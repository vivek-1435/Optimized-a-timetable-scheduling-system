#pragma once
#include "university.h"
#include "constraints.h"
#include <fstream>
#include <algorithm>

class CSVReporter {
public:
    const University&    uni;
    const ScheduleState& state;

    CSVReporter(const University& u, const ScheduleState& s)
        : uni(u), state(s) {}

    // ── 1. Master Timetable ────────────────────────────────
    void saveMasterTimetable(const std::string& path) {
        std::ofstream f(path);
        f << "Day,Time,Subject,SubjectCode,Room,Floor,Building,"
             "Teacher,Group,Type,Duration\n";

        auto sorted = state.entries;
        std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) {
            if (a.slot.day != b.slot.day) return a.slot.day < b.slot.day;
            return a.slot.period < b.slot.period;
        });

        for (const auto& e : sorted) {
            const Subject& subj    = uni.getSubject(e.subjectId);
            const Room&    room    = uni.getRoom(e.roomId);
            const Teacher& teacher = uni.getTeacher(e.teacherId);
            const ClassGroup& grp  = uni.getGroup(e.groupId);
            const Building& bldg   = uni.getBuilding(room.buildingId);

            f << dayShort(e.slot.day)            << ","
              << e.slot.clockTime(uni.startHour)  << ","
              << quote(subj.name)                 << ","
              << subj.code                        << ","
              << room.code                        << ","
              << room.floor                       << ","
              << quote(bldg.name)                 << ","
              << quote(teacher.name)              << ","
              << grp.label                        << ","
              << subjectTypeName(subj.type)        << ","
              << e.duration                       << "\n";
        }
        std::cout << "[CSV] Master timetable saved: " << path << "\n";
    }

    // ── 2. Teacher-wise Timetable ──────────────────────────
    void saveTeacherTimetables(const std::string& path) {
        std::ofstream f(path);
        f << "Teacher,Day,Time,Subject,Room,Group,Duration\n";

        for (const auto& teacher : uni.teachers) {
            auto entries = getTeacherEntries(teacher.id);
            for (const auto& e : entries) {
                const Subject&    subj = uni.getSubject(e.subjectId);
                const Room&       room = uni.getRoom(e.roomId);
                const ClassGroup& grp  = uni.getGroup(e.groupId);

                f << quote(teacher.name)            << ","
                  << dayShort(e.slot.day)            << ","
                  << e.slot.clockTime(uni.startHour) << ","
                  << quote(subj.name)               << ","
                  << room.code                      << ","
                  << grp.label                      << ","
                  << e.duration                     << "\n";
            }
        }
        std::cout << "[CSV] Teacher timetables saved: " << path << "\n";
    }

    // ── 3. Student-wise Timetable ──────────────────────────
    void saveStudentTimetables(const std::string& path) {
        std::ofstream f(path);
        f << "StudentId,StudentName,Day,Time,Subject,Room,Teacher,Group\n";

        for (const auto& student : uni.students) {
            auto entries = getStudentEntries(student.id);
            for (const auto& e : entries) {
                const Subject&    subj    = uni.getSubject(e.subjectId);
                const Room&       room    = uni.getRoom(e.roomId);
                const Teacher&    teacher = uni.getTeacher(e.teacherId);
                const ClassGroup& grp     = uni.getGroup(e.groupId);

                f << student.id                     << ","
                  << quote(student.name)            << ","
                  << dayShort(e.slot.day)            << ","
                  << e.slot.clockTime(uni.startHour) << ","
                  << quote(subj.name)               << ","
                  << room.code                      << ","
                  << quote(teacher.name)            << ","
                  << grp.label                      << "\n";
            }
        }
        std::cout << "[CSV] Student timetables saved: " << path << "\n";
    }

    // ── Save all three at once ─────────────────────────────
    void saveAll(const std::string& folder) {
        saveMasterTimetable(folder + "master_timetable.csv");
        saveTeacherTimetables(folder + "teacher_timetables.csv");
        saveStudentTimetables(folder + "student_timetables.csv");
    }

private:
    // Wrap string in quotes if it contains a comma
    std::string quote(const std::string& s) {
        if (s.find(',') != std::string::npos)
            return "\"" + s + "\"";
        return s;
    }

    std::vector<TimetableEntry> getTeacherEntries(int teacherId) {
        std::vector<TimetableEntry> result;
        for (const auto& e : state.entries)
            if (e.teacherId == teacherId) result.push_back(e);
        std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
            if (a.slot.day != b.slot.day) return a.slot.day < b.slot.day;
            return a.slot.period < b.slot.period;
        });
        return result;
    }

    std::vector<TimetableEntry> getStudentEntries(int studentId) {
        std::vector<TimetableEntry> result;
        for (const auto& e : state.entries) {
            const ClassGroup& grp = uni.getGroup(e.groupId);
            for (int sid : grp.studentIds) {
                if (sid == studentId) { result.push_back(e); break; }
            }
        }
        std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
            if (a.slot.day != b.slot.day) return a.slot.day < b.slot.day;
            return a.slot.period < b.slot.period;
        });
        return result;
    }
};