#include "types.hpp"

const char* team_to_str(Team team) {
    return (team == Team::Blue ? "Blue" : "Yellow");
}

const char* shootmode_to_str(ShootMode sm) {
    return (sm == ShootMode::Chip ? "Chip" : "Kick"); 
}

const char* triggermode_to_str(TriggerMode tm) {
    switch (tm) {
        case TriggerMode::Breakbeam:
            return "Breakbeam";
        case TriggerMode::Immediate:
            return "Immediate";
        default:
            return "Disabled";
    }
}