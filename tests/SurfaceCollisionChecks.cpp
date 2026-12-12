#include "SurfaceCollision.h"
#include <iterator>

void Require(bool,const char*);

void CheckSurfaceCollision(){
    const glm::dmat3 frame({.8,0,-.6},{.6,0,.8},{0,-1,0});
    const auto origin=frame[1]*6371000.;
    struct Vertex {glm::vec3 position,normal{1,0,0};};
    const Vertex wall[]={{{.6f,0,-2}},{{.6f,0,2}},{{.6f,2,-2}},
                         {{.6f,2,-2}},{{.6f,0,2}},{{.6f,2,2}}};
    SurfaceWalls walls;
    walls.Build(wall,std::size(wall));
    const auto waist=origin+frame[1]*.88;
    const glm::vec3 delta(frame*glm::dvec3(1,0,.2));
    SurfaceCollision slide(waist,delta);
    walls.Collect(slide,frame,origin);
    Require(glm::distance(slide.Slide(),glm::vec3(frame*glm::dvec3(.21,0,.2)))<1e-5f,"Planet-scale wall slide");
    slide.Edge(frame*glm::dvec3(-1,0,.5),frame*glm::dvec3(1,0,.5));
    Require(glm::distance(slide.Slide(),glm::vec3(frame*glm::dvec3(.21,0,.11)))<1e-5f,"Corner clipping");
    SurfaceCollision opening(waist,delta);
    walls.Collect(opening,frame,origin+frame[1]*2.5);
    Require(opening.Slide()==delta,"Pass under arch");
    const auto tree=frame[0]*.91;
    SurfaceCollision trunk(waist,glm::vec3(frame[0]));
    trunk.Edge(tree,tree,.38);
    Require(glm::distance(trunk.Slide(),glm::vec3(frame[0]*.14))<1e-5f,"Trunk clearance");
    SurfaceCollision escape(waist,-delta);
    escape.Edge(tree*.5,tree*.5,.38);
    Require(escape.Slide()==-delta,"Can leave overlapping trunk");

    using Shape=SurfaceCollision::Shape;
    const auto right=frame[0],up=frame[1],forward=frame[2];
    SurfaceCollision suit(waist,delta,Shape::Standing);
    walls.Collect(suit,frame,origin);
    Require(glm::distance(suit.SlideMetres(),.21*right+.2*forward)<1e-5,"Suit slides along a rotated facade");
    // The last partial block must still participate after skipping distant batches.
    std::vector<Vertex> sparse(3*512,Vertex{{500,0,500}});
    sparse.insert(sparse.end(),std::begin(wall),std::end(wall));
    walls.Build(sparse.data(),sparse.size());
    SurfaceCollision tail(waist,delta,Shape::Standing);
    walls.Collect(tail,frame,origin);
    Require(glm::distance(tail.SlideMetres(),suit.SlideMetres())<1e-9,"Contact in last partial mesh block");
    const Vertex ceiling[]={{{-2,2.1f,-2}},{{2,2.1f,-2}},{{0,2.1f,2}}};
    walls.Build(ceiling,std::size(ceiling));
    SurfaceCollision jump(waist,up,Shape::Standing);
    walls.Collect(jump,frame,origin);
    Require(std::abs(glm::dot(jump.SlideMetres(),up)-.21)<1e-5,"Helmet stops at ceiling");
    Require(jump.Floor({},-.88)==-.88,"Ceiling cannot catch boots below it");
    SurfaceCollision overhead(waist,forward,Shape::Standing);
    overhead.Capsule(-right+.85*up+.7*forward,right+.85*up+.7*forward,.12);
    Require(glm::length(overhead.SlideMetres())<.35,"Low bough above waist");
    SurfaceCollision dive(waist,-3.*up,Shape::Swimming,forward);
    dive.Sphere(-1.5*up-.52*forward,.2);
    Require(std::abs(glm::length(dive.SlideMetres())-.69)<1e-5,"Submerged rock blocks vertical dive");
    Require(glm::length(dive.Sweep(up)-up)<1e-9,"Swimmer surfaces freely");
    SurfaceCollision fast(waist,8.*right,Shape::Standing);
    fast.Capsule(3.*right-up,3.*right+up,.025);
    Require(std::abs(glm::length(fast.SlideMetres())-2.585)<1e-5,"Long sweep stops at thin pole");
    SurfaceCollision low(waist,forward,Shape::Standing);
    low.Triangle(-right-forward-.6*up,right-forward-.6*up,2.*forward-.6*up);
    Require(std::abs(low.Floor({},-.88)+.60)<1e-7 && glm::distance(low.SlideMetres(),forward)<1e-7,
            "Shallow step supports the feet without snagging");
}
