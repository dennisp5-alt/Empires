// Original Empires experiment: validates the upstream rules loader without game assets.
#include "core/Rules.h"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
namespace R = Core::Rules;
void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
int main(int argc, char** argv) {
    try {
        check(argc == 2, "usage: rules_probe path/to/rules.json");
        check(!R::Load(std::string(argv[1]) + ".missing"), "missing pack must be rejected");
        check(R::Load(argv[1]), "original rules load");
        const auto* citizen = R::Unit(1000);
        const auto* warrior = R::Unit(1001);
        const auto* settlement = R::Unit(1002);
        check(citizen && warrior && settlement, "original unit IDs");
        check(R::Unit(999) == nullptr && R::Unit(-1) == nullptr, "unknown IDs rejected");
        check(citizen->hp == 40 && citizen->speed > Core::Fixed32(0), "citizen stats");
        check(citizen->task_count == 2 && citizen->tasks[0].action == R::TaskAction::Gather, "gather tasks");
        check(citizen->cost_count == 2 && citizen->costs[0].amount == 45, "production costs");
        check(citizen->train_loc == 1002, "production building");
        check(R::ClassValue(warrior->attacks, warrior->attack_count, 4, 0) == 8, "combat table");
        check(R::IsBuilding(*settlement) && !R::IsBuilding(*citizen), "unit classification");
        check(settlement->storage_count == 1 && settlement->storage[0].resource == R::Res::PopulationHeadroom, "housing data");
        check(R::Passable(0,0) && !R::Passable(0,1) && !R::Passable(99,0), "terrain restrictions");
        check(R::Buildable(0,0) && !R::Buildable(0,1), "construction terrain");
        const auto* civ = R::Civ(1);
        check(civ && civ->name == "First Settlement" && civ->enabled.size() == 5, "original civilisation");
        check(R::UnitLabel(1000) == "Citizen", "original display names");
        auto speed = citizen->speed.value;
        check(R::Load(argv[1]) && R::Unit(1000)->speed.value == speed, "repeat load fixed-point consistency");
        std::cout << "PASS: original rules loaded using upstream native C++ code; no CD assets used\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}
