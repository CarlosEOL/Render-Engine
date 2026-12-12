#include "Astronaut.h"
#include "Astronomy.h"
#include "SurfaceCollision.h"
#include "SurfaceFleet.h"
#include "BodyPhysics.h"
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
    for(const auto& vehicle:Fleet::models){
        if(vehicle.kind!=Fleet::Kind::Vehicle)continue;
        std::vector<AstronautMesh::Vertex> mesh;
        Fleet::Builder builder{mesh,true};
        size_t full=0;
        for(bool detail:{true,false}){
            mesh.clear();
            builder.detail=detail;
            vehicle.generate(builder);
            Require(!mesh.empty() && mesh.size()%3==0,"Vehicle must be a triangle list");
            glm::vec3 lo(1e6f),hi(-1e6f);
            for(auto& v:mesh){
                Require(std::abs(glm::length(v.normal)-1.f)<.001f,"Vehicle normal");
                Require(glm::length(v.position)<8.f,"Non-finite or oversized vehicle");
                lo=glm::min(lo,v.position);hi=glm::max(hi,v.position);
            }
            Require(std::abs(lo.y)<.025f,"Vehicle ground contact");
            const auto extent=glm::max(-lo,hi);
            Require(extent.x<=vehicle.halfSize.x+.02f && extent.z<=vehicle.halfSize.z+.02f &&
                    hi.y<=vehicle.halfSize.y*2.f+.02f,"Vehicle deployment envelope");
            if(detail)full=mesh.size();
            else Require(mesh.size()<full/2,"Vehicle LOD reduction");
        }
        SurfaceWalls chassis;
        chassis.Build(mesh.data(),mesh.size());
        const auto travel=right*6.;
        SurfaceCollision approach(waist-right*3.,travel,Shape::Standing);
        chassis.Collect(approach,frame,origin);
        Require(glm::dot(approach.SlideMetres(),right)<3.,"Suit crossed parked vehicle");
        bool blockedCamera=false;
        for(double height:{.48,.75,1.04,1.34}){
            SurfaceCollision boom(origin+up*height-right*3.,travel,Shape::Camera);
            chassis.Collect(boom,frame,origin);
            if(glm::length(boom.Sweep(travel))<3.5)blockedCamera=true;
        }
        Require(blockedCamera,"Chase camera crossed parked vehicle");
    }
    const auto flat=[](glm::dvec3){return 6371000.;};
    SurfaceCollision lens(waist,4.*right+2.*forward,Shape::Camera);
    walls.Collect(lens,frame,origin);
    Require(std::abs(lens.CameraFraction(flat)-(.6-SurfaceCollision::cameraRadius)/4.)<1e-6,
            "Camera stops at a slanted approach to a wall without sliding");
    SurfaceCollision rail(waist,9.*right,Shape::Camera);
    rail.Capsule(3.*right-up,3.*right+up,.025);
    Require(std::abs(rail.CameraFraction(flat)*9.-2.785)<1e-6,"Thin rail between the suit and camera");
    Require(glm::distance(rail.Sweep(-right),-right)<1e-7,"Turning away frees the boom");
    SurfaceCollision ridge(waist,4.*right,Shape::Camera);
    const auto hill=[&](glm::dvec3 p){
        const double x=glm::dot(p,right)*6371000.;
        return 6371000.+std::max(0.,1.-std::abs(x-2.));
    };
    Require(std::abs(ridge.CameraFraction(hill)*4.-1.69)<.004,"Ridge blocks camera even with both endpoints clear");
    Require(ridge.CameraFraction(flat)>.999999,"Unobstructed camera preserves zoom");
    SurfaceCollision visor(waist,.84*up,Shape::Camera);
    visor.Triangle(-right-forward+.9*up,right-forward+.9*up,2.*forward+.9*up);
    Require(std::abs(visor.CameraFraction(flat)*.84-.71)<1e-6,"First-person lens stays under low ceiling");
    const double nacelle=BodyPhysics::CameraFraction({2.52,0,-7},{0,0,4},.19,true,true);
    Require(std::abs(nacelle*4.-1.25)<1e-6,"Camera stops before the Explorer nacelle");
    Require(BodyPhysics::CameraFraction({0,0,-7},{0,0,4},.19,true,true)==1.,
            "Interior camera can pass through the open ramp");
    Require(BodyPhysics::CameraFraction({0,0,-7},{0,0,4},.19,true)<.5,
            "Remote ship blocks the boom");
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

    Astronaut player;
    const glm::vec3 aim(0,0,1),vertical(0,1,0);
    player.Step({},false,0,aim,vertical,0,9.81f,[](glm::vec3){return 0.f;});
    auto camera=[&](double fraction){
        auto view=aim;
        const auto eye=player.Follow(view,vertical,glm::mat3(1),0,0,0,1.f/60,
            [&](glm::dvec3,glm::dvec3 move){return move.z<0?fraction:1.;});
        Multiplayer::Pose peer{};
        peer.position=eye/Astronomy::metresPerAu;
        player.Export(peer);
        Require(glm::distance(peer.position*Astronomy::metresPerAu,glm::dvec3(0,player.Height(),0))<1e-5,
                "Camera collision must not displace the networked astronaut");
        return -eye.z;
    };
    Require(std::abs(camera(.5)-player.range*.5)<1e-5,"Boom retracts immediately on contact");
    const double recovering=camera(1.);
    Require(recovering>player.range*.5 && recovering<player.range,"Boom eases back after leaving cover");
    const auto blocked=camera(0.);
    Require(!player.firstPerson && std::abs(blocked)<.5,"Tight clearance uses a temporary visor view");
    player.firstPerson=true;
    Require(std::abs(camera(1.)-blocked)<1e-5,"Temporary visor view matches first person");
}
