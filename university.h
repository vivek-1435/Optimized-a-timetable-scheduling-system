/*
============================================================
  UNIVERSITY TIMETABLE SYSTEM - UNIVERSITY DATA STORE
  File: university.h

  The University class holds all data about the campus:
    - Buildings and rooms
    - Subjects, teachers, students
    - Class groups (who takes what with whom)
    - Time configuration

  Think of this as the "database" for the whole system.
============================================================
*/

#pragma once
#include "structures.h"
#include <algorithm>
#include <stdexcept>
#include <cmath>

class University {
public:
    // ── Campus configuration ──────────────────────────────
    int  periodsPerDay   = 8;   // 9 AM to 5 PM = 8 periods
    int  startHour       = 9;   // university opens at 9 AM
    int  daysPerWeek     = 6;   // Monday to Saturday
    int  lunchPeriod     = 4;   // period index 4 = 1 PM (no classes during lunch)
    int  maxBreakPeriods = 2;   // soft limit: gap between classes should be ≤ 2 periods

    // ── All campus entities ───────────────────────────────
    std::vector<Building>      buildings;
    std::vector<Room>          rooms;
    std::vector<Subject>       subjects;
    std::vector<Teacher>       teachers;
    std::vector<Student>       students;
    std::vector<ClassGroup>    groups;    // scheduling units

    // ─────────────────────────────────────────────────────
    //  ADD methods (used during setup)
    // ─────────────────────────────────────────────────────

    void addBuilding(Building b) {
        buildings.push_back(b);
    }

    void addRoom(Room r) {
        rooms.push_back(r);
    }

    void addSubject(Subject s) {
        subjects.push_back(s);
    }

    void addTeacher(Teacher t) {
        teachers.push_back(t);
    }

    void addStudent(Student s) {
        students.push_back(s);
    }

    void addGroup(ClassGroup g) {
        groups.push_back(g);
    }

    // ─────────────────────────────────────────────────────
    //  LOOKUP methods (used during scheduling)
    // ─────────────────────────────────────────────────────

    Room& getRoom(int id) {
        for (auto& r : rooms) if (r.id == id) return r;
        throw std::runtime_error("Room not found: " + std::to_string(id));
    }

    const Room& getRoom(int id) const {
        for (const auto& r : rooms) if (r.id == id) return r;
        throw std::runtime_error("Room not found: " + std::to_string(id));
    }

    Subject& getSubject(int id) {
        for (auto& s : subjects) if (s.id == id) return s;
        throw std::runtime_error("Subject not found: " + std::to_string(id));
    }

    const Subject& getSubject(int id) const {
        for (const auto& s : subjects) if (s.id == id) return s;
        throw std::runtime_error("Subject not found: " + std::to_string(id));
    }

    Teacher& getTeacher(int id) {
        for (auto& t : teachers) if (t.id == id) return t;
        throw std::runtime_error("Teacher not found: " + std::to_string(id));
    }

    const Teacher& getTeacher(int id) const {
        for (const auto& t : teachers) if (t.id == id) return t;
        throw std::runtime_error("Teacher not found: " + std::to_string(id));
    }

    Building& getBuilding(int id) {
        for (auto& b : buildings) if (b.id == id) return b;
        throw std::runtime_error("Building not found: " + std::to_string(id));
    }

    const Building& getBuilding(int id) const {
        for (const auto& b : buildings) if (b.id == id) return b;
        throw std::runtime_error("Building not found: " + std::to_string(id));
    }

    ClassGroup& getGroup(int id) {
        for (auto& g : groups) if (g.id == id) return g;
        throw std::runtime_error("Group not found: " + std::to_string(id));
    }
    const ClassGroup& getGroup(int id) const {
        for (const auto& g : groups) if (g.id == id) return g;
        throw std::runtime_error("Group not found: " + std::to_string(id));
    }

    // ─────────────────────────────────────────────────────
    //  TIME SLOT UTILITIES
    // ─────────────────────────────────────────────────────

    // Returns all valid time slots for the week
    // (excludes lunch period)
    std::vector<TimeSlot> allValidSlots() const {
        std::vector<TimeSlot> slots;
        for (int d = 0; d < daysPerWeek; ++d) {
            for (int p = 0; p < periodsPerDay; ++p) {
                if (p == lunchPeriod) continue;  // skip lunch
                slots.push_back({ static_cast<Day>(d), p });
            }
        }
        return slots;
    }

    // Check if a slot is valid (within hours, not lunch)
    bool isValidSlot(const TimeSlot& slot) const {
        int d = static_cast<int>(slot.day);
        if (d < 0 || d >= daysPerWeek) return false;
        if (slot.period < 0 || slot.period >= periodsPerDay) return false;
        if (slot.period == lunchPeriod) return false;
        return true;
    }

    // Are two slots consecutive on the same day?
    bool areConsecutive(const TimeSlot& a, const TimeSlot& b) const {
        return (a.day == b.day) && (b.period == a.period + 1);
    }

    // Is the next period (slot+1) a valid schedulable slot?
    bool nextSlotValid(const TimeSlot& slot) const {
        TimeSlot next = { slot.day, slot.period + 1 };
        return isValidSlot(next);
    }

    // ─────────────────────────────────────────────────────
    //  ROOM FINDING UTILITIES
    // ─────────────────────────────────────────────────────

    // Returns rooms that can physically host a given subject
    // with at least 'studentCount' capacity.
    // Sorted by capacity (smallest fitting room first → better utilization)
    std::vector<int> findCompatibleRooms(int subjectId, int studentCount) const {
        const Subject& subj = getSubject(subjectId);
        std::vector<int> result;

        for (const auto& room : rooms) {
            // Room type must match subject type
            if (!room.canHost(subj.type)) continue;
            // Room must be big enough
            if (room.capacity < studentCount) continue;
            result.push_back(room.id);
        }

        // Sort: smallest room that fits = less waste
        std::sort(result.begin(), result.end(), [&](int a, int b) {
            return getRoom(a).capacity < getRoom(b).capacity;
        });

        return result;
    }

    // ─────────────────────────────────────────────────────
    //  MOVEMENT COST CALCULATION
    //  Used by the optimizer to measure how much students
    //  have to travel between consecutive classes.
    // ─────────────────────────────────────────────────────

    // Distance between two buildings (Euclidean on campus map)
    double buildingDistance(int bId1, int bId2) const {
        if (bId1 == bId2) return 0.0;
        const Building& b1 = getBuilding(bId1);
        const Building& b2 = getBuilding(bId2);
        double dx = b1.x - b2.x;
        double dy = b1.y - b2.y;
        return std::sqrt(dx*dx + dy*dy);
    }

    // Movement cost from one room to another.
    // This is a composite score:
    //   - Same room          = 0 (no movement)
    //   - Same floor         = 1 (small walk)
    //   - Different floor    = 2 × floor_diff (stairs/elevator)
    //   - Different building = 10 + campus_distance (big penalty)
    double movementCost(int fromRoomId, int toRoomId) const {
        if (fromRoomId < 0 || toRoomId < 0) return 0.0;
        if (fromRoomId == toRoomId) return 0.0;

        const Room& from = getRoom(fromRoomId);
        const Room& to   = getRoom(toRoomId);

        // Different building: heavy penalty + distance
        if (from.buildingId != to.buildingId) {
            return 10.0 + buildingDistance(from.buildingId, to.buildingId);
        }

        // Same building, different floor: floor penalty
        int floorDiff = std::abs(from.floor - to.floor);
        if (floorDiff > 0) {
            return 2.0 * floorDiff;
        }

        // Same floor, different room: small walk
        return 1.0;
    }

    // ─────────────────────────────────────────────────────
    //  PRINT SUMMARY
    // ─────────────────────────────────────────────────────
    void printSummary() const {
        std::cout << "\n╔══════════════════════════════════════════╗\n";
        std::cout <<   "║        UNIVERSITY CAMPUS SUMMARY         ║\n";
        std::cout <<   "╚══════════════════════════════════════════╝\n";
        std::cout << "  Buildings : " << buildings.size() << "\n";
        std::cout << "  Rooms     : " << rooms.size() << "\n";
        std::cout << "  Subjects  : " << subjects.size() << "\n";
        std::cout << "  Teachers  : " << teachers.size() << "\n";
        std::cout << "  Students  : " << students.size() << "\n";
        std::cout << "  Groups    : " << groups.size() << " (scheduling units)\n";

        int classrooms = 0, labs = 0, halls = 0;
        for (const auto& r : rooms) {
            if (r.type == RoomType::CLASSROOM)    classrooms++;
            else if (r.type == RoomType::LAB)     labs++;
            else                                   halls++;
        }
        std::cout << "  Room breakdown: "
                  << classrooms << " classrooms, "
                  << labs       << " labs, "
                  << halls      << " seminar halls\n";

        std::cout << "  Schedule  : "
                  << daysPerWeek << " days × "
                  << periodsPerDay << " periods (starting " << startHour << ":00)\n";

        std::cout << "\n  Buildings:\n";
        for (const auto& b : buildings) b.print();
        std::cout << "\n";
    }
};
