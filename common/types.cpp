#include "types.hpp"

const char* team_to_str(Team team) {
    return (team == Team::Blue ? "Blue" : "Yellow");
}