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
#include "ecs/Population.h"
#include "ecs/Combat.h"
#include "ecs/Victory.h"
#include "ecs/components/Worker.h"
#include <algorithm>
#include <cstdlib>
#include "ecs/components/Building.h"
#include "ecs/components/Identity.h"
#include "ecs/components/Health.h"
#include "ecs/components/Owner.h"
#include "ecs/components/Resource.h"
#include "ecs/components/Transform.h"
#include "scenario/Scenario.h"
#include "original_ai.h"
#include "original_view.h"
#include <array>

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
Outcome match(uint32_t seed, int stage) {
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
    auto tick = [&](int n) { for (int t=0;t<n;++t) sim.Update(16); };
    auto until = [&](auto done, int limit, const char* label) {
        for (int t=0;t<limit;++t) {
            if (done()) return;
            sim.Update(16);
        }
        check(done(), label);
    };
    auto stock = [&](int p,int kind) {
        return ECS::Players::Resource(*ECS::Players::Find(reg,p),kind);
    };
    auto command = [&](auto order) { Core::CommandQueue::Get().PushCommand(order); };
    auto nearest_node = [&](int kind) {
        entt::entity node = entt::null;
        for (auto e : reg.view<C::Identity,C::Resource,C::Transform>()) {
            if (reg.get<C::Identity>(e).unit_id == kind &&
                reg.get<C::Transform>(e).position.x < Fixed32(24)) node = e;
        }
        check(node != entt::null, "nearby original resource exists");
        return node;
    };
    auto complete = [&](int kind) {
        auto sites = find(reg,kind,1);
        return sites.size() == 1 && reg.all_of<C::Building>(sites.front()) &&
               reg.get<C::Building>(sites.front()).state == C::BuildingState::Complete;
    };
    if (stage >= 2) {
        auto crew = find(reg,1000,1);
        std::sort(crew.begin(),crew.end());
        auto berry = nearest_node(1005), timber_node = nearest_node(1006);
        // A deliberately small food node tests the final partial load.
        reg.get<C::Resource>(berry).current_amount = 12;
        const auto f0 = stock(1,Core::Rules::Res::Food);
        const auto w0 = stock(1,Core::Rules::Res::Wood);
        const auto enemy_f = stock(2,Core::Rules::Res::Food);
        const auto enemy_w = stock(2,Core::Rules::Res::Wood);
        command(Core::GatherCommand{crew[0],berry,1});
        command(Core::GatherCommand{crew[1],timber_node,1});
        until([&]{return stock(1,Core::Rules::Res::Food) == f0 + Fixed32(12) &&
                         stock(1,Core::Rules::Res::Wood) >= w0 + Fixed32(10);},
              18000,"two workers gather, carry and deposit; depleted food delivers final partial load");
        check(!reg.valid(berry) || !reg.all_of<C::Resource>(berry), "depleted food node removed");
        check(stock(2,Core::Rules::Res::Food)==enemy_f && stock(2,Core::Rules::Res::Wood)==enemy_w,
              "opposing economy unchanged by gathering");
        const int remaining = reg.get<C::Resource>(timber_node).current_amount;
        const int carried = reg.get<C::Worker>(crew[1]).carried[static_cast<int>(Core::ResourceType::Wood)];
        check(remaining + carried + (stock(1,Core::Rules::Res::Wood)-w0).ToInt() == 200,
              "wood conservation: resource plus carried plus deposited");
        command(Core::StopCommand{crew[0],1});
        command(Core::StopCommand{crew[1],1});
        tick(1);
        std::cout << "PASS 2B gathering, depletion, resource conservation and ownership\n";
        const int cap = ECS::Population::Capacity(reg,1);
        const auto wood = stock(1,Core::Rules::Res::Wood);
        // Wrong owner and occupied land must not spend or create anything.
        command(Core::BuildCommand{crew[2],1003,19,19,2});
        command(Core::BuildCommand{crew[2],1003,10,10,1});
        tick(1);
        check(find(reg,1003,1).empty() && find(reg,1003,2).empty() &&
              stock(1,Core::Rules::Res::Wood)==wood, "invalid construction rejected");
        const auto save_wood = stock(1,Core::Rules::Res::Wood);
        ECS::Players::SetResource(*ECS::Players::Find(reg,1),Core::Rules::Res::Wood,Fixed32(0));
        command(Core::BuildCommand{crew[2],1003,18,10,1});
        tick(1);
        check(find(reg,1003,1).empty() && stock(1,Core::Rules::Res::Wood)==Fixed32(0),
              "unaffordable construction rejected");
        ECS::Players::SetResource(*ECS::Players::Find(reg,1),Core::Rules::Res::Wood,save_wood);
        command(Core::BuildCommand{crew[2],1003,18,10,1});
        tick(1);
        check(find(reg,1003,1).size()==1 && !complete(1003), "real foundation created");
        check(stock(1,Core::Rules::Res::Wood)==wood-Fixed32(25), "shelter price paid once");
        // A second builder joins the same foundation without paying again.
        command(Core::BuildCommand{crew[3],1003,18,10,1});
        tick(1);
        check(find(reg,1003,1).size()==1 && stock(1,Core::Rules::Res::Wood)==wood-Fixed32(25),
              "shared construction does not duplicate cost or foundation");
        until([&]{return complete(1003);},6000,"shelter construction completes");
        check(ECS::Population::Capacity(reg,1)==cap+5,"housing increases capacity by five");
        check(reg.get<C::Health>(find(reg,1003,1).front()).current_hp==180,"completed shelter health");
        std::cout << "PASS 2B construction, shared work, invalid orders and population expansion\n";
        if (stage >= 3) {
            const auto lodge_wood=stock(1,Core::Rules::Res::Wood);
            command(Core::BuildCommand{crew[2],1004,20,12,1});
            until([&]{return complete(1004);},8000,"warrior lodge construction");
            check(stock(1,Core::Rules::Res::Wood)==lodge_wood-Fixed32(100),"lodge construction cost");
            auto lodge=find(reg,1004,1).front();
            auto food_before=stock(1,Core::Rules::Res::Food);
            auto wood_before=stock(1,Core::Rules::Res::Wood);
            command(Core::TrainCommand{lodge,1001,1});
            until([&]{return find(reg,1001,1).size()==1;},4000,"military production");
            check(stock(1,Core::Rules::Res::Food)==food_before-Fixed32(50) &&
                  stock(1,Core::Rules::Res::Wood)==wood_before-Fixed32(15),"warrior costs");
            auto warrior=find(reg,1001,1).front();
            check(reg.get<C::Health>(warrior).current_hp==65,"warrior health");
            auto enemy=find(reg,1000,2);
            std::sort(enemy.begin(),enemy.end());
            // Cross-player and friendly attack orders must be rejected.
            const int friendly_hp=reg.get<C::Health>(crew[0]).current_hp;
            command(Core::AttackCommand{warrior,crew[0],1});
            command(Core::AttackCommand{warrior,enemy[0],2});
            tick(250);
            check(reg.get<C::Health>(crew[0]).current_hp==friendly_hp &&
                  reg.get<C::Health>(enemy[0]).current_hp==40,"invalid attacks have no effect");
            for (auto target:enemy) {
                command(Core::AttackCommand{warrior,target,1});
                until([&]{return !ECS::Combat::Alive(reg,target);},12000,"enemy citizen defeated by real combat");
            }
            std::cout << "PASS 2C military production, command ownership and melee combat\n";
            command(Core::AttackCommand{warrior,t2.front(),1});
            until([&]{return !ECS::Combat::Alive(reg,t2.front());},16000,"enemy settlement defeated by real combat");
            tick(200);
            auto victory=ECS::Victory::Read(reg);
            check(victory && victory->over && victory->Won(1) && victory->Defeated(2),
                  "conquest victory awarded after eliminating opposing settlement");
            std::cout << "PASS 2C building destruction and conquest victory\n";
        }
    }
    outcome.final = ECS::Digest::Of(reg);
    return outcome;
}
struct AIResult {
    uint64_t hash=0;
    int ticks=0,winner=0;
    std::array<EmpiresAI::Stats,2> stats{};
    friend bool operator==(const AIResult&,const AIResult&)=default;
};
void init_ai_world(ECS::Simulation& sim,uint32_t seed,bool extended,bool obstacles=false) {
    Core::GameSetup setup{};
    setup.seed=seed;setup.map_size=48;setup.population_limit=25;
    setup.victory=Core::VictoryKind::Conquest;
    setup.reveal=Core::Reveal::Normal;
    setup.players[0].active=true;setup.players[0].civ=0;
    Scenario::File file{};
    file.width=48;file.height=48;file.enabled_players=2;
    file.terrain.assign(48*48,0);file.elevation.assign(48*48,0);
    file.victory.mode=Scenario::VictoryMode::Conquest;
    int id=1;
    auto place=[&](int player,int kind,int x,int y) {
        Scenario::Unit u{};u.id=id++;u.unit_id=kind;
        auto half=Fixed32(1)/Fixed32(2);
        u.x=Fixed32(48-y)-half;u.y=Fixed32(x)+half;
        file.players[player].units.push_back(u);
    };
    // Seeded geometry variation, without importing a map or random map script.
    Core::Random rng(seed);
    for(int p=1;p<=2;++p) {
        auto& chair=setup.players[p];chair.active=true;chair.civ=1;
        chair.computer=false; // custom policy, not original script interpreter
        chair.name=p==1?"Ember":"Flint";
        auto& f=file.players[p];f.active=true;f.human=true;f.civ=1;f.name=chair.name;
        f.food=250;f.wood=200;f.stone=100;f.gold=100;f.stance[3-p]=3;
        int base=p==1?10:36;
        int bx=base+(int)rng.NextInt(5)-2,by=base+(int)rng.NextInt(5)-2;
        place(p,1002,bx,by);
        place(p,1000,bx+3,by);place(p,1000,bx,by+3);place(p,1000,bx-3,by);
        // Near starting units, so the nodes are discoverable under normal fog.
        place(0,1005,bx+4,by+2);place(0,1006,bx-4,by-2);
        place(0,1005,bx+2,by-4);place(0,1006,bx-2,by+4);
        if(extended) {
            // Additional finite, gatherable deposits for extended matches;
            // no automatic resource grants or free reinforcements.
            place(0,1005,bx+6,by);place(0,1005,bx-6,by);
            place(0,1006,bx,by+6);place(0,1006,bx,by-6);
        }
    }
    if(obstacles) {
        // A connected central water barrier, with three wide crossings.
        // Scenario files are rotated onto the engine grid at initialization.
        for(int x=23;x<=25;++x) for(int y=3;y<=44;++y) {
            if(std::abs(y-12)<=2 || std::abs(y-24)<=2 || std::abs(y-36)<=2) continue;
            file.terrain[x*48+(47-y)]=1;
        }
    }
    sim.InitFromFile(setup,file);
}
AIResult ai_match(uint32_t seed,bool improved,int profile=0,bool swapped=false) {
    ECS::Simulation sim;
    init_ai_world(sim,seed,improved||profile!=0,profile==2);
    // Profile 1: same strategy personality for both seats, identical resources,
    // time and map across both seat assignments. Only policy revision differs.
    const bool eco=(seed&1)==0;
    EmpiresAI::Policy a(1,eco,profile==1?!swapped:improved),
                     b(2,profile==1?eco:!eco,profile==1?swapped:improved);
    AIResult result{};result.hash=1469598103934665603ull;
    auto mix=[&]{result.hash^=ECS::Digest::Of(sim.GetRegistry());result.hash*=1099511628211ull;};
    mix();
    // Baseline remains 240s; extended scenario allows 720s. Never fake a winner.
    const int limit=(improved||profile!=0)?45000:15000;
    for(int t=0;t<limit;++t) {
        if(t%64==0) {a.think(sim,t);b.think(sim,t);}
        sim.Update(16);result.ticks=t+1;
        if(t%512==0) mix();
        auto v=ECS::Victory::Read(sim.GetRegistry());
        if(v && v->over) {
            result.winner=v->Won(1)?1:(v->Won(2)?2:0);
            break;
        }
    }
    a.observe(sim.GetRegistry());b.observe(sim.GetRegistry());
    mix();result.stats={a.stats,b.stats};return result;
}
void tournament(int count,bool improved) {
    int wins[3]={},stalls=0,attacks=0,scouts=0,losses=0,damage=0,building_losses=0;
    int damage_matches=0;
    std::cout<<"Tournament profile="<<(improved?"coordinated-extended":"baseline")<<std::endl;
    AIResult first{};
    for(int i=0;i<count;++i) {
        auto result=ai_match(101u+(uint32_t)i,improved);
        if(i==0) first=result;
        ++wins[result.winner];
        bool progress=true;
        int match_damage=0;
        for(const auto& s:result.stats) {
            progress &= s.lodge && s.max_citizens>=4 && s.max_warriors>=1 && s.max_delivered>=10;
            attacks+=s.attacks;scouts+=s.scouts;
            losses+=s.military_losses+s.citizen_losses;building_losses+=s.building_losses;
            match_damage+=s.observed_damage;
        }
        damage+=match_damage;if(match_damage>0) ++damage_matches;
        if(!progress) ++stalls;
        std::cout<<"AI seed="<<101+i<<" ticks="<<result.ticks<<" winner="<<result.winner
                 <<" progress="<<progress<<" hash="<<result.hash;
        for(const auto& s:result.stats)
            std::cout<<" [citizens="<<s.max_citizens<<" warriors="<<s.max_warriors
                     <<" delivered="<<s.max_delivered<<" lodge="<<s.lodge<<" shelter="<<s.shelter
                     <<" attacks="<<s.attacks<<" scouts="<<s.scouts
                     <<" military_losses="<<s.military_losses<<" citizen_losses="<<s.citizen_losses
                     <<" building_losses="<<s.building_losses<<" observed_damage="<<s.observed_damage<<"]";
        std::cout<<std::endl;
    }
    auto repeat=ai_match(101,improved);
    std::cout<<"AI tournament summary: matches="<<count<<" seat1="<<wins[1]<<" seat2="<<wins[2]
             <<" no_winner="<<wins[0]<<" stalled="<<stalls<<" attack_orders="<<attacks
             <<" scout_orders="<<scouts<<" unit_losses="<<losses<<" building_losses="<<building_losses
             <<" observed_damage="<<damage<<" matches_with_damage="<<damage_matches
             <<" same_seed_repeat="<<(repeat==first)<<std::endl;
    check(repeat==first,"AI same-seed repeat including policy statistics and sampled digests");
    check(stalls==0,"both policies must develop economy and train military in every match");
    check(attacks>0 && scouts>0,"tournament exercises scouting and actual attack orders");
    if(improved) {
        check(damage_matches*100>=count*90,"at least 90% of extended matches show observed combat damage");
        check((wins[1]+wins[2])*100>=count*30,"quality gate: at least 30% decisive native victories");
    }
}
void robustness(int count,int profile) {
    int progress_fail=0,damage_count=0,decisive=0,new_wins=0,old_wins=0,draws=0;
    AIResult first{};
    const int runs=profile==1?2*count:count;
    for(int i=0;i<runs;++i) {
        bool swap=profile==1 && i%2;
        uint32_t seed=301u+(uint32_t)(profile==1?i/2:i);
        auto r=ai_match(seed,true,profile,swap);
        if(i==0) first=r;
        bool progress=true;int damage=0;
        for(const auto& s:r.stats) {
            progress &= s.lodge && s.max_citizens>=4 && s.max_warriors>=1 && s.max_delivered>=10;
            damage+=s.observed_damage;
        }
        progress_fail+=!progress;damage_count+=damage>0;decisive+=r.winner!=0;
        if(!r.winner) ++draws;
        else if(profile==1) {
            if(r.winner==(swap?2:1)) ++new_wins;else ++old_wins;
        }
        std::cout<<"Robustness profile="<<profile<<" seed="<<seed<<" swap="<<swap
                 <<" winner="<<r.winner<<" progress="<<progress<<" damage="<<damage
                 <<" ticks="<<r.ticks<<" hash="<<r.hash<<std::endl;
    }
    bool repeat=ai_match(301,true,profile,false)==first;
    std::cout<<"Robustness summary profile="<<profile<<" matches="<<runs<<" decisive="<<decisive
             <<" coordinated_wins="<<new_wins<<" baseline_wins="<<old_wins<<" timeouts="<<draws
             <<" progress_failures="<<progress_fail<<" damage_matches="<<damage_count
             <<" deterministic="<<repeat<<std::endl;
    check(repeat,"robustness repeat deterministic");
    check(progress_fail*100<=runs*5,"at least 95% of matches develop both economies");
    check(damage_count*100>=runs*80,"at least 80% of matches show damage");
    // The A/B win ratio is an observation, not a forced acceptance result.
    if(profile==2) check(decisive*100>=runs*20,"obstacle profile: at least 20% decisive");
}
void view_probe(const std::string& output) {
    ECS::Simulation sim;init_ai_world(sim,301,true,true);
    auto& reg=sim.GetRegistry();
    EmpiresView::Controller controller(1);
    auto citizens=find(reg,1000,1);
    check(citizens.size()==3,"view fixture citizens");
    auto e=citizens.front();
    const auto start=reg.get<C::Transform>(e).position;
    auto screen=controller.project(start.x,start.y);
    check(controller.tap(sim,screen.x,screen.y),"select own citizen");
    check(controller.selected==e,"selected entity identity");
    auto opposite=find(reg,1000,2).front();
    auto op=reg.get<C::Transform>(opposite).position;
    auto hidden=controller.project(op.x,op.y);
    check(controller.pick(sim,hidden.x,hidden.y)==entt::null,"hidden enemy not selectable");
    check(!controller.tap(sim,950,530),"outside map rejected");
    // Use a legal nearby tile which does not contain a selectable entity.
    int tx=Physics::TileOf(start.x),ty=Physics::TileOf(start.y);
    SDL_Point destination{};bool found=false;
    for(int dy=-5;dy<=5 && !found;++dy) for(int dx=-5;dx<=5 && !found;++dx) {
        if(std::abs(dx)+std::abs(dy)<4) continue;
        int x=tx+dx,y=ty+dy;
        if(!sim.GetGrid().IsWalkable(x,y)) continue;
        auto p=controller.project(Fixed32(x),Fixed32(y));
        if(controller.pick(sim,p.x,p.y)!=entt::null) continue;
        destination=p;found=true;
    }
    check(found && controller.tap(sim,destination.x,destination.y),"tap issues move");
    for(int t=0;t<1200;++t) sim.Update(16);
    auto after=reg.get<C::Transform>(e).position;
    check(after.x!=start.x || after.y!=start.y,"tap-driven movement in actual simulation");
    auto expected=controller.unproject(destination.x,destination.y);
    check(std::abs((after.x-expected.x).ToFloat())<1.1f &&
          std::abs((after.y-expected.y).ToFloat())<1.1f,"tap world-coordinate arrival");
    // Also test the original selection and command routing for gathering.
    entt::entity node=entt::null;
    for(auto n:reg.view<C::Identity,C::Resource,C::Transform>()) {
        if(reg.get<C::Identity>(n).unit_id==1005 && controller.visible(sim,n)) {node=n;break;}
    }
    check(node!=entt::null,"visible gather target");
    auto np=reg.get<C::Transform>(node).position;
    auto ns=controller.project(np.x,np.y);
    check(controller.tap(sim,ns.x,ns.y),"tap issues gather");
    auto orders=Core::CommandQueue::Get().PopAllCommands();
    check(orders.size()==1 && std::holds_alternative<Core::GatherCommand>(orders.front()),"gather command mapping");
    Core::CommandQueue::Get().PushCommand(orders.front());
    for(int t=0;t<500;++t)sim.Update(16);
    const auto digest=ECS::Digest::Of(reg);
    check(EmpiresView::snapshot(sim,controller,output),"original SDL software rendering and BMP export");
    check(digest==ECS::Digest::Of(reg),"renderer does not mutate simulation");
    std::cout<<"PASS 4A original renderer, fog filtering, tap selection, coordinate mapping, move/gather command routing and screenshot "<<output<<std::endl;
}
int main(int argc,char** argv) {
    try {
        check(argc >= 2 && argc <= 4, "usage: world_probe pack-directory [stage 1|2|3|4|5|6|7|8] [count or BMP path]");
        const int stage = argc >= 3 ? std::atoi(argv[2]) : 1;
        check(stage>=1 && stage<=8,"valid stage");
        std::string dir = argv[1];
        auto& cfg = Core::ConfigManager::Get();
        check(Core::Rules::Load(dir+"/rules.json"),"rules loaded");
        check(cfg.LoadExtractedData(dir+"/units.json",dir+"/graphics.json"),"original identities loaded");
        check(cfg.LoadTerrainData(dir+"/terrain.json"),"original terrain loaded");
        check(cfg.LoadInterfaceData(dir+"/interface.json"),"original interface metadata loaded");
        if(stage==8) {view_probe(argc==4?argv[3]:"empires-preview.bmp");return 0;}
        if(stage>=6) {
            int count=argc==4?std::atoi(argv[3]):100;
            check(count>=1 && count<=1000,"valid robustness count");
            robustness(count,stage==6?1:2);return 0;
        }
        if(stage>=4) {
            int count=argc==4?std::atoi(argv[3]):100;
            check(count>=1 && count<=1000,"valid tournament count");
            tournament(count,stage==5);return 0;
        }
        auto a = match(42,stage);
        auto b = match(42,stage);
        check(a.initial == b.initial && a.after_move == b.after_move && a.final == b.final,
              "same-seed identical native world digests");
        std::cout << "PASS: original-world stage and repeat-run digests " << a.final << '\n';
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}
