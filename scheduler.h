/*
============================================================
  UNIVERSITY TIMETABLE SYSTEM - GREEDY SCHEDULER
  File: scheduler.h

  This is the FIRST PASS scheduler.
  Goal: Generate a VALID (zero hard violations) timetable.

  Algorithm:
    For each ClassGroup (sorted by hardest to schedule first):
      For each slot needed (weeklySlots times):
        Try every time slot × room combination:
          → If all hard constraints pass → assign it
          → Otherwise try next option

  This is a greedy approach.
  After this, the Optimizer (optimizer.h) will improve
  the schedule on soft constraints (movement, gaps, etc.)
============================================================
*/

#pragma once
#include "constraints.h"
#include <algorithm>
#include <random>
#include <chrono>

class Scheduler {
public:
    University&        uni;
    ConstraintChecker  checker;

    explicit Scheduler(University& u) : uni(u), checker(u) {}

    // ─────────────────────────────────────────────────────
    //  MAIN SCHEDULE METHOD
    //  Returns a ScheduleState with all entries assigned.
    //  Groups that could not be fully scheduled are listed
    //  in 'unscheduledGroups'.
    // ─────────────────────────────────────────────────────
    ScheduleState schedule(std::vector<int>& unscheduledGroups) {
        ScheduleState state;
        unscheduledGroups.clear();

        // Step 1: Sort groups from hardest to schedule to easiest.
        //   Hardest = lab groups (need specific room type + consecutive slots)
        //           + large groups (fewer compatible rooms)
        //           + more weekly slots needed
        std::vector<int> groupOrder = buildSchedulingOrder();

        std::cout << "\n[Scheduler] Scheduling " << groupOrder.size() << " groups...\n";

        // Step 2: For each group, assign the required number of weekly slots
        for (int gid : groupOrder) {
            ClassGroup& group = uni.getGroup(gid);
            const Subject& subj = uni.getSubject(group.subjectId);

            int slotsNeeded  = subj.weeklySlots;   // e.g. 4 lectures / 2 labs per week
            int duration     = subj.slotDuration;  // 1 = normal, 2 = consecutive lab

            int scheduled = 0;

            // Find all rooms compatible with this subject and group size
            std::vector<int> compatibleRooms =
                uni.findCompatibleRooms(group.subjectId, group.size());

            if (compatibleRooms.empty()) {
                std::cout << "  [WARN] No compatible room for: " << group.label
                          << " (size=" << group.size() << ", type="
                          << subjectTypeName(subj.type) << ")\n";
                unscheduledGroups.push_back(gid);
                continue;
            }

            // Try all valid time slots
            std::vector<TimeSlot> allSlots = uni.allValidSlots();

            // Spread classes across the week: try to not put all slots on same day
            // We do this by iterating days in round-robin for each required slot
            for (int attempt = 0; attempt < slotsNeeded; ++attempt) {
                bool found = false;

                // Try each slot in order
                for (const TimeSlot& slot : allSlots) {

                    // Skip: this slot is needed on a day we already used for this group
                    // (helps spread across the week naturally)
                    if (alreadyOnDay(state, gid, slot.day) && slotsNeeded > 1)
                        continue;

                    for (int roomId : compatibleRooms) {
                        TimetableEntry entry;
                        entry.groupId   = gid;
                        entry.subjectId = group.subjectId;
                        entry.teacherId = group.teacherId;
                        entry.roomId    = roomId;
                        entry.slot      = slot;
                        entry.duration  = duration;

                        // Check ALL hard constraints
                        std::string reason;
                        if (checker.canSchedule(state, entry, group, &reason)) {
                            // Constraint passed → add to schedule
                            state.occupy(entry, group.studentIds);
                            scheduled++;
                            found = true;
                            break;  // move to next required slot
                        }
                    }
                    if (found) break;
                }

                // If we couldn't find a slot even ignoring day-spread constraint:
                if (!found) {
                    // Retry without the "spread across days" restriction
                    for (const TimeSlot& slot : allSlots) {
                        for (int roomId : compatibleRooms) {
                            TimetableEntry entry;
                            entry.groupId   = gid;
                            entry.subjectId = group.subjectId;
                            entry.teacherId = group.teacherId;
                            entry.roomId    = roomId;
                            entry.slot      = slot;
                            entry.duration  = duration;

                            std::string reason;
                            if (checker.canSchedule(state, entry, group, &reason)) {
                                state.occupy(entry, group.studentIds);
                                scheduled++;
                                found = true;
                                break;
                            }
                        }
                        if (found) break;
                    }
                }

                if (!found) {
                    std::cout << "  [WARN] Could not find slot #" << (attempt+1)
                              << " for group: " << group.label << "\n";
                }
            }

            if (scheduled < slotsNeeded) {
                unscheduledGroups.push_back(gid);
                std::cout << "  [WARN] " << group.label
                          << " only got " << scheduled << "/" << slotsNeeded
                          << " slots\n";
            } else {
                // Uncomment for verbose output:
                // std::cout << "  [OK] " << group.label << " → " << scheduled << " slots\n";
            }
        }

        std::cout << "[Scheduler] Done. Entries scheduled: "
                  << state.entries.size() << "\n";
        std::cout << "[Scheduler] Groups not fully scheduled: "
                  << unscheduledGroups.size() << "\n";

        return state;
    }

private:
    // ─────────────────────────────────────────────────────
    //  SCHEDULING ORDER
    //  Schedule harder groups first (lab groups, large groups)
    //  so they get first pick of rooms and slots.
    // ─────────────────────────────────────────────────────
    std::vector<int> buildSchedulingOrder() const {
        std::vector<std::pair<int,int>> scored; // (priority score, groupId)

        for (const auto& group : uni.groups) {
            const Subject& subj = uni.getSubject(group.subjectId);
            int score = 0;

            // Labs are hardest (need specific rooms + consecutive slots)
            if (subj.type == SubjectType::LAB) score += 100;

            // Large groups are harder (fewer rooms big enough)
            score += group.size();

            // More weekly slots = more constraints
            score += subj.weeklySlots * 10;

            scored.push_back({ score, group.id });
        }

        // Sort descending: highest score (hardest) first
        std::sort(scored.begin(), scored.end(),
                  [](const auto& a, const auto& b){ return a.first > b.first; });

        std::vector<int> order;
        for (const auto& [score, gid] : scored)
            order.push_back(gid);
        return order;
    }

    // Check if a group already has a class on the given day
    bool alreadyOnDay(const ScheduleState& state, int groupId, Day day) const {
        for (const auto& entry : state.entries) {
            if (entry.groupId == groupId && entry.slot.day == day)
                return true;
        }
        return false;
    }
};
