// process.cpp
#include "process.h"

std::string stateToString(State s) {
    switch (s) {
        case State::New:        return "new";
        case State::Ready:      return "ready";
        case State::Running:    return "running";
        case State::Waiting:    return "waiting";
        case State::Terminated: return "terminated";
    }
    return "?";
}
