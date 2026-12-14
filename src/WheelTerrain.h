#pragma once
#include "CoastalRelief.h"
#include "MarsRocks.h"
#include <algorithm>
#include <cmath>
#include <vector>

// One patch per locally simulated vehicle. The grid stays fixed to the body
// as the wheels move. Moving platforms must be tested before this lookup.
struct WheelTerrain {
    using V=glm::dvec3;

    MarsRocks::Patch rocks;
    void Reset(){radius=0.;rocks.Reset();}

    double Sample(int system,int body,unsigned seed,V direction,double radiusMetres,
                  const auto& sampleRadius){
        // Miller's ocean is time-dependent even when the vehicle is parked.
        if(system==0 && body==0){Reset();return sampleRadius(direction);}
        const bool same=radius>0. && radius==radiusMetres && system==systemId && body==bodyId && seed==bodySeed;
        const bool cliffs=system==-2 && body==2 &&
            CoastalRelief::Nearby(direction,same && width==16?3700.:3500.);
        const auto jump=(direction-last)*radiusMetres;
        if(!same || cliffs!=(width==16) || glm::dot(jump,jump)>32.*32. || glm::dot(direction,anchor)<.99995){
            systemId=system;bodyId=body;bodySeed=seed;radius=radiusMetres;
            width=cliffs?16:8;
            spacing=25./(cliffs?48.:16.);
            const V ref=std::abs(direction.y)<.9?V(0,1,0):V(1,0,0);
            SetFrame(direction,glm::cross(ref,direction));
        }
        last=direction;
        auto p=Project(direction);
        // Shift by whole pairs of cells to preserve the terrain diagonals.
        // Transport the old east axis across poles rather than flipping it.
        if(glm::dot(p,p)*spacing*spacing>800.*800.){
            const auto shift=glm::round(.5*p)*2.;
            SetFrame(At(shift.x,shift.y),east);
            p=Project(direction);
        }
        int x=int(std::floor(p.x)),y=int(std::floor(p.y));
        double u=p.x-x,v=p.y-y;
        // SurfaceLodVertices alternates its diagonal each cell. Reflect odd
        // cells so the same barycentric interpolation handles both cases.
        const int step=((x+y)&1)?-1:1;
        if(step<0){++x;u=1.-u;}
        const auto vertex=[&](int i,int j){
            const unsigned mask=width-1;
            auto& node=nodes[(unsigned(i)&mask)+width*(unsigned(j)&mask)];
            if(node.x!=i || node.y!=j || !node.radius)
                node={i,j,sampleRadius(At(i,j))};
            return node.radius;
        };
        const double a=vertex(x,y);
        const double edge=u>v?vertex(x+step,y):vertex(x,y+1);
        const double opposite=vertex(x+step,y+1);
        return a+std::abs(u-v)*(edge-a)+std::min(u,v)*(opposite-a);
    }

private:
    struct Node {int x=0,y=0;double radius=0.;};
    std::vector<Node> nodes;
    int systemId=0,bodyId=-1;
    unsigned bodySeed=0,width=0;
    double radius=0.,spacing=0.;
    V anchor{},east{},north{},last{};

    void SetFrame(V up,V right){
        anchor=up;
        east=glm::normalize(right-up*glm::dot(right,up));
        north=glm::cross(anchor,east);
        nodes.assign(width*width,Node{});
    }
    glm::dvec2 Project(V direction)const{
        const V offset=direction-anchor;
        return glm::dvec2(glm::dot(offset,east),glm::dot(offset,north))*
               (radius/(spacing*glm::dot(direction,anchor)));
    }
    V At(double x,double y)const{
        return glm::normalize(anchor+(east*x+north*y)*(spacing/radius));
    }
};
