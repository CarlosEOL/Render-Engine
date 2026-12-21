#pragma once
#include "MammalGait.h"
#include "OceanFish.h"
#include "PlanetBirds.h"
#include "PlanetMammals.h"
#include <stdexcept>

// Stage one animal without creating a planetary habitat or a network group.
// The three game renderers retain ownership of their meshes and shaders.
struct SandboxWildlife {
    static constexpr int Count(){return firstBird+int(PlanetBirds::speciesCount);}
    static const char* Name(int index){
        if(index<0 || index>=Count())return "";
        if(index<firstFish)return Mammal::Info(Mammal::Species(index)).name;
        if(index<firstBird)return swimmers[index-firstFish].name;
        constexpr const char* birds[]={"Gull","Swallow","Goose"};
        return birds[index-firstBird];
    }
    static float Speed(int index){
        if(index<0 || index>=firstFish)return 0;
        return .48f+1.08f*Mammal::Info(Mammal::Species(index)).height;
    }
    static int Feet(int index,double seconds,glm::vec3* out){
        if(index<0 || index>=firstFish || !out)return 0;
        const auto animal=Walker(index,seconds);
        const auto rest=Mammal::Rest(animal.species);
        for(int i=0;i<4;++i){
            const auto foot=Mammal::Leg(i,3);
            out[i]=walkingAxes*animal.live[foot];
            out[i].y-=rest[foot].y;
        }
        return 4;
    }
    static float Height(int index){
        if(index<0 || index>=Count())return 1;
        if(index>=firstBird)return .92f*PlanetBirds::spans[index-firstBird];
        if(index>=firstFish)return .87f*swimmers[index-firstFish].scale;
        const auto species=Mammal::Species(index);
        const auto& b=Mammal::Info(species);
        const float crown=species==Mammal::Elk?3.f:species==Mammal::Deer || species==Mammal::Ibex?2.4f:
            species==Mammal::Rabbit || species==Mammal::Hare?1.7f:1.1f;
        return std::max(b.height+.73f*b.width,Mammal::Rest(species)[Mammal::Head].y+crown*b.head);
    }
    static float Radius(int index){
        const float radius=.55f*Height(index);
        if(index<0 || index>=firstFish)return radius;
        const auto& b=Mammal::Info(Mammal::Species(index));
        return std::max(radius,.36f*(b.length+b.neck+b.head+b.tail));
    }
    void Draw(int index,const glm::mat4& vp,glm::vec3 eye,glm::vec3 light,double seconds){
        if(index<0 || index>=Count())return;
        const bool land=index<firstFish,air=index>=firstBird;
        if((land && !mammals.program && !mammals.Initialize()) ||
           (air && !birds.program && !birds.Initialize()) ||
           (!land && !air && !fish.program && !fish.Initialize()))
            throw std::runtime_error("Could not initialize the wildlife preview");
        const auto program=land?mammals.program:air?birds.program:fish.program;
        const bool blend=glIsEnabled(GL_BLEND),cull=glIsEnabled(GL_CULL_FACE);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);
        glUseProgram(program);
        const auto uniform=[&](const char* name){return glGetUniformLocation(program,name);};
        glUniformMatrix4fv(uniform(land?"vp":"viewProjection"),1,GL_FALSE,glm::value_ptr(vp));
        glUniform3fv(uniform(land || air?"light":"lightDirection"),1,glm::value_ptr(light));
        glUniform3f(uniform(land?"up":"localUp"),0,1,0);
        const glm::vec3 centre=glm::vec3(0,.5f*Height(index),0)-eye;
        if(land)Walk(index,eye,seconds);
        else if(air)Fly(index-firstBird,centre,float(seconds));
        else{
            glUniform1i(uniform("animalKind"),index-firstFish);
            glUniform1f(uniform("daylight"),glm::smoothstep(-.16f,.25f,light.y));
            Swim(index-firstFish,centre,float(seconds));
        }
#ifdef RENDER_ENGINE_DX12
        if(NativeDX12::CapturingRayScene())NativeDX12::SetRayMaterial({});
#endif
        glBindVertexArray(0);
        if(blend)glEnable(GL_BLEND);
        if(cull)glEnable(GL_CULL_FACE);
    }
    void Release(){
        mammals.Release();
        birds.Release();
        fish.Release();
    }
private:
    PlanetMammals mammals;
    WildlifeTissue::Torso previewTorso{};
    double previousWalk=0;
    int previousSpecies=-1;
    PlanetBirds birds;
    OceanFish fish;
    static constexpr int firstFish=Mammal::Count,firstBird=firstFish+int(Wildlife::KindCount);
    struct Swimmer {const char* name;float scale;};
    static constexpr Swimmer swimmers[]={
        {"Silver fish",.74f},{"Shark",3.f},{"Dolphin",2.45f},{"Sea turtle",1.22f},
        {"Blue tang",.30f},{"Clownfish",.17f},{"Pennant bannerfish",.30f}
    };
    static_assert(std::size(swimmers)==Wildlife::KindCount);

    // The native rig faces +X. Turn the whole animal toward +Z so planted
    // paws and their shadows follow the moving floor.
    static inline const glm::mat3 walkingAxes{{0,0,1},{0,1,0},{-1,0,0}};
    static PlanetMammals::Animal Walker(int index,double seconds){
        PlanetMammals::Animal animal;
        animal.species=Mammal::Species(index);
        animal.seed=unsigned(index)+1;
        animal.health=1;
        animal.age=float(seconds);
        const float speed=Speed(index);
        animal.motion={speed,0,0};
        animal.phase=glm::fract(animal.age*Mammal::Cadence(animal.species,speed));
        animal.live=Mammal::Animate(animal.species,animal.phase,animal.age,speed,{},0);
        return animal;
    }
    void Walk(int index,glm::vec3 eye,double seconds){
        mammals.habitat.gravity=9.81f;
        mammals.batch.clear();
        mammals.tuftBudget=42000;
        auto animal=Walker(index,seconds);
        if(previousSpecies!=index)previewTorso={};
        previewTorso.Advance(float(seconds-previousWalk),animal.live,animal.species,1.f);
        previousWalk=seconds;
        previousSpecies=index;
        animal.tissue=previewTorso;
        mammals.Draw(animal,-eye,walkingAxes,true,1,{});
        mammals.fur.Submit(seconds);
        glBindVertexArray(mammals.vao);
        glBindBuffer(GL_ARRAY_BUFFER,mammals.vbo);
        glBufferData(GL_ARRAY_BUFFER,mammals.batch.size()*sizeof(PlanetMammals::DrawVertex),
                     mammals.batch.data(),GL_STREAM_DRAW);
#ifdef RENDER_ENGINE_DX12
        if(NativeDX12::CapturingRayScene())NativeDX12::SetRayMaterial(
            {NativeDX12::RayKind::Solid,NativeDX12::RaySpace::RelativeMetres,{.24f,.15f,.09f},.026f,true,false,0,.82f});
#endif
        glDrawArrays(GL_TRIANGLES,0,int(mammals.batch.size()));
    }
    template<class Renderer>
    static void DrawInstance(Renderer& renderer,int index,const typename Renderer::Instance& instance){
        glBindVertexArray(renderer.vao);
        glBindBuffer(GL_ARRAY_BUFFER,renderer.instances);
        glBufferData(GL_ARRAY_BUFFER,sizeof(instance),&instance,GL_DYNAMIC_DRAW);
        glDrawArraysInstanced(GL_TRIANGLES,renderer.vertexStart[index],renderer.vertexCount[index],1);
    }
    void Fly(int index,glm::vec3 centre,float seconds){
        const auto pose=PlanetBirds::FlightPose(index,Wildlife::Agent{},seconds);
        const float bank=.1f*std::sin(1.2f*seconds);
#ifdef RENDER_ENGINE_DX12
        constexpr glm::vec3 colors[]={{.58f,.63f,.69f},{.11f,.15f,.21f},{.39f,.32f,.24f}};
        if(NativeDX12::CapturingRayScene())NativeDX12::SetRayMaterial(
            {NativeDX12::RayKind::Solid,NativeDX12::RaySpace::RelativeMetres,colors[index],.025f});
#endif
        DrawInstance(birds,index,{{centre,PlanetBirds::spans[index]},{0,0,1,bank},pose});
    }
    void Swim(int index,glm::vec3 centre,float seconds){
        Wildlife::Agent animal;
        animal.kind=Wildlife::Kind(index);
        animal.tint=.5f;
        animal.velocity.x=index==Wildlife::Shark?2.1f:index==Wildlife::Fish?1.4f:.77f;
        const float rate=index==Wildlife::Dolphin?3.7f:index==Wildlife::Turtle?2.5f:Wildlife::StrokeRate(animal);
        float phase=seconds*rate,bend=0,roll=0;
        if(index==Wildlife::Turtle)OceanFish::TurtleStroke(phase,animal.tint,bend,roll);
#ifdef RENDER_ENGINE_DX12
        constexpr glm::vec3 colors[]={{.18f,.31f,.31f},{.47f,.49f,.50f},{.25f,.36f,.43f},
            {.26f,.24f,.09f},{.04f,.22f,.84f},{.98f,.26f,.065f},{.86f,.71f,.25f}};
        if(NativeDX12::CapturingRayScene()){
            NativeDX12::RayMaterial material{index==Wildlife::Dolphin?NativeDX12::RayKind::Solid:NativeDX12::RayKind::Submerged,
                NativeDX12::RaySpace::RelativeMetres,colors[index],.06f};
            material.roughness=index==Wildlife::Dolphin?.32f:index==Wildlife::Shark?.43f:index==Wildlife::Turtle?.48f:.36f;
            NativeDX12::SetRayMaterial(material);
        }
#endif
        DrawInstance(fish,index,{{centre,swimmers[index].scale},{.866f,0,-.5f,bend},{0,phase,animal.tint,roll}});
    }
};
