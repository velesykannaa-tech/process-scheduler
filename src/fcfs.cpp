// fcfs.cpp
#include "fcfs.h"

Process* FCFSScheduler::pickNext(int /*time*/) {
    return takeAt(0);  // перший у черзі
}
