#include "ModelPhysics.h"
#include <cmath>
#include <limits>
#include <stdexcept>

void CheckModelPhysics(){
    auto check=[](bool ok,const char* message){
        if(!ok)throw std::runtime_error(message);
    };
    ModelPhysics preview;
    preview.Toggle({});
    preview.Toggle({0,0,0,0,1,0});
    preview.Toggle({0,0,0,0,1,0,std::numeric_limits<float>::infinity(),1,1,0,1,0});
    check(!preview.Active(),"Invalid model bounds entered physics preview");

    // A translated four-unit cube should become a centred one-metre body.
    std::vector<float> vertices;
    const glm::vec4 centre(2,-5,3,1);
    for(int i=0;i<8;++i){
        const auto p=centre+glm::vec4(i&1?2:-2,i&2?2:-2,i&4?2:-2,0);
        vertices.insert(vertices.end(),{p.x,p.y,p.z,0,1,0});
    }
    auto lowest=[&](glm::mat4 m){
        float height=100;
        for(size_t i=0;i<vertices.size();i+=6){
            auto p=m*glm::vec4(vertices[i],vertices[i+1],vertices[i+2],1);
            check(std::isfinite(p.y),"Model physics produced invalid pose");
            height=std::min(height,p.y);
        }
        check(height>=ModelPhysics::floorY-.0001,"Moving collider penetrated the floor");
        return height;
    };
    glm::vec4 reference;
    for(int hz:{30,120}){
        preview.Toggle(vertices);
        auto start=preview.Transform();
        check(preview.Active() && std::abs(lowest(start)+.5f)<.0001f,"Model physics bounds not fitted");
        bool landed=false,bounced=false;
        for(int i=0;i<3*hz;++i){
            preview.Step(1.f/hz);
            const auto h=lowest(preview.Transform());
            if(h<ModelPhysics::floorY+.01)landed=true;
            if(landed && h>ModelPhysics::floorY+.035)bounced=true;
        }
        check(bounced,"Level impact did not rebound");
        auto rest=preview.Transform();
        auto centreAtRest=rest*centre;
        check(std::abs(centreAtRest.x)+std::abs(centreAtRest.z)<.001,"Level drop drifted sideways");
        check(std::abs(lowest(rest)-ModelPhysics::floorY)<.002,"Model failed to settle");
        preview.Kick({0,0,-1});
        for(int i=0;i<hz/5;++i)preview.Step(1.f/hz);
        auto kicked=preview.Transform();
        check((kicked*centre).y>(rest*centre).y+.4,"Impulse failed to lift resting model");
        check(glm::length(kicked[0]-rest[0])>.01,"Off-centre impulse failed to rotate model");
        if(hz==30)reference=kicked*centre;
        else check(glm::length(kicked*centre-reference)<.0001,"Model physics depended on frame rate");
        for(int i=0;i<hz*4;++i){
            preview.Step(1.f/hz);
            lowest(preview.Transform());
        }
        preview.Toggle(vertices);
        check(!preview.Active() && preview.Transform()==glm::mat4(1),"Preview did not restore model transform");
    }
}
