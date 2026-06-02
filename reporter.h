/*
============================================================
  UNIVERSITY TIMETABLE SYSTEM - REPORT GENERATOR
  File: reporter.h

  Generates all output views:
    1. Master timetable (all entries sorted by day/time)
    2. Room-wise schedule (what happens in each room each day)
    3. Teacher-wise timetable (each teacher's weekly schedule)
    4. Student-wise timetable (each student's personal schedule)
    5. Analytics report (metrics: conflicts, movement, utilization)
============================================================
*/

#pragma once
#include "optimizer.h"
#include <fstream>
#include <map>
#include <set>
#include <iomanip>

// Separator line helpers
static void line(char ch = '-', int len = 65) {
    for (int i = 0; i < len; ++i) std::cout << ch;
    std::cout << "\n";
}

class Reporter {
public:
    const University&  uni;
    const ScheduleState& state;
    CostCalculator     costCalc;
    ConstraintChecker  checker;

    Reporter(const University& u, const ScheduleState& s)
        : uni(u), state(s), costCalc(u), checker(u) {}

    // ─────────────────────────────────────────────────────
    //  1. MASTER TIMETABLE
    //  Shows all scheduled entries, sorted by day → time
    // ─────────────────────────────────────────────────────
    void printMasterTimetable() const {
        std::cout << "\n";
        line('=');
        std::cout << "  MASTER TIMETABLE\n";
        line('=');

        // Group entries by day
        std::map<Day, std::vector<const TimetableEntry*>> byDay;
        for (const auto& e : state.entries)
            byDay[e.slot.day].push_back(&e);

        for (auto& [day, entries] : byDay) {
            std::cout << "\n  ── " << dayName(day) << " ──────────────────────────────────────\n";
            std::cout << "  " << std::left
                      << std::setw(10) << "Time"
                      << std::setw(28) << "Subject"
                      << std::setw(12) << "Room"
                      << std::setw(20) << "Teacher"
                      << "Group\n";
            line('-');

            // Sort by period
            std::sort(entries.begin(), entries.end(),
                [](const auto* a, const auto* b){ return a->slot.period < b->slot.period; });

            for (const auto* e : entries) {
                const Subject& subj    = uni.getSubject(e->subjectId);
                const Room&    room    = uni.getRoom(e->roomId);
                const Teacher& teacher = uni.getTeacher(e->teacherId);
                const ClassGroup& grp  = uni.getGroup(e->groupId);

                std::cout << "  " << std::left
                          << std::setw(10) << e->slot.clockTime(uni.startHour)
                          << std::setw(28) << subj.name.substr(0, 26)
                          << std::setw(12) << room.code
                          << std::setw(20) << teacher.name.substr(0, 18)
                          << grp.label;
                if (e->duration > 1)
                    std::cout << " [" << e->duration << "h lab]";
                std::cout << "\n";
            }
        }
        std::cout << "\n";
    }

    // ─────────────────────────────────────────────────────
    //  2. ROOM-WISE SCHEDULE
    //  Shows each room's weekly usage
    // ─────────────────────────────────────────────────────
    void printRoomSchedules() const {
        std::cout << "\n";
        line('=');
        std::cout << "  ROOM-WISE SCHEDULE\n";
        line('=');

        for (const auto& room : uni.rooms) {
            // Find all entries in this room
            std::vector<const TimetableEntry*> roomEntries;
            for (const auto& e : state.entries)
                if (e.roomId == room.id) roomEntries.push_back(&e);

            if (roomEntries.empty()) continue;

            std::cout << "\n  Room " << room.code
                      << "  [" << roomTypeName(room.type) << "]"
                      << "  Capacity=" << room.capacity
                      << "  Floor=" << room.floor
                      << "\n";

            std::sort(roomEntries.begin(), roomEntries.end(),
                [](const auto* a, const auto* b){ return a->slot < b->slot; });

            for (const auto* e : roomEntries) {
                const Subject& subj    = uni.getSubject(e->subjectId);
                const Teacher& teacher = uni.getTeacher(e->teacherId);
                const ClassGroup& grp  = uni.getGroup(e->groupId);
                std::cout << "    " << std::left
                          << std::setw(14) << e->slot.label(uni.startHour)
                          << std::setw(28) << subj.name.substr(0, 26)
                          << std::setw(20) << teacher.name.substr(0, 18)
                          << "Students=" << grp.size()
                          << "\n";
            }
        }
    }

    // ─────────────────────────────────────────────────────
    //  3. TEACHER-WISE TIMETABLE
    //  Each teacher's weekly schedule
    // ─────────────────────────────────────────────────────
    void printTeacherTimetables() const {
        std::cout << "\n";
        line('=');
        std::cout << "  TEACHER-WISE TIMETABLE\n";
        line('=');

        for (const auto& teacher : uni.teachers) {
            std::vector<const TimetableEntry*> myClasses;
            for (const auto& e : state.entries)
                if (e.teacherId == teacher.id) myClasses.push_back(&e);

            if (myClasses.empty()) {
                std::cout << "\n  " << teacher.name << " → No classes scheduled\n";
                continue;
            }

            std::sort(myClasses.begin(), myClasses.end(),
                [](const auto* a, const auto* b){ return a->slot < b->slot; });

            std::cout << "\n  Teacher: " << teacher.name << "\n";
            line('-', 55);

            Day lastDay = static_cast<Day>(-1);
            for (const auto* e : myClasses) {
                if (e->slot.day != lastDay) {
                    std::cout << "  " << dayName(e->slot.day) << ":\n";
                    lastDay = e->slot.day;
                }
                const Subject& subj   = uni.getSubject(e->subjectId);
                const Room&    room   = uni.getRoom(e->roomId);
                const ClassGroup& grp = uni.getGroup(e->groupId);
                std::cout << "    " << std::left
                          << std::setw(10) << e->slot.clockTime(uni.startHour)
                          << std::setw(28) << subj.name.substr(0, 26)
                          << "Room=" << std::setw(10) << room.code
                          << "Students=" << grp.size()
                          << "\n";
            }

            // Teacher movement stats
            double moveScore = teacherDayMovement(teacher.id);
            std::cout << "  Movement cost: " << std::fixed
                      << std::setprecision(1) << moveScore << "\n";
        }
    }

    // ─────────────────────────────────────────────────────
    //  4. STUDENT-WISE TIMETABLE
    //  Each student's personal weekly schedule
    //  (Only prints first 10 students to keep output manageable)
    // ─────────────────────────────────────────────────────
    void printStudentTimetables(int limit = 5) const {
        std::cout << "\n";
        line('=');
        std::cout << "  STUDENT-WISE TIMETABLE  (showing first " << limit << " students)\n";
        line('=');

        int count = 0;
        for (const auto& student : uni.students) {
            if (count++ >= limit) break;

            // Find all entries this student is enrolled in
            std::vector<const TimetableEntry*> myClasses;
            for (const auto& e : state.entries) {
                const ClassGroup& grp = uni.getGroup(e.groupId);
                for (int sid : grp.studentIds) {
                    if (sid == student.id) {
                        myClasses.push_back(&e);
                        break;
                    }
                }
            }

            std::sort(myClasses.begin(), myClasses.end(),
                [](const auto* a, const auto* b){ return a->slot < b->slot; });

            std::cout << "\n  Student: " << student.name
                      << "  [" << programName(student.program) << " Sem "
                      << student.semester << "]\n";
            line('-', 55);

            Day lastDay = static_cast<Day>(-1);
            int prevRoom = -1;
            double totalMove = 0.0;

            for (const auto* e : myClasses) {
                if (e->slot.day != lastDay) {
                    std::cout << "  " << dayName(e->slot.day) << ":\n";
                    lastDay  = e->slot.day;
                    prevRoom = -1;  // reset room tracking per day
                }
                const Subject& subj = uni.getSubject(e->subjectId);
                const Room&    room = uni.getRoom(e->roomId);

                double move = (prevRoom >= 0) ? uni.movementCost(prevRoom, e->roomId) : 0.0;
                totalMove += move;

                std::cout << "    " << std::left
                          << std::setw(10) << e->slot.clockTime(uni.startHour)
                          << std::setw(28) << subj.name.substr(0, 26)
                          << "Room=" << std::setw(10) << room.code;
                if (move > 0)
                    std::cout << " [move=" << std::setprecision(1) << move << "]";
                std::cout << "\n";

                prevRoom = e->roomId;
            }
            std::cout << "  Total weekly movement cost: "
                      << std::setprecision(2) << totalMove << "\n";
        }
    }

    // ─────────────────────────────────────────────────────
    //  5. ANALYTICS REPORT
    //  Metrics measuring the quality of the schedule
    // ─────────────────────────────────────────────────────
    void printAnalytics() const {
        std::cout << "\n";
        line('=');
        std::cout << "  ANALYTICS REPORT\n";
        line('=');

        // ── Hard constraint violations ──────────────────────
        int violations = checker.countViolations(state);
        std::cout << "\n  HARD CONSTRAINTS\n";
        std::cout << "  Violations found  : " << violations
                  << (violations == 0 ? "  ✓ (Perfect!)" : "  ✗ (Fix required)") << "\n";

        // ── Scheduling completeness ─────────────────────────
        std::cout << "\n  SCHEDULING COMPLETENESS\n";
        int fullyScheduled = 0;
        int partiallyScheduled = 0;
        int totalGroupsNeeded = 0;
        for (const auto& grp : uni.groups) {
            const Subject& subj = uni.getSubject(grp.subjectId);
            int needed = subj.weeklySlots;
            int got    = state.scheduledCount(grp.id);
            totalGroupsNeeded++;
            if (got >= needed) fullyScheduled++;
            else if (got > 0)  partiallyScheduled++;
        }
        std::cout << "  Groups fully scheduled    : " << fullyScheduled
                  << " / " << totalGroupsNeeded << "\n";
        std::cout << "  Groups partially scheduled: " << partiallyScheduled << "\n";
        std::cout << "  Total entries created     : " << state.entries.size() << "\n";

        // ── Room utilization ───────────────────────────────
        std::cout << "\n  ROOM UTILIZATION\n";
        int totalSlots = (int)uni.allValidSlots().size();
        int totalRooms = (int)uni.rooms.size();
        int occupied   = (int)state.entries.size();
        int available  = totalSlots * totalRooms;
        double util    = available > 0 ? (double)occupied / available * 100.0 : 0.0;
        std::cout << "  Total room-slots available: " << available << "\n";
        std::cout << "  Room-slots occupied       : " << occupied  << "\n";
        std::cout << "  Utilization rate          : " << std::fixed
                  << std::setprecision(1) << util << "%\n";

        // ── Movement statistics ────────────────────────────
        std::cout << "\n  MOVEMENT STATISTICS\n";
        double totalStudentMove  = countTotalMovement();
        int    buildingSwitches  = countBuildingSwitches();
        int    floorChanges      = countFloorChanges();
        double avgGap            = averageIdleGap();

        std::cout << "  Total student movement cost : " << std::fixed
                  << std::setprecision(2) << totalStudentMove << "\n";
        std::cout << "  Total building switches     : " << buildingSwitches << "\n";
        std::cout << "  Total floor changes         : " << floorChanges << "\n";
        std::cout << "  Average idle gap (periods)  : " << std::fixed
                  << std::setprecision(2) << avgGap << "\n";

        // ── Soft cost breakdown ────────────────────────────
        std::cout << "\n  SOFT CONSTRAINT COSTS\n";
        costCalc.printCostBreakdown(state);

        // ── Student comfort score ──────────────────────────
        // 100 = perfect comfort (no movement, no gaps)
        // Lower score = more movement/gaps
        double comfortScore = computeComfortScore();
        std::cout << "\n  STUDENT COMFORT SCORE  : " << std::fixed
                  << std::setprecision(1) << comfortScore << " / 100\n";

        // ── Per-subject scheduling check ───────────────────
        std::cout << "\n  SUBJECT SCHEDULING STATUS\n";
        line('-', 55);
        std::cout << "  " << std::left
                  << std::setw(25) << "Subject"
                  << std::setw(10) << "Required"
                  << std::setw(10) << "Scheduled"
                  << "Status\n";
        line('-', 55);

        for (const auto& grp : uni.groups) {
            const Subject& subj = uni.getSubject(grp.subjectId);
            int needed = subj.weeklySlots;
            int got    = state.scheduledCount(grp.id);
            std::string status = (got >= needed) ? "OK" : "INCOMPLETE";
            std::cout << "  " << std::left
                      << std::setw(25) << grp.label.substr(0, 23)
                      << std::setw(10) << needed
                      << std::setw(10) << got
                      << status << "\n";
        }

        line('=');
    }

    // ── Save timetable to a text file ──────────────────────
    void saveToFile(const std::string& filename) const {
        std::ofstream out(filename);
        if (!out.is_open()) {
            std::cerr << "[Reporter] Could not open file: " << filename << "\n";
            return;
        }

        out << "UNIVERSITY TIMETABLE\n";
        out << std::string(60, '=') << "\n\n";

        for (const auto& e : state.entries) {
            const Subject& subj    = uni.getSubject(e.subjectId);
            const Room&    room    = uni.getRoom(e.roomId);
            const Teacher& teacher = uni.getTeacher(e.teacherId);
            const ClassGroup& grp  = uni.getGroup(e.groupId);

            out << dayShort(e.slot.day) << " "
                << e.slot.clockTime(uni.startHour) << "  |  "
                << std::left << std::setw(25) << subj.name
                << "Room=" << std::setw(10) << room.code
                << "Teacher=" << std::setw(15) << teacher.name
                << "Group=" << grp.label << "\n";
        }

        out << "\n" << std::string(60, '=') << "\n";
        std::cout << "[Reporter] Timetable saved to: " << filename << "\n";
    }

private:
    // ── Helpers for analytics ──────────────────────────────

    double countTotalMovement() const {
        double total = 0.0;
        std::map<int, std::vector<std::pair<TimeSlot, int>>> studentSchedule;
        for (const auto& e : state.entries) {
            const ClassGroup& grp = uni.getGroup(e.groupId);
            for (int sid : grp.studentIds)
                studentSchedule[sid].push_back({ e.slot, e.roomId });
        }
        for (auto& [sid, classes] : studentSchedule) {
            std::sort(classes.begin(), classes.end(),
                [](const auto& a, const auto& b){ return a.first < b.first; });
            for (int i = 1; i < (int)classes.size(); ++i)
                if (classes[i-1].first.day == classes[i].first.day)
                    total += uni.movementCost(classes[i-1].second, classes[i].second);
        }
        return total;
    }

    int countBuildingSwitches() const {
        int switches = 0;
        std::map<int, std::vector<std::pair<TimeSlot, int>>> studentSchedule;
        for (const auto& e : state.entries) {
            const ClassGroup& grp = uni.getGroup(e.groupId);
            for (int sid : grp.studentIds)
                studentSchedule[sid].push_back({ e.slot, e.roomId });
        }
        for (auto& [sid, classes] : studentSchedule) {
            std::sort(classes.begin(), classes.end(),
                [](const auto& a, const auto& b){ return a.first < b.first; });
            for (int i = 1; i < (int)classes.size(); ++i) {
                if (classes[i-1].first.day != classes[i].first.day) continue;
                int b1 = uni.getRoom(classes[i-1].second).buildingId;
                int b2 = uni.getRoom(classes[i].second).buildingId;
                if (b1 != b2) switches++;
            }
        }
        return switches;
    }

    int countFloorChanges() const {
        int changes = 0;
        std::map<int, std::vector<std::pair<TimeSlot, int>>> studentSchedule;
        for (const auto& e : state.entries) {
            const ClassGroup& grp = uni.getGroup(e.groupId);
            for (int sid : grp.studentIds)
                studentSchedule[sid].push_back({ e.slot, e.roomId });
        }
        for (auto& [sid, classes] : studentSchedule) {
            std::sort(classes.begin(), classes.end(),
                [](const auto& a, const auto& b){ return a.first < b.first; });
            for (int i = 1; i < (int)classes.size(); ++i) {
                if (classes[i-1].first.day != classes[i].first.day) continue;
                const Room& r1 = uni.getRoom(classes[i-1].second);
                const Room& r2 = uni.getRoom(classes[i].second);
                if (r1.buildingId == r2.buildingId && r1.floor != r2.floor)
                    changes++;
            }
        }
        return changes;
    }

    double averageIdleGap() const {
        double totalGap  = 0.0;
        int    gapCount  = 0;
        std::map<int, std::vector<TimeSlot>> studentSlots;
        for (const auto& e : state.entries) {
            const ClassGroup& grp = uni.getGroup(e.groupId);
            for (int sid : grp.studentIds)
                studentSlots[sid].push_back(e.slot);
        }
        for (auto& [sid, slots] : studentSlots) {
            std::sort(slots.begin(), slots.end());
            for (int i = 1; i < (int)slots.size(); ++i) {
                if (slots[i-1].day != slots[i].day) continue;
                int gap = slots[i].period - slots[i-1].period - 1;
                if (gap > 0) { totalGap += gap; gapCount++; }
            }
        }
        return gapCount > 0 ? totalGap / gapCount : 0.0;
    }

    double teacherDayMovement(int teacherId) const {
        double cost = 0.0;
        std::vector<std::pair<TimeSlot, int>> classes;
        for (const auto& e : state.entries)
            if (e.teacherId == teacherId) classes.push_back({ e.slot, e.roomId });
        std::sort(classes.begin(), classes.end(),
            [](const auto& a, const auto& b){ return a.first < b.first; });
        for (int i = 1; i < (int)classes.size(); ++i)
            if (classes[i-1].first.day == classes[i].first.day)
                cost += uni.movementCost(classes[i-1].second, classes[i].second);
        return cost;
    }

    double computeComfortScore() const {
        // Score starts at 100, deducted for movement and gaps
        double score = 100.0;
        double move  = countTotalMovement();
        double gap   = averageIdleGap();
        int    sw    = countBuildingSwitches();

        // Normalize against student count
        int n = std::max(1, (int)uni.students.size());
        score -= std::min(40.0, move / n * 5.0);
        score -= std::min(30.0, gap * 10.0);
        score -= std::min(20.0, sw / (double)n * 100.0);
        return std::max(0.0, score);
    }
};
