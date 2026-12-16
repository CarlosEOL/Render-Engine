#pragma once
#include "Multiplayer.h"
#include "HubRooms.h"

// The deck lies inside the central pressure vessel. Everything is expressed
// in hub metres, never rounded through orbital world-space coordinates.
namespace HubDeck {
using Point=glm::dvec2;
constexpr double wall=37.4,counter=2.12,shops=12.,pads=33.;
inline const auto axes=[]{
    std::array<Point,Multiplayer::HubPorts> directions;
    for(unsigned i=0;i<directions.size();++i){
        const auto angle=glm::two_pi<double>()*i/directions.size();
        directions[i]={std::sin(angle),std::cos(angle)};
    }
    return directions;
}();
inline Point Flat(glm::dvec3 p){return {p.x,p.z};}
inline glm::dvec3 Lift(Point p,double y){return {p.x,y,p.y};}
inline int Nearest(Point p,double radius,double limit){
    int best=-1;
    for(int i=0;i<int(axes.size());++i){
        const auto d=glm::distance(p,axes[i]*radius);
        if(d<=limit){limit=d;best=i;}
    }
    return best;
}
inline int Counter(Point p){return Nearest(p,shops,3.55);}
inline int Port(Point p){
    const auto radius=glm::length(p);
    if(radius<pads-2.65 || radius>wall+.01)return -1;
    // Include the last two metres between the lit pad and the actual doors.
    return Nearest(p,std::max(radius,pads),2.65);
}
constexpr double threshold=wall-.55, carHalfWidth=.53;
inline bool CrossedDoor(Point start,Point point,int port){
    if(port<0 || port>=int(axes.size()))return false;
    const auto forward=axes[port];
    const Point right(-forward.y,forward.x);
    // Use the car's actual walkable width. A player who reaches the wall
    // off-centre can still sidestep through the opening without snapping.
    const auto inside=[&](Point p){
        return glm::dot(p,forward)>=threshold && std::abs(glm::dot(p,right))<=carHalfWidth;
    };
    return inside(point) && !inside(start);
}
inline std::string Number(int n){return (n<9?"0":"")+std::to_string(n+1);}

// Step in fractions of the suit radius so even a slow frame cannot tunnel
// through a kiosk. Project only the blocked component onto the perimeter.
inline Point Walk(Point start,Point delta){
    const int count=std::max(1,int(std::ceil(glm::length(delta)/.3)));
    delta/=double(count);
    for(int i=0;i<count;++i){
        start+=delta;
        const double length=glm::length(start);
        if(length>wall)start*=wall/length;
        if(length>shops+counter || length<shops-counter)continue;
        for(auto dir:axes){
            const auto d=start-shops*dir;
            const auto r2=glm::dot(d,d);
            if(r2<counter*counter)
                start=shops*dir+(r2>1.e-12?d/std::sqrt(r2):-dir)*counter;
        }
    }
    return start;
}
inline double Camera(glm::dvec3 pelvis,glm::dvec3 boom){
    const Point p=Flat(pelvis),d=Flat(boom);
    double fraction=HubRooms::Camera(pelvis,boom);
    const auto y=pelvis.y+.78;
    if(boom.y<0)fraction=std::min(fraction,(y-.22)/-boom.y);
    if(boom.y>0)fraction=std::min(fraction,(6.7-y)/boom.y);
    const double a=glm::dot(d,d);
    if(a>1.e-12){
        const auto b=glm::dot(p,d);
        fraction=std::min(fraction,(std::sqrt(std::max(0.,b*b+a*(37.9*37.9-glm::dot(p,p))))-b)/a);
        for(auto dir:axes){
            const auto v=p-dir*shops;
            const auto proj=glm::dot(v,d),disc=proj*proj-a*(glm::dot(v,v)-1.92*1.92);
            if(proj<0 && disc>=0)fraction=std::min(fraction,(-proj-std::sqrt(disc))/a);
        }
    }
    return std::clamp(fraction,0.,1.);
}
inline double PassageCamera(glm::dvec3 pelvis,glm::dvec3 boom,bool hubOpen,bool shipOpen){
    const glm::dvec3 eye=pelvis+glm::dvec3(0,.78,0);
    const glm::dvec3 low(-.74,.2,hubOpen?0.:1.89),high(.74,2.17,shipOpen?6.:5.);
    double fraction=1.;
    for(int i=0;i<3;++i){
        if(std::abs(boom[i])<1.e-7)continue;
        fraction=std::min(fraction,((boom[i]>0?high[i]:low[i])-eye[i])/boom[i]);
    }
    return std::clamp(fraction,0.,1.);
}
inline bool Present(const Multiplayer::ShipState& hub,int system,int body){
    return hub.variant==Multiplayer::StationHub && hub.system==system && hub.body==body &&
           hub.owner<Multiplayer::MaxShips && !hub.grounded && hub.health>.25f;
}
using Ship=Multiplayer::ShipState;
inline const Ship* Find(const std::vector<Ship>& ships,unsigned id){
    for(const auto& ship:ships)if(ship.owner==id)return &ship;
    return nullptr;
}
// A chain of two-ended modules extends the same numbered lift. Follow the
// live socket links in either direction, stopping at the next hub.
inline const Ship* Destination(const std::vector<Ship>& ships,const Ship& child,int& port){
    auto* current=&child;
    for(size_t i=0;i<ships.size() && current->Moored();++i){
        port=current->stationPort;
        current=Find(ships,current->stationParent);
        if(!current || current->system!=child.system || current->body!=child.body ||
           !Multiplayer::Station(current->variant) || current->health<=.25f)return nullptr;
        if(current->variant==Multiplayer::StationHub)
            return port<int(axes.size()) && !current->grounded?current:nullptr;
        if(port!=1)return nullptr;
    }
    return nullptr;
}
inline const Ship* Occupant(const std::vector<Ship>& ships,unsigned hub,int port){
    for(size_t i=0;i<ships.size();++i){
        const auto next=std::find_if(ships.begin(),ships.end(),[&](const auto& s){
            return s.stationParent==hub && s.stationPort==port;
        });
        if(next==ships.end() || next->health<=0 || next->variant==Multiplayer::StationHub)return nullptr;
        if(!Multiplayer::Station(next->variant))return &*next;
        if(next->health<=.25f)return nullptr;
        hub=next->owner;
        port=1;
    }
    return nullptr;
}
inline bool AtLift(glm::dvec3 p){
    // Connect EVA to the central tower or one of the outer berth arms.
    if(std::abs(p.y)<36 && glm::length(Flat(p))<=70)return true;
    if(std::abs(p.y)>27)return false;
    for(auto dir:axes){
        const auto v=Flat(p);
        if(glm::distance(v,dir*glm::clamp(glm::dot(dir,v),248.,360.))<24.)return true;
    }
    return false;
}
}
