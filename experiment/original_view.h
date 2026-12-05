#pragma once
// Original presentation/input layer. No game graphics, archive or font dependency.
#include <SDL2/SDL.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include "core/Command.h"
#include "core/CommandQueue.h"
#include "ecs/Simulation.h"
#include "ecs/Vision.h"
#include "ecs/Combat.h"
#include "ecs/Players.h"
#include "ecs/Population.h"
#include "ecs/components/Identity.h"
#include "ecs/components/Owner.h"
#include "ecs/components/Transform.h"
#include "ecs/components/Health.h"
#include "ecs/components/Resource.h"
#include "ecs/components/Building.h"

namespace EmpiresView {
namespace C=ECS::Components;
using F=Core::Fixed32;
using E=entt::entity;
constexpr int WIDTH=960,HEIGHT=540,LEFT=16,TOP=16,SCALE=10,SIDE=480;
struct Controller {
    Core::PlayerId player;
    E selected=entt::null;
    explicit Controller(Core::PlayerId p):player(p){}
    SDL_Point project(F x,F y) const {
        return {LEFT+5+(int)std::lround(x.ToFloat()*SCALE),TOP+5+(int)std::lround(y.ToFloat()*SCALE)};
    }
    C::Vector2D unproject(int x,int y) const {
        return {F(x-LEFT-5)/F(SCALE),F(y-TOP-5)/F(SCALE)};
    }
    bool in_map(int x,int y) const {return x>=LEFT&&x<LEFT+SIDE&&y>=TOP&&y<TOP+SIDE;}
    int owner(const entt::registry& r,E e) const {
        auto o=r.try_get<C::Owner>(e);return o?o->player_id:0;
    }
    bool visible(const ECS::Simulation& sim,E e) const {
        const auto& r=sim.GetRegistry();
        auto t=r.try_get<C::Transform>(e);
        if(!t)return false;
        return owner(r,e)==player || ECS::Vision::Visible(r,player,Physics::TileOf(t->position.x),Physics::TileOf(t->position.y));
    }
    E pick(const ECS::Simulation& sim,int sx,int sy) const {
        if(!in_map(sx,sy)) return entt::null;
        const auto& r=sim.GetRegistry();E best=entt::null;int score=100000;
        for(auto e:r.view<const C::Identity,const C::Transform>()) {
            int id=r.get<C::Identity>(e).unit_id;
            if(id<1000||id>1006||!visible(sim,e))continue;
            if(id<=1004&&!ECS::Combat::Alive(r,e))continue;
            if(id>=1005&&!r.all_of<C::Resource>(e))continue;
            auto t=r.get<C::Transform>(e).position;auto p=project(t.x,t.y);
            int dx=sx-p.x,dy=sy-p.y,d=dx*dx+dy*dy;
            int radius=id==1002?15:(id==1004?11:7);
            if(d<=radius*radius && (d<score||(d==score&&e<best))){best=e;score=d;}
        }
        return best;
    }
    bool tap(ECS::Simulation& sim,int sx,int sy) {
        if(!in_map(sx,sy))return false;
        auto& r=sim.GetRegistry();auto target=pick(sim,sx,sy);
        if(target!=entt::null && owner(r,target)==player){selected=target;return true;}
        if(!r.valid(selected)||owner(r,selected)!=player||!ECS::Combat::Alive(r,selected)){selected=entt::null;return false;}
        auto id=r.get<C::Identity>(selected).unit_id;
        auto& q=Core::CommandQueue::Get();
        if(target!=entt::null) {
            if(id==1000 && r.all_of<C::Resource>(target)){q.PushCommand(Core::GatherCommand{selected,target,player});return true;}
            if(id==1001 && owner(r,target)!=0 && owner(r,target)!=player){q.PushCommand(Core::AttackCommand{selected,target,player});return true;}
        }
        if(id!=1000&&id!=1001)return false;
        auto at=unproject(sx,sy);
        auto tx=std::clamp(Physics::TileOf(at.x),0,sim.GetGrid().GetWidth()-1);
        auto ty=std::clamp(Physics::TileOf(at.y),0,sim.GetGrid().GetHeight()-1);
        q.PushCommand(Core::MoveCommand{selected,F(tx),F(ty),player});return true;
    }
};
inline void fill(SDL_Renderer* r,int x,int y,int w,int h,SDL_Color c) {
    SDL_SetRenderDrawColor(r,c.r,c.g,c.b,255);SDL_Rect rect{x,y,w,h};SDL_RenderFillRect(r,&rect);
}
inline void outline(SDL_Renderer* r,int x,int y,int w,int h,SDL_Color c) {
    SDL_SetRenderDrawColor(r,c.r,c.g,c.b,255);SDL_Rect rect{x,y,w,h};SDL_RenderDrawRect(r,&rect);
}
inline void draw(SDL_Renderer* out,const ECS::Simulation& sim,const Controller& v) {
    const auto& grid=sim.GetGrid();const auto& r=sim.GetRegistry();
    fill(out,0,0,WIDTH,HEIGHT,{24,29,34,255});
    for(int y=0;y<grid.GetHeight();++y)for(int x=0;x<grid.GetWidth();++x) {
        bool known=ECS::Vision::Explored(r,v.player,x,y),now=ECS::Vision::Visible(r,v.player,x,y);
        SDL_Color c{12,17,19,255};
        if(known) {
            bool water=grid.GetTile(x,y).terrain==Core::TerrainType::DeepWater;
            c=water?SDL_Color{54,103,144,255}:SDL_Color{(Uint8)(98+(x+y)%2*5),133,75,255};
            if(!now){c.r/=2;c.g/=2;c.b/=2;}
        }
        fill(out,LEFT+x*SCALE,TOP+y*SCALE,SCALE,SCALE,c);
    }
    // Buildings and resources first, then units. No fogged opponent draw.
    for(int layer=0;layer<2;++layer) {
        for(auto e:r.view<const C::Identity,const C::Transform>()) {
            const int id=r.get<C::Identity>(e).unit_id;
            if(id<1000||id>1006||!v.visible(sim,e)||((id<=1001)!=(layer==1)))continue;
            if(id<=1004&&!ECS::Combat::Alive(r,e))continue;
            if(id>=1005&&!r.all_of<C::Resource>(e))continue;
            auto at=r.get<C::Transform>(e).position;auto p=v.project(at.x,at.y);
            int owner=v.owner(r,e);
            SDL_Color team=owner==1?SDL_Color{92,174,237,255}:SDL_Color{235,115,86,255};
            int rad=id==1002?15:id==1004?10:id==1003?6:4;
            if(id==1005) {fill(out,p.x-3,p.y-3,7,7,{170,69,97,255});}
            else if(id==1006){fill(out,p.x-1,p.y-2,3,8,{119,75,40,255});fill(out,p.x-5,p.y-6,11,7,{43,105,47,255});}
            else {
                fill(out,p.x-rad,p.y-rad,rad*2+1,rad*2+1,team);
                if(id==1001)fill(out,p.x-1,p.y-7,3,12,{234,224,190,255});
                if(id>=1002)fill(out,p.x-rad+2,p.y-rad+2,rad*2-3,4,{125,97,61,255});
                if(auto hp=r.try_get<C::Health>(e);hp && hp->max_hp>0) {
                    fill(out,p.x-rad,p.y-rad-4,2*rad+1,2,{45,40,37,255});
                    fill(out,p.x-rad,p.y-rad-4,std::clamp((2*rad+1)*hp->current_hp/hp->max_hp,0,2*rad+1),2,{147,227,115,255});
                }
            }
            if(e==v.selected)outline(out,p.x-rad-3,p.y-rad-3,rad*2+7,rad*2+7,{250,240,172,255});
        }
    }
    outline(out,LEFT-1,TOP-1,SIDE+2,SIDE+2,{148,156,157,255});
    // Prototype resource HUD: four coloured stock bars plus population.
    fill(out,516,16,428,480,{39,48,51,255});
    auto player=ECS::Players::Find(r,v.player);
    constexpr SDL_Color colors[]={{177,82,102,255},{150,103,53,255},{208,181,74,255},{151,164,171,255}};
    if(player) for(int k=0;k<4;++k) {
        int amount=ECS::Players::Stock(*player,static_cast<Core::ResourceType>(k));
        int y=48+k*62;
        fill(out,540,y,32,32,colors[k]);
        fill(out,586,y+6,330,20,{21,27,30,255});
        fill(out,586,y+6,std::clamp(amount*330/500,0,330),20,colors[k]);
    }
    int used=ECS::Population::Used(r,v.player),cap=ECS::Population::Capacity(r,v.player);
    fill(out,540,322,376,22,{21,27,30,255});
    if(cap>0)fill(out,540,322,std::clamp(376*used/cap,0,376),22,{92,174,237,255});
    if(r.valid(v.selected)) {
        auto hp=r.try_get<C::Health>(v.selected);
        fill(out,540,382,376,88,{58,68,73,255});
        if(hp && hp->max_hp>0)fill(out,560,416,std::clamp(336*hp->current_hp/hp->max_hp,0,336),16,{147,227,115,255});
    }
    SDL_RenderPresent(out);
}
inline bool snapshot(const ECS::Simulation& sim,const Controller& v,const std::string& path) {
    std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(SDL_CreateRGBSurfaceWithFormat(0,WIDTH,HEIGHT,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
    if(!surface)return false;
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);
    if(!renderer)return false;
    draw(renderer.get(),sim,v);
    // Check a pixel in the panel and one in known map ground; the output
    // must not be a blank surface. No screenshot fabrication.
    auto* pixels=static_cast<const Uint32*>(surface->pixels);
    int pitch=surface->pitch/4;
    if(pixels[20*pitch+520]==pixels[20*pitch+20])return false;
    return SDL_SaveBMP(surface.get(),path.c_str())==0;
}
} // namespace EmpiresView
