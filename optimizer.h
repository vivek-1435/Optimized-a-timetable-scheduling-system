/*
============================================================
  UNIVERSITY TIMETABLE SYSTEM - SOFT CONSTRAINT OPTIMIZER
  File: optimizer.h

  SECOND PASS after the greedy scheduler.
  Takes a valid schedule and tries to IMPROVE it on:
    1. Student movement cost (building switches, floor changes)
    2. Teacher movement cost
    3. Idle gaps between classes
    4. Room utilization (avoid oversized rooms)
    5. Congestion (avoid too many classes starting at same time)

  Algorithm: SIMULATED ANNEALING
  ─────────────────────────────────────────────────────────
  Simulated Annealing (SA) is a probabilistic optimization
  technique inspired by the annealing process in metallurgy.

  How it works:
    - Start with the greedy schedule (initial solution)
    - At each step, make a small random change (swap room or slot)
    - If the change IMPROVES cost → always accept it
    - If the change WORSENS cost  → accept it with probability
        P = exp(-delta_cost / temperature)
      This lets us escape local minima.
    - Gradually lower the "temperature" → fewer bad moves accepted
    - Result: a near-optimal schedule

  Temperature schedule: T = T_start × (cooling_rate ^ iteration)
============================================================
*/

#pragma once
#include "constraints.h"
#include <random>
#include <cmath>
#include <chrono>
#include <functional>

// ─────────────────────────────────────────────────────────
//  COST CALCULATOR
//  Computes the total "soft cost" of a schedule.
//  Lower is better.
// ─────────────────────────────────────────────────────────
class CostCalculator {
public:
    const University& uni;

    // Weights for each soft constraint (tunable)
    double wMovement      = 1.0;   // student movement cost
    double wTeacherMove   = 0.5;   // teacher movement cost
    double wIdleGap       = 2.0;   // penalty per excess idle period
    double wRoomWaste     = 0.3;   // penalty for empty seats
    double wCongestion    = 1.5;   // penalty for simultaneous big classes

    explicit CostCalculator(const University& u) : uni(u) {}

    // ── Total soft cost of the whole schedule ──────────────
    double totalCost(const ScheduleState& state) const {
        return studentMovementCost(state)
             + teacherMovementCost(state)
             + idleGapCost(state)
             + roomWasteCost(state)
             + congestionCost(state);
    }

    // ── 1. Student movement cost ───────────────────────────
    // For each student, look at consecutive classes on the same day.
    // If the rooms are far apart → high cost.
    double studentMovementCost(const ScheduleState& state) const {
        double cost = 0.0;

        // Build per-student schedule: studentId → sorted list of (slot, roomId)
        std::map<int, std::vector<std::pair<TimeSlot, int>>> studentSchedule;

        for (const auto& entry : state.entries) {
            const ClassGroup& group = uni.getGroup(entry.groupId);
            for (int sid : group.studentIds) {
                studentSchedule[sid].push_back({ entry.slot, entry.roomId });
            }
        }

        // For each student, sort by day then period and sum movement between consecutive classes
        for (auto& [sid, classes] : studentSchedule) {
            std::sort(classes.begin(), classes.end(),
                [](const auto& a, const auto& b){ return a.first < b.first; });

            for (int i = 1; i < (int)classes.size(); ++i) {
                const TimeSlot& prev = classes[i-1].first;
                const TimeSlot& curr = classes[i].first;
                int prevRoom = classes[i-1].second;
                int currRoom = classes[i].second;

                // Only count movement between consecutive classes on the same day
                if (prev.day == curr.day) {
                    cost += uni.movementCost(prevRoom, currRoom);
                }
            }
        }

        return cost * wMovement;
    }

    // ── 2. Teacher movement cost ───────────────────────────
    double teacherMovementCost(const ScheduleState& state) const {
        double cost = 0.0;

        std::map<int, std::vector<std::pair<TimeSlot, int>>> teacherSchedule;
        for (const auto& entry : state.entries) {
            teacherSchedule[entry.teacherId].push_back({ entry.slot, entry.roomId });
        }

        for (auto& [tid, classes] : teacherSchedule) {
            std::sort(classes.begin(), classes.end(),
                [](const auto& a, const auto& b){ return a.first < b.first; });

            for (int i = 1; i < (int)classes.size(); ++i) {
                if (classes[i-1].first.day == classes[i].first.day) {
                    cost += uni.movementCost(classes[i-1].second, classes[i].second);
                }
            }
        }

        return cost * wTeacherMove;
    }

    // ── 3. Idle gap cost ───────────────────────────────────
    // Penalize students who have long gaps between classes on the same day.
    // A gap of 1 period (lunch) is normal → not penalized.
    // A gap of 2+ periods → penalized.
    double idleGapCost(const ScheduleState& state) const {
        double cost = 0.0;

        std::map<int, std::vector<TimeSlot>> studentDayClasses;
        for (const auto& entry : state.entries) {
            const ClassGroup& group = uni.getGroup(entry.groupId);
            for (int sid : group.studentIds) {
                studentDayClasses[sid].push_back(entry.slot);
            }
        }

        for (auto& [sid, slots] : studentDayClasses) {
            std::sort(slots.begin(), slots.end());

            for (int i = 1; i < (int)slots.size(); ++i) {
                if (slots[i-1].day != slots[i].day) continue;

                int gap = slots[i].period - slots[i-1].period - 1;
                // Account for lunch period: if gap crosses lunchPeriod, one slot is free anyway
                if (slots[i-1].period < uni.lunchPeriod && slots[i].period > uni.lunchPeriod)
                    gap--;  // lunch period doesn't count as a "wasted" gap

                if (gap > uni.maxBreakPeriods) {
                    // Only penalize excess gap beyond the allowed maximum
                    cost += (gap - uni.maxBreakPeriods);
                }
            }
        }

        return cost * wIdleGap;
    }

    // ── 4. Room waste cost ─────────────────────────────────
    // Penalize assigning a 20-student group to a 200-seat hall.
    // We want room capacity to be close to group size.
    double roomWasteCost(const ScheduleState& state) const {
        double cost = 0.0;

        for (const auto& entry : state.entries) {
            const ClassGroup& group = uni.getGroup(entry.groupId);
            const Room& room = uni.getRoom(entry.roomId);
            int wasted = room.capacity - group.size();
            if (wasted > 0) cost += wasted * 0.01;  // small penalty per empty seat
        }

        return cost * wRoomWaste;
    }

    // ── 5. Congestion cost ─────────────────────────────────
    // Penalize time slots where many large groups are scheduled simultaneously.
    // This represents students all moving around campus at the same time.
    double congestionCost(const ScheduleState& state) const {
        double cost = 0.0;

        // Count total students per slot
        std::map<TimeSlot, int> slotLoad;
        for (const auto& entry : state.entries) {
            const ClassGroup& group = uni.getGroup(entry.groupId);
            slotLoad[entry.slot] += group.size();
        }

        // Penalize slots with unusually high load
        int totalStudents = (int)uni.students.size();
        double avgLoad = totalStudents > 0 ? (double)totalStudents / uni.allValidSlots().size() : 1.0;

        for (const auto& [slot, load] : slotLoad) {
            if (load > avgLoad * 2.0) {  // slot has more than 2x average load
                cost += (load - avgLoad * 2.0);
            }
        }

        return cost * wCongestion;
    }

    // ── Breakdown print ────────────────────────────────────
    void printCostBreakdown(const ScheduleState& state) const {
        double move  = studentMovementCost(state);
        double tmove = teacherMovementCost(state);
        double gap   = idleGapCost(state);
        double waste = roomWasteCost(state);
        double cong  = congestionCost(state);
        double total = move + tmove + gap + waste + cong;

        std::cout << "  Cost breakdown:\n";
        std::cout << "    Student movement  : " << std::fixed << std::setprecision(2) << move  << "\n";
        std::cout << "    Teacher movement  : " << std::fixed << std::setprecision(2) << tmove << "\n";
        std::cout << "    Idle gaps         : " << std::fixed << std::setprecision(2) << gap   << "\n";
        std::cout << "    Room waste        : " << std::fixed << std::setprecision(2) << waste << "\n";
        std::cout << "    Congestion        : " << std::fixed << std::setprecision(2) << cong  << "\n";
        std::cout << "    ─────────────────────────────────────\n";
        std::cout << "    TOTAL SOFT COST   : " << std::fixed << std::setprecision(2) << total << "\n";
    }
};

// ─────────────────────────────────────────────────────────
//  SIMULATED ANNEALING OPTIMIZER
// ─────────────────────────────────────────────────────────
class Optimizer {
public:
    University&       uni;
    ConstraintChecker checker;
    CostCalculator    costCalc;

    // SA parameters
    double startTemperature = 1000.0;
    double coolingRate      = 0.995;
    int    maxIterations    = 5000;

    explicit Optimizer(University& u)
        : uni(u), checker(u), costCalc(u) {}

    // ── Entry point ────────────────────────────────────────
    // Takes the schedule from the greedy scheduler and improves it.
    // Returns the improved schedule.
    ScheduleState optimize(const ScheduleState& initial) {
        std::cout << "\n[Optimizer] Starting Simulated Annealing...\n";

        ScheduleState current = initial;
        double currentCost    = costCalc.totalCost(current);

        ScheduleState best    = current;
        double bestCost       = currentCost;

        std::cout << "  Initial soft cost: " << std::fixed << std::setprecision(2)
                  << currentCost << "\n";
        costCalc.printCostBreakdown(current);

        // Random number generation
        std::mt19937 rng(std::chrono::steady_clock::now().time_since_epoch().count());
        std::uniform_real_distribution<double> prob(0.0, 1.0);

        double temperature = startTemperature;
        int    accepted    = 0;
        int    rejected    = 0;

        std::vector<TimeSlot> allSlots = uni.allValidSlots();
        std::vector<int>      allRooms;
        for (const auto& r : uni.rooms) allRooms.push_back(r.id);

        for (int iter = 0; iter < maxIterations; ++iter) {
            // ── Generate a neighbour solution ──────────────
            // Pick a random entry and try to:
            //   Move A: reassign it to a different room
            //   Move B: reassign it to a different time slot
            // (50/50 chance of each move type)

            if (current.entries.empty()) break;

            std::uniform_int_distribution<int> entryDist(0, (int)current.entries.size()-1);
            int entryIdx = entryDist(rng);

            ScheduleState neighbor = current;
            bool validNeighbor = false;

            if (prob(rng) < 0.5) {
                // Move A: try a different room
                validNeighbor = tryRoomSwap(neighbor, entryIdx, allRooms, rng);
            } else {
                // Move B: try a different time slot
                validNeighbor = trySlotSwap(neighbor, entryIdx, allSlots, rng);
            }

            if (!validNeighbor) {
                rejected++;
                continue;
            }

            // ── Evaluate the neighbour ─────────────────────
            double neighborCost = costCalc.totalCost(neighbor);
            double delta        = neighborCost - currentCost;

            // ── Accept or reject ───────────────────────────
            bool accept = false;
            if (delta < 0) {
                // Improvement → always accept
                accept = true;
            } else {
                // Worse → accept with probability P = exp(-delta/T)
                double p = std::exp(-delta / temperature);
                accept = (prob(rng) < p);
            }

            if (accept) {
                current     = neighbor;
                currentCost = neighborCost;
                accepted++;

                if (currentCost < bestCost) {
                    best     = current;
                    bestCost = currentCost;
                }
            } else {
                rejected++;
            }

            // ── Cool down temperature ──────────────────────
            temperature *= coolingRate;

            // Print progress every 1000 iterations
            if ((iter + 1) % 1000 == 0) {
                std::cout << "  Iter " << std::setw(5) << (iter+1)
                          << "  Temp=" << std::fixed << std::setprecision(1) << temperature
                          << "  Cost=" << std::fixed << std::setprecision(2) << bestCost
                          << "  Accepted=" << accepted << "\n";
            }
        }

        std::cout << "\n[Optimizer] Done.\n";
        std::cout << "  Final soft cost  : " << std::fixed << std::setprecision(2)
                  << bestCost << "\n";
        std::cout << "  Improvement      : " << std::fixed << std::setprecision(2)
                  << (initialCost_ - bestCost) << " ("
                  << std::setprecision(1)
                  << (initialCost_ > 0 ? (initialCost_ - bestCost) / initialCost_ * 100 : 0)
                  << "% better)\n";
        std::cout << "  Accepted moves   : " << accepted << "\n";
        std::cout << "  Rejected moves   : " << rejected << "\n";
        costCalc.printCostBreakdown(best);

        return best;
    }

private:
    double initialCost_ = 0.0;

    // ── Room swap: change the room of one entry ────────────
    // Returns true if a valid neighbour was created.
    bool tryRoomSwap(ScheduleState& state, int entryIdx,
                     const std::vector<int>& allRooms,
                     std::mt19937& rng)
    {
        TimetableEntry& entry = state.entries[entryIdx];
        const ClassGroup& group = uni.getGroup(entry.groupId);

        // Find compatible rooms for this subject + group size
        std::vector<int> candidates =
            uni.findCompatibleRooms(entry.subjectId, group.size());

        if (candidates.size() <= 1) return false;

        // Remove the current room from candidates
        candidates.erase(
            std::remove(candidates.begin(), candidates.end(), entry.roomId),
            candidates.end());
        if (candidates.empty()) return false;

        // Pick a random different room
        std::uniform_int_distribution<int> dist(0, (int)candidates.size()-1);
        int newRoom = candidates[dist(rng)];

        // Temporarily remove this entry and check if new room works
        int oldRoom = entry.roomId;
        entry.roomId = newRoom;

        // Quick conflict check: is the new room free at this slot?
        // (We need to check against other entries, not this one)
        int duration = entry.duration;
        for (const auto& other : state.entries) {
            if (&other == &entry) continue;
            for (int d = 0; d < duration; ++d) {
                TimeSlot s = { entry.slot.day, entry.slot.period + d };
                for (int od = 0; od < other.duration; ++od) {
                    TimeSlot os = { other.slot.day, other.slot.period + od };
                    if (other.roomId == newRoom && s == os) {
                        entry.roomId = oldRoom;  // revert
                        return false;
                    }
                }
            }
        }

        // Also check room type compatibility
        if (!uni.getRoom(newRoom).canHost(uni.getSubject(entry.subjectId).type)) {
            entry.roomId = oldRoom;
            return false;
        }

        // Update the occupancy maps
        // state.roomOccupied[oldRoom].erase(entry.slot);
        // state.roomOccupied[newRoom].insert(entry.slot);
        // return true;
        // Update the occupancy maps for ALL duration slots (fixes bug for 2-period labs)

        for (int d = 0; d < duration; ++d) {
            TimeSlot s = { entry.slot.day, entry.slot.period + d };
            state.roomOccupied[oldRoom].erase(s);
            state.roomOccupied[newRoom].insert(s);
        }
        return true;
    }

    // ── Slot swap: change the time slot of one entry ───────
    bool trySlotSwap(ScheduleState& state, int entryIdx,
                     const std::vector<TimeSlot>& allSlots,
                     std::mt19937& rng)
    {
        TimetableEntry& entry = state.entries[entryIdx];
        const ClassGroup& group = uni.getGroup(entry.groupId);
        int duration = entry.duration;

        // Pick a random slot
        std::uniform_int_distribution<int> dist(0, (int)allSlots.size()-1);
        TimeSlot newSlot = allSlots[dist(rng)];

        if (newSlot == entry.slot) return false;

        // For duration=2, ensure next slot is also valid
        if (duration == 2) {
            TimeSlot next = { newSlot.day, newSlot.period + 1 };
            if (!uni.isValidSlot(next)) return false;
        }

        // Check: room free at new slot?
        if (!state.isRoomFree(entry.roomId, newSlot, duration)) return false;

        // Check: teacher free at new slot?
        if (!state.isTeacherFree(entry.teacherId, newSlot, duration)) return false;

        // Check: all students free at new slot?
        if (!state.areStudentsFree(group.studentIds, newSlot, duration)) return false;

        // Check: teacher available at new slot?
        const Teacher& teacher = uni.getTeacher(entry.teacherId);
        for (int d = 0; d < duration; ++d) {
            TimeSlot s = { newSlot.day, newSlot.period + d };
            if (!teacher.isAvailable(s)) return false;
        }

        // Apply the change: update occupancy maps
        // Remove old slot occupancies
        for (int d = 0; d < duration; ++d) {
            TimeSlot s = { entry.slot.day, entry.slot.period + d };
            state.roomOccupied[entry.roomId].erase(s);
            state.teacherOccupied[entry.teacherId].erase(s);
            for (int sid : group.studentIds)
                state.studentOccupied[sid].erase(s);
        }

        // Add new slot occupancies
       // TimeSlot oldSlot = entry.slot;
        entry.slot = newSlot;
        for (int d = 0; d < duration; ++d) {
            TimeSlot s = { newSlot.day, newSlot.period + d };
            state.roomOccupied[entry.roomId].insert(s);
            state.teacherOccupied[entry.teacherId].insert(s);
            for (int sid : group.studentIds)
                state.studentOccupied[sid].insert(s);
        }

        return true;
    }

    // Called at start of optimize()
    void captureInitialCost(const ScheduleState& s) {
        initialCost_ = costCalc.totalCost(s);
    }

public:
    void setInitialCost(const ScheduleState& s) {
        initialCost_ = costCalc.totalCost(s);
    }
};
