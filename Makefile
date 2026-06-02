# ── University Timetable System - Makefile ──────────────
CXX      = g++
CXXFLAGS = -std=c++17 -O2 -Wall
TARGET   = timetable
SRC      = main.cpp

all: $(TARGET)

$(TARGET): $(SRC) structures.h university.h constraints.h scheduler.h optimizer.h reporter.h
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(SRC)
	@echo "Build successful. Run with: ./timetable"

clean:
	rm -f $(TARGET) timetable_output.txt

run: all
	./$(TARGET)
