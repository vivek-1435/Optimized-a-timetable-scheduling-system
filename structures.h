/*
============================================================
  UNIVERSITY TIMETABLE SYSTEM - DATA STRUCTURES
  File: structures.h

  This file defines everything the system needs to know about:
    - The campus (buildings, floors, rooms)
    - Academic entities (programs, subjects, sections)
    - People (teachers, students)
    - Time (days, slots)
    - A timetable entry (one class scheduled at a time/room)
============================================================
*/

#pragma once
#include <string>
#include <vector>
#include <set>
#include <map>
#include <iostream>
#include <iomanip>
#include <sstream>

// ─────────────────────────────────────────────────────────
//  ENUMERATIONS
// ─────────────────────────────────────────────────────────

// Types of rooms on campus
enum class RoomType {
    CLASSROOM,     // regular lecture room
    LAB,           // computer / science / networking lab
    SEMINAR_HALL   // large hall for seminars or workshops
};

// What kind of session a subject needs
enum class SubjectType {
    LECTURE,   // theory class → needs classroom or seminar hall
    LAB,       // practical   → needs a lab
    SEMINAR,   // seminar     → needs seminar hall or classroom
    WORKSHOP   // workshop    → needs lab or seminar hall
};

// Academic programs offered by the university
enum class Program {
    BTECH, MTECH, MBA, MCA,
    POLYTECHNIC, DIPLOMA, RESEARCH
};

// Days of the week (Mon–Sat)
enum class Day { MON=0, TUE, WED, THU, FRI, SAT };

// Helper: convert Day to readable string
inline std::string dayName(Day d) {
    switch(d) {
        case Day::MON: return "Monday";
        case Day::TUE: return "Tuesday";
        case Day::WED: return "Wednesday";
        case Day::THU: return "Thursday";
        case Day::FRI: return "Friday";
        case Day::SAT: return "Saturday";
    }
    return "?";
}

// Helper: convert Day to short string
inline std::string dayShort(Day d) {
    switch(d) {
        case Day::MON: return "Mon";
        case Day::TUE: return "Tue";
        case Day::WED: return "Wed";
        case Day::THU: return "Thu";
        case Day::FRI: return "Fri";
        case Day::SAT: return "Sat";
    }
    return "?";
}

// Helper: program to string
inline std::string programName(Program p) {
    switch(p) {
        case Program::BTECH:       return "B.Tech";
        case Program::MTECH:       return "M.Tech";
        case Program::MBA:         return "MBA";
        case Program::MCA:         return "MCA";
        case Program::POLYTECHNIC: return "Polytechnic";
        case Program::DIPLOMA:     return "Diploma";
        case Program::RESEARCH:    return "Research";
    }
    return "?";
}

// Helper: roomtype to string
inline std::string roomTypeName(RoomType t) {
    switch(t) {
        case RoomType::CLASSROOM:    return "Classroom";
        case RoomType::LAB:          return "Lab";
        case RoomType::SEMINAR_HALL: return "Seminar Hall";
    }
    return "?";
}

// Helper: subjecttype to string
inline std::string subjectTypeName(SubjectType t) {
    switch(t) {
        case SubjectType::LECTURE:  return "Lecture";
        case SubjectType::LAB:      return "Lab";
        case SubjectType::SEMINAR:  return "Seminar";
        case SubjectType::WORKSHOP: return "Workshop";
    }
    return "?";
}

// ─────────────────────────────────────────────────────────
//  TIME SLOT
//  A time slot = one period on one day.
//  Example: Monday 9:00 AM = slot {MON, 0}
// ─────────────────────────────────────────────────────────
struct TimeSlot {
    Day day;
    int period;  // 0-indexed: 0=9am, 1=10am, ..., 7=5pm (for 8 periods/day)

    bool operator==(const TimeSlot& o) const {
        return day == o.day && period == o.period;
    }
    bool operator<(const TimeSlot& o) const {
        if (day != o.day) return day < o.day;
        return period < o.period;
    }

    // Returns the clock time as a string e.g. "09:00"
    std::string clockTime(int startHour = 9) const {
        int hour = startHour + period;
        std::ostringstream oss;
        oss << std::setw(2) << std::setfill('0') << hour << ":00";
        return oss.str();
    }

    // Full label e.g. "Mon 09:00"
    std::string label(int startHour = 9) const {
        return dayShort(day) + " " + clockTime(startHour);
    }
};

// ─────────────────────────────────────────────────────────
//  ROOM
//  Represents one physical room in a building.
// ─────────────────────────────────────────────────────────
struct Room {
    int         id;
    std::string code;       // e.g. "A-2-101" = Building A, Floor 2, Room 101
    int         buildingId;
    int         floor;
    RoomType    type;
    int         capacity;   // max students that can sit here
    bool        hasProjector;
    bool        hasComputers;

    // Can this room host a given subject type?
    bool canHost(SubjectType subjectType) const {
        switch(subjectType) {
            case SubjectType::LECTURE:  return type == RoomType::CLASSROOM
                                            || type == RoomType::SEMINAR_HALL;
            case SubjectType::LAB:      return type == RoomType::LAB;
            case SubjectType::SEMINAR:  return type == RoomType::SEMINAR_HALL
                                            || type == RoomType::CLASSROOM;
            case SubjectType::WORKSHOP: return type == RoomType::LAB
                                            || type == RoomType::SEMINAR_HALL;
        }
        return false;
    }

    void print() const {
        std::cout << "  Room [" << id << "] " << code
                  << "  Type=" << roomTypeName(type)
                  << "  Cap=" << capacity
                  << "  Floor=" << floor
                  << "  Building=" << buildingId
                  << "\n";
    }
};

// ─────────────────────────────────────────────────────────
//  BUILDING
//  A campus building identified by an id and name.
//  We store campus coordinates (x, y) so we can compute
//  distance between buildings.
// ─────────────────────────────────────────────────────────
struct Building {
    int         id;
    std::string name;   // e.g. "Block A"
    int         floors;
    double      x, y;   // campus map coordinates (meters)

    void print() const {
        std::cout << "  Building [" << id << "] " << name
                  << "  Floors=" << floors
                  << "  Location=(" << x << "," << y << ")\n";
    }
};

// ─────────────────────────────────────────────────────────
//  SUBJECT
//  One academic subject, e.g. "Data Structures", "Networks Lab"
// ─────────────────────────────────────────────────────────
struct Subject {
    int         id;
    std::string name;
    std::string code;           // e.g. "CS301"
    SubjectType type;
    Program     program;
    int         semester;
    int         weeklySlots;    // how many slots needed per week
    int         slotDuration;   // 1 = normal, 2 = double (for labs needing consecutive periods)
    bool        isElective;     // true = students choose this, false = mandatory for all

    void print() const {
        std::cout << "  Subject [" << id << "] " << name
                  << "  (" << code << ")"
                  << "  Type=" << subjectTypeName(type)
                  << "  Program=" << programName(program)
                  << "  Sem=" << semester
                  << "  Slots/week=" << weeklySlots
                  << "  Duration=" << slotDuration
                  << (isElective ? "  [Elective]" : "  [Core]")
                  << "\n";
    }
};

// ─────────────────────────────────────────────────────────
//  TEACHER
//  A faculty member who teaches one or more subjects.
// ─────────────────────────────────────────────────────────
struct Teacher {
    int                  id;
    std::string          name;
    std::vector<int>     subjectIds;       // which subjects this teacher can teach
    std::set<TimeSlot>   unavailableSlots; // blocked (leave, meetings, etc.)
    int                  preferredBuilding; // -1 = no preference

    bool canTeach(int subjectId) const {
        for (int s : subjectIds)
            if (s == subjectId) return true;
        return false;
    }

    bool isAvailable(const TimeSlot& slot) const {
        return unavailableSlots.find(slot) == unavailableSlots.end();
    }

    void print() const {
        std::cout << "  Teacher [" << id << "] " << name
                  << "  Teaches " << subjectIds.size() << " subject(s)";
        if (preferredBuilding >= 0)
            std::cout << "  PreferBuilding=" << preferredBuilding;
        std::cout << "\n";
    }
};

// ─────────────────────────────────────────────────────────
//  STUDENT
//  One enrolled student with their subject list.
// ─────────────────────────────────────────────────────────
struct Student {
    int              id;
    std::string      name;
    int              sectionId;
    Program          program;
    int              semester;
    std::vector<int> enrolledSubjectIds; // all subjects this student takes

    void print() const {
        std::cout << "  Student [" << id << "] " << name
                  << "  Section=" << sectionId
                  << "  Program=" << programName(program)
                  << "  Sem=" << semester
                  << "  Subjects=" << enrolledSubjectIds.size()
                  << "\n";
    }
};

// ─────────────────────────────────────────────────────────
//  CLASS GROUP
//  A group of students who attend the SAME subject together.
//  Example: All 60 students → one group for core "Maths"
//           20 students     → one group for elective "AI"
//  The scheduler creates one timetable entry per ClassGroup.
// ─────────────────────────────────────────────────────────
struct ClassGroup {
    int              id;
    int              subjectId;
    int              teacherId;
    std::vector<int> studentIds;  // students in this group
    std::string      label;       // e.g. "CS3A-DataStructures" or "CS3-AI-Elective"

    int size() const { return (int)studentIds.size(); }

    void print() const {
        std::cout << "  Group [" << id << "] " << label
                  << "  Subject=" << subjectId
                  << "  Teacher=" << teacherId
                  << "  Students=" << studentIds.size()
                  << "\n";
    }
};

// ─────────────────────────────────────────────────────────
//  TIMETABLE ENTRY
//  One scheduled class: a group, in a room, at a time.
//  This is the OUTPUT the scheduler produces.
// ─────────────────────────────────────────────────────────
struct TimetableEntry {
    int       groupId;
    int       subjectId;
    int       teacherId;
    int       roomId;
    TimeSlot  slot;
    int       duration;  // number of consecutive periods (1 or 2 for labs)

    void print(const std::string& roomCode,
               const std::string& subjectName,
               const std::string& teacherName,
               int startHour = 9) const
    {
        std::cout << "    " << std::left << std::setw(12) << slot.label(startHour)
                  << "  " << std::setw(25) << subjectName
                  << "  Room: " << std::setw(10) << roomCode
                  << "  Teacher: " << teacherName
                  << (duration > 1 ? "  [" + std::to_string(duration) + "-slot lab]" : "")
                  << "\n";
    }
};
