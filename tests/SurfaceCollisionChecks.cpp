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
}
