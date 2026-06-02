================================================================
 INTELLIGENT UNIVERSITY TIMETABLE OPTIMIZATION SYSTEM (C++17)
================================================================

PROBLEM STATEMENT:
  A university has multiple buildings, classrooms, labs, teachers, and
  hundreds of students. Every week, each subject needs to be taught a
  certain number of times. The challenge is to automatically decide —
  which class happens, in which room, at what time, taught by which
  teacher — for every subject, every group, every week.

  This sounds simple but becomes very hard because of many rules that
  must all be satisfied at the same time:

  - A room cannot have two classes at the same time
  - A teacher cannot teach two classes at the same time
  - A student cannot attend two classes at the same time
  - A lab class needs a lab room, not a regular classroom
  - Lab sessions need two back-to-back hours, not split across a gap
  - No class can be scheduled during lunch or outside working hours
  - If a teacher is on leave, they cannot be assigned a class that day

  On top of these strict rules, the schedule should also be comfortable
  for students and teachers:

  - Students should not have to walk between distant buildings between
    consecutive classes
  - Students should not have long idle gaps between their classes
  - Rooms should not be unnecessarily oversized for a small group
  - Too many large classes should not start at the exact same time

  The goal is to build a system that automatically generates a complete
  weekly timetable for the entire university — satisfying all the strict
  rules with zero violations, and making the schedule as comfortable as
  possible for everyone.

================================================================

HOW TO BUILD AND RUN:
  g++ -std=c++17 -O2 -o timetable main.cpp
  ./timetable

  OR using Makefile:
  make
  make run

  To clean compiled binary:
  make clean

INPUT (CSV files — place in input/ folder):
  input/buildings.csv    Building IDs, names, floor counts, campus coordinates
  input/rooms.csv        Room codes, types, capacities, facilities
  input/subjects.csv     Subject names, types, weekly slots, duration, elective flag
  input/teachers.csv     Teacher names, subject assignments, unavailable slots
  input/students.csv     Student names, sections, enrolled subjects, accessibility
  input/groups.csv       Class groups linking students + subject + teacher

OUTPUT (CSV files — written to output/ folder):
  output/master_timetable.csv    All classes sorted by day and time
  output/teacher_timetables.csv  Each teacher's weekly schedule
  output/student_timetables.csv  Each student's personal weekly schedule

FILES:
  structures.h   All data types (Room, Subject, Teacher, Student,
                 ClassGroup, TimeSlot, TimetableEntry)

  university.h   University class: holds all campus data,
                 lookup methods, movement cost calculation

  constraints.h  Hard constraint checker.
                 ScheduleState tracks all occupancies.
                 ConstraintChecker validates every proposed assignment.

  scheduler.h    Greedy scheduler (first pass).
                 Schedules hardest groups first.
                 Guarantees zero hard violations.

  optimizer.h    Simulated Annealing optimizer (second pass).
                 CostCalculator: computes soft cost (movement,
                 gaps, room waste, congestion).
                 Optimizer: improves schedule without breaking
                 hard constraints.

  reporter.h     Console output generator.
                 Prints: master timetable, room schedules,
                 teacher timetables, student timetables,
                 analytics report.

  loader.h       Loads all university data from CSV files
                 in the input/ folder into the University object.

  csv_reporter.h Saves the final schedule as CSV files
                 to the output/ folder (master, teacher, student).

  main.cpp       Entry point. Runs Steps 1-4.

HARD CONSTRAINTS ENFORCED:
  1. No two classes in same room at same time
  2. Room capacity >= group size
  3. No teacher teaches two classes simultaneously
  4. No student attends two classes simultaneously
  5. Lab subjects assigned only to lab rooms
  6. All slots within university hours (9AM-5PM)
  7. Consecutive slots for lab sessions (2-hour labs)
  8. Teacher unavailability respected

SOFT CONSTRAINTS OPTIMIZED (Simulated Annealing):
  1. Student movement minimized (building switches, floor changes)
  2. Teacher movement minimized
  3. Idle gaps between classes minimized
  4. Room utilization improved (avoid oversized rooms)
  5. Congestion reduced (balanced slot loads)

SAMPLE OUTPUT STATS (on included data):
  Hard violations     : 0 (perfect)
  All 28 groups       : fully scheduled
  Optimization gain   : ~78% reduction in soft cost
  Total runtime       : ~1.3 seconds
================================================================
