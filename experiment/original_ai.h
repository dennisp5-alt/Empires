#pragma once
// Empires original policy, intentionally separate from native tactical systems.
// Included by the experiment entry point; no upstream AI scripts are loaded.
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <map>
#include <cstdlib>
#include "ecs/components/Health.h"
#include <vector>
#include "core/Command.h"
#include "core/CommandQueue.h"
#include "ecs/Buildings.h"
#include "ecs/Combat.h"
#include "ecs/Players.h"
#include "ecs/Population.h"
#include "ecs/Simulation.h"
#include "ecs/Vision.h"
#include "ecs/components/Building.h"
#include "ecs/components/Combat.h"
#include "ecs/components/Identity.h"
#include "ecs/components/Owner.h"
#include "ecs/components/Path.h"
#include "ecs/components/ProductionQueue.h"
#include "ecs/components/Resource.h"
#include "ecs/components/Worker.h"

namespace EmpiresAI {
namespace C=ECS::Components;
using E=entt::entity;
using P=Core::PlayerId;
using F=Core::Fixed32;
struct Stats {
    int max_citizens=0, max_warriors=0, max_delivered=0;
    bool lodge=false, shelter=false;
    int gathers=0, builds=0, trains=0, scouts=0, attacks=0;
    int military_losses=0, citizen_losses=0, building_losses=0, observed_damage=0;
    friend bool operator==(const Stats&,const Stats&)=default;
};
struct Policy {
    P player;
    bool economic;
    bool coordinated;
    Stats stats{};
    std::map<E,std::pair<int,int>> previous_health;
    int survey=-1;
    uint64_t survey_started=0;
    unsigned scout_cursor=0;
    Policy(P p,bool eco,bool improved=false):player(p),economic(eco),coordinated(improved) {}
    template<class T> void issue(T order) { Core::CommandQueue::Get().PushCommand(order); }
    static int x(const entt::registry& r,E e) {return Physics::TileOf(r.get<C::Transform>(e).position.x);}
    static int y(const entt::registry& r,E e) {return Physics::TileOf(r.get<C::Transform>(e).position.y);}
    static int distance(int a,int b,int c,int d) {return (a-c)*(a-c)+(b-d)*(b-d);}
    std::vector<E> owned(entt::registry& r,int id) const {
        std::vector<E> result;
        for(auto e:r.view<C::Identity,C::Owner,C::Transform>())
            if(r.get<C::Identity>(e).unit_id==id && r.get<C::Owner>(e).player_id==player && ECS::Combat::Alive(r,e))
                result.push_back(e);
        std::sort(result.begin(),result.end());
        return result;
    }
    bool visible(const entt::registry& r,E e) const {
        return ECS::Vision::Visible(r,player,x(r,e),y(r,e));
    }
    static bool finished(const entt::registry& r,E e) {
        auto b=r.try_get<C::Building>(e);
        return b && b->state==C::BuildingState::Complete;
    }
    static bool queue_free(const entt::registry& r,E e) {
        auto q=r.try_get<C::ProductionQueue>(e);
        return !q || q->count==0;
    }
    bool afford(entt::registry& r,int id) const {
        auto p=ECS::Players::Find(r,player);
        auto u=ECS::Players::UnitOf(r,player,id);
        return p && u && u->enabled && ECS::Players::CanPay(*p,u->costs,u->cost_count);
    }
    void observe(entt::registry& r) {
        // Snapshot only our own living entities. Loss/damage counters are
        // observations, not inferred from the number of attack orders.
        std::map<E,std::pair<int,int>> current;
        for(auto e:r.view<C::Identity,C::Owner,C::Health>()) {
            if(r.get<C::Owner>(e).player_id!=player || !ECS::Combat::Alive(r,e)) continue;
            const int kind=r.get<C::Identity>(e).unit_id;
            if(kind<1000 || kind>1004) continue;
            int hp=r.get<C::Health>(e).current_hp;
            current[e]={kind,hp};
            auto old=previous_health.find(e);
            if(old!=previous_health.end()) stats.observed_damage+=std::max(0,old->second.second-hp);
        }
        for(const auto& [entity,old]:previous_health) if(!current.contains(entity)) {
            stats.observed_damage+=old.second;
            if(old.first==1000) ++stats.citizen_losses;
            else if(old.first==1001) ++stats.military_losses;
            else ++stats.building_losses;
        }
        previous_health=std::move(current);
        auto citizens=owned(r,1000), warriors=owned(r,1001);
        stats.max_citizens=std::max(stats.max_citizens,(int)citizens.size());
        stats.max_warriors=std::max(stats.max_warriors,(int)warriors.size());
        int delivered=0;
        for(auto e:citizens) if(auto w=r.try_get<C::Worker>(e)) delivered+=w->delivered;
        stats.max_delivered=std::max(stats.max_delivered,delivered);
        for(auto e:owned(r,1004)) stats.lodge|=finished(r,e);
        for(auto e:owned(r,1003)) stats.shelter|=finished(r,e);
    }
    // Economic planner: build on explored, legal ground; allocate idle labour;
    // train from an available queue only when actual rules allow the cost.
    void economy(ECS::Simulation& sim) {
        auto& r=sim.GetRegistry();
        auto& grid=sim.GetGrid();
        auto citizens=owned(r,1000), bases=owned(r,1002), lodges=owned(r,1004), houses=owned(r,1003);
        if(bases.empty()||citizens.empty()) return;
        E base=bases.front();
        int bx=x(r,base), by=y(r,base);
        auto p=ECS::Players::Find(r,player);
        if(!p) return;
        int food=ECS::Players::Resource(*p,Core::Rules::Res::Food).ToInt();
        int wood=ECS::Players::Resource(*p,Core::Rules::Res::Wood).ToInt();
        std::vector<E> idle;
        int food_workers=0,wood_workers=0;
        for(auto e:citizens) {
            const auto* w=r.try_get<C::Worker>(e);
            if(!w) continue;
            if(w->state==Core::UnitState::Idle) idle.push_back(e);
            else if(w->state!=Core::UnitState::Building) {
                if(w->carry_type==Core::ResourceType::Food) ++food_workers;
                if(w->carry_type==Core::ResourceType::Wood) ++wood_workers;
            }
        }
        auto build=[&](int kind) {
            if(!afford(r,kind)) return false;
            if(idle.empty() && coordinated) {
                // Do not wait forever for an idle citizen when housing or a
                // replacement lodge is necessary. Reassign an empty-handed worker.
                for(auto e:citizens) {
                    const auto* w=r.try_get<C::Worker>(e);
                    if(!w || w->state!=Core::UnitState::Gathering) continue;
                    bool carrying=false;
                    for(int amount:w->carried) carrying|=amount>0;
                    if(!carrying) {idle.push_back(e);break;}
                }
            }
            if(idle.empty()) return false;
            // Search deterministic rings, with enough separation from the base.
            for(int d=3;d<=7;++d) for(int dy=-d;dy<=d;++dy) for(int dx=-d;dx<=d;++dx) {
                if(std::max(std::abs(dx),std::abs(dy))!=d) continue;
                int tx=bx+dx,ty=by+dy;
                if(!grid.InBounds(tx,ty)) continue;
                if(ECS::Buildings::Check(r,grid,player,kind,tx,ty,ECS::Buildings::Ask::Placing)!=ECS::Buildings::Site::Clear) continue;
                issue(Core::BuildCommand{idle.back(),kind,tx,ty,player});
                idle.pop_back(); ++stats.builds; return true;
            }
            return false;
        };
        bool built=false;
        if(lodges.empty()) built=build(1004);
        // Include a shelter in early expansion; subsequent ones are demand-led.
        if(!built && (houses.empty() || (ECS::Population::Capacity(r,player)-ECS::Population::Used(r,player)<=2 &&
                      ECS::Population::Capacity(r,player)<ECS::Players::PopulationLimit(r)))) {
            bool unfinished=false;
            for(auto e:houses) unfinished|=!finished(r,e);
            if(!unfinished) built=build(1003);
        }
        // Rejoin an abandoned foundation with an idle worker, not a new one.
        if(!built && !idle.empty()) {
            std::vector<E> sites=lodges; sites.insert(sites.end(),houses.begin(),houses.end());
            for(auto site:sites) {
                if(finished(r,site)) continue;
                bool attended=false;
                for(auto e:citizens) {
                    auto w=r.try_get<C::Worker>(e);
                    attended|=w && w->state==Core::UnitState::Building && w->target_building==site;
                }
                if(!attended) {
                    issue(Core::BuildCommand{idle.back(),r.get<C::Identity>(site).unit_id,x(r,site),y(r,site),player});
                    idle.pop_back(); ++stats.builds; break;
                }
            }
        }
        for(auto e:idle) {
            bool want_food=food_workers<=wood_workers || food<50;
            if(coordinated) want_food=food_workers<2*wood_workers || food<100;
            if(wood_workers==0 && food_workers>0) want_food=false;
            E target=entt::null;
            for(int attempt=0;attempt<2 && target==entt::null;++attempt) {
                int kind=want_food?1005:1006;
                int best=std::numeric_limits<int>::max();
                for(auto n:r.view<C::Resource,C::Identity,C::Transform>()) {
                    if(r.get<C::Identity>(n).unit_id!=kind || r.get<C::Resource>(n).current_amount<=0 || !visible(r,n)) continue;
                    int d=distance(x(r,e),y(r,e),x(r,n),y(r,n));
                    if(d<best || (d==best && n<target)) {best=d;target=n;}
                }
                if(target==entt::null) want_food=!want_food;
            }
            if(target!=entt::null) {
                issue(Core::GatherCommand{e,target,player});++stats.gathers;
                if(want_food) ++food_workers;else ++wood_workers;
            }
        }
        const int citizen_goal=coordinated?(economic?8:6):(economic?6:5);
        const int army_goal=coordinated?(economic?9:8):4;
        auto warriors=owned(r,1001);
        // At most one train command per decision: avoid double-spending a stockpile.
        if(ECS::Population::HasRoom(r,player,1)) {
            bool train_citizen=(citizens.size()<4 || (economic && (int)citizens.size()<citizen_goal && warriors.size()>=2));
            if(train_citizen && finished(r,base) && queue_free(r,base) && afford(r,1000)) {
                issue(Core::TrainCommand{base,1000,player}); ++stats.trains;
            } else {
                bool trained=false;
                if((int)warriors.size()<army_goal) for(auto e:lodges) {
                    if(finished(r,e)&&queue_free(r,e)&&afford(r,1001)) {
                        issue(Core::TrainCommand{e,1001,player}); ++stats.trains;trained=true;break;
                    }
                }
                if(!trained && (int)citizens.size()<citizen_goal && finished(r,base) && queue_free(r,base) &&
                    afford(r,1000) && food>=95 && wood>=15) {
                    issue(Core::TrainCommand{base,1000,player}); ++stats.trains;
                }
            }
        }
    }
    // Tactical orders: visible targets only; native movement/combat do execution.
    // Delay offensive movement to let both economies establish themselves.
    void military(ECS::Simulation& sim,uint64_t tick) {
        if(coordinated) { coordinated_military(sim,tick);return; }
        auto& r=sim.GetRegistry();
        auto army=owned(r,1001), bases=owned(r,1002);
        if(army.empty()) return;
        std::vector<E> enemies;
        for(auto e:r.view<C::Owner,C::Identity,C::Transform>()) {
            if(r.get<C::Owner>(e).player_id!=3-player || !ECS::Combat::Alive(r,e) || !visible(r,e)) continue;
            enemies.push_back(e);
        }
        std::sort(enemies.begin(),enemies.end());
        for(auto e:army) {
            auto c=r.try_get<C::Combat>(e);
            if(!c) continue;
            if(c->state!=C::CombatState::Idle && ECS::Combat::Alive(r,c->target)) continue;
            E target=entt::null;int best=std::numeric_limits<int>::max();
            for(auto n:enemies) {
                int kind=r.get<C::Identity>(n).unit_id;
                // Defend against military first; then workers; then buildings.
                int priority=kind==1001?0:(kind==1000?1:2);
                int score=priority*10000+distance(x(r,e),y(r,e),x(r,n),y(r,n));
                if(score<best) {best=score;target=n;}
            }
            if(target!=entt::null) {
                issue(Core::AttackCommand{e,target,player});++stats.attacks;continue;
            }
            if(tick<6000 || (economic && army.size()<2 && tick<8500)) continue;
            if(auto path=r.try_get<C::Path>(e);path && path->has_goal) continue;
            // Map geometry only: no enemy coordinates or hidden unit data.
            // Explore the centre, then an alternating grid of survey points.
            constexpr int points[][2]={{24,24},{32,32},{16,16},{32,16},{16,32},{40,40},{8,8},{40,8},{8,40}};
            int choice=-1;
            for(unsigned i=0;i<9;++i) {
                unsigned k=(scout_cursor+i)%9;
                if(!ECS::Vision::Explored(r,player,points[k][0],points[k][1])) {choice=(int)k;break;}
            }
            if(choice<0) choice=(int)(scout_cursor%9);
            scout_cursor=(unsigned)choice+1;
            issue(Core::MoveCommand{e,F(points[choice][0]),F(points[choice][1]),player});++stats.scouts;
        }
    }
    // Shared offensive objective instead of distributing each warrior across
    // unrelated survey points. Only target currently visible opposing units.
    void coordinated_military(ECS::Simulation& sim,uint64_t tick) {
        auto& r=sim.GetRegistry();
        auto army=owned(r,1001), bases=owned(r,1002);
        if(army.empty()) return;
        int ax=0,ay=0;
        for(auto e:army){ax+=x(r,e);ay+=y(r,e);}
        ax/=(int)army.size();ay/=(int)army.size();
        E target=entt::null;int best=std::numeric_limits<int>::max();
        for(auto e:r.view<C::Owner,C::Identity,C::Transform,C::Health>()) {
            if(r.get<C::Owner>(e).player_id!=3-player || !ECS::Combat::Alive(r,e) || !visible(r,e)) continue;
            const int kind=r.get<C::Identity>(e).unit_id;
            // Neutralize enemy troops first, then cut off reinforcements and
            // destroy the economic centre. Workers are pursued when nearby.
            const int priority=kind==1001?0:kind==1004?1:kind==1002?2:kind==1000?3:4;
            const int score=priority*10000+distance(ax,ay,x(r,e),y(r,e));
            if(score<best || (score==best && e<target)){best=score;target=e;}
        }
        if(target!=entt::null) {
            for(auto e:army) {
                auto c=r.try_get<C::Combat>(e);
                if(!c) continue;
                // Keep an ongoing swing on a living target, but let idle
                // soldiers and chasers concentrate on the shared objective.
                if(c->target==target && c->state!=C::CombatState::Idle) continue;
                if(c->state==C::CombatState::Attacking && ECS::Combat::Alive(r,c->target)) continue;
                issue(Core::AttackCommand{e,target,player});++stats.attacks;
            }
            return;
        }
        const uint64_t attack_at=economic?7500:5000;
        if(tick<attack_at || (army.size()<3 && tick<11000)) return;
        // Choose a single survey destination, then move the army together.
        // Geometry only; no access to hidden enemy positions.
        constexpr int points[][2]={{24,24},{32,32},{16,16},{40,40},{8,8},{32,16},{16,32},{40,8},{8,40},
                                    {24,8},{24,40},{8,24},{40,24}};
        constexpr int n=sizeof(points)/sizeof(points[0]);
        bool reached=survey>=0 && distance(ax,ay,points[survey][0],points[survey][1])<=16;
        bool expired=survey>=0 && tick-survey_started>=3500;
        if(survey<0 || reached || expired) {
            int next=-1;
            for(int i=0;i<n;++i) {
                int k=(int)((scout_cursor+i)%n);
                if(!ECS::Vision::Explored(r,player,points[k][0],points[k][1])) {next=k;break;}
            }
            if(next<0) next=(int)(scout_cursor%n);
            survey=next;scout_cursor=(unsigned)next+1;survey_started=tick;
            std::vector<E> movers;
            for(auto e:army) {
                auto c=r.try_get<C::Combat>(e);
                if(c && c->state==C::CombatState::Idle) movers.push_back(e);
            }
            if(!movers.empty()) {
                issue(Core::FormationMoveCommand{movers,F(points[survey][0]),F(points[survey][1]),Core::Formation::Line,player});
                ++stats.scouts;
            }
        } else {
            // Reinforcements follow the same objective rather than wandering alone.
            for(auto e:army) {
                auto c=r.try_get<C::Combat>(e);
                if(!c || c->state!=C::CombatState::Idle) continue;
                auto path=r.try_get<C::Path>(e);
                if(path && path->has_goal) continue;
                if(distance(x(r,e),y(r,e),points[survey][0],points[survey][1])<=9) continue;
                issue(Core::MoveCommand{e,F(points[survey][0]),F(points[survey][1]),player});++stats.scouts;
            }
        }
    }
    void think(ECS::Simulation& sim,uint64_t tick) {
        observe(sim.GetRegistry());
        economy(sim);
        military(sim,tick);
    }
};
} // namespace EmpiresAI
