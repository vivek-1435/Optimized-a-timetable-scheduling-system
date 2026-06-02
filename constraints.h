/*
============================================================
  UNIVERSITY TIMETABLE SYSTEM - CONSTRAINT CHECKER
  File: constraints.h

  This file implements ALL HARD CONSTRAINTS.
  A proposed class assignment is ONLY accepted if ALL
  hard constraints pass.

  Hard constraints checked:
    1. Room Collision      - no two classes in same room at same time
    2. Room Capacity       - room must fit all students
    3. Teacher Conflict    - teacher can only teach one class at a time
    4. Student Conflict    - student cannot attend two classes at once
    5. Room Type Match     - lab subject must be in lab, etc.
    6. Valid Time Slot     - must be within operating hours
    7. Consecutive Slots   - labs needing 2 slots must get adjacent periods
    8. Teacher Availability- teacher must not be blocked at that time
============================================================
*/

#pragma once
#include "university.h"
#include <unordered_map>
#include <unordered_set>

// ─────────────────────────────────────────────────────────
//  SCHEDULE STATE
//  Tracks what is already assigned so we can quickly check
//  whether a new assignment would violate any hard constraint.
// ─────────────────────────────────────────────────────────
struct ScheduleState {
    // roomId → set of occupied time slots
    std::map<int, std::set<TimeSlot>> roomOccupied;

    // teacherId → set of occupied time slots
    std::map<int, std::set<TimeSlot>> teacherOccupied;

    // studentId → set of occupied time slots
    std::map<int, std::set<TimeSlot>> studentOccupied;

    // groupId → how many entries have been scheduled so far
    std::map<int, int> groupScheduledCount;

    // All scheduled entries (the actual timetable being built)
    std::vector<TimetableEntry> entries;

    // Mark a slot (and possibly next slot for duration=2) as occupied
    void occupy(const TimetableEntry& e, const std::vector<int>& studentIds) {
        for (int d = 0; d < e.duration; ++d) {
            TimeSlot s = { e.slot.day, e.slot.period + d };
            roomOccupied[e.roomId].insert(s);
            teacherOccupied[e.teacherId].insert(s);
            for (int sid : studentIds)
                studentOccupied[sid].insert(s);
        }
        groupScheduledCount[e.groupId]++;
        entries.push_back(e);
    }

    // Check if a room is free for a given slot (and next slot if duration=2)
    bool isRoomFree(int roomId, const TimeSlot& slot, int duration) const {
        auto it = roomOccupied.find(roomId);
        if (it == roomOccupied.end()) return true;
        for (int d = 0; d < duration; ++d) {
            TimeSlot s = { slot.day, slot.period + d };
            if (it->second.count(s)) return false;
        }
        return true;
    }

    bool isTeacherFree(int teacherId, const TimeSlot& slot, int duration) const {
        auto it = teacherOccupied.find(teacherId);
        if (it == teacherOccupied.end()) return true;
        for (int d = 0; d < duration; ++d) {
            TimeSlot s = { slot.day, slot.period + d };
            if (it->second.count(s)) return false;
        }
        return true;
    }

    bool areStudentsFree(const std::vector<int>& studentIds,
                         const TimeSlot& slot, int duration) const {
        for (int sid : studentIds) {
            auto it = studentOccupied.find(sid);
            if (it == studentOccupied.end()) continue;
            for (int d = 0; d < duration; ++d) {
                TimeSlot s = { slot.day, slot.period + d };
                if (it->second.count(s)) return false;
            }
        }
        return true;
    }

    int scheduledCount(int groupId) const {
        auto it = groupScheduledCount.find(groupId);
        return it == groupScheduledCount.end() ? 0 : it->second;
    }
};

// ─────────────────────────────────────────────────────────
//  CONSTRAINT CHECKER
//  Call canSchedule() before adding any entry.
//  It returns true only if ALL hard constraints pass.
// ─────────────────────────────────────────────────────────
class ConstraintChecker {
public:
    const University& uni;

    explicit ConstraintChecker(const University& u) : uni(u) {}

    // ── Main check: can we place this entry in the current state? ──
    // Returns true if ALL hard constraints are satisfied.
    // If 'reason' is provided, fills it with the first violation found.
    bool canSchedule(const ScheduleState& state,
                     const TimetableEntry& entry,
                     const ClassGroup& group,
                     std::string* reason = nullptr) const
    {
        const Subject& subj   = uni.getSubject(entry.subjectId);
        const Room&    room   = uni.getRoom(entry.roomId);
        const Teacher& teacher= uni.getTeacher(entry.teacherId);
        int duration          = entry.duration;
        const TimeSlot& slot  = entry.slot;

        // ── Constraint 1: Valid time slot ──────────────────
        // All slots (including slot+1 for labs) must be valid
        for (int d = 0; d < duration; ++d) {
            TimeSlot s = { slot.day, slot.period + d };
            if (!uni.isValidSlot(s)) {
                if (reason) *reason = "Invalid slot: " + s.label(uni.startHour);
                return false;
            }
        }

        // ── Constraint 2: Consecutive slots for labs ───────
        // If duration=2, period and period+1 must be consecutive
        // AND must not cross the lunch break
        if (duration == 2) {
            TimeSlot next = { slot.day, slot.period + 1 };
            if (!uni.isValidSlot(next)) {
                if (reason) *reason = "Second lab slot crosses lunch or end of day";
                return false;
            }
        }

        // ── Constraint 3: Room type must match subject type ─
        if (!room.canHost(subj.type)) {
            if (reason) *reason = "Room type mismatch: room=" +
                roomTypeName(room.type) + " subject=" + subjectTypeName(subj.type);
            return false;
        }

        // ── Constraint 4: Room capacity must be enough ─────
        if (room.capacity < group.size()) {
            if (reason) *reason = "Room capacity " + std::to_string(room.capacity) +
                " < group size " + std::to_string(group.size());
            return false;
        }

        // ── Constraint 5: Room must not be occupied ────────
        if (!state.isRoomFree(entry.roomId, slot, duration)) {
            if (reason) *reason = "Room " + room.code + " already occupied at " +
                slot.label(uni.startHour);
            return false;
        }

        // ── Constraint 6: Teacher must not be occupied ─────
        if (!state.isTeacherFree(entry.teacherId, slot, duration)) {
            if (reason) *reason = "Teacher " + teacher.name +
                " already teaching at " + slot.label(uni.startHour);
            return false;
        }

        // ── Constraint 7: Teacher must be available ────────
        // (not on leave / blocked for this slot)
        for (int d = 0; d < duration; ++d) {
            TimeSlot s = { slot.day, slot.period + d };
            if (!teacher.isAvailable(s)) {
                if (reason) *reason = "Teacher " + teacher.name +
                    " unavailable at " + s.label(uni.startHour);
                return false;
            }
        }

        // ── Constraint 8: Students must not have conflict ──
        // No student in this group can have another class at the same time
        if (!state.areStudentsFree(group.studentIds, slot, duration)) {
            if (reason) *reason = "Student conflict for group " + group.label +
                " at " + slot.label(uni.startHour);
            return false;
        }

        // All constraints passed!
        return true;
    }

    // ── Check how many hard constraints the full schedule violates ──
    // Used to evaluate a complete or partial timetable.
    int countViolations(const ScheduleState& state) const {
        // Re-run full validation on all entries
        ScheduleState fresh;
        int violations = 0;

        for (const auto& entry : state.entries) {
            const ClassGroup& group = uni.getGroup(entry.groupId);
            std::string reason;
            if (!canSchedule(fresh, entry, group, &reason)) {
                violations++;
                // still "add" it so subsequent checks detect clashes with it
            }
            fresh.occupy(entry, group.studentIds);
        }

        return violations;
    }
};
