#pragma once
#include "ShipDocking.h"
#include <stdexcept>

inline void CheckDockingMotion(){
    using Dock=ShipDocking;
    using V=glm::dvec3;
    auto check=[](bool ok,const char* message){if(!ok)throw std::runtime_error(message);};
    Dock::Ship a,b;
    a.owner=0;b.owner=1;a.body=b.body=2;
    a.variant=Multiplayer::RangerHull;b.variant=Multiplayer::EnduranceHull;
    a.axes=glm::mat3_cast(glm::angleAxis(.48f,glm::vec3(1,0,0)));
    a.velocity={4,-2,1};a.angularVelocity={-.1,.3,.04};
    a.rampFoot=b.rampFoot=ExplorerCabin::deck;
    Dock::SetPort(a,true);Dock::SetPort(b,true);
    b.hatch=b.ramp=1;
    Dock path;
    for(int route=0;route<3;++route){
        if(route==0)a.position={26,-5,4};
        if(route==1)a.position={0,0,165};
        if(route==2){
            a.axes=glm::mat3(Dock::MatingFrame(a,b));
            a.position=Dock::Port(b)-glm::dmat3(a.axes)*Dock::Tip(a,a.rampFoot)-V(0,0,4);
        }
        path.Begin(a,b,1);
        check(path.direct==(route==2),"Wrong route for short final approach");
        V p;
        glm::dmat3 axes;
        const auto entry=path.Pose(b,0,p,axes);
        check(glm::distance(p,a.position)<1.e-6 && glm::distance(entry.velocity,a.velocity)<1.e-6 &&
              glm::distance(entry.angularVelocity,a.angularVelocity)<1.e-6,"Docking discarded initial momentum");
        // Check both rates against the path at arbitrary cancellation times.
        constexpr double dt=1.e-5;
        for(double t:{.1,.47*path.duration,.91*path.duration}){
            V before,after;
            glm::dmat3 left,right;
            const auto rate=path.Pose(b,t,p,axes);
            path.Pose(b,t-dt,before,left);
            path.Pose(b,t+dt,after,right);
            check(glm::distance((after-before)/(2.*dt),rate.velocity)<.0001,"Cancelled approach changed velocity");
            for(int i=0;i<3;++i)
                check(glm::distance((right[i]-left[i])/(2.*dt),glm::cross(rate.angularVelocity,axes[i]))<.0001,
                      "Cancelled approach changed spin");
        }
        const auto latch=path.Pose(b,path.duration,p,axes);
        check(glm::length(latch.velocity)<1.e-9 && glm::length(latch.angularVelocity)<1.e-9,
              "Approach retained relative motion at contact");
    }
    b.position={0,6900000,0};b.velocity={7600,0,0};b.angularVelocity={0,.08,0};
    glm::dmat3 frame;
    const auto latch=path.Pose(b,path.duration,a.position,frame);
    a.axes=glm::mat3(frame);a.velocity=latch.velocity;a.angularVelocity=latch.angularVelocity;
    check(Dock::Joined(a,b) && Dock::Stable(a,b) && glm::distance(a.velocity,b.velocity)>.5,
          "Rigidly rotating bridge treated as a flyby");
    check(glm::distance(Dock::PortVelocity(a),Dock::PortVelocity(b))<1.e-5,
          "Rotating ports have different contact velocities");
    check(glm::length(Dock::Separation(a)+Dock::Separation(b))<1.e-5,
          "Aft and floor ports do not separate along opposing normals");
    a.velocity+=Dock::Separation(a);
    check(!Dock::Stable(a,b),"Crew could transfer after separation started");
    check(Dock::OnBridge(b,{1.1f,0,-8}),"Ramp retracted on the shoulder of a passing suit");

    SuitPhysics suit;
    for(int i=0;i<22;++i)suit.Advance(1.f/60,{0,1},{0,-1},false,9.81f,0,[](glm::vec2){return 0.f;});
    const auto before=suit;
    suit.ReverseDeck(.2f);
    check(glm::length(before.Velocity())>.2f && suit.Velocity()==-before.Velocity() &&
          std::abs(suit.Height()-before.Height()-.2f)<.0001f,"Crew stopped at the deck change");
    for(int i=0;i<2;++i){
        const auto& was=before.Boot(i);
        const auto& now=suit.Boot(i);
        check(now.planted==was.planted && now.offset==-was.offset && now.forward==-was.forward &&
              std::abs(now.height-was.height-.2f)<.0001f,"Deck change displaced a boot");
    }
}
