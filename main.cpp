/*
============================================================
  UNIVERSITY TIMETABLE AND CAMPUS MOVEMENT OPTIMIZATION
  ============================================================

  File: main.cpp
  Language: C++17

  HOW THIS SYSTEM WORKS (step by step):
  ─────────────────────────────────────
  Step 1: BUILD the university
          Load buildings, rooms, subjects, teachers, students,
          and class groups from CSV files in input/ folder

  Step 2: SCHEDULE (Greedy First Pass)
          For each class group (hardest first):
            Try every time slot × room combination.
            Accept the first combination that satisfies
            ALL hard constraints (no conflicts).

  Step 3: OPTIMIZE (Simulated Annealing Second Pass)
          Take the valid schedule and improve it by:
            - Reducing student movement between rooms
            - Reducing teacher movement
            - Minimizing idle gaps in student timetables
            - Better room utilization

  Step 4: REPORT
          Print master timetable, room schedules,
          teacher timetables, student timetables,
          and full analytics.

  Files:
    structures.h  → all data types (Room, Subject, Teacher, etc.)
    university.h  → campus model + movement cost functions
    constraints.h → hard constraint checker
    scheduler.h   → greedy scheduler (first pass)
    optimizer.h   → simulated annealing optimizer (second pass)
    reporter.h    → timetable output and analytics
    loader.h      → loads university data from CSVs
    main.cpp      → this file
============================================================
*/

#include "loader.h"
#include "csv_reporter.h"
#include "scheduler.h"
#include "optimizer.h"
#include "reporter.h"
#include <iostream>
#include <chrono>

int main() {
    std::cout << "\n";
    std::cout << "╔══════════════════════════════════════════════════════════╗\n";
    std::cout << "║   INTELLIGENT UNIVERSITY TIMETABLE OPTIMIZATION SYSTEM  ║\n";
    std::cout << "║                     Using C++                           ║\n";
    std::cout << "╚══════════════════════════════════════════════════════════╝\n";

    auto globalStart = std::chrono::steady_clock::now();

    // ─────────────────────────────────────────────────────
    //  STEP 1: BUILD THE UNIVERSITY
    // ─────────────────────────────────────────────────────
    std::cout << "\n[Step 1] Building university data...\n";
    University uni = loadUniversityFromCSV("input/");
    uni.printSummary();

    // ─────────────────────────────────────────────────────
    //  STEP 2: GREEDY SCHEDULING (First Pass)
    //  Goal: produce a schedule with ZERO hard violations.
    //  Every hard constraint must be satisfied here.
    // ─────────────────────────────────────────────────────
    std::cout << "\n[Step 2] Running greedy scheduler...\n";
    auto schedStart = std::chrono::steady_clock::now();

    Scheduler scheduler(uni);
    std::vector<int> unscheduled;
    ScheduleState schedule = scheduler.schedule(unscheduled);

    auto schedEnd = std::chrono::steady_clock::now();
    double schedMs = std::chrono::duration<double, std::milli>(schedEnd - schedStart).count();
    std::cout << "[Step 2] Scheduling completed in " << std::fixed
              << std::setprecision(1) << schedMs << " ms\n";

    if (!unscheduled.empty()) {
        std::cout << "\n[Warning] The following groups could not be fully scheduled:\n";
        for (int gid : unscheduled) {
            const ClassGroup& g = uni.getGroup(gid);
            std::cout << "  - Group " << gid << ": " << g.label << "\n";
        }
    }

    // Verify hard constraints on the greedy result
    ConstraintChecker checker(uni);
    int violations = checker.countViolations(schedule);
    std::cout << "\n[Step 2] Hard constraint violations after greedy: "
              << violations << (violations == 0 ? " ✓" : " ✗") << "\n";

    // ─────────────────────────────────────────────────────
    //  STEP 3: SIMULATED ANNEALING OPTIMIZATION (Second Pass)
    //  Goal: minimize movement cost, gaps, room waste
    //        while NEVER breaking hard constraints.
    // ─────────────────────────────────────────────────────
    std::cout << "\n[Step 3] Running Simulated Annealing optimizer...\n";
    auto optStart = std::chrono::steady_clock::now();

    Optimizer optimizer(uni);

    // Tune SA parameters:
    //   Higher iterations = better result but slower
    //   Lower cooling rate = more exploration
    optimizer.startTemperature = 500.0;
    optimizer.coolingRate      = 0.995;
    optimizer.maxIterations    = 3000;
    optimizer.setInitialCost(schedule);

    ScheduleState optimized = optimizer.optimize(schedule);

    auto optEnd = std::chrono::steady_clock::now();
    double optMs = std::chrono::duration<double, std::milli>(optEnd - optStart).count();
    std::cout << "[Step 3] Optimization completed in " << std::fixed
              << std::setprecision(1) << optMs << " ms\n";

    // Verify hard constraints are still satisfied after optimization
    int postOptViolations = checker.countViolations(optimized);
    std::cout << "[Step 3] Hard constraint violations after optimization: "
              << postOptViolations << (postOptViolations == 0 ? " ✓" : " ✗") << "\n";

    // If SA introduced violations (shouldn't happen), fall back to greedy result
    const ScheduleState& finalSchedule =
        (postOptViolations <= violations) ? optimized : schedule;

    if (postOptViolations > violations) {
        std::cout << "[Warning] Optimizer introduced violations. "
                  << "Using greedy schedule instead.\n";
    }

    // ─────────────────────────────────────────────────────
    //  STEP 4: GENERATE REPORTS
    // ─────────────────────────────────────────────────────
    std::cout << "\n[Step 4] Generating reports...\n";

    Reporter reporter(uni, finalSchedule);

    // 4a. Master timetable (all classes, sorted by day/time)
    reporter.printMasterTimetable();

    // 4b. Room-wise schedule
    reporter.printRoomSchedules();

    // 4c. Teacher-wise timetables
    reporter.printTeacherTimetables();

    // 4d. Student-wise timetables (first 5 students shown)
    reporter.printStudentTimetables(5);

    // 4e. Full analytics report
    reporter.printAnalytics();

    // 4f. Save to file
    //reporter.saveToFile("timetable_output.txt");

    // 4g. Save CSV reports
    std::cout << "\n[Step 4] Saving CSV reports...\n";
    CSVReporter csvReporter(uni, finalSchedule);
    csvReporter.saveAll("output/");

    // ─────────────────────────────────────────────────────
    //  SUMMARY
    // ─────────────────────────────────────────────────────
    auto globalEnd = std::chrono::steady_clock::now();
    double totalMs = std::chrono::duration<double, std::milli>(globalEnd - globalStart).count();

    std::cout << "\n╔══════════════════════════════════════════════════════════╗\n";
    std::cout << "║                    EXECUTION SUMMARY                    ║\n";
    std::cout << "╠══════════════════════════════════════════════════════════╣\n";
    std::cout << "║  Students     : " << std::left << std::setw(42) << uni.students.size() << "║\n";
    std::cout << "║  Groups       : " << std::left << std::setw(42) << uni.groups.size()   << "║\n";
    std::cout << "║  Entries      : " << std::left << std::setw(42) << finalSchedule.entries.size() << "║\n";
    std::cout << "║  Hard violations : " << std::left << std::setw(39)
              << (std::to_string(postOptViolations) + (postOptViolations==0?" (Perfect ✓)":" (Fix needed ✗)")) << "║\n";
    std::cout << "║  Scheduling time : " << std::left << std::setw(39)
              << (std::to_string((int)schedMs) + " ms") << "║\n";
    std::cout << "║  Optimizer time  : " << std::left << std::setw(39)
              << (std::to_string((int)optMs) + " ms") << "║\n";
    std::cout << "║  Total time      : " << std::left << std::setw(39)
              << (std::to_string((int)totalMs) + " ms") << "║\n";
    std::cout << "╚══════════════════════════════════════════════════════════╝\n\n";

    return 0;
}
