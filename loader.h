#pragma once
#include "university.h"
#include <fstream>
#include <sstream>
#include <stdexcept>

// ── Helper: split a CSV line respecting quoted fields ──
std::vector<std::string> splitCSV(const std::string& line) {
    std::vector<std::string> fields;
    std::string field;
    bool inQuotes = false;
    for (char c : line) {
        if (c == '"') { inQuotes = !inQuotes; }
        else if (c == ',' && !inQuotes) { fields.push_back(field); field.clear(); }
        else { field += c; }
    }
    fields.push_back(field);
    return fields;
}

// ── Helper: split "1,2,3" into vector<int> ──
std::vector<int> splitInts(const std::string& s) {
    std::vector<int> result;
    std::stringstream ss(s);
    std::string token;
    while (std::getline(ss, token, ',')) {
        token.erase(0, token.find_first_not_of(" "));
        token.erase(token.find_last_not_of(" ") + 1);
        if (!token.empty()) result.push_back(std::stoi(token));
    }
    return result;
}

// ── Helper: parse unavailable slots "MON-0,TUE-2" ──
std::set<TimeSlot> parseUnavailable(const std::string& s) {
    std::set<TimeSlot> result;
    if (s.empty()) return result;
    std::stringstream ss(s);
    std::string token;
    std::map<std::string, Day> dayMap = {
        {"MON", Day::MON}, {"TUE", Day::TUE}, {"WED", Day::WED},
        {"THU", Day::THU}, {"FRI", Day::FRI}, {"SAT", Day::SAT}
    };
    while (std::getline(ss, token, ',')) {
        auto dash = token.find('-');
        if (dash == std::string::npos) continue;
        std::string dayStr = token.substr(0, dash);
        int period = std::stoi(token.substr(dash + 1));
        if (dayMap.count(dayStr))
            result.insert({ dayMap[dayStr], period });
    }
    return result;
}

University loadUniversityFromCSV(const std::string& folder) {
    University uni;
    std::string line;

    // ── Buildings ──────────────────────────────────────────
    {
        std::ifstream f(folder + "buildings.csv");
        if (!f) throw std::runtime_error("Cannot open buildings.csv");
        std::getline(f, line); // skip header
        while (std::getline(f, line)) {
            if (line.empty()) continue;
            auto col = splitCSV(line);
            Building b;
            b.id     = std::stoi(col[0]);
            b.name   = col[1];
            b.floors = std::stoi(col[2]);
            b.x      = std::stod(col[3]);
            b.y      = std::stod(col[4]);
            uni.addBuilding(b);
        }
    }

    // ── Rooms ──────────────────────────────────────────────
    {
        std::ifstream f(folder + "rooms.csv");
        if (!f) throw std::runtime_error("Cannot open rooms.csv");
        std::getline(f, line);
        while (std::getline(f, line)) {
            if (line.empty()) continue;
            auto col = splitCSV(line);
            Room r;
            r.id         = std::stoi(col[0]);
            r.code       = col[1];
            r.buildingId = std::stoi(col[2]);
            r.floor      = std::stoi(col[3]);
            std::string type = col[4];
            if      (type == "CLASSROOM")    r.type = RoomType::CLASSROOM;
            else if (type == "LAB")          r.type = RoomType::LAB;
            else                             r.type = RoomType::SEMINAR_HALL;
            r.capacity               = std::stoi(col[5]);
            r.hasProjector           = std::stoi(col[6]);
            r.hasComputers           = std::stoi(col[7]);
            uni.addRoom(r);
        }
    }

    // ── Subjects ───────────────────────────────────────────
    {
        std::ifstream f(folder + "subjects.csv");
        if (!f) throw std::runtime_error("Cannot open subjects.csv");
        std::getline(f, line);
        while (std::getline(f, line)) {
            if (line.empty()) continue;
            auto col = splitCSV(line);
            Subject s;
            s.id           = std::stoi(col[0]);
            s.name         = col[1];
            s.code         = col[2];
            std::string type = col[3];
            if      (type == "LECTURE")  s.type = SubjectType::LECTURE;
            else if (type == "LAB")      s.type = SubjectType::LAB;
            else if (type == "SEMINAR")  s.type = SubjectType::SEMINAR;
            else                         s.type = SubjectType::WORKSHOP;
            std::string prog = col[4];
            if      (prog == "BTECH") s.program = Program::BTECH;
            else if (prog == "MTECH") s.program = Program::MTECH;
            else if (prog == "MBA")   s.program = Program::MBA;
            else if (prog == "MCA")   s.program = Program::MCA;
            else                      s.program = Program::BTECH;
            s.semester     = std::stoi(col[5]);
            s.weeklySlots  = std::stoi(col[6]);
            s.slotDuration = std::stoi(col[7]);
            s.isElective   = std::stoi(col[8]);
            uni.addSubject(s);
        }
    }

    // ── Teachers ───────────────────────────────────────────
    {
        std::ifstream f(folder + "teachers.csv");
        if (!f) throw std::runtime_error("Cannot open teachers.csv");
        std::getline(f, line);
        while (std::getline(f, line)) {
            if (line.empty()) continue;
            auto col = splitCSV(line);
            Teacher t;
            t.id                = std::stoi(col[0]);
            t.name              = col[1];
            t.subjectIds        = splitInts(col[2]);
            t.preferredBuilding = std::stoi(col[3]);
            t.unavailableSlots  = parseUnavailable(col[4]);
            uni.addTeacher(t);
        }
    }

    // ── Students ───────────────────────────────────────────
    {
        std::ifstream f(folder + "students.csv");
        if (!f) throw std::runtime_error("Cannot open students.csv");
        std::getline(f, line);
        while (std::getline(f, line)) {
            if (line.empty()) continue;
            auto col = splitCSV(line);
            Student s;
            s.id                  = std::stoi(col[0]);
            s.name                = col[1];
            s.sectionId           = std::stoi(col[2]);
            std::string prog      = col[3];
            if      (prog == "BTECH") s.program = Program::BTECH;
            else if (prog == "MBA")   s.program = Program::MBA;
            else if (prog == "MCA")   s.program = Program::MCA;
            else                      s.program = Program::BTECH;
            s.semester            = std::stoi(col[4]);
            s.enrolledSubjectIds  = splitInts(col[5]);
            uni.addStudent(s);
        }
    }

    // ── Groups ─────────────────────────────────────────────
    {
        std::ifstream f(folder + "groups.csv");
        if (!f) throw std::runtime_error("Cannot open groups.csv");
        std::getline(f, line);
        while (std::getline(f, line)) {
            if (line.empty()) continue;
            auto col = splitCSV(line);
            ClassGroup g;
            g.id         = std::stoi(col[0]);
            g.subjectId  = std::stoi(col[1]);
            g.teacherId  = std::stoi(col[2]);
            g.label      = col[3];
            g.studentIds = splitInts(col[4]);
            uni.addGroup(g);
        }
    }

    return uni;
}