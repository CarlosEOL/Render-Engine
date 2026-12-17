#pragma once

#include <glad/glad.h>
#include "Astronaut.h"
#include "Astronomy.h"
#include "BlackHole.h"
#include "CameraOptics.h"
#include "InterstellarWorlds.h"
#include "StarSystem.h"
#include <glm/gtc/matrix_transform.hpp>
#include <array>
#include <cmath>
#include <iostream>
#include <memory>
#include <stdexcept>

struct SandboxWorld {
    void Draw(bool earth,bool earthClouds,Astronaut& actors,CameraOptics& optics,const glm::mat4& vp,
              glm::vec3 front,glm::vec3 up,float fov,float aspect,int lens,bool hdr,Astronaut::PreviewFrame& frame){
        const double seconds=frame.seconds;
        if(!sky || (earth && !solar))Initialize(earth);
        if(earth && !earthReady)std::cout<<"[Sandbox] Preparing Earth orbit sky...\n";
        sky->SetGalaxyAutoExposure(optics.UsesAutoExposure(lens,hdr));
        sky->SetInstrumentSky(LensCalibration::IsInstrument(lens),LensCalibration::IsSpaceTelescope(lens),
                              lens==LensCalibration::webbProfile);
        glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
        glDisable(GL_CULL_FACE);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LESS);

        // Keep post-processing registered to the astronomical light sources
        // even as the preview camera orbits the subject.
        std::array<glm::vec4,8> sources{};
        int count=0;
        const float imageHeight=2.f*std::tan(.5f*glm::radians(fov));
        const auto emitter=[&](glm::dvec3 delta,double radius,bool star){
            const glm::vec4 clip=vp*glm::vec4(glm::vec3(delta),1);
            if(clip.w<=0)return glm::vec3(-1,-1,0);
            const glm::vec3 hint(.5f+.5f*glm::vec2(clip)/clip.w,float(radius)/(clip.w*imageHeight));
            if(count<int(sources.size()))sources[count++]=glm::vec4(hint,star?1.f:0.f);
            return hint;
        };
        optics.SetStellarHint({-1,-1,0});
        optics.SetBlackHoleHint({-1,-1,0});
        if(earth){
            // Keep the globe just off centre and on its sunlit hemisphere.
            // The shared solar frame already uses +Y for ecliptic north.
            constexpr int home=2;
            const double time=.35*Astronomy::secondsPerDay+seconds;
            solar->SetEarthClouds(earthClouds);
            const double radius=solar->Planets()[home].radiusEarth*Astronomy::earthRadiusAu;
            solar->camera=solar->Position(home,time)+glm::normalize(glm::dvec3(-.21,.10,1))*(4.6*radius);
            optics.SetStellarHint(emitter(-solar->camera,Astronomy::solarRadiusAu,true));
            const auto projection=glm::perspective(glm::radians(fov),aspect,.00001f,20000.f);
            sky->RenderBackground(projection*glm::lookAt(glm::vec3(0),front,up),solar->camera);
            if(!earthReady)std::cout<<"[Sandbox] Rendering Earth and atmosphere...\n";
            solar->Render(fov,aspect,front,up,time,false,0,0,false,&actors);
            if(!earthReady)std::cout<<"[Sandbox] Earth orbit ready.\n";
            earthReady=true;
        }else{
            const auto camera=glm::normalize(glm::dvec3(.18,.09,1))*(16.*BlackHole::HorizonRadius());
            optics.SetBlackHoleHint(emitter(-camera,sky->GargantuaDiskOuterRadius(),false));
            for(int id=4;id<=InterstellarWorlds::neutronStarId;++id){
                const auto star=sky->ResolveTarget(id,seconds);
                const auto hint=emitter(star.position-camera,star.radius,true);
                if(id==4)optics.SetStellarHint(hint);
            }
            // The disk is behind the subject. Aim the preview key from the
            // companion star above the camera so the front remains visible.
            const auto key=BlackHole::PlanetPosition(seconds,InterstellarWorlds::neutronStarId-1)-camera;
            frame.light=glm::vec3(glm::normalize(key));
            sky->Render(vp,camera,seconds,glm::vec3(0),false,-1,0,glm::vec3(0),false,hdr,
                        0.f,0,false,&actors);
            optics.SetDiskForegroundTexture(sky->DiskForegroundTexture());
        }
        optics.SetSystemSources(sources,lens==LensCalibration::webbProfile?-1:count);
        glDisable(GL_BLEND);
        glActiveTexture(GL_TEXTURE0);
        glBindVertexArray(0);
    }

    void Release(){
        if(solar){solar->Release();solar.reset();}
        if(sky){sky->Release();sky.reset();}
    }

private:
    std::unique_ptr<BlackHole> sky;
    std::unique_ptr<StarSystem> solar;
    bool earthReady=false;

    void Initialize(bool earth){
        // Sky initialization builds an offscreen cube and binds framebuffer
        // zero. Restore the sandbox's already-cleared HDR scene afterwards.
        GLint target,viewport[4];
        glGetIntegerv(GL_FRAMEBUFFER_BINDING,&target);
        glGetIntegerv(GL_VIEWPORT,viewport);
        if(!sky){
            sky=std::make_unique<BlackHole>();
            if(!sky->Initialize())throw std::runtime_error("Could not initialize the sandbox sky");
            sky->SetWormholeEnabled(false);
        }
        if(earth && !solar){
            std::cout<<"[Sandbox] Loading the planetary renderer...\n";
            solar=std::make_unique<StarSystem>();
            if(!solar->Initialize())throw std::runtime_error("Could not initialize the sandbox solar system");
            std::cout<<"[Sandbox] Loading the solar system...\n";
            solar->LoadSolarSystem(false);
        }
        glBindFramebuffer(GL_FRAMEBUFFER,target);
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
    }
};
