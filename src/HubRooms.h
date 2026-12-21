#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <algorithm>
#include <array>
#include <cmath>

// Local +Z points away from the station centre, so all doors face the
// common concourse. Coordinates are shared by art, walking and the server.
namespace HubRooms {
using P=glm::dvec2;
using V=glm::dvec3;
inline constexpr double radius=24.,width=3.5,depth=3.,height=3.35;
inline constexpr int count=12;
struct Room {
    P right,out;
    P Local(P point)const{return {glm::dot(point,right),glm::dot(point,out)-radius};}
    P World(P point)const{return point.x*right+(point.y+radius)*out;}
    P Direction(P dir)const{return {glm::dot(dir,right),glm::dot(dir,out)};}
};
inline const auto rooms=[](){
    std::array<Room,count> result{};
    for(int i=0;i<count;++i){
        const double angle=(i+.5)*glm::two_pi<double>()/count;
        const P out(std::sin(angle),std::cos(angle));
        result[i]={{out.y,-out.x},out};
    }
    return result;
}();
enum class Action {Bed,Medical,Seat,Refresh};
struct Fixture {
    Action action;
    V point;
    P facing;
    int room;
    bool Reclined()const{return action==Action::Bed || action==Action::Medical;}
};
inline constexpr double medX=1.58,bedZ=1.30,sofaZ=2.18,barX=2.48;
inline constexpr double pillowSide=.452;
// Wire slots 1 and 2 sit under the two real suite pillows. A legacy
// centre sleeper occupies both lanes until they stand up.
inline V BedPoint(const Fixture& bed,int slot,double clearance){
    const auto side=rooms[bed.room].right*(slot==1?-pillowSide:pillowSide);
    return bed.point+V(side.x,clearance,side.y);
}
inline int BedLane(const Fixture& bed,V pelvis,double clearance){
    if(bed.action!=Action::Bed)return -1;
    for(int slot:{1,2})if(glm::distance(pelvis,BedPoint(bed,slot,clearance))<.10)return slot;
    return glm::distance(pelvis,bed.point+V(0,clearance,0))<.10?0:-1;
}
inline constexpr double seatX(int n){return -1.96+1.08*n;}
inline const auto fixtures=[](){
    std::array<Fixture,count/3*7> result{};
    int n=0;
    for(int i=0;i<count;++i){
        const auto put=[&](Action action,double x,double y,double z){
            const auto p=rooms[i].World({x,z});
            result[n++]={action,{p.x,y,p.y},-rooms[i].out,i};
        };
        // Top of the quilt or cot. The occupant supplies the back clearance.
        if(i%3==0)put(Action::Bed,0,.681+.060,bedZ);
        if(i%3==1)for(double x:{-medX,medX})put(Action::Medical,x,.78+.081,bedZ);
        if(i%3==2){
            for(int j=0;j<3;++j)put(Action::Seat,seatX(j),.60,sofaZ);
            put(Action::Refresh,barX,1.17,1.51);
        }
    }
    return result;
}();

// The outline uses the same half dimensions as the mesh builder.
template<class Visit> inline void Solids(int i,Visit visit){
    visit(P(0,2.90),P(width,.10),height);
    for(double s:{-1.,1.}){
        visit(P(s*3.40,-.10),P(.10,2.90),height);
        if(i%3==0)visit(P(s*1.57,2.32),P(.42,.39),.86);
        if(i%3==1)visit(P(s*medX,bedZ),P(.76,1.23),1.15);
    }
    switch(i%3){
    case 0:visit(P(0,bedZ),P(.97,1.25),.74);break;
    case 1:visit(P(0,2.38),P(.48,.40),1.28);break;
    case 2:
        visit(P(seatX(1),2.19),P(1.78,.55),1.25);
        visit(P(barX,2.10),P(.72,.65),1.15);
        visit(P(seatX(1),-.02),P(.89,.38),.50);
        break;
    }
}

inline int Near(P point){
    int id=-1;
    double distance=2.;
    for(int j=0;j<int(fixtures.size());++j){
        const auto& f=fixtures[j];
        const auto p=rooms[f.room].Local(point);
        if(std::abs(p.x)>width-.1 || p.y< -depth || p.y>depth-.1)continue;
        const double d=glm::distance(P(f.point.x,f.point.z),point);
        if(d<=distance){id=j;distance=d;}
    }
    return id;
}

inline P Walk(P start,P delta){
    const int steps=std::max(1,int(std::ceil(glm::length(delta)/.22)));
    const double r=.40;
    for(int k=0;k<steps;++k){
        start+=delta/double(steps);
        if(std::abs(glm::length(start)-radius)>5.)continue;
        for(int i=0;i<count;++i){
            auto p=rooms[i].Local(start);
            if(std::abs(p.x)>width+r || std::abs(p.y)>depth+r)continue;
            Solids(i,[&](P center,P half,double){
                const auto d=p-center,q=d-glm::clamp(d,-half,half);
                const double len=glm::length(q);
                if(len>=r)return;
                if(len>.00001)p+=q*(r/len-1.);
                else{
                    const auto gap=half-glm::abs(d);
                    const int axis=gap.x<gap.y?0:1;
                    p[axis]=center[axis]+std::copysign(half[axis]+r,d[axis]);
                }
            });
            start=rooms[i].World(p);
            break;
        }
    }
    return start;
}

// Clip the chase boom to room walls, roof and furniture, preserving its
// direction. A seated wearer's head is above the corresponding cushion.
inline double Camera(V pelvis,V boom){
    double fraction=1.;
    const double reach=glm::length(boom)+.18;
    if(std::abs(glm::length(P(pelvis.x,pelvis.z))-radius)>5.+reach)return fraction;
    for(int i=0;i<count;++i){
        const auto p=rooms[i].Local({pelvis.x,pelvis.z}),d=rooms[i].Direction({boom.x,boom.z});
        if(std::abs(p.x)>width+reach || std::abs(p.y)>depth+reach)continue;
        const V origin(p.x,pelvis.y+.78,p.y),ray(d.x,boom.y,d.y);
        const auto test=[&](P center,P half,double bottom,double top){
            const V low(center.x-half.x-.17,bottom-.17,center.y-half.y-.17);
            const V high(center.x+half.x+.17,top+.17,center.y+half.y+.17);
            double a=0,b=fraction;
            for(int j=0;j<3;++j){
                if(std::abs(ray[j])<1.e-8){
                    if(origin[j]<low[j] || origin[j]>high[j])return;
                }else{
                    const double lo=(low[j]-origin[j])/ray[j],hi=(high[j]-origin[j])/ray[j];
                    a=std::max(a,std::min(lo,hi));b=std::min(b,std::max(lo,hi));
                    if(a>b)return;
                }
            }
            if(a>0)fraction=a;
        };
        Solids(i,[&](P center,P half,double top){test(center,half,0,top);});
        test({0,0},{width,depth},2.80,height);
    }
    return fraction;
}

// Separating-axis tests preserve the usable floor between furniture.
inline bool Clear(V point,glm::dmat3 axes,V half){
    const P center(point.x,point.z);
    const double span=std::hypot(half.x,half.z);
    if(std::abs(glm::length(center)-radius)>5.+span)return true;
    for(int i=0;i<count;++i){
        const auto p=rooms[i].Local(center);
        if(std::abs(p.x)>width+span || std::abs(p.y)>depth+span)continue;
        const auto x=rooms[i].Direction({axes[0].x,axes[0].z}),z=rooms[i].Direction({axes[2].x,axes[2].z});
        const auto overlaps=[&](P c,P h){
            const auto d=p-c;
            h+=.08;
            if(glm::any(glm::greaterThan(glm::abs(d),h+glm::abs(x)*half.x+glm::abs(z)*half.z)))return false;
            return std::abs(glm::dot(d,x))<=half.x+glm::dot(h,glm::abs(x)) &&
                   std::abs(glm::dot(d,z))<=half.z+glm::dot(h,glm::abs(z));
        };
        if(2*half.y>=2.75 && overlaps({0,0},{width,depth}))return false;
        bool blocked=false;
        Solids(i,[&](P c,P h,double){blocked|=overlaps(c,h);});
        if(blocked)return false;
    }
    return true;
}
} // namespace HubRooms
