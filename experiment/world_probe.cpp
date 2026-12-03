// Original-data integration test for OpenAoK's actual simulation.
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include "core/ConfigManager.h"
#include "core/Command.h"
#include "core/CommandQueue.h"
#include "core/Rules.h"
#include "ecs/Simulation.h"
#include "ecs/Digest.h"
#include "ecs/Players.h"
#include "ecs/components/Building.h"
#include "ecs/components/Identity.h"
#include "ecs/components/Health.h"
#include "ecs/components/Owner.h"
#include "ecs/components/Resource.h"
#include "ecs/components/Transform.h"
#include "scenario/Scenario.h"

namespace C = ECS::Components;
using Core::Fixed32;
void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
std::vector<entt::entity> find(entt::registry& reg, int id, Core::PlayerId p) {
    std::vector<entt::entity> result;
    auto view = reg.view<C::Identity, C::Owner>();
    for (auto e : view)
        if (view.get<C::Identity>(e).unit_id == id && view.get<C::Owner>(e).player_id == p)
            result.push_back(e);
    return result;
}
struct Outcome { uint64_t initial; uint64_t after_move; uint64_t final; };
Outcome match(uint32_t seed) {
    Core::GameSetup setup{};
    setup.seed = seed;
    setup.map_size = 48;
    setup.population_limit = 25;
    setup.victory = Core::VictoryKind::Conquest;
    setup.starting_scout = nullptr;
    setup.players[0].active = true;
    setup.players[0].civ = 0;
    Scenario::File file{};
    file.width = 48;
    file.height = 48;
    file.terrain.assign(48 * 48, 0);
    file.elevation.assign(48 * 48, 0);
    file.enabled_players = 2;
    file.victory.mode = Scenario::VictoryMode::Conquest;
    int id = 1;
    // Convert world coordinates to the scenario's coordinate convention.
    auto place = [&](int player, int kind, int x, int y) {
        Scenario::Unit u{};
        u.id = id++;
        u.unit_id = kind;
        const Fixed32 half = Fixed32(1) / Fixed32(2);
        u.x = Fixed32(48-y) - half;
        u.y = Fixed32(x) + half;
        file.players[player].units.push_back(u);
    };
    for (int p = 1; p <= 2; ++p) {
        auto& chair = setup.players[p];
        chair.active = true;
        chair.civ = 1;
        chair.computer = false; // no proprietary AI scripts
        chair.name = p == 1 ? "First Settlement" : "Second Settlement";
        auto& f = file.players[p];
        f.active = true;
        f.human = true;
        f.civ = 1;
        f.name = chair.name;
        f.food = 200;
        f.wood = 200;
        f.stone = 100;
        f.gold = 100;
        f.stance[3-p] = 3;
        const int center = p == 1 ? 10 : 36;
        place(p, 1002, center, center);
        place(p, 1000, center+3, center);
        place(p, 1000, center, center+3);
        place(p, 1000, center-3, center);
        place(0, 1005, center+5, center+4);
        place(0, 1006, center-5, center-4);
    }
    ECS::Simulation sim;
    sim.InitFromFile(setup, file);
    auto& reg = sim.GetRegistry();
    check(sim.GetGrid().GetWidth() == 48 && sim.GetGrid().GetHeight() == 48, "original 48x48 world");
    auto p1 = find(reg,1000,1), p2 = find(reg,1000,2);
    auto t1 = find(reg,1002,1), t2 = find(reg,1002,2);
    check(p1.size() == 3 && p2.size() == 3, "six original citizens");
    check(t1.size() == 1 && t2.size() == 1, "two original settlements");
    check(reg.all_of<C::Building>(t1.front()), "settlement is a real building");
    check(reg.get<C::Health>(p1.front()).current_hp == 40, "spawned citizen health");
    int berries = 0, timber = 0;
    auto resources = reg.view<C::Identity,C::Resource>();
    for (auto e : resources) {
        auto kind = resources.get<C::Identity>(e).unit_id;
        if (kind == 1005 && resources.get<C::Resource>(e).current_amount == 150) ++berries;
        if (kind == 1006 && resources.get<C::Resource>(e).current_amount == 200) ++timber;
    }
    check(berries == 2 && timber == 2, "original resource nodes");
    check(ECS::Players::Find(reg,1) && ECS::Players::Find(reg,2), "two independent player economies");
    Outcome outcome{};
    outcome.initial = ECS::Digest::Of(reg);
    auto mover = p1.front();
    auto before = reg.get<C::Transform>(mover).position;
    auto target_x = Fixed32(17), target_y = Fixed32(10);
    Core::CommandQueue::Get().PushCommand(Core::MoveCommand{mover,target_x,target_y,1});
    for (int t=0;t<1500;++t) sim.Update(16);
    check(sim.Tick() == 1500, "fixed tick count");
    auto after = reg.get<C::Transform>(mover).position;
    check(after.x != before.x || after.y != before.y, "citizen actually moves");
    check((after.x-target_x).ToFloat() < 1.0f && (after.x-target_x).ToFloat() > -1.0f &&
          (after.y-target_y).ToFloat() < 1.0f && (after.y-target_y).ToFloat() > -1.0f, "citizen reaches destination");
    outcome.after_move = ECS::Digest::Of(reg);
    check(outcome.after_move != outcome.initial, "digest responds to movement");
    auto* economy = ECS::Players::Find(reg,1);
    const auto food = ECS::Players::Resource(*economy,Core::Rules::Res::Food);
    Core::CommandQueue::Get().PushCommand(Core::TrainCommand{t1.front(),1000,1});
    for (int t=0;t<1600;++t) sim.Update(16);
    check(find(reg,1000,1).size() == 4, "production creates a citizen");
    check(ECS::Players::Resource(*economy,Core::Rules::Res::Food) == food - Fixed32(45), "training deducts original cost");
    check(find(reg,1000,2).size() == 3, "opposing player unaffected");
    outcome.final = ECS::Digest::Of(reg);
    return outcome;
}
int main(int argc,char** argv) {
    try {
        check(argc == 2, "usage: world_probe pack-directory");
        std::string dir = argv[1];
        auto& cfg = Core::ConfigManager::Get();
        check(Core::Rules::Load(dir+"/rules.json"),"rules loaded");
        check(cfg.LoadExtractedData(dir+"/units.json",dir+"/graphics.json"),"original identities loaded");
        check(cfg.LoadTerrainData(dir+"/terrain.json"),"original terrain loaded");
        check(cfg.LoadInterfaceData(dir+"/interface.json"),"original interface metadata loaded");
        auto a = match(42);
        auto b = match(42);
        check(a.initial == b.initial && a.after_move == b.after_move && a.final == b.final,
              "same-seed identical native world digests");
        std::cout << "PASS: original world, two players, resource nodes, movement, citizen production and repeat-run digests " << a.final << '\n';
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}
