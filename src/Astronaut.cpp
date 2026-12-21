#include "Astronaut.h"
#include "AtmosphericFlight.h"
#include "CrewRemains.h"
#include "MeleeMotion.h"
#include "CardScannerMesh.h"
#include "HatchDisplay.h"
#include "HelmDisplay.h"
#include "ShipReaders.h"
#include "ExplorerCabin.h"
#include "MagneticBoots.h"
#include "AstronautMesh.h"
#include "CrewOutfit.h"
#include "CrewGrip.h"
#include <optional>
#include "ExplorerMesh.h"
#include "PlanetTerrain.h"
#include "FighterMesh.h"
#include "CargoMesh.h"
#include "FlightSticks.h"
#include "SeatedSuit.h"
#include "LuxuryMesh.h"
#include "SolenneFinish.h"
#include "SolenneService.h"
#include "LuxuryAmenities.h"
#include "MiningMesh.h"
#include "LightFleetMesh.h"
#include "FleetShapes.h"
#include "MissionMesh.h"
#include "StationMesh.h"
#include "DockingPort.h"
#include "MineField.h"
#include "SurfaceFleet.h"
#include "CasinoLive.h"
#include "GearArt.h"
#include "VehicleRider.h"
#include "SpawnCatalog.h"
#include "HybridCompanion.h"
#include "HybridMesh.h"
#include "SurfaceMaterial.h"
#include "HullFinish.h"
#include "SkinScattering.h"
#include "ShipLighting.h"
#include "Astronomy.h"
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#ifdef RENDER_ENGINE_DX12
#include "dx12/Dx12SceneBridge.h"
#include "dx12/ShipEmitters.h"
#endif
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <format>
#include <string>

unsigned int compileShaderProgram(const char*,const char*);

namespace {
glm::vec3 Tangent(glm::vec3 v,glm::vec3 up){
    v-=up*glm::dot(v,up);
    if(glm::dot(v,v)<1e-8f)v=glm::cross(up,std::abs(up.y)<.95f?glm::vec3(0,1,0):glm::vec3(1,0,0));
    return glm::normalize(v);
}
float Swimming(double water){return glm::smoothstep(.82f,1.48f,float(water));}

// Solve in torso space so carried objects follow breathing and gait.
void Reach(SuitPhysics::Pose& pose,int i,glm::vec3 grip,bool support=false,bool piloting=false,float flare=0,
           glm::vec3 clavicle={},bool wristTarget=false){
    using namespace AstronautMesh;
    const float side=i?-1.f:1.f;
    const glm::vec3 bindShoulder(.29f*side,1.48f,0),elbow(.34f*side,1.16f,0);
    const auto tip=wristTarget?HandRig::BindWrist(i):glm::vec3(.355f*side,.85f,.016f);
    const auto shoulder=bindShoulder+clavicle;
    const float upper=glm::distance(bindShoulder,elbow),lower=glm::distance(elbow,tip);
    const float distance=glm::distance(shoulder,grip);
    const auto axis=(grip-shoulder)/distance;
    const glm::vec3 pole=piloting?glm::vec3((.22f+flare)*side,-1,-.45f):
        support?glm::vec3(.68f*side,-1,-.67f):glm::vec3(side,-1,.6f);
    const float along=(upper*upper+distance*distance-lower*lower)/(2*distance);
    auto outward=pole-axis*glm::dot(axis,pole);
    if(glm::dot(outward,outward)<1e-8f)outward=glm::cross(axis,glm::vec3(0,0,1));
    const auto bend=shoulder+axis*along+glm::normalize(outward)*
        std::sqrt(std::max(0.f,upper*upper-along*along));
    const auto align=[&](glm::vec3 start,glm::vec3 end,glm::vec3 bind,glm::vec3 tip,bool cup=false){
        const auto direction=glm::normalize(end-start);
        glm::quat rotation(glm::normalize(tip-bind),direction);
        if(cup){
            // Roll about the forearm, keeping both joints fixed and the
            // curved fingers cupped under the load.
            const auto pad=rotation*glm::vec3(-side,0,0);
            const auto up=glm::vec3(0,1,-.25f);
            const auto twist=std::atan2(glm::dot(direction,glm::cross(pad,up)),
                glm::dot(pad,up)-glm::dot(pad,direction)*glm::dot(up,direction));
            rotation=glm::angleAxis(twist,direction)*rotation;
        }
        return glm::translate(glm::translate(pose[Body],start)*glm::mat4_cast(rotation),-bind);
    };
    pose[ArmX+2*i]=align(shoulder,bend,bindShoulder,elbow);
    pose[ForearmX+2*i]=align(bend,grip,elbow,tip,support);
}
void SupportPassenger(SuitPhysics::Pose& pose,bool shoulderCarry){
    if(shoulderCarry){
        // Separate contact points under the near shin and glove, expressed
        // in the same torso frame as the passenger's carry offset.
        Reach(pose,0,{.625f,1.339f,-.175f},true);
        Reach(pose,1,{-.635f,1.204f,-.065f},true);
        return;
    }
    for(int i=0;i<2;++i){
        const float side=i?-1.f:1.f;
        Reach(pose,i,glm::vec3(.42f*side,.94f,-.24f));
    }
}

glm::vec3 SignPalm(int i){return {i?-.16f:.16f,1.36f,.407f};}

// The replicated skeleton ends at the forearms. Both palms at these fixed
// chest-relative sockets identify the sign without another packet field.
bool Signing(const SuitPhysics::Pose& bones){
    using namespace AstronautMesh;
    for(int i=0;i<2;++i){
        const auto palm=bones[ForearmX+2*i]*glm::vec4(i?-.355f:.355f,.85f,.016f,1);
        if(glm::distance(palm,bones[Body]*glm::vec4(SignPalm(i),1))>.006f)return false;
    }
    return true;
}

// Replace the two fixed grips below the wrist seals. Both gestures face
// forward and remain separated, with the index and thumb forming one loop.
void SignGlove(Fleet::Builder& b,int i){
    using namespace Fleet;
    const V white(.83f,.85f,.84f),pad(.062f,.078f,.09f);
    const V palm=SignPalm(i);
    SuitPhysics::Pose reference{};
    reference[AstronautMesh::Body]=glm::mat4(1);
    Reach(reference,i,palm,false,true);
    const auto& arm=reference[AstronautMesh::ForearmX+2*i];
    const V wrist(arm*glm::vec4(i?-.355f:.355f,.932f,.016f,1));
    const auto begin=b.vertices.size();
    b.tube(wrist,palm,.049f,white,Fabric);
    b.oval(palm,{.062f,.073f,.043f},white,Fabric);
    const auto finger=[&](V base,V tip){
        b.tube(palm+base,palm+tip,.015f,white,Fabric);
        b.oval(palm+tip,V(.0155f),pad,Matte);
    };
    if(!i){
        finger({-.036f,.042f,0},{-.036f,.157f,0});
        for(int k=0;k<3;++k){
            const float x=-.011f+.027f*k;
            finger({x,.045f,0},{x,.027f,.045f});
        }
        finger({-.048f,.002f,0},{-.009f,.002f,.054f});
    }else{
        b.ring(palm+V(.039f,.086f,0),{0,0,1},.039f,.016f,white,Fabric);
        finger({.047f,0,0},{.077f,.08f,0});
        for(int k=0;k<3;++k)
            finger({-.008f-.022f*k,.032f,0},{-.025f-.036f*k,.146f-.014f*k,0});
    }
    const auto bind=glm::inverse(arm);
    for(auto n=begin;n<b.vertices.size();++n){
        auto& v=b.vertices[n];
        v.position=V(bind*glm::vec4(v.position,1));
        v.normal=glm::mat3(bind)*v.normal;
    }
}

// Periodic basket weave. The two yarns trade height at every crossing.
// Normal RGB is linear data. Alpha stores visibility between the yarns.
constexpr int weaveThreads=16,weaveSamples=16,weaveSize=weaveThreads*weaveSamples;
std::vector<glm::u8vec4> WeaveTile(){
    constexpr int samples=weaveSamples,size=weaveSize;
    constexpr float pi=3.14159265f;
    std::vector<float> surface(size*size);
    auto height=[&](int x,int y)->float&{
        return surface[((y+size)%size)*size+(x+size)%size];
    };
    for(int y=0;y<size;++y)for(int x=0;x<size;++x){
        float u=(x+.5f)/samples,v=(y+.5f)/samples;
        u+=.032f*std::sin(pi*v*.5f)+.018f*std::sin(pi*v*.875f);
        v+=.027f*std::sin(pi*u*.375f);
        float cross=std::cos(pi*u)*std::cos(pi*v);
        auto yarn=[&](float t,float along,float over){
            float round=std::pow(std::abs(std::cos(pi*t)),.65f);
            float fibres=.009f*std::cos(8*pi*t+.55f*std::sin(2*pi*along));
            return round*(.142f+.078f*over+fibres);
        };
        height(x,y)=std::max(yarn(u,v,cross),yarn(v,u,-cross));
    }
    std::vector<glm::u8vec4> pixels(size*size);
    for(int y=0;y<size;++y)for(int x=0;x<size;++x){
        glm::vec3 n=glm::normalize(glm::vec3(height(x-1,y)-height(x+1,y),
            height(x,y-1)-height(x,y+1),2.f/samples));
        float visibility=.66f+.34f*glm::smoothstep(.025f,.18f,height(x,y));
        pixels[y*size+x]=glm::u8vec4(glm::vec4(n*.5f+.5f,visibility)*255.f+.5f);
    }
    return pixels;
}

unsigned CreateMaterialMap(const std::vector<glm::u8vec4>& pixels,int size){
    int previous=0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&previous);
    unsigned texture=0;
    glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D,texture);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,size,size,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D,previous);
    return texture;
}
}

namespace {
// Solve in the wearer's unscaled chest frame. Restore the original scale
// after blending, including when an adult is holding a smaller avatar's hand.
void ReachHand(SuitPhysics::Pose& bones,CabinMotion::ArmRig rig,int i,glm::vec3 goal,float weight){
    using namespace AstronautMesh;
    if(weight<=0)return;
    const int arm=ArmX+2*i;
    const auto inverse=glm::inverse(bones[Body]);
    SuitPhysics::Pose local;
    local[Body]=glm::mat4(1);
    local[arm]=inverse*bones[arm];
    local[arm+1]=inverse*bones[arm+1];
    CabinMotion::Reach(local,i,goal,weight,rig,true);
    bones[arm]=bones[Body]*local[arm];
    bones[arm+1]=bones[Body]*local[arm+1];
}

// Project the palm, thumb and curled fingertips onto the contact normal.
// The direction includes the wearer's scale. A glove meeting another
// fingertips-first needs more room than two hands hanging side by side.
float HandExtent(CabinMotion::ArmRig rig,AstronautMesh::Style style,int hand,glm::vec3 n,float grip){
    using V=glm::vec3;
    using AstronautMesh::Style;
    if(hand)n.x=-n.x;
    if(rig==CabinMotion::ArmRig::Suit){
        // Suit::finish narrows the adult sleeves around the wrist axis.
        const bool mitten=style==Style::Boy || style==Style::Girl;
        const float width=mitten?1.08f:style==Style::Aurora?.795f:style==Style::Woman?.894f:1.f;
        n.x*=width;
        n.z*=width;
        const float palm=.045f*n.y+glm::length(n*V(.051f,.080f,.062f));
        if(mitten)return std::max({palm,
            glm::dot(n,V(-.005f,-.020f,0))+glm::length(n*V(.054f,.071f,.067f)),
            glm::dot(n,V(-.041f,.009f,.051f))+glm::length(n*V(.037f,.056f,.033f))});
        const float thumb=glm::dot(n,V(-.063f,-.025f,.046f))+.021f*glm::length(n);
        // The finger pads follow a curved arc, with the outermost point
        // moving from the knuckles to the middle joints as the arm lifts.
        const float knuckles=glm::dot(n,V(.011f,-.013f,0))+.042f*std::abs(n.z)+.017f*glm::length(n);
        const float middle=glm::dot(n,V(-.001f,-.048f,0))+.042f*std::abs(n.z)+.015f*glm::length(n);
        const float tips=glm::dot(n,V(-.028f,-.077f,0))+glm::length(n*V(.014f,.016f,.054f));
        return std::max({palm,thumb,knuckles,middle,tips});
    }
    // Civilian hands are turned slightly inward at the wrist.
    n=V(.924f*n.x+.383f*n.z,n.y,-.383f*n.x+.924f*n.z);
    const float width=rig==CabinMotion::ArmRig::Woman?.89f:1.f;
    n.x*=width;
    n.z*=width;
    // Use the actual palm rings and narrow knuckles. A single bounding
    // ellipsoid projects into the empty space below the heel of the hand.
    const float palm=.045f*n.y+glm::length(n*V(rig==CabinMotion::ArmRig::Woman?.0215f:.0185f,0,.046f));
    const float heel=glm::dot(n,V(-.002f,.022f,.004f))+glm::length(n*V(.019f,0,.043f));
    const float thumb=glm::dot(n,V(-.031f,.005f,.057f))+.011f*glm::length(n);
    const float knuckles=glm::dot(n,V(-.010f,-.009f,.003f))+.032f*std::abs(n.z)+.009f*glm::length(n);
    // LimbFit curls the tips toward the wearer's own hip on elbow flexion.
    const V tip(-.046f-.026f*grip,-.066f+.044f*grip+(width<1.f?.007f:0.f),.004f);
    const float tips=glm::dot(n,tip)+glm::length(n*V(.009f,.010f,.037f));
    return std::max({palm,heel,thumb,knuckles,tips});
}
}

void Astronaut::FitHandPairs(const Multiplayer::Session* session,const Multiplayer::SocialState& staged){
    using namespace AstronautMesh;
    using namespace Multiplayer;
    using V=glm::vec3;
    // The network carries the unmodified gait and the accepted pair. Solve
    // after interpolation so both arms meet in this observer's frame.
    struct Wearer {
        SuitPhysics::Pose* bones=nullptr;
        glm::mat4 frame;
        CabinMotion::ArmRig rig;
        Style style;
    };
    std::array<Wearer,MaxPlayers> people{};
    const unsigned self=session?session->Self():MaxPlayers;
    if(active && self<MaxPlayers && !limp && !recovering && !carried && !carrying)
        people[self]={&pose,root,PilotRig(),style};
    for(auto& guest:visitors)if(guest.player<MaxPlayers)
        people[guest.player]={&guest.joints,guest.transform,CabinMotion::RigFor(Style(guest.style),guest.look),Style(guest.style)};
    for(unsigned id=0;id<MaxPlayers;++id){
        if(!people[id].bones)continue;
        const auto state=session?session->SocialOf(id):staged;
        if(state.initiator!=id || state.partner>=MaxPlayers || state.status!=SocialStatus::Active ||
           state.action!=SocialAction::HoldHands || !people[state.partner].bones)continue;
        const Wearer pair[]={people[id],people[state.partner]};
        const V delta(pair[1].frame[3]-pair[0].frame[3]);
        const V vertical(pair[0].frame[1]+pair[1].frame[1]);
        if(glm::length(vertical)<.1f || glm::length(delta)>2.2f)continue;
        const V up=glm::normalize(vertical);
        const V flat=delta-up*glm::dot(delta,up);
        const float spacing=glm::length(flat);
        if(spacing<.25f)continue;
        const V across=flat/spacing;
        const glm::mat4 chest[]={pair[0].frame*(*pair[0].bones)[Body],pair[1].frame*(*pair[1].bones)[Body]};
        if(glm::determinant(glm::mat3(chest[0]))<.01f || glm::determinant(glm::mat3(chest[1]))<.01f)continue;
        auto& link=handPairs[id];
        const bool start=link.serial!=state.serial || !session;
        if(start)link={state.serial};
        V shoulder[2];
        float reach[2],pad[2];
        float alignment=1.f;
        for(int i=0;i<2;++i){
            const float scale=glm::length(V(chest[i][0]));
            const float side=glm::dot(V(chest[i][0]),i?-across:across)/std::max(scale,.01f);
            // Facing each other, offer opposite anatomical hands. Walking
            // side by side, keep the nearer hand through shoulder sway.
            int& hand=link.hands[i];
            if(start)hand=std::abs(side)<.36f?i:int(side<0);
            else if((hand?-side:side)<-.52f){
                hand=1-hand;
                link.joinTime=state.elapsed;
            }
            alignment=std::min(alignment,glm::smoothstep(-.52f,-.22f,hand?-side:side));
            const auto bind=CabinMotion::BindArm(hand,pair[i].rig,true);
            shoulder[i]=CabinMotion::Point(chest[i],bind.shoulder);
            reach[i]=scale*(bind.Reach()-.04f);
            pad[i]=scale*(pair[i].rig==CabinMotion::ArmRig::Suit?.061f:.033f);
        }
        const V span=shoulder[1]-shoulder[0];
        const float length=glm::length(span);
        if(length<.08f || std::min(reach[0],reach[1])<.1f)continue;
        const V axis=span/length;
        // Let joined hands hang between the shoulders. Use the available
        // reach of each arm, including the height difference on a slope.
        const float ratio=reach[0]/(reach[0]+reach[1]);
        const V ahead=V(chest[0][2])+V(chest[1][2]);
        const V hang=-up+.19f*ahead;
        const V bend=hang-axis*glm::dot(axis,hang);
        const float join=alignment*glm::smoothstep(0.f,handJoinSeconds,float(state.elapsed-link.joinTime))*
            glm::smoothstep(.08f,.21f,length);
        if(join<=0 || length>reach[0]+reach[1]+.40f)continue;
        const glm::mat4 inverse[]={glm::inverse(chest[0]),glm::inverse(chest[1])};
        // First estimate both wrist directions, then place the visible
        // surfaces together. Blend only the final solution into the gait.
        for(int pass=0;pass<3;++pass){
            const float gap=std::max(0.f,length-pad[0]-pad[1]);
            const float extension=gap/(reach[0]+reach[1]);
            const float drop=std::min(.84f,std::sqrt(std::max(0.f,1.f-extension*extension)));
            const V sag=bend*(drop*std::min(reach[0],reach[1])/std::max(.35f,glm::length(bend)));
            const float blend=join*(1.f-glm::smoothstep(0.f,.18f,gap-reach[0]-reach[1]));
            for(int i=0;i<2;++i){
                const V normal=i?-axis:axis;
                const V target=shoulder[i]+normal*(gap*(i?1.f-ratio:ratio))+sag;
                const V goal=CabinMotion::Point(inverse[i],target);
                const int hand=link.hands[i];
                if(pass<2){
                    auto preview=*pair[i].bones;
                    ReachHand(preview,pair[i].rig,hand,goal,1.f);
                    const auto& sleeve=preview[ForearmX+2*hand];
                    const auto wrist=glm::mat3(pair[i].frame*sleeve);
                    const float flex=1.f-glm::dot(V(preview[ArmX+2*hand][1]),V(sleeve[1]));
                    const float grip=glm::smoothstep(.012f,.67f,flex);
                    const V localNormal=glm::transpose(wrist)*normal;
                    // Allow the fabric or skin to settle by two millimetres
                    // so the tessellated surface meets its smooth profile.
                    pad[i]=HandExtent(pair[i].rig,pair[i].style,hand,localNormal,grip)-.002f*glm::length(localNormal);
                }else ReachHand(*pair[i].bones,pair[i].rig,hand,goal,blend);
            }
        }
    }
}

void Astronaut::PoseSocial(const Multiplayer::SocialState& state,unsigned self,glm::vec3 offset,
                           AstronautMesh::Style partnerStyle,SuitPhysics::Pose* deckBones){
    using namespace AstronautMesh;
    using Multiplayer::SocialAction;
    using Multiplayer::SocialStatus;
    using V=glm::vec3;
    const bool request=state.status==SocialStatus::Pending;
    if(state.initiator>=Multiplayer::MaxPlayers || state.partner>=Multiplayer::MaxPlayers ||
       state.initiator==state.partner || (self!=state.initiator && (request || self!=state.partner)) ||
       (!request && state.status!=SocialStatus::Active) || !std::isfinite(state.elapsed))return;
    if(!deckBones && (!active || limp || recovering || carried || carrying))return;
    const auto adult=[](Style s){return s==Style::Man || s==Style::Woman;};
    if(state.action!=SocialAction::HoldHands && (!adult(style) || !adult(partnerStyle)))return;
    auto& bones=deckBones?*deckBones:pose;
    if(!deckBones)offset=glm::transpose(basis)*offset;
    const V up(0,1,0),flat(offset.x,0,offset.z);
    const float distance=glm::length(flat),seconds=float(state.elapsed);
    if(!(distance>.001f && glm::length(offset)<=Multiplayer::SocialReachMetres+.25))return;
    const auto toBody=glm::inverse(bones[Body]);
    const V toward=glm::normalize(V(toBody*glm::vec4(flat,0)));
    const bool holding=state.action==SocialAction::HoldHands;
    const int arm=toward.x<(holding?-.36f:0.f)?1:0;
    // The host starts a new clock on acceptance. Keep the offered hand up
    // until the synchronized clasp has taken over from the request pose.
    const float fade=holding && !request?1.f-glm::smoothstep(0.f,handJoinSeconds,seconds):
                                         glm::smoothstep(0.f,.30f,seconds);
    if(fade<=0)return;
    // Use the new gait each frame. Only replace the interacting limbs, keeping
    // the other hand free and both feet planted as the suits walk together.
    auto hand=[&](int i,V target,bool palmUp=false){
        const float side=i?-1.f:1.f;
        const V shoulder(.29f*side,1.48f,0);
        const V current(toBody*bones[ForearmX+2*i]*glm::vec4(.355f*side,.85f,.016f,1));
        const V delta=glm::mix(current,target,fade)-shoulder;
        const float length=glm::length(delta);
        if(length>.001f)Reach(bones,i,shoulder+delta*(glm::clamp(length,.12f,.627f)/length),palmUp,!palmUp);
    };
    if(holding){
        if(self==state.initiator){
            const auto rig=PilotRig();
            const auto origin=CabinMotion::BindArm(arm,rig).shoulder;
            const float room=.5f*distance/Scale(style,look)-origin.x*toward.x-.065f;
            const float reach=glm::clamp(room,.04f,.49f);
            ReachHand(bones,rig,arm,origin+toward*reach-up*(.54f-.65f*reach),fade);
        }
    }else if(state.action==SocialAction::Procreate){
        if(request)for(int i=0;i<2;++i)hand(i,SignPalm(i));
    }else if(state.action==SocialAction::Kiss){
        if(request){
            hand(arm,{arm?-.123f:.123f,1.64f,.30f},true);
            return;
        }
        // A mutual visor touch. Turn about the pelvis and ease the upper body
        // forward only after acceptance. Keep the collision roots stationary.
        const float ease=glm::smoothstep(0.f,.82f,seconds)*
            glm::smoothstep(0.f,.75f,float(Multiplayer::KissSeconds)-seconds);
        if(ease<=0)return;
        const float yaw=ease*std::atan2(toward.x,toward.z);
        const float pitch=ease*glm::clamp((distance-.40f)/1.43f,0.f,.24f);
        const V pivot(0,.91f,0),neck(0,1.59f,0);
        const auto turn=glm::rotate(glm::translate(bones[Body],pivot),yaw,up);
        const auto lean=glm::rotate(turn,pitch,V(1,0,0));
        for(int j=0;j<JointCount;++j)
            bones[j]=glm::translate(j<ThighX?lean:turn,-pivot)*toBody*bones[j];
        auto head=glm::rotate(glm::translate(bones[Body],neck),-.78f*pitch,V(1,0,0));
        bones[Head]=glm::translate(glm::rotate(head,.13f*ease,V(0,0,1)),-neck);
    }
}

void EvaMotion::Advance(float seconds,glm::vec3 input,float thrust,float rollRate){
    dt=glm::clamp(seconds,0.f,.1f);
    // Seats, lifts and ragdolls supply their own starting poses.
    if(!sampled){remaining=0;weight=1;source=Source::None;}
    sampled=false;
    phase=std::fmod(phase+dt*1.32f,glm::two_pi<float>());
    // In the +Z-facing suit rig the wearer's right is -X. Pack output
    // without a stick command is the automatic descent brake.
    input.x=-input.x;
    const float magnitude=glm::length(input);
    const auto direction=magnitude>.001f?input/magnitude:glm::vec3(0,1,0);
    const float response=1.f-std::exp(-10.f*dt);
    drive=glm::mix(drive,direction*glm::clamp(thrust,0.f,1.f),response);
    bank=glm::mix(bank,glm::clamp(rollRate/1.5f,-1.f,1.f),response);
}

EvaMotion::Pose EvaMotion::Flight()const{
    using namespace AstronautMesh;
    using CabinMotion::Around;
    using V=glm::vec3;
    constexpr V x(1,0,0),z(0,0,1),neck(0,1.59f,0);
    const float power=glm::length(drive);
    const float breath=std::sin(phase),drift=std::cos(phase)*(1.f-.7f*power);
    // Lean into thrust about the pelvis. Keep the lenses on the sightline
    // while the pack, shoulders and hips bank underneath the helmet.
    const float pitch=.16f*drive.z+.038f*drive.y+.012f*breath;
    const float roll=-.12f*drive.x-.08f*bank+.012f*drift;
    const auto tilt=glm::rotate(glm::rotate(glm::mat4(1),roll,z),pitch,x);
    const auto torso=glm::translate(tilt,V(0,-.91f,0));
    Pose bones;
    bones[Body]=torso;
    bones[Head]=glm::translate(glm::mat4(1),CabinMotion::Point(torso,neck)-neck);
    for(int i=0;i<2;++i){
        const float s=i?-1.f:1.f;
        const float brace=s*(.65f*drive.x+.35f*bank);
        const V shoulder(.29f*s,1.48f,0),elbow(.34f*s,1.16f,0);
        const auto raised=Around(torso,shoulder,x,-.24f-.15f*power-.08f*drive.z+.045f*s*drift);
        auto& arm=bones[ArmX+2*i];
        arm=Around(raised,shoulder,z,s*(.095f+.078f*brace+.024f*breath));
        bones[ForearmX+2*i]=Around(arm,elbow,x,-.72f-.23f*power-.12f*brace-.05f*s*breath);

        // Relax into a staggered, bent-knee float. Draw the knees up on
        // braking and let the boots trail when accelerating forward.
        const float tuck=s*(.083f+.037f*drift)+.08f*drive.y-.07f*drive.z;
        const float flex=1.f+1.38f*tuck+.13f*power;
        const V hip(.145f*s,.91f,0),knee(.145f*s,.49f,0),ankle(.145f*s,.13f,0);
        auto& thigh=bones[ThighX+2*i];
        thigh=Around(Around(torso,hip,z,s*.054f-.055f*drive.x),hip,x,-.48f-tuck);
        auto& shin=bones[ShinX+2*i];
        shin=Around(thigh,knee,x,flex);
        // Counter the chest pitch to keep both heel and toe clear at hover height.
        const float anklePitch=-.47f-.22f*tuck+.027f*s*breath-.11f*power-.7f*pitch;
        bones[BootX+i]=Around(shin,ankle,x,anklePitch);
    }
    return bones;
}

EvaMotion::Pose EvaMotion::Exterior(const MagneticBoots& boots,glm::mat3 axes){
    previous=boots.BlendPose(axes,[&]{return Flight();});
    previousAxes=axes;
    weight=boots.Weight();
    remaining=0;
    source=Source::Exterior;
    sampled=true;
    return previous;
}

void EvaMotion::Transition(Pose& target,bool floating,glm::mat3 axes){
    constexpr float duration=.22f;
    const float goal=floating?0.f:1.f;
    const auto mode=floating?Source::Flight:Source::Deck;
    if(source==Source::None)weight=goal;
    else if(source==Source::Exterior?weight!=goal:source!=mode)remaining=duration;
    if(remaining>0){
        // Use the last displayed pose, including a partially completed
        // transfer if the pack was toggled again. Account for both a moving
        // deck and a rolling visor before interpolating each rigid joint.
        const auto relative=glm::mat4(glm::transpose(axes)*previousAxes);
        for(auto& bone:previous)bone=relative*bone;
        const float before=glm::smoothstep(0.f,duration,remaining);
        remaining=std::max(0.f,remaining-dt);
        const float t=1.f-glm::smoothstep(0.f,duration,remaining)/before;
        CabinMotion::Blend(target,previous,t);
        weight=glm::mix(weight,goal,t);
    }
    previous=target;
    previousAxes=axes;
    source=mode;
    sampled=true;
}

EvaMotion::Pose EvaMotion::Cabin(const ExplorerCabin& cabin,bool floating,glm::mat3 axes,glm::vec3 look){
    if(!floating && !cabin.FreeToFly()){
        weight=1;
        return cabin.WalkingPose(look);
    }
    // The incoming free-flight rig is view-relative, even as the airlock
    // changes the coordinate system used to send the pose to other players.
    if(source==Source::Exterior)previousAxes=axes;
    auto bones=floating?Flight():cabin.WalkingPose(look);
    Transition(bones,floating,floating?axes:glm::mat3(1));
    if(floating){
        SuitPhysics::AimHead(bones,glm::transpose(axes)*look);
        for(auto& bone:bones)bone=glm::mat4(axes)*bone;
    }
    return bones;
}

bool Astronaut::Begin(glm::vec3 front,glm::vec3 up,double water,double initialDepth,double radiusAu){
    if(!Prepare())return false;
    const auto z=Tangent(front,up);
    basis={glm::cross(up,z),up,z};
    physics=SuitPhysics{};
    if(limp)firstPerson=priorFirstPerson;
    limp=recovering=false;
    carried=carrying=0;
    datumAu=radiusAu;
    phase=effort=sprint=vertical=0;
    pickupView={};
    heldMotion={};
    boomFraction=1;
    swim=Swimming(water);
    depth=glm::clamp(initialDepth,0.0,std::max(0.0,water-1.15));
    active=true;
    return true;
}

SuitPhysics::Pose Astronaut::PilotPose(glm::vec4 sticks,glm::vec3 look,float seated,CabinMotion::ArmRig rig,float stature){
    using namespace AstronautMesh;
    using glm::vec3;
    auto bones=SeatedSuit::Pose(0,true,seated);
    const auto root=glm::translate(glm::mat4(1),PilotSeat::origin-PilotSeat::pelvis);
    for(auto& joint:bones)joint=root*joint;
    // Lean about the hip while the boots stay planted on the footplates.
    // Civilian shoulders sit further inboard. A fixed extra five degrees
    // lets either hand reach full forward throw without stretching a link.
    const bool casual=rig!=CabinMotion::ArmRig::Suit;
    const auto lean=glm::rotate(glm::mat4(1),(casual?.235f:.145f)*seated,vec3(1,0,0));
    bones[Body]=lean*bones[Body];
    bones[Head]=lean*bones[Head];
    SuitPhysics::TrackHead(bones,look,!casual);
    const auto toTorso=glm::scale(glm::inverse(bones[Body]),vec3(1.f/stature))*
                       glm::translate(glm::mat4(1),-PilotSeat::pelvis);
    for(int i=0;i<2;++i){
        const float side=i?-1.f:1.f;
        const auto handle=PilotSeat::GripFrame(side,sticks);
        const vec3 grip(toTorso*handle*glm::vec4(PilotSeat::PalmOffset(side),1));
        const auto goal=glm::mix(vec3(.39f*side,1.15f,.30f),grip,seated);
        if(casual)CabinMotion::Reach(bones,i,goal,1.f,rig);
        else Reach(bones,i,goal,false,true);
    }
    return bones;
}

void Astronaut::BeginRagdoll(glm::vec3 localVelocity,bool impulse){
    if(limp || !active || (SwimmingFully() && !vitality))return;
    if(!recovering || !impulse){
        auto initial=physics.Bones(swim,phase,effort,0);
        if(carrying)SupportPassenger(initial,carrying==2);
        ragdoll.Begin(initial,physics.Height(),localVelocity,impulse);
    }
    priorFirstPerson=firstPerson;
    firstPerson=false;
    carrying=0;
    sprint=effort=0;
    limp=true;
    recovering=false;
}

void Astronaut::SetRagdoll(bool enabled){
    if(enabled==limp)return;
    if(enabled){
        const auto& hit=physics.Impact();
        const auto speed=physics.Velocity();
        if(!recovering && hit.Hard())BeginRagdoll(hit.velocity,false);
        else BeginRagdoll({speed.x,physics.VerticalSpeed(),speed.y},true);
        return;
    }
    Detach();
    firstPerson=priorFirstPerson;
    limp=false;
    recovering=true;
}

void Astronaut::SupportCarry(SuitPhysics::Pose& bones) const{
    if(carrying)SupportPassenger(bones,carrying==2);
}

void Astronaut::CarryPose(Multiplayer::Pose& passenger,const Multiplayer::Pose& carrier,unsigned style){
    if(style!=1 && style!=2)return;
    // Network interpolation blends bone matrices. Recover a rigid frame
    // before using the chest as a socket so its scale never shrinks a suit.
    const auto& chest=carrier.bones[AstronautMesh::Body];
    glm::mat3 socket(1);
    glm::vec3 up(chest[1]),forward(chest[2]);
    const auto side=glm::cross(up,forward);
    if(glm::dot(side,side)>1e-8f){
        socket[0]=glm::normalize(side);
        socket[1]=glm::normalize(up);
        socket[2]=glm::cross(socket[0],socket[1]);
    }
    passenger.mode=Multiplayer::Pose::Suit;
    passenger.system=carrier.system;
    passenger.body=carrier.body;
    passenger.walking=carrier.walking;
    if(carrier.walking)passenger.crew=carrier.crew+socket*SuitRagdoll::CarryOffset(style==2);
    passenger.axes=carrier.axes*socket;
    const auto offset=passenger.axes*SuitRagdoll::CarryOffset(style==2);
    passenger.position=carrier.position+glm::dvec3(offset)/Astronomy::metresPerAu;
    passenger.bones=SuitRagdoll::Carried(style==2);
}

void Astronaut::Attach(unsigned style,glm::mat3 axes,float height,glm::vec3 velocity,glm::vec3 up){
    if(style!=1 && style!=2){Detach();return;}
    if(!limp)SetRagdoll(true);
    if(!limp)return;
    carried=style;
    carryAxes=axes;
    carryVelocity=velocity;
    carryHeight=cameraHeight=height;
    if(glm::length(up)>.5f){
        up=glm::normalize(up);
        const auto z=Tangent(axes[2],up);
        basis={glm::cross(up,z),up,z};
    }
}

void Astronaut::Detach(){
    if(!Carried())return;
    auto dropped=SuitRagdoll::Carried(carried==2);
    const glm::mat4 rotation(glm::transpose(basis)*carryAxes);
    for(auto& bone:dropped)bone=rotation*bone;
    ragdoll.Begin(dropped,carryHeight,glm::transpose(basis)*carryVelocity,false);
    carried=0;
}

glm::vec3 Astronaut::Step(glm::vec3 input,bool hurry,float seconds,glm::vec3 front,
                         glm::vec3 up,double water,float gravity,const std::function<float(glm::vec3)>& floor){
    if(Carried())return {};
    const float dt=glm::clamp(seconds,0.f,.1f);
    localGravity=gravity;
    const bool wasSwimming=swim>=.99f;
    swim=Swimming(water);
    if(water<1.48)input.y=0;
    input/=std::max(1.f,glm::length(input));
    const auto z=Tangent(basis[2],up);
    basis={glm::cross(up,z),up,z};
    const auto view=glm::transpose(basis)*Tangent(front,up);
    auto local=[&](glm::vec2 p){return basis*glm::vec3(p.x,0,p.y);};
    const SuitPhysics::Floor surface=[&](glm::vec2 p){return floor(local(p));};
    if(limp && SwimmingFully() && !vitality)SetRagdoll(false);
    if(limp){
        swim=0;
        const auto travel=ragdoll.Advance(dt,gravity,surface);
        cameraHeight=glm::mix(cameraHeight,ragdoll.Height(),1-std::exp(-dt*15.f));
        return local(travel);
    }
    if(recovering){
        // Replant at the landing site. Keep release velocity if the player
        // regains control in free fall rather than snapping to the ground.
        physics=SuitPhysics{};
        physics.Advance(0,{},{view.x,view.z},false,gravity,swim,surface);
        if(!SwimmingFully() && ragdoll.Height()>physics.Height()+.01f)
            physics.SetAirborneMotion(ragdoll.Height(),ragdoll.Velocity());
        recovering=false;
    }
    physics.style=style;
    physics.SetMovement(look,crouching,sneaking);
    auto delta=physics.Advance(dt,{input.x,input.z},{view.x,view.z},hurry,gravity,swim,
        surface,firstPerson || pickupView.item>=0,std::asin(glm::clamp(glm::dot(front,up),-1.f,1.f)));
    // Filter the chase camera separately from the pelvis and foot contacts.
    if(dt==0 || swim>=.99f || wasSwimming)cameraHeight=physics.Height();
    cameraHeight=glm::mix(cameraHeight,physics.Height(),1-std::exp(-dt*(physics.Airborne()?24.f:10.f)));
    const float speed=hurry?2.15f:1.15f;
    const float response=1-std::exp(-dt*4.4f);
    vertical=glm::mix(vertical,input.y*speed,response);
    depth=glm::clamp(depth+dt*vertical,0.0,std::max(0.0,water-1.15));
    if((depth==0 && vertical<0) || (depth>=water-1.15 && vertical>0))vertical=0;
    const float gravityScale=glm::clamp(std::sqrt(gravity/9.81f),.53f,1.16f);
    sprint=glm::mix(sprint,glm::smoothstep(1.7f,3.8f,Speed()/gravityScale),response);
    effort=glm::mix(effort,glm::smoothstep(0.f,1.1f,Speed()),response);
    phase=std::fmod(phase+6.2831853f*dt*(.21f+.39f*Speed()),6.2831853f);
    return local(delta);
}

void Astronaut::FloatEva(float height,glm::vec3 velocity,glm::vec3 front,float seconds){
    // EVA collision and drift own the position. Keep the suit's airborne
    // pose and gaze current without applying a second translation.
    if(limp){
        ragdoll.Advance(seconds,0,[&](glm::vec2){return height-3.f;});
        ragdoll.ConstrainHeight(height);
        cameraHeight=height;
        return;
    }
    const auto local=glm::transpose(basis)*velocity;
    physics.SetAirborneMotion(height,local);
    Step({},false,seconds,front,basis[1],0,0,[&](glm::vec3){return height-2.f;});
    physics.SetAirborneMotion(height,local);
    cameraHeight=height;
}

float Astronaut::Speed() const {
    if(Carried())return glm::length(carryVelocity);
    if(limp)return glm::length(ragdoll.Velocity());
    return std::hypot(glm::length(physics.Velocity()),vertical);
}
const char* Astronaut::Activity() const {
    if(Carried())return "Being carried";
    if(limp)return "Ragdoll";
    if(carrying)return carrying==2?"Shoulder carry":"Back carry";
    if(swim>.5f)return depth>.1?"Diving":"Swimming";
    if(physics.Airborne())return physics.VerticalSpeed()>0?"Jumping":"Falling";
    return Speed()<.05f?"Standing":sprint>.5f?"Running":"Walking";
}

// Project the direction, not the length, onto the new tangent plane.
// A pitched ramp must not shorten a stride on each crossing.
static glm::mat2 WalkRotation(glm::mat3 from,glm::mat3 to){
    const auto forward=glm::transpose(to)*from[2];
    glm::vec2 z(forward.x,forward.z);
    if(glm::dot(z,z)<1e-8f)return glm::mat2(1);
    z=glm::normalize(z);
    return {glm::vec2(z.y,-z.x),z};
}
void Astronaut::BoardOnFoot(ExplorerCabin& cabin,glm::mat3 deck,float localHeight)const{
    cabin.suit=physics;
    cabin.suit.ReorientDeck(WalkRotation(basis,deck),localHeight-physics.Height());
    cabin.suit.SetDescent(0,false);
    cabin.chaseLag=cameraHeight-physics.Height();
    cabin.chaseSprint=sprint;
    cabin.chaseFraction=boomFraction;
}
void Astronaut::DisembarkOnFoot(const ExplorerCabin& cabin,glm::mat3 deck,double radius){
    physics=cabin.suit;
    const float height=float(radius-datumAu*Astronomy::metresPerAu);
    physics.ReorientDeck(WalkRotation(deck,basis),height-physics.Height());
    cameraHeight=height+cabin.chaseLag;
    sprint=cabin.chaseSprint;
    boomFraction=cabin.chaseFraction;
}
glm::vec3 Astronaut::WalkBoom(glm::vec3 front,glm::vec3 up,float run,float minRise)const{
    const float boom=range*(1.f+.14f*run);
    const float rise=std::max(minRise,glm::clamp(-glm::dot(front,up)*boom,-.95f*boom,.95f*boom));
    return up*rise-Tangent(front,up)*std::sqrt(std::max(.02f,boom*boom-rise*rise));
}
float Astronaut::RecoverBoom(float previous,float limit,float seconds){
    return std::min(limit,glm::mix(previous,limit,1.f-std::exp(-10.f*std::max(0.f,seconds))));
}

glm::dvec3 Astronaut::Follow(glm::vec3& front,glm::vec3 up,const glm::mat3& frame,
                             double water,double descent,double anchorRadiusAu,float dt,const CameraSweep& sweep,
                             bool placementView,bool drifting,bool interactionView){
    heldMotion.BeginFrame(dt);
    upAxis=up;
    constexpr float walkFocus=.11f,driftFocus=.32f;
    if(drifting && !limp){
        // Deck height remains station-relative even when the suit is inverted.
        const auto pivot=glm::dvec3(frame[2])*double(Height());
        const auto forward=Tangent(front,up);
        const glm::mat3 axes(glm::cross(up,forward),up,forward);
        pose=evaMotion.Flight();
        evaMotion.Transition(pose,true,glm::transpose(frame)*axes);
        SuitPhysics::TrackHead(pose,glm::transpose(axes)*front,Helmeted());
        const auto deckUp=glm::transpose(axes)*frame[2];
        const float support=evaMotion.DeckWeight();
        SuitPhysics::SizePose(pose,style,deckUp*(physics.FootAnchor()*support),look);
        auto offset=-front*range*(1.f+.14f*sprint*support)+glm::mix(up*driftFocus,frame[2]*walkFocus,support);
        const float limit=float(sweep(pivot,offset));
        boomFraction=std::min(limit,glm::mix(boomFraction,limit,1.f-std::exp(-10.f*dt)));
        offset*=boomFraction;
        helmetView=firstPerson || interactionView || glm::length(offset)<.85f;
        if(helmetView){
            offset=axes*glm::vec3(pose[AstronautMesh::Head]*glm::vec4(0,1.75f,.1f,1));
            offset*=float(sweep(pivot,offset));
        }
        root=glm::translate(glm::mat4(1),-offset)*glm::mat4(axes);
        return pivot+glm::dvec3(offset);
    }
    float elevation=float((anchorRadiusAu-datumAu)*Astronomy::metresPerAu+descent-Astronomy::observerLengthMetres*.5);
    const float focus=limp?.38f:walkFocus;
    const float surface=1.f-glm::smoothstep(0.f,.8f,float(depth));
    const float scale=AstronautMesh::Scale(style,look);
    constexpr float surfaceFocus=.38f,shoulderClearance=.09f;
    const float swimFocus=glm::mix(.055f,surfaceFocus*scale,surface);
    const float targetHeight=glm::mix(cameraHeight-elevation+focus,swimFocus-float(depth),swim);
    float bob=glm::mix(Height()-cameraHeight-focus,.045f*scale*std::sin(phase),swim);
    // Ease into treading water before upward velocity stops at the surface.
    const float divePitch=glm::smoothstep(.1f,1.2f,float(depth))*.29f+
        glm::mix(.24f*vertical,-.30f*(1.f-effort),surface);
    const bool landing=swim==0 && (datumAu==0 || evaMotion.Landing());
    if(Carried())pose=SuitRagdoll::Carried(carried==2);
    else if(limp || recovering)pose=ragdoll.Bones();
    else{
        pose=physics.Bones(swim,phase,effort,divePitch);
        // Endurance uses its rotating deck as the datum. A planetary landing
        // picks up the exterior suit's world orientation for the last few frames.
        if(landing)evaMotion.Transition(pose,false,datumAu==0?basis:frame*basis);
        if(swim>0 && surface>0){
            // Float by the animated shoulder line. Keep the hips submerged
            // and the shoulder joints just above the local wave.
            const float shoulders=(pose[AstronautMesh::Body]*glm::vec4(0,1.48f,0,1)).y;
            bob-=swim*surface*scale*(shoulders+surfaceFocus-shoulderClearance);
        }
        if(carrying)SupportPassenger(pose,carrying==2);
    }
    const auto axes=glm::mat4(frame*(Carried()?carryAxes:basis));
    if(pickupView.item>=0 && !limp && !Carried()){
        // The foot solver catches up over several steps after a quick
        // camera turn. Keep the shoulders within reach of both hands now,
        // even when changing from a reverse chase view to the visor.
        const glm::vec3 localUp(0,1,0);
        const auto facing=Tangent(glm::vec3(pose[AstronautMesh::Body][2]),localUp);
        const auto gaze=glm::transpose(glm::mat3(axes))*Tangent(front,up);
        const float yaw=std::atan2(glm::cross(facing,gaze).y,glm::dot(facing,gaze));
        const glm::vec3 hip(pose[AstronautMesh::Body]*glm::vec4(0,.91f,0,1));
        const auto align=glm::translate(glm::rotate(glm::translate(glm::mat4(1),hip),
                             yaw-glm::clamp(yaw,-.22f,.22f),localUp),-hip);
        // Keep the anchored legs in the gait solver's frame. The spine
        // takes the difference until the feet finish their pivot steps.
        for(int j=0;j<AstronautMesh::ThighX;++j)pose[j]=align*pose[j];
    }
    const auto pivot=glm::dvec3(up)*(targetHeight+descent-Astronomy::observerLengthMetres*.5);
    glm::vec3 offset{};
    helmetView=firstPerson || interactionView || pickupView.Raised();
    if(helmetView){
        if(!interactionView)boomFraction=1;
    }
    else{
        // Water never steers the view. The collision sweep can still shorten
        // the boom against the seabed or a solid object along the sightline.
        const float deck=datumAu==0 && !limp?evaMotion.DeckWeight():1.f;
        const float run=sprint*(1.f-swim)*deck;
        const float boom=range*(1.f+.14f*run);
        const auto horizontal=Tangent(front,up);
        if(swim>.5f)offset=-front*boom;
        else offset=WalkBoom(front,up,run,anchorRadiusAu>0?.32f-float(water)-targetHeight:-boom);
        // Clear the centre ray for placement without rotating the player's aim.
        const auto look=-glm::normalize(offset);
        // Lower the chase camera as the boots take weight on the EVA deck.
        offset+=up*((driftFocus-walkFocus)*(1.f-deck));
        if(placementView)offset+=glm::cross(horizontal,up)*std::clamp(.34f*boom,.8f,1.65f);
        // Retract immediately. Only smooth the return to the user's zoom.
        const float limit=float(sweep(pivot,offset));
        boomFraction=RecoverBoom(boomFraction,limit,dt);
        offset*=boomFraction;
        helmetView=!limp && glm::length(offset)<.85f;
        if(swim<=.5f && !helmetView && glm::length(offset)>.001f)front=look;
    }
    if(helmetView || pickupView.item>=0)
        SuitPhysics::TrackHead(pose,glm::transpose(glm::mat3(axes))*front,Helmeted());
    if(panelGesture.Active() && !limp && !recovering && !Carried() && !carrying && pickupView.item<0)
        panelGesture.Apply(pose,{},scale,{0,physics.FootAnchor(),0});
    const float support=landing?evaMotion.DeckWeight():1.f-swim;
    SuitPhysics::SizePose(pose,style,{0,Carried() || limp?0.f:physics.FootAnchor()*support,0},look);
    if(helmetView){
        // When backed against a wall use the visor instead of filming
        // through the backpack. Preserve the selected view and aim.
        offset=up*bob+glm::vec3(axes*pose[AstronautMesh::Head]*glm::vec4(0,1.75f,.1f,1));
        offset*=float(sweep(pivot,offset));
    }
    root=glm::translate(glm::mat4(1),-offset+up*bob)*axes;
    return glm::dvec3(offset)+pivot;
}

static void BindMeshAttributes(){
    using Vertex=AstronautMesh::Vertex;
    const size_t offsets[]={offsetof(Vertex,position),offsetof(Vertex,normal),offsetof(Vertex,color),
                            offsetof(Vertex,material),offsetof(Vertex,position)};
    for(unsigned i=0;i<std::size(offsets);++i){
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,i==3?1:3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsets[i]));
    }
}

// Keep the fixed cabinet and hull buffers shared. Only resubmit the small
// per-instance mesh when a card, wager, selection or drum position changes.
bool Astronaut::AddGamePieces(const glm::mat4& transform,Lounge::View view,unsigned viewer,unsigned discard,float frame){
    if(gameCount==gameMeshes.size())gameMeshes.emplace_back();
    auto& mesh=gameMeshes[gameCount++];
    mesh.transform=transform;
    view.ack=view.seconds=0;
    view.result=Lounge::Result::Ok;
    if(!view.Slots())frame=0;
    if(mesh.vao && mesh.view==view && mesh.viewer==viewer && mesh.discard==discard && mesh.frame==frame)return false;
    mesh.view=view;mesh.viewer=viewer;mesh.discard=discard;mesh.frame=frame;
    std::vector<AstronautMesh::Vertex> vertices;
    vertices.reserve(view.Slots()?4096:8192);
    Fleet::Builder builder{vertices,true};
    Fleet::Casino::RoundPieces(builder,view,viewer,discard,frame);
    mesh.vertices=int(vertices.size());
    if(!mesh.vertices)return true;
    if(!mesh.vao){
        glGenVertexArrays(1,&mesh.vao);
        glGenBuffers(1,&mesh.vbo);
    }
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER,mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(vertices.front()),vertices.data(),
                 view.Slots() && frame<Lounge::spinFrames?GL_STREAM_DRAW:GL_STATIC_DRAW);
    BindMeshAttributes();
    glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
    return true;
}

Astronaut::Bounds Astronaut::Bounds::Fit(std::span<const AstronautMesh::Vertex> vertices){
    if(vertices.empty())return {};
    auto low=vertices.front().position,high=low;
    for(const auto& v:vertices){
        low=glm::min(low,v.position);
        high=glm::max(high,v.position);
    }
    return {(low+high)*.5f,(high-low)*.5f+glm::vec3(.001f)};
}

void Astronaut::ModelRanges::Hull::PrepareIndexed(std::vector<AstronautMesh::Vertex>& batch,
                                                 std::vector<unsigned>& indices){
    // The procedural mesh emits each fitting in order. Keep those neighbours
    // together for culling, splitting at every change of transform or finish.
    sections.clear();
    auto fit=[&](int first,int end){
        return Bounds::Fit({batch.data()+first,size_t(end-first)});
    };
    auto split=[&](int first,int end){
        constexpr int step=3*2048;
        for(int i=first;i<end;i+=step){
            const int next=std::min(end,i+step);
            sections.push_back({i,next,fit(i,next)});
        }
    };
    if(chairEnd){
        split(shipStart,chairs);
        const int count=(chairEnd-chairs)/4;
        for(int i=0;i<4;++i)chairBounds[i]=fit(chairs+i*count,chairs+(i+1)*count);
        split(fridgeEnd,doors);
        gateBounds=fit(shipEnd,cargoEnd);
    }else split(shipStart,doors);
    split(doors,ramp);

    // Compact the tail in place. A cache collision only loses reuse. Exact
    // matches preserve hard edges, material seams and the DXR triangle stream.
    // Part offsets stay in the original triangle list, relative to shipStart.
    firstIndex=int(indices.size());
    std::array<unsigned,4096> cache{};
    unsigned write=unsigned(shipStart);
    for(unsigned i=write;i<batch.size();++i){
        const auto& vertex=batch[i];
        const auto p=glm::floatBitsToUint(vertex.position);
        auto& hit=cache[(p.x*73856093u ^ p.y*19349663u ^ p.z*83492791u)>>20];
        if(!hit || std::memcmp(&vertex,&batch[hit],sizeof(vertex))!=0){
            hit=write++;
            batch[hit]=vertex;
        }
        indices.push_back(hit);
    }
    batch.resize(write);
}

glm::vec3 Astronaut::HoldAnimal(){
    // The ragdoll constrains its grabbed joint to the glove, not the view.
    const glm::vec3 palm(-.39f,1.20f,.535f);
    Reach(pose,1,palm);
    return glm::vec3(root*pose[AstronautMesh::Body]*glm::vec4(palm,1));
}

void Astronaut::ScanPose(float phase,SuitPhysics::Pose* staged){
    using namespace AstronautMesh;
    using V=glm::vec3;
    if(!(phase>0 && phase<1) || (!staged && (!active || limp || recovering || carried || carrying || pickupView.item>=0)))return;
    auto& bones=staged?*staged:pose;
    if(style!=Style::Man && style!=Style::Woman && style!=Style::Aurora)return;

    const bool doubleTap=style!=Style::Man;
    const auto weight=[&](int i){
        return glm::smoothstep(i?.17f:0.f,i?.355f:.29f,phase)*
            (1.f-glm::smoothstep(i?(doubleTap?.62f:.49f):.75f,i?.83f:1.f,phase));
    };
    const auto press=[&](float centre){
        return 1.f-glm::smoothstep(.012f,.091f,std::abs(phase-centre));
    };
    const float contact=press(.42f)+(doubleTap?press(.57f):0.f);
    const float read=glm::smoothstep(.52f,.72f,phase);
    const auto rig=PilotRig();
    if(rig!=CabinMotion::ArmRig::Suit){
        // Frame the sample as the pod closes. Keep the palms on opposite
        // sides and draw the leading hand back as the other releases.
        const V left=V(.105f,1.30f,.47f)+read*V(.023f,.043f,-.073f);
        const V right=V(-.138f,1.51f,.425f)+contact*V(.043f,-.063f,.034f);
        CabinMotion::Reach(bones,0,left,weight(0),rig);
        CabinMotion::Reach(bones,1,right,weight(1),rig);
        return;
    }

    const auto gait=bones;
    // The telemetry glass is on the +X sleeve. Turn it toward the visor
    // around the elbow-wrist axis without moving either end of the bone.
    const V elbow(.34f,1.16f,0),wrist=HandRig::BindWrist(0);
    Reach(bones,0,V(.024f,1.56f,.425f)+read*V(.026f,.026f,-.018f),false,true,2.3f,{},true);
    const auto toBody=glm::inverse(bones[Body]);
    auto& sleeve=bones[ForearmX];
    const auto axis=glm::normalize(wrist-elbow);
    const auto toward=glm::transpose(glm::mat3(toBody*sleeve))*V(0,1,-.52f);
    const float twist=std::atan2(glm::dot(axis,glm::cross(V(1,0,0),toward)),
                                toward.x-axis.x*glm::dot(axis,toward));
    sleeve=glm::translate(glm::rotate(glm::translate(sleeve,elbow),twist,axis),-elbow);

    // Follow the physical screen through the readback motion. The second
    // glove hovers above the bezel, then touches it with its padded edge.
    const V screen=glm::mix(elbow,wrist,.54f)+V(.104f,0,0);
    const auto panel=toBody*sleeve;
    const V tap=V(panel*glm::vec4(screen,1))+V(panel[0])*(.145f-.075f*contact);
    Reach(bones,1,tap+V(-.045f,0,0),false,true,2.f);

    // Interpolate rotations and rebuild from the parent socket. This keeps
    // both elbows connected while the walk or swim cycle continues.
    for(int i=0;i<2;++i){
        const float side=i?-1.f:1.f;
        const float amount=weight(i);
        const int arm=ArmX+2*i;
        auto blend=[&](int joint,int parent,V pivot){
            const auto from=glm::quat_cast(glm::mat3(gait[joint]));
            const auto to=glm::quat_cast(glm::mat3(bones[joint]));
            auto m=glm::mat4_cast(glm::slerp(from,to,amount));
            m[3]=bones[parent]*glm::vec4(pivot,1);
            bones[joint]=glm::translate(m,-pivot);
        };
        blend(arm,Body,{.29f*side,1.48f,0});
        blend(arm+1,arm,{.34f*side,1.16f,0});
    }
}

void Astronaut::StrikePose(float phase,bool heavy){
    using namespace AstronautMesh;
    if(phase<=0 || phase>=1)return;
    // Wind up, extend, then blend back to the moving hand from the walk pose.
    const auto wrist=glm::inverse(pose[Body])*pose[ForearmX]*glm::vec4(.355f,.85f,.016f,1);
    const glm::vec3 guard=heavy?glm::vec3(.40f,1.65f,.25f):glm::vec3(.32f,1.33f,.31f);
    const float peak=heavy?.44f:.30f;
    const auto target=glm::mix(guard,glm::vec3(.22f,1.32f,.60f),glm::smoothstep(.13f,peak,phase));
    const float weight=glm::smoothstep(0.f,.14f,phase)*(1.f-glm::smoothstep(peak,1.f,phase));
    Reach(pose,0,glm::mix(glm::vec3(wrist),target,weight));
}

glm::mat4 Astronaut::HoldShared(int model,Multiplayer::Pose* crew){
    if((!crew && !active) || !SharedProp::IsId(model))return glm::mat4(1);
    const auto& slot=sharedProps[model-SharedProp::first];
    if(!slot.asset || !SharedProp::Portable(slot.asset->handling))return glm::mat4(1);
    using V=glm::vec3;
    auto& joints=crew?crew->bones:pose;
    const auto torso=(crew?glm::mat4(crew->axes):root)*joints[AstronautMesh::Body];
    const float scale=glm::length(V(torso[0]));
    if(!(scale>0) || !std::isfinite(scale))return glm::mat4(1);
    const V half=slot.half/scale;
    const bool both=slot.asset->handling==SharedProp::Handling::Carry;
    const bool cradle=half.y<.25f;
    // The import pivot is on the floor. Rest shallow objects on the palms
    // and brace taller loads at the near face, leaving clearance for the torso.
    const V bottom(both?0.f:-.255f,glm::clamp(1.62f-2*half.y,.36f,1.34f)+
        (crew?0.f:.012f*effort*std::sin(2*phase)),std::max(.46f,.31f+half.z));
    for(int i=both?0:1;i<2;++i){
        const float side=i?-1.f:1.f;
        const V shoulder(.29f*side,1.48f,0);
        const float spread=glm::clamp(half.x-.035f,.061f,.235f);
        const V hand(bottom.x+(both?side*spread:0),
            cradle?bottom.y-.045f:glm::clamp(bottom.y+half.y,1.12f,1.26f),
            cradle?std::min(bottom.z,.44f):bottom.z-half.z-.03f);
        const auto delta=hand-shoulder;
        Reach(joints,i,shoulder+delta*std::min(1.f,.627f/glm::length(delta)),cradle,!cradle);
    }
    // Carry the same rigid scale on the local suit and remote replicas.
    return glm::scale(glm::translate(torso,bottom),V(1.f/scale));
}

#ifdef RENDER_SANDBOX
void Astronaut::StagePickup(Multiplayer::Pose& actor,glm::vec3 relative,int model,float seconds){
    // Scrubbing to a tick must give the same recoil as playing through it.
    // Replay the short spring history with the gameplay solver in avatar space.
    const auto mask=GearMods::Default(model);
    root=glm::mat4(1);
    helmetView=false;
    heldMotion={};
    pickupView={};
    pickupView.item=model;
    glm::mat4 prop(1);
    for(int i=24;i>=0;--i){
        const float t=seconds-i/60.f;
        pickupView.blend=glm::clamp((glm::min(t,4.8f-t)-.65f)/.42f,0.f,1.f);
        const float action=(t-(t<2.4f?1.7f:2.4f))/.35f;
        heldMotion.BeginFrame(1.f/60);
        pose=actor.bones;
        prop=HoldPickup(model,{0,0,1},{0,1,0},mask,action);
    }
    actor.bones=pose;
    actor.prop.model=model;
    actor.prop.driver=0;
    prop[3]+=glm::vec4(relative,0);
    const auto binding=PickupMesh::mount(PickupMesh::Kind(model-PickupMesh::first));
    BindPickup(0,model,glm::translate(prop,binding.origin)*glm::mat4(binding.rest()));
    AddGear(model,prop,mask);
}
#endif

glm::mat4 Astronaut::HoldPickup(int model,glm::vec3 front,glm::vec3 up,GearMods::Set mask,float action,
                                Multiplayer::Pose* crew,float gravity){
    model=PickupMesh::ForSize(model,AstronautMesh::Scale(style)<1.f);
    const auto kind=PickupMesh::Kind(model-PickupMesh::first);
    const auto binding=PickupMesh::mount(kind);
    const bool compact=PickupView::Compact(model);
    const auto rig=CabinMotion::RigFor(style,look);
    const bool civilian=rig!=CabinMotion::ArmRig::Suit && PickupView::Supported(model);
    using V=glm::vec3;
    auto& motion=heldMotion;
    // Deck and EVA poses already contain the lift, ring and boot rotations.
    // Solve into those joints directly so visitors see the same grip.
    auto& joints=crew?crew->bones:pose;
    const auto transform=crew?glm::mat4(crew->axes):root;
    const float running=crew?0.f:sprint;
    if(crew)motion.BeginFrame(evaMotion.FrameTime());
    else gravity=localGravity;
    const auto driveTorso=[&](V target){
        using namespace AstronautMesh;
        // Counter the load around the waist. The gait solver already owns
        // the pelvis, ground contacts, acceleration and landing response.
        const float load=motion.weight*(crew?1.f:Airborne()?0.f:1.f-swim);
        target+=V(.065f*load,-.09f*load,-.035f*load);
        const V angle=motion.body.Drive(target,.6f*motion.frequency,motion.dt);
        auto lean=glm::rotate(glm::mat4(1),angle.y,V(0,1,0));
        lean=glm::rotate(lean,angle.x,V(1,0,0));
        lean=glm::rotate(lean,angle.z,V(0,0,1));
        const V waist(0,1.01f,0),neck(0,1.59f,0);
        const auto chest=joints[Body];
        joints[Body]=glm::translate(glm::translate(chest,waist)*lean,-waist);
        // Move the collar with the chest, preserving the world-space gaze.
        const auto change=joints[Body]*glm::inverse(chest);
        joints[Head][3]+=joints[Body]*glm::vec4(neck,1)-chest*glm::vec4(neck,1);
        for(int j=ArmX;j<ThighX;++j)joints[j]=change*joints[j];
    };
    // Resolve the two hand targets together. A common correction moves
    // the prop as well, so one arm cannot slip off at its reach limit.
    const auto solve=[&](V primary,V other,bool both,bool linked,bool cup,V axis=V(0)){
        const bool directed=glm::dot(axis,axis)>.5f;
        const float focus=directed?pickupView.Focus():0.f;
        const float tuck=directed?1.f-focus:0.f;
        if(directed && civilian){
            // Solve from the civilian seams, then publish the usual suit
            // pivots for CasualPose on both the local and remote renderer.
            const auto left=CabinMotion::BindArm(0,rig),right=CabinMotion::BindArm(1,rig);
            const auto l=other-left.shoulder,r=primary-right.shoulder;
            const float reach=left.Reach();
            const float limit=std::min(PickupView::Extension(l,axis,reach),
                                       PickupView::Extension(r,axis,reach));
            const V extension=axis*(focus*(limit-.028f*motion.response.value.x));
            const V shift=extension+PickupView::ReachShift(l+extension,r+extension,reach);
            CabinMotion::Reach(joints,1,primary+shift,1.f,rig);
            CabinMotion::Reach(joints,0,other+shift,1.f,rig);
            return shift;
        }
        // Keep a small bend before the straight-arm singularity.
        const float radius=compact?glm::mix(.549f,.552f,focus):glm::mix(.632f,.6342f,focus);
        V sockets[2]{};
        if(directed){
            const V offset=glm::mix(V(-.008f,-.029f,.009f),V(-.009f,.034f,.019f),focus);
            sockets[0]=offset;
            sockets[1]=V(-offset.x,offset.y,offset.z);
        }
        const V a=other-V(.29f,1.48f,0)-sockets[0],b=primary-V(-.29f,1.48f,0)-sockets[1];
        V extension(0);
        if(focus>0){
            // Intersect each arm's reach sphere with the view axis. Let
            // the shoulders share the difference without scaling the bones.
            const float left=PickupView::Extension(a,axis,radius);
            const float right=PickupView::Extension(b,axis,radius);
            const float balance=glm::clamp(.5f*(right-left),-.048f,.048f)*focus;
            sockets[0]+=axis*balance;
            sockets[1]-=axis*balance;
            const float limit=glm::min(left+balance,right-balance);
            extension=axis*(focus*glm::max(0.f,limit-.028f*motion.response.value.x));
        }
        const V l=other+extension-V(.29f,1.48f,0)-sockets[0];
        const V r=primary+extension-V(-.29f,1.48f,0)-sockets[1];
        const V shift=extension+PickupView::ReachShift(linked?l:r,r,radius);
        const float flare=.14f*motion.weight+.12f*running-.065f*tuck+
            .065f*glm::min(2.f,glm::length(motion.body.velocity));
        Reach(joints,1,primary+shift,false,true,flare,sockets[1],compact);
        if(both){
            const V correction=linked?shift:PickupView::ReachShift(l,l,radius);
            Reach(joints,0,other+correction,cup,true,flare,sockets[0],compact);
        }
        return shift;
    };
    if(PickupMesh::Melee(model)){
        motion.Bind(model,gravity);
        auto frame=PickupMesh::Handling::Sample(kind,action);
        motion.DriveClip(frame);
        // Transfer part of the moving load to the chest, including on
        // one-handed clips that don't have authored spine keyframes.
        const auto speed=glm::clamp(motion.primary.velocity,V(-2),V(2));
        driveTorso(frame.torso+V(.038f*speed.z,.068f*speed.x,-.035f*speed.x));
        const V shift=solve(frame.hand,frame.other,frame.both,frame.socket!=0,false);
        const float scale=AstronautMesh::Scale(style,look);
        auto grip=glm::translate(transform*joints[AstronautMesh::Body],frame.hand+shift)*frame.turn;
        grip=glm::translate(grip*glm::mat4(glm::transpose(binding.rest())),-binding.origin);
        // The network carries a rigid transform. Restore model scale at draw time.
        for(int i=0;i<3;++i)grip[i]/=scale;
        return grip;
    }
    if((crew || pickupView.item==model) && PickupView::Supported(model)){
        motion.Bind(model,gravity);
        const bool extended=model==PickupView::arc || PickupMesh::Wardrobe::Long(kind) ||
            (PickupMesh::Blaster(model) && !compact);
        const float focus=pickupView.Focus();
        const auto kick=PickupMesh::Handling::Reaction(action);
        // Drive the authored action through a damped motor in prop space.
        // Only the pose changes carry momentum, never the camera direction.
        const V response=motion.response.Drive({kick.x,kick.y,0},motion.frequency*2.f,motion.dt);
        // Step already integrates the sprint transition at simulation rate.
        // Filtering this again here makes the posture depend on draw count.
        const float run=running*(1.f-focus);
        const float lift=response.y*(compact?.19f:extended?.075f:.12f)*(1.f-.32f*focus);
        const float elevation=glm::clamp(glm::dot(front,up),-1.f,1.f);
        // Lead with the support shoulder so the carbine stock can clear
        // the civilian's cheek without moving the sights off the view axis.
        const float shoulderLead=civilian && PickupView::MagazineGrip(model)?.50f*focus:0.f;
        driveTorso({.038f+.065f*focus-.11f*elevation-.45f*lift,
                    -.115f+.07f*focus+.038f*response.x-shoulderLead,.027f-.045f*run});
        const auto torso=transform*joints[AstronautMesh::Body];
        const auto forward=glm::normalize(front);
        const auto left=glm::normalize(glm::cross(up,Tangent(forward,up)));
        const auto vertical=glm::cross(forward,left);
        const V eye=!crew && helmetView?V(0):V(transform*joints[AstronautMesh::Head]*glm::vec4(0,1.75f,.10f,1));
        const float scale=AstronautMesh::Scale(style,look);
        const float propScale=compact?AstronautMesh::Scale(style):1.f;
        const auto mark=PickupMesh::Wardrobe::Supports(model)?
            PickupMesh::Wardrobe::ViewMark(kind,GearMods::Kit(model,mask)):PickupMesh::ViewMark(kind);
        const V ready=compact?V(.032f,-.154f,.361f):V(-.13f,-.266f,.306f);
        const V raised(0,-mark.y*propScale,scale*.36f);
        V offset=glm::mix(scale*ready,raised,focus);
        offset+=scale*run*(compact?V(.029f,-.10f,-.03f):V(.056f,-.04f,-.03f));
        offset+=scale*(1.f-.32f*focus)*V(-.005f*response.y,.019f*response.y,-.052f*response.x);
        auto grip=glm::mat4(glm::mat3(left,vertical,forward));
        grip[3]=glm::vec4(eye+glm::mat3(grip)*offset,1);
        const float yaw=compact?-.065f*(1.f-focus):0.f;
        const float pitch=(compact?-.065f:.052f)*(1.f-focus);
        grip=glm::rotate(grip,yaw+.14f*run,V(0,1,0));
        grip=glm::rotate(grip,pitch+.59f*run-lift,V(1,0,0));
        grip=glm::rotate(grip,-.11f*(1.f-focus)-.32f*run-.16f*lift,V(0,0,1));
        if(compact)grip=glm::scale(grip,V(propScale));
        const auto inverse=glm::inverse(torso);
        const auto hands=inverse*grip;
        const V primary=civilian?PickupView::CivilianPalm(model,1):
            compact?AstronautMesh::HandRig::Wrist(1):V(-.038f,0,-.012f);
        const V other=civilian?PickupView::CivilianPalm(model,0):
            compact?AstronautMesh::HandRig::Wrist(0):V(.044f,.007f,extended?.17f:.112f);
        const auto shift=solve(V(hands*glm::vec4(primary,1)),V(hands*glm::vec4(other,1)),true,true,!compact,
                               glm::normalize(glm::mat3(inverse)*forward));
        if(compact && !civilian){
            // Parent the socket to the solved right wrist. Keep the authored
            // hand rotation independent of forearm roll as the elbow bends.
            auto handBone=grip;
            handBone[3]=transform*joints[AstronautMesh::ForearmNegX]*glm::vec4(AstronautMesh::HandRig::BindWrist(1),1);
            auto modelPose=glm::translate(glm::translate(handBone,-primary)*
                glm::mat4(glm::transpose(binding.rest())),-binding.origin);
            for(int i=0;i<3;++i)modelPose[i]/=propScale;
            return modelPose;
        }
        grip[3]+=torso*glm::vec4(shift,0);
        return glm::translate(grip*glm::mat4(glm::transpose(binding.rest())),-binding.origin);
    }
    const bool card=kind<=PickupMesh::Kind::Command;
    const glm::vec3 palm(-.22f,binding.onSide?1.35f:1.45f,.52f);
    Reach(joints,1,palm);
    // Support a serving at its base. Bottles, stems and cans use the
    // authored centre grip, just like the other one-handed cylinders.
    const bool serveOnPalm=PickupMesh::Catalogue(model) || (PickupMesh::Provision(model) &&
        kind!=PickupMesh::Kind::DippedBerry && (!PickupMesh::Drink(model) || kind==PickupMesh::Kind::Tea));
    const auto offset=serveOnPalm?glm::vec3(.016f,.041f+binding.origin.y/AstronautMesh::Scale(style,look),.015f):
        PickupMesh::Provision(model) || PickupMesh::Burst(model) || PickupMesh::Magazine(model)?glm::vec3(.034f,.058f,.025f):
        binding.onSide || kind==PickupMesh::Kind::Sheath?glm::vec3(.044f,.01f,.01f):
        card?glm::vec3(.046f,.068f,.005f):glm::vec3(.026f,.115f,.015f);
    auto grip=glm::translate(transform*joints[AstronautMesh::Body],palm+offset);
    grip=glm::scale(grip,V(1.f/AstronautMesh::Scale(style,look)));
    if(card)grip=glm::rotate(grip,-.72f,glm::vec3(1,0,0));
    return glm::translate(grip*glm::mat4(glm::transpose(binding.rest())),-binding.origin);
}

void Astronaut::AddPair(int model,const glm::mat4& transform,const SuitPhysics::Pose& bones){
    const auto binding=PickupMesh::mount(PickupMesh::Kind(model-PickupMesh::first));
    for(int i=0;i<2;++i){
        auto grip=glm::translate(transform*bones[AstronautMesh::ForearmX+2*i],
                                 glm::vec3(i?-.355f:.355f,.85f,.016f));
        grip=glm::rotate(grip,1.5707963f,glm::vec3(1,0,0));
        if(i)grip=glm::rotate(grip,3.14159265f,glm::vec3(0,0,1));
        AddGear(model,glm::translate(grip,-binding.origin),0,0,1,glm::vec3(transform[1]));
    }
}

void Astronaut::AddWorn(const SuitInventory& items,const std::array<GearMods::Set,2>& mods,
                        const glm::mat4& transform,const SuitPhysics::Pose& bones,unsigned form,
                        const Appearance::Look& wardrobe,bool helmet){
    using V=glm::vec3;
    using namespace AstronautMesh;
    const V x(1,0,0),y(0,1,0),z(0,0,1);
    const bool casual=form<2 && wardrobe[Appearance::Mode];
    const int bottom=wardrobe[Appearance::Bottom];
    const auto anchor=[&](V p){return FittedAnchor(p,Style(form),wardrobe);};
    std::optional<SuitPhysics::Pose> fitted;
    std::optional<Appearance::Pelvis> pelvis;
    const auto beltFrame=[&](float height){
        if(!pelvis)pelvis.emplace(bones,false);
        return transform*pelvis->Apply(bones[Body],height);
    };
    for(int slot=helmet?2:0;slot<SuitInventory::count;++slot){
        const int model=PickupMesh::ForSize(items.Item(slot),glm::length(V(bones[Body][0]))<.8f);
        if(model<0)continue;
        const float side=(slot&1)?-1.f:1.f;
        const V half=Fleet::models[model].halfSize;
        // A skirt has no exposed trouser pockets. Carry the small
        // accessories just below its waistband instead, clear of the hem.
        const bool waistband=casual && bottom>=4;
        const int joint=slot<4 || waistband?Body:slot==4?ThighX:ThighNegX;
        if(casual && joint!=Body && !fitted)fitted=Appearance::CasualPose(bones,form==1);
        auto mount=transform*(fitted?(*fitted)[joint]:bones[joint]);
        if(slot<2 && PickupMesh::Melee(model)){
            mount=glm::translate(mount,V(0,1.16f,slot?-.48f:.28f+2.f*half.y));
            mount=glm::rotate(mount,-1.5707963f,x);
        }else if(slot<2){
            // Lie flat against the telemetry panel or life-support pack.
            const auto panel=casual?anchor(V(0,1.29f,slot?-.126f:.138f))+side*z*(half.y+.009f):
                                    V(0,slot?1.29f:1.26f,slot?-.432f:.237f);
            mount=glm::translate(mount,panel);
            mount=glm::rotate(mount,slot?-.96f:.32f,z);
            mount*=glm::mat4(glm::mat3(-y,side*z,-side*x));
        }else if(slot<4){
            // Seat each sample on the belt clip, in front of the wrist's arc.
            const auto belt=casual?anchor(V(.110f*side,1.065f,.108f))+V(.53f*side,0,.85f)*(half.z+.012f):
                                   V(.213f*side,.928f,.190f);
            if(form<2)mount=beltFrame(belt.y);
            mount=glm::translate(mount,belt);
            mount=glm::rotate(mount,.56f*side,y);
        }else{
            // The thigh pouch moves independently of the torso when kneeling.
            const auto pocket=waistband?V(.196f*side,.952f,-.017f):V((bottom==2?.224f:.180f)*side,.667f,.015f);
            const auto offset=casual?anchor(pocket)+side*x*(half.y+.004f):V(.316f*side,.667f,.063f);
            if(waistband)mount=beltFrame(offset.y);
            mount=glm::translate(mount,offset);
            if(model==PickupMesh::first+int(PickupMesh::Kind::Sheath)){
                mount*=glm::mat4(glm::mat3(-side*z,y,side*x));
                mount=glm::translate(mount,V(0,-half.y,half.z));
            }else mount*=glm::mat4(glm::mat3(-side*z,side*x,-y));
        }
        AddGear(model,mount,slot<2?mods[slot]:0,0,1,V(transform[1]));
    }
}

// The two junior bike configurations are render variants of the same vehicle.
static constexpr unsigned riddenBikes=unsigned(Fleet::models.size())+Hybrid::formCount;
static constexpr unsigned juniorBikes=riddenBikes+2,bikeStands=juniorBikes+2,bootSupport=bikeStands+2;
// Session IDs are sparse. Keep a compact slot per imported prop before the
// open-ended set of gear combinations, with no reindexing on catalog changes.
static constexpr unsigned firstReader=bootSupport+1;
static constexpr unsigned firstDisplay=firstReader+2;
static constexpr unsigned firstServing=firstDisplay+unsigned(HatchDisplay::State::Count);
static constexpr unsigned firstShared=firstServing+LuxuryAmenities::bed,firstLook=firstShared+SharedProp::limit;

int Astronaut::MeshIndex(int model)const{
    if(model>=0 && model<int(Fleet::models.size()))return model;
    if(!SharedProp::IsId(model))return -1;
    const int slot=model-SharedProp::first;
    return sharedProps[slot].asset?int(firstShared)+slot:-1;
}

void Astronaut::SetSharedProps(const SharedProp::Catalog& catalog){
    for(size_t i=0;i<sharedProps.size();++i){
        auto asset=i<catalog.size()?catalog[i]:nullptr;
        auto& slot=sharedProps[i];
        if(slot.asset==asset)continue;
        if(asset && !asset->vertices.empty() && asset->vertices.size()%3==0)
            slot={asset,SharedProp::Half(*asset)};
        else slot={};
        if(firstShared+i>=vehicleMeshes.size())continue;
        auto& mesh=vehicleMeshes[firstShared+i];
        if(mesh.vao && preview.vao==mesh.vao)preview={};
        parkedCount-=mesh.count;
        mesh.Release();
    }
}

void Astronaut::AddVehicle(int index,const glm::mat4& cameraRelativeMetres,float wear,float health,
                           AstronautMesh::Style rider,const VehicleRider::Frame* riding,const WheelRig::Poses* wheels){
    const int mesh=MeshIndex(index);
    if(mesh<0)return;
    if(!riding || !VehicleSeats::Bike(index)){
        QueueMesh(unsigned(mesh),cameraRelativeMetres,wear,health,wheels,{},0,0,riding?riding->door:0);
        return;
    }
    const auto chassis=cameraRelativeMetres*riding->chassis;
    const unsigned body=AstronautMesh::Scale(rider)<1.f?juniorBikes:riddenBikes;
    QueueMesh(body+index-2,chassis,wear,health,wheels);
    QueueMesh(bikeStands+index-2,chassis*VehicleSeats::StandPose(index,riding->folded),wear,health);
    if(riding->extension>.002f)
        QueueMesh(bootSupport,glm::scale(glm::translate(cameraRelativeMetres,riding->shoe),
                  glm::vec3(1,riding->extension,1)),0,1);
}

static SuitPhysics::Pose InfantStride(float gait){
    using namespace AstronautMesh;
    using V=glm::vec3;
    const V x(1,0,0),z(0,0,1);
    const float wave=gait>0?std::sin(gait):0,weight=gait>0?std::cos(gait):0;
    const auto pivot=[](glm::mat4 frame,V joint,float angle,V axis){
        return glm::translate(glm::rotate(glm::translate(frame,joint),angle,axis),-joint);
    };
    SuitPhysics::Pose bones;
    bones[Body]=pivot(glm::mat4(1),{0,.91f,0},.085f*weight,z);
    bones[Head]=pivot(bones[Body],{0,1.59f,0},-.06f-.04f*wave,x);
    float lowest=1;
    for(int i=0;i<2;++i){
        const float s=i?-1.f:1.f,lift=std::max(0.f,s*weight);
        const V shoulder(s*.29f,1.48f,0),hip(s*.145f,.91f,0),ankle(s*.145f,.13f,0);
        const auto arm=pivot(pivot(bones[Body],shoulder,s*.29f,z),shoulder,.4f*s*wave,x);
        bones[ArmX+2*i]=arm;
        bones[ForearmX+2*i]=pivot(arm,{s*.34f,1.16f,0},-.65f,x);
        const float pitch=-.12f-.32f*s*wave-.38f*lift,knee=.24f+.8f*lift;
        const auto thigh=pivot(glm::mat4(1),hip,pitch,x);
        const auto shin=pivot(thigh,{s*.145f,.49f,0},knee,x);
        bones[ThighX+2*i]=thigh;
        bones[ShinX+2*i]=shin;
        bones[BootX+i]=pivot(shin,ankle,-pitch-knee,x);
        lowest=std::min(lowest,(shin*glm::vec4(ankle,1)).y);
    }
    // Keep the supporting boot on the surface while its partner swings forward.
    for(auto& bone:bones)bone[3]+=glm::vec4(-.048f*weight,.13f-lowest,0,0);
    return bones;
}

void Astronaut::AddInfant(unsigned form,const glm::mat4& transform,bool seated,float gait){
    if(!Prepare())return;
    auto bones=seated?SeatedSuit::Pose(0,true):InfantStride(gait);
    const auto size=glm::scale(glm::mat4(1),glm::vec3(.245f));
    const auto fit=seated?glm::translate(size,glm::vec3(0,-.86f,-.18f)):size;
    for(auto& bone:bones)bone=fit*bone;
    const auto suit=form==Hybrid::babyBoy?AstronautMesh::Style::Boy:AstronautMesh::Style::Girl;
    visitors.push_back({transform,bones,false,{},false,unsigned(suit)});
}

void Astronaut::AddHybrid(unsigned form,const glm::mat4& feet,float gait){
    // Keep human IDs out of the mesh slots reserved for bike variants.
    if(!form || form>Hybrid::formCount)return;
    const float size=form>Hybrid::speciesCount?1.f:.72f;
    QueueMesh(unsigned(Fleet::models.size())+form-1,glm::scale(feet,glm::vec3(size)),0,1,nullptr,{},0,gait);
}

void Astronaut::AddCompanion(unsigned companion,const glm::mat4& mount){
    if(Hybrid::Human(companion))AddInfant(companion,mount,true,0);
    else AddHybrid(companion,glm::translate(mount,glm::vec3(0,-.175f,0)));
}

void Astronaut::ShowGroundCompanion(unsigned form,glm::vec3 feetRelative,glm::mat3 axes,float gait){
    if(!form || form>Hybrid::lastForm)return;
    auto feet=glm::translate(glm::mat4(1),feetRelative)*glm::mat4(axes);
    if(Hybrid::Human(form)){
        AddInfant(form,feet,false,gait);
        return;
    }
    AddHybrid(form,feet,gait);
}

void Astronaut::WearCompanion(unsigned companion,const glm::mat4& torso){
    const auto mount=glm::translate(torso,glm::vec3(.25f,1.56f,-.381f));
    AddCompanion(companion,glm::rotate(mount,2.76f,glm::vec3(0,1,0)));
}

void Astronaut::ShowCompanion(unsigned companion){
    if(companion && active && !helmetView)WearCompanion(companion,root*pose[AstronautMesh::Body]);
}

void Astronaut::QueueMesh(unsigned index,const glm::mat4& cameraRelativeMetres,float wear,float health,
                          const WheelRig::Poses* wheels,glm::vec3 up,float propMotion,float companionGait,float door){
    if(!Prepare())return;
    auto& mesh=EnsureMesh(index);
    if(mesh.count==mesh.instances.size())mesh.instances.emplace_back();
    auto& instance=mesh.instances[mesh.count++];
    instance={cameraRelativeMetres,glm::clamp(wear,0.f,1.f),glm::clamp(1.f-health,0.f,1.f)};
    instance.propMotion=propMotion*mesh.shellTravel;
    instance.companionGait=companionGait;
    instance.door=door;
    if(glm::dot(up,up)<1e-8f)up=glm::vec3(cameraRelativeMetres[1]);
    instance.up=glm::dot(up,up)>1e-8f?glm::normalize(up):glm::vec3(0,1,0);
    if(wheels && !mesh.sections[0].empty() && std::any_of(wheels->begin(),wheels->end(),[](auto p){
        return p.travel!=0 || p.angle!=0 || p.steer!=0;
    })){
        instance.wheels=int(wheelPoses.size());
        wheelPoses.push_back(*wheels);
    }
    ++parkedCount;
}

// An immutable pair of LODs per visible combination. Two players can
// hold the same model in the same frame with completely different looks.
void Astronaut::AddGear(int model,const glm::mat4& transform,GearMods::Set mask,float wear,float health,glm::vec3 up,float propMotion){
    mask=GearMods::Normalize(model,mask);
    if(mask==GearMods::Default(model)){
        QueueMesh(unsigned(model),transform,wear,health,nullptr,up,propMotion);
        return;
    }
    auto it=std::find_if(propLooks.begin(),propLooks.end(),[&](const auto& look){
        return look.model==model && look.mask==mask;
    });
    const unsigned index=unsigned(it-propLooks.begin());
    if(it==propLooks.end())propLooks.push_back({model,mask});
    QueueMesh(firstLook+index,transform,wear,health,nullptr,up,propMotion);
}

Astronaut::VehicleMesh& Astronaut::EnsureMesh(unsigned index){
    // All players deploying the same model share one immutable pair of LODs.
    const auto* look=index>=firstLook?&propLooks[index-firstLook]:nullptr;
    const auto* shared=index>=firstShared && index<firstLook?&sharedProps[index-firstShared]:nullptr;
    const bool serving=index>=firstServing && index<firstShared;
    const bool display=index>=firstDisplay && index<firstServing;
    const bool reader=index>=firstReader && index<firstDisplay;
    const bool bike=index>=riddenBikes && index<firstReader;
    const bool animal=index>=Fleet::models.size() && index<riddenBikes;
    const unsigned model=look?unsigned(look->model):bike?2+(index-riddenBikes)%2:index;
    if(index>=vehicleMeshes.size())vehicleMeshes.resize(std::max(Fleet::models.size(),size_t(index)+1));
    auto& mesh=vehicleMeshes[index];
    if(!mesh.vao){
        mesh.halfSize=serving?glm::vec3(.045f,.155f,.045f):display?glm::vec3(.155f,.215f,.055f):reader?glm::vec3(.11f,.15f,.045f):shared?shared->half:animal?glm::vec3(.16f,.2f,.15f):Fleet::models[model].halfSize;
        std::vector<AstronautMesh::Vertex> batch;
        auto generate=[&](bool detailed){
            const size_t lodStart=batch.size();
            Fleet::Builder builder{batch,detailed,&mesh.sections[detailed?0:1]};
            builder.section();
            if(serving)LuxuryMesh::Serve(builder,{},int(index-firstServing));
            else if(display)HatchDisplay::Append(builder,HatchDisplay::State(index-firstDisplay));
            else if(reader)CardScanner::Append(builder,index!=firstReader);
            else if(shared)SharedProp::Append(builder,*shared->asset);
            else if(look){
                const auto kind=PickupMesh::Kind(model-PickupMesh::first);
                const auto bind=PickupMesh::mount(kind);
                const auto start=batch.size();
                if(kind==PickupMesh::Kind::Butterfly)
                    PickupMesh::MeleeArt::Append(builder,kind,GearMods::SkinIndex(look->mask));
                else if(PickupMesh::Wardrobe::Supports(model))
                    PickupMesh::Wardrobe::Append(builder,kind,GearMods::Kit(model,look->mask));
                else{
                    PickupMesh::AppendEquipment(batch,kind,detailed);
                    for(int i=0;i<GearMods::rail;++i)if(GearMods::Installed(look->mask,i)){
                        const auto begin=batch.size();
                        GearArt::Append(builder,i,GearMods::Enabled(model,look->mask,i));
                        const auto mount=GearArt::Mount(model,i);
                        for(size_t j=begin;j<batch.size();++j){
                            batch[j].position=glm::vec3(mount*glm::vec4(batch[j].position,1));
                            batch[j].normal=glm::mat3(mount)*batch[j].normal;
                        }
                    }
                }
                for(size_t i=start;i<batch.size();++i){
                    batch[i].position=bind.rest()*batch[i].position+bind.origin;
                    batch[i].normal=bind.rest()*batch[i].normal;
                }
            }
            else if(animal){
                const auto form=unsigned(index-Fleet::models.size());
                HybridMesh::Build(builder,form%Hybrid::speciesCount,form>=Hybrid::speciesCount,
                                  detailed?&mesh.companionFur:nullptr);
            }
            else if(index==bootSupport){
                using namespace Fleet::Bike;
                builder.tube({0,0,0},{0,-.94f,0},.022f,alloy);
                builder.tube({0,0,0},{0,-.52f,0},.031f,graphite);
                builder.tube({0,-.48f,0},{0,-.54f,0},.033f,gold);
                builder.box({0,-.965f,0},{.055f,.035f,.069f},carbon,Fleet::Rubber,.009f);
            }
            else if(index>=bikeStands)Fleet::BikeStand(builder,model);
            else if(bike){
                if(model==2)Fleet::KestrelBody(builder);
                else Fleet::FluxBody(builder);
                Fleet::CompanionRack(builder,model);
                const bool junior=index>=juniorBikes;
                if(junior)Fleet::Bike::juniorKit(builder,model);
            }
            else Fleet::models[model].generate(builder);
            if(PickupMesh::IsItem(int(model)))PickupMesh::FinishArtwork(batch,lodStart,int(model));
            if(!animal)builder.finishSections();
            if(PickupMesh::Wardrobe::Supports(int(model))){
                // All three vertices carry the same joint tag. Stable grouping
                // preserves triangle winding and leaves idle items one draw.
                const auto split=std::stable_partition(batch.begin()+lodStart,batch.end(),
                    [](const auto& v){return v.joint==0;});
                mesh.shellStart[detailed?0:1]=int(split-batch.begin());
                mesh.shellTravel=PickupMesh::Wardrobe::Long(PickupMesh::Kind(model-PickupMesh::first))?.016f:.027f;
            }
        };
        generate(true);
        mesh.nearCount=int(batch.size());
        // Imported triangle lists have no alternate LOD. Reuse their VBO at every distance.
        if(!shared)generate(false);
        mesh.farCount=int(batch.size())-mesh.nearCount;
        mesh.bounds=Bounds::Fit(batch);
        mesh.bounds.extent.z+=mesh.shellTravel;
        if(!mesh.sections[0].empty())mesh.bounds.extent+=glm::vec3(animal?.075f:.24f);
        glGenVertexArrays(1,&mesh.vao);
        glGenBuffers(1,&mesh.vbo);
        glBindVertexArray(mesh.vao);
        glBindBuffer(GL_ARRAY_BUFFER,mesh.vbo);
        glBufferData(GL_ARRAY_BUFFER,batch.size()*sizeof(batch.front()),batch.data(),GL_STATIC_DRAW);
        BindMeshAttributes();
        glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
    }
    return mesh;
}

static constexpr char modelVertex[]=R"(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 albedo;
layout(location=3) in float surface;
layout(location=4) in vec3 bindPosition;
uniform vec3 eyeMotion;
uniform vec4 hairTurn;
uniform vec3 hairOffset;
uniform vec4 pelvisTurn;
uniform vec4 companionBend;
uniform mat4 viewProjection;
uniform mat4 bone;
out vec3 relativeMetres,N,tint,restPosition;
out float skinDepth;
flat out float finish;
flat out float rayShipNormal;
// Store the smooth world normal in the spare fourth component of the
// DXR position stream. Two 12-bit octahedral coordinates fit exactly.
float packShipNormal(vec3 n){
    vec2 uv=n.xy/max(dot(abs(n),vec3(1.)),1.e-12);
    if(n.z<0.)uv=(1.-abs(uv.yx))*(2.*step(vec2(0.),uv)-1.);
    vec2 bits=floor(clamp(uv*.5+.5,0.,1.)*4095.+.5);
    return bits.x+4096.*bits.y;
}
vec3 rotateVector(vec4 q,vec3 p){
    return p+2.*cross(q.xyz,cross(q.xyz,p)+q.w*p);
}
void main(){
    restPosition=position;
    N=normal;
    tint=albedo;
    // The fitted scalp shades like hair but must rotate with the skull.
    finish=surface==8.25?8.:surface;
    // The upper half of the skin tag remains reserved for eyelid motion.
    skinDepth=34.;
    if(surface>27. && surface<27.5){
        skinDepth=(surface-27.)*128.;
        finish=27.;
    }
    if(companionBend.w>0. && surface==4.){
        // Pin the companion's fabric to the pressure collar, pelvis and
        // pack. Rigid hardware and independently animated limbs are excluded.
        float y=(position.y-companionBend.w)/.042;
        float z=clamp((position.z+.048)/.076,0.,1.);
        float h=max(0.,1.-y*y), front=z*z*(3.-2.*z);
        vec3 gradient=vec3(0.,-4.*y*h*front/.042,6.*z*(1.-z)*h*h/.076);
        restPosition+=companionBend.xyz*(h*h*front);
        N-=gradient*(dot(N,companionBend.xyz)/(1.+dot(gradient,companionBend.xyz)));
    }else if(pelvisTurn.w>0. && position.y<1.18){
        // Match Pelvis::Apply on the rigid torso draw. The flexible seat
        // and upper trouser rows are already posed on the CPU.
        vec4 q=normalize(mix(pelvisTurn,vec4(0.,0.,0.,1.),smoothstep(.98,1.18,position.y)));
        vec3 pivot=vec3(0.,.91,0.);
        restPosition=pivot+rotateVector(q,position-pivot);
        N=rotateVector(q,normal);
    }else if(surface==8. && position.y<1.696 && hairTurn.w>0.){
        // Same shoulder anchoring as Appearance::HairAnchor in the editor.
        float t=1.-smoothstep(1.435,1.696,position.y);
        vec4 q=normalize(mix(vec4(0.,0.,0.,1.),hairTurn,t));
        vec3 pivot=vec3(0.,1.59,0.);
        vec3 d=rotateVector(q,position-pivot)+(t-1.)*hairOffset;
        vec3 p=rotateVector(vec4(-hairTurn.xyz,hairTurn.w),d);
        float shoulder=1.-smoothstep(-.085,-.025,p.y);
        float reach=1.-smoothstep(1.635,1.676,position.y);
        float r=length(p.xz/(vec2(.068,.069)+shoulder*vec2(.106,.059)));
        p.xz+=p.xz*reach*max(0.,1.-r)/max(.08,r);
        restPosition=pivot+rotateVector(hairTurn,p)+hairOffset;
        N=rotateVector(q,N);
    }else if(surface>=27.5 && surface<28.){
        // Decode AstronautMesh::Blink before flat interpolation.
        finish=27.;
        int bits=int((surface-27.5)*524288.);
        vec2 delta=vec2(bits/512-400,bits%512-256)/vec2(20000.,32000.);
        restPosition.yz+=eyeMotion.x*delta;
    }else if(surface==28.){
        // CrewFace stores the corneal offset in the normal's slope.
        // Leave the perimeter fixed so the eyes stay sealed at the lids.
        vec2 mm=15.*normal.xy/normal.z;
        float u=(mm.x*sign(position.x)-1.19)/16.8;
        float vertical=abs(mm.y-1.85*u)/max(.1,1.-u*u);
        float influence=(1.-smoothstep(.48,.84,abs(u)))*(1.-smoothstep(1.6,3.4,vertical));
        restPosition.xy+=eyeMotion.yz*influence;
        restPosition.z-=.00085*eyeMotion.x*influence;
    }
    relativeMetres=(bone*vec4(restPosition,1)).xyz;
    rayShipNormal=packShipNormal(mat3(bone)*N);
    // The dynamic seam stream replaces only position and normal. Keep
    // weave, stains, wetness and occlusion in the garment's bind space.
    restPosition=bindPosition;
    gl_Position=viewProjection*vec4(relativeMetres/149597870700.0,1);
})";

// DX12 links interpolants by register as well as semantic. Keep the full
// vertex signature even for the placement shader, which only reads a subset.
static constexpr char modelInputs[]=R"(
in vec3 relativeMetres,N,tint,restPosition;
in float skinDepth;
flat in float finish;
flat in float rayShipNormal;
)";

void Astronaut::AddSpawnPreview(int id,glm::vec3 relativeMetres,glm::mat3 axes,bool valid){
    preview.count=0;
    const int index=MeshIndex(id);
    if((id<0 ? !SpawnCatalog::IsShip(id) : index<0) || !Prepare())return;
    if(!previewProgram){
        const auto hologram=std::string("#version 330 core\n")+modelInputs+R"(
uniform mat4 bone;
uniform vec3 projectionColor;
uniform float sweep;
out vec4 color;
void main(){
    vec3 n=normalize(mat3(bone)*N);
    float facing=dot(n,normalize(-relativeMetres));
    // Retain two-sided panels, but keep the far side faint through the shell.
    float rim=pow(clamp(1.-abs(facing),0.,1.),2.);
    float band=sin(restPosition.y*1.6-sweep);
    float scan=smoothstep(.91,1.,band);
    float lines=step(4.,mod(gl_FragCoord.y,5.));
    float intensity=.52+.22*dot(n,bone[1].xyz)+.74*rim+.29*lines+.35*scan;
    float opacity=(.16+.34*rim+.18*lines+.09*scan)*(facing<0. ? .27 : 1.);
    color=vec4(projectionColor*intensity,opacity);
    gl_FragDepth=log2(1.0+length(relativeMetres)*(1e12/149597870700.0))/log2(1.0+20000.0*1e12);
})";
        previewProgram=compileShaderProgram(modelVertex,hologram.c_str());
        int linked=0;
        if(previewProgram)glGetProgramiv(previewProgram,GL_LINK_STATUS,&linked);
        if(!linked){
            if(previewProgram)glDeleteProgram(previewProgram);
            previewProgram=0;
            return;
        }
        const auto loc=[&](const char* name){return glGetUniformLocation(previewProgram,name);};
        previewUniform={loc("viewProjection"),loc("bone"),loc("projectionColor"),loc("sweep")};
    }
    const auto transform=glm::translate(glm::mat4(1),relativeMetres)*glm::mat4(axes);
    if(id>=0){
        const auto& mesh=EnsureMesh(unsigned(index));
        preview={transform,mesh.vao,0,mesh.nearCount,valid};
    }else{
        // Closed hull and doors only. The exterior LOD avoids projecting the cabin through the walls.
        const auto variant=SpawnCatalog::Variant(id);
        const auto& hull=id==SpawnCatalog::Carrier?farModel.carrier:id==SpawnCatalog::Fighter?farModel.fighter:
                         variant?farModel.variants[variant-1]:farModel.explorer;
        preview={transform,vao,hull.glassStart,hull.ramp-hull.glassStart,valid};
    }
}

void Astronaut::DrawPreview(const glm::mat4& vp) const {
    int src,dst,srcA,dstA;
    GLboolean write;
    glGetIntegerv(GL_BLEND_SRC_RGB,&src);glGetIntegerv(GL_BLEND_DST_RGB,&dst);
    glGetIntegerv(GL_BLEND_SRC_ALPHA,&srcA);glGetIntegerv(GL_BLEND_DST_ALPHA,&dstA);
    glGetBooleanv(GL_DEPTH_WRITEMASK,&write);
    glDepthMask(GL_FALSE);glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);
    glUseProgram(previewProgram);glBindVertexArray(preview.vao);
    glUniformMatrix4fv(previewUniform.viewProjection,1,GL_FALSE,glm::value_ptr(vp));
    glUniformMatrix4fv(previewUniform.bone,1,GL_FALSE,glm::value_ptr(preview.transform));
    const auto tint=preview.valid?glm::vec3(.035f,1.2f,1.75f):glm::vec3(1.9f,.10f,.045f);
    glUniform3fv(previewUniform.projectionColor,1,glm::value_ptr(tint));
    glUniform1f(previewUniform.sweep,float(std::fmod(glfwGetTime()*2.,6.28318530718)));
    glDrawArrays(GL_TRIANGLES,preview.first,preview.count);
    glDepthMask(write);glBlendFuncSeparate(src,dst,srcA,dstA);glDisable(GL_BLEND);
    glUseProgram(program);
}

// Pack once per outfit. No extra vertex attribute or per-frame anatomical
// tests. Keep the original CPU knee/hip blend tags for the animation rig.
static void PackSkin(std::vector<AstronautMesh::Vertex>& vertices,unsigned form,const Appearance::Look& look){
    using namespace AstronautMesh;
    const auto skin=CrewSkin(form==unsigned(Style::Woman),look);
    for(auto& v:vertices){
        const bool bareLeg=(v.material==TrouserKnee || v.material==float(Fabric)+.125f) &&
            v.joint>=float(ThighX) && v.joint<=float(ShinNegX) && v.color==skin;
        if(v.material==27.f || bareLeg)
            v.material=27.f+SkinScattering::Thickness(v.position)/128.f;
    }
}

bool Astronaut::PackSuit(SuitRanges& range,AstronautMesh::Mesh mesh,unsigned type,bool detailed,
                         const Appearance::Look& look,std::vector<AstronautMesh::Vertex>& batch,
                         std::vector<unsigned>& indices){
    const bool adult=type==unsigned(AstronautMesh::Style::Man) || type==unsigned(AstronautMesh::Style::Woman);
    auto& starts=range.joints;
    starts.fill(0);
    starts.front()=int(indices.size());
    if(mesh.indices.empty())return false;
    std::array<glm::vec3,AstronautMesh::JointCount> low{},high{};
    for(unsigned i:mesh.indices){
        const auto& vertex=mesh.vertices[i];
        const int joint=int(vertex.joint);
        if(joint<0 || joint>=AstronautMesh::JointCount)return false;
        if(!starts[joint+1])low[joint]=high[joint]=vertex.position;
        low[joint]=glm::min(low[joint],vertex.position);
        high[joint]=glm::max(high[joint],vertex.position);
        ++starts[joint+1];
    }
    for(int j=0;j<AstronautMesh::JointCount;++j){
        range.bounds[j]={(high[j]+low[j])*.5f,(high[j]-low[j])*.5f+glm::vec3(.001f)};
        starts[j+1]+=starts[j];
    }
    auto cursor=starts;
    indices.resize(starts.back());
    const unsigned base=static_cast<unsigned>(batch.size());
    for(unsigned i:mesh.indices)indices[cursor[int(mesh.vertices[i].joint)]++]=base+i;
    PackSkin(mesh.vertices,type,look);
    batch.insert(batch.end(),mesh.vertices.begin(),mesh.vertices.end());
    auto& sleeves=range.sleeveEnd;
    for(int i=0;i<2;++i)
        sleeves[i]=starts[AstronautMesh::ForearmX+2*i]+int(mesh.sleeveCount[i]);
    if(adult && !look[Appearance::Mode]){
        auto& sign=range.signGloves;
        for(int side=0;side<2;++side){
            sign[side]=int(indices.size());
            const int arm=AstronautMesh::ForearmX+2*side;
            for(int n=starts[arm];n<sleeves[side];++n)indices.push_back(indices[n]);
            Fleet::Builder glove{batch,false};
            const unsigned first=unsigned(batch.size());
            SignGlove(glove,side);
            auto& bounds=range.bounds[arm];
            for(unsigned n=first;n<batch.size();++n){
                indices.push_back(n);
                bounds.extent=glm::max(bounds.extent,glm::abs(batch[n].position-bounds.center));
            }
        }
        sign[2]=int(indices.size());
        auto& parts=range.parts;
        for(unsigned p=unsigned(AstronautMesh::Part::Glazing);p<unsigned(AstronautMesh::Part::Count);++p){
            auto item=AstronautMesh::Wearable(detailed,AstronautMesh::Style(type),AstronautMesh::Part(p),look);
            parts[p]=int(indices.size());
            for(unsigned i:item.indices)indices.push_back(unsigned(batch.size())+i);
            for(const auto& vertex:item.vertices){
                auto& bounds=range.bounds[int(vertex.joint)];
                bounds.extent=glm::max(bounds.extent,glm::abs(vertex.position-bounds.center));
            }
            batch.insert(batch.end(),item.vertices.begin(),item.vertices.end());
        }
        parts.back()=int(indices.size());
    }
    return true;
}

void Astronaut::DressedSuit::Release(){
    if(vao)glDeleteVertexArrays(1,&vao);
    if(seamVao)glDeleteVertexArrays(1,&seamVao);
    if(seamBase)glDeleteBuffers(1,&seamBase);
    if(seamElements)glDeleteBuffers(1,&seamElements);
    if(ebo)glDeleteBuffers(1,&ebo);
    if(vbo)glDeleteBuffers(1,&vbo);
    *this={};
}

const Astronaut::DressedSuit* Astronaut::Outfit(unsigned form,unsigned cut,bool detailed,
                                               const Appearance::Look& choice)const{
    if(form>1 || choice==Appearance::Look{} || !choice.Valid())return nullptr;
    // The close mesh only distinguishes the uncovered bun. Far meshes
    // include the silhouette of the cut once simulated strands fade out.
    if(!choice[Appearance::Mode] || detailed)
        cut=choice[Appearance::Mode] && form==1 && !Appearance::FullHat(choice) && cut==0?0:1;
    for(auto& suit:dressed)if(suit.style==form && suit.cut==cut && suit.detailed==detailed && suit.look==choice){
        suit.lastUse=++suitUse;return &suit;
    }
    auto& suit=dressed.size()<2*(Multiplayer::MaxPlayers+2)?dressed.emplace_back():
        *std::min_element(dressed.begin(),dressed.end(),[](const auto& a,const auto& b){return a.lastUse<b.lastUse;});
    suit.Release();
    const auto style=AstronautMesh::Style(form);
    auto mesh=Appearance::Dressed(detailed,style,cut,choice);
    const bool responsive=detailed && choice[Appearance::Mode];
    std::vector<SoftTissue::Fit> tissue;
    if(responsive){
        tissue.reserve(mesh.vertices.size());
        for(const auto& v:mesh.vertices)tissue.push_back(SoftTissue::Bind(v));
    }
    // Never sort the three corners of a triangle into different draw calls.
    // Share the flexible corners across triangles. Only unique vertices
    // need to be skinned and streamed each frame, even at a dense bend.
    std::vector<unsigned> remap(mesh.vertices.size(),~0u),seamIndices,neckIndices;
    auto seamIndex=[&](unsigned i){
        if(remap[i]==~0u){
            remap[i]=unsigned(suit.seams.size());
            const auto& vertex=mesh.vertices[i];
            suit.seams.push_back(vertex);
            if(responsive)suit.tissueFit.push_back(tissue[i]);
            const auto& digits=mesh.digits[int(vertex.joint)==AstronautMesh::ForearmNegX];
            suit.digits.push_back(digits.At(i,detailed));
        }
        seamIndices.push_back(remap[i]);
    };
    size_t dst=0;
    for(size_t n=0;n<mesh.indices.size();n+=3){
        auto a=mesh.indices[n],b=mesh.indices[n+1],c=mesh.indices[n+2];
        const auto bends=[](const auto& v){
            return Appearance::NeckRig::Bends(v) || Appearance::HandGrip::Affects(v);
        };
        const bool soft=responsive && (tissue[a].weight || tissue[b].weight || tissue[c].weight);
        const bool flexible=soft || (choice[Appearance::Mode] && (bends(mesh.vertices[a]) ||
            bends(mesh.vertices[b]) || bends(mesh.vertices[c])));
        if(flexible || mesh.vertices[a].joint!=mesh.vertices[b].joint || mesh.vertices[b].joint!=mesh.vertices[c].joint){
            if(mesh.vertices[a].joint==float(AstronautMesh::Head) && mesh.vertices[b].joint==float(AstronautMesh::Head) &&
               mesh.vertices[c].joint==float(AstronautMesh::Head))
                neckIndices.insert(neckIndices.end(),{a,b,c});
            else for(auto i:{a,b,c})seamIndex(i);
        }else for(auto i:{a,b,c})mesh.indices[dst++]=i;
    }
    suit.bodyCount=int(seamIndices.size());
    suit.bodyVertices=suit.seams.size();
    for(auto i:neckIndices)seamIndex(i);
    mesh.indices.resize(dst);
    std::vector<AstronautMesh::Vertex> vertices;
    std::vector<unsigned> elements;
    if(!PackSuit(suit.ranges,std::move(mesh),form,detailed,choice,vertices,elements))return nullptr;
    suit.style=form;suit.look=choice;suit.cut=cut;suit.detailed=detailed;suit.lastUse=++suitUse;
    int previous=0;
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&previous);
    if(!seamIndices.empty()){
        glGenVertexArrays(1,&suit.seamVao);glBindVertexArray(suit.seamVao);
        glGenBuffers(1,&suit.seamBase);glBindBuffer(GL_ARRAY_BUFFER,suit.seamBase);
        auto seamVertices=suit.seams;
        PackSkin(seamVertices,form,choice);
        glBufferData(GL_ARRAY_BUFFER,seamVertices.size()*sizeof(seamVertices.front()),seamVertices.data(),GL_STATIC_DRAW);
        BindMeshAttributes();
        if(!seamMotion)glGenBuffers(1,&seamMotion);
        glBindBuffer(GL_ARRAY_BUFFER,seamMotion);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(SeamMotion),nullptr);
        glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(SeamMotion),reinterpret_cast<void*>(offsetof(SeamMotion,normal)));
        suit.seamCount=int(seamIndices.size());
        glGenBuffers(1,&suit.seamElements);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,suit.seamElements);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,seamIndices.size()*sizeof(unsigned),seamIndices.data(),GL_STATIC_DRAW);
    }
    glGenVertexArrays(1,&suit.vao);glBindVertexArray(suit.vao);
    glGenBuffers(1,&suit.vbo);glBindBuffer(GL_ARRAY_BUFFER,suit.vbo);
    glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(vertices.front()),vertices.data(),GL_STATIC_DRAW);
    glGenBuffers(1,&suit.ebo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,suit.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,elements.size()*sizeof(unsigned),elements.data(),GL_STATIC_DRAW);
    BindMeshAttributes();
    glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,previous);
    return &suit;
}


bool Astronaut::Prepare(){
    if(program)return true;
    FleetArt::crewPath=PlanetTerrain::AssetPath("assets/fleet/crew.bin");
    FleetArt::Load(PlanetTerrain::AssetPath("assets/fleet/finish.bin"));
    // Bake the fixed wing outlet into the shader once. The thrust channel
    // already drives the core, plume and reflected light on both sides.
    const auto wingDrive=std::format("const vec4 vigilDrive=vec4({:.6f},{:.6f},{:.6f},{:.6f});\n",
        VigilWing::driveX,VigilWing::driveY,VigilWing::driveZ,VigilWing::driveRadius);
    const std::string fragment=std::string("#version 330 core\n")+SurfaceMaterial::GLSL+HullFinish::glsl+ShipProbe::glsl+SkinScattering::GLSL+
        ShipLighting::lamp+wingDrive+ShipLighting::fleet+LuxuryMesh::finishes+modelInputs+R"(
uniform bool skinScattering;
uniform vec3 light,radial;
uniform float enginePower,liftPower,projectionSide,spaTime;
uniform vec4 reentryFlow;
uniform vec3 burnPositive,burnNegative;
uniform bool headlamp;
uniform bool shipModel;
uniform mat4 pressureFrame;
uniform bool wayfarer;
uniform vec3 vehicleSize;
uniform vec2 vehicleWearDamage;
uniform vec4 suitBlood,suitWater,suitMud,suitSnow;
uniform float decayWear;
uniform bool exposedHair;
uniform vec4 visorLight;
uniform mat4 fittingFrame;
uniform int portGuide;
uniform int suitPaint;
uniform mat4 bone;
uniform sampler2D wovenNormal;
uniform sampler2D spaVideo;
uniform vec4 spaScreen;
layout(location=0) out vec4 color;
layout(location=1) out vec4 rayNormal;

// Project in bind space so the cloth pattern stays attached to the
// individual limbs. Blend surface gradients instead of three unit normals.
vec3 fabricNormal(vec3 n,out float visibility){
    // 16 yarns per repeat, about 3 mm apart. Mips integrate the weave at distance.
    vec3 p=restPosition*21.0;
    vec3 w=n*n;
    w=w*w*w;
    w/=dot(w,vec3(1));
    vec4 a=texture(wovenNormal,p.zy);
    vec4 b=texture(wovenNormal,p.xz);
    vec4 c=texture(wovenNormal,p.xy);
    visibility=dot(w,vec3(a.a,b.a,c.a));
    vec2 dx=(2.*a.xy-1.)/max(.35,2.*a.z-1.);
    vec2 dy=(2.*b.xy-1.)/max(.35,2.*b.z-1.);
    vec2 dz=(2.*c.xy-1.)/max(.35,2.*c.z-1.);
    vec3 g=w.x*vec3(0,dx.y,dx.x)+w.y*vec3(dy.x,0,dy.y)+w.z*vec3(dz,0);
    return normalize(n+.62*(g-n*dot(n,g)));
}
// Interpolate the four immersion bands in bind space. The stain follows
// the limb through an IK reach and never slides with the world or camera.
float exposureAt(vec4 levels,float height){
    float a=mix(levels.x,levels.y,smoothstep(.22,.72,height));
    a=mix(a,levels.z,smoothstep(.72,1.20,height));
    return mix(a,levels.w,smoothstep(1.20,1.72,height));
}
float suitDrops(vec2 uv,float density){
    vec3 h=fract(floor(uv).xyx*vec3(.1031,.1030,.0973));
    h+=dot(h,h.yzx+33.33);
    h=fract((h.xxy+h.yzz)*h.zyx);
    vec2 d=fract(uv)-.5-(h.xy-.5)*.32;
    d.x+=.22*d.y*(h.z-.5);
    float radius=.06+.26*h.z*h.z;
    float aa=max(.014,.48*length(fwidth(uv)));
    return (1.-smoothstep(radius-aa,radius+aa,length(d)))*
        smoothstep(1.-density-.12,1.-density,h.z)*(1.-smoothstep(.15,.58,aa));
}
void coatSuit(inout vec3 base,inout float roughness,inout float metallic,inout float f0,
              inout vec3 ambient,vec3 n,vec3 v,float sun){
    vec3 p=restPosition;
    bool hair=finish==8.;
    float wet=hair?suitWater.w:exposureAt(suitWater,p.y);
    float stain=hair?0.:exposureAt(suitBlood,p.y);
    float soil=hair?0.:exposureAt(suitMud,p.y);
    float frost=hair?suitSnow.w:exposureAt(suitSnow,p.y);
    vec2 uv=vec2(p.x+.63*p.z,p.y-.32*p.z+.12*p.x);
    if(wet>0.){
        float beads=suitDrops(uv*vec2(98.,67.),.28+.35*wet);
        float patches=sin(uv.x*49.+sin(uv.y*37.))*sin(uv.y*32.+uv.x*13.);
        float coat=clamp(wet+wet*(1.-wet)*(.63*patches+.76*beads),0.,1.);
        base*=1.-coat*(finish>3.5?.51:.23);
        roughness=mix(roughness,.28-.16*beads,coat);
        f0=mix(f0,.038+.033*beads,coat);
        float horizon=smoothstep(-.18,.37,dot(reflect(-v,n),radial));
        ambient+=sun*coat*horizon*vec3(.10,.17,.27);
    }
    if(soil>0.){
        // Caked boot edges give way to scattered fan-shaped splashes.
        vec2 trail=uv+vec2(.018*sin(42.*uv.y),.011*sin(85.*uv.x));
        float cake=1.-smoothstep(.09,.36,p.y+.053*sin(51.*p.x+36.*p.z));
        float clods=suitDrops(trail*vec2(13.,8.)+4.7,.94);
        float spray=suitDrops(uv*vec2(74.,59.)+1.3,.76);
        float film=clamp(soil*(.19+cake+.94*clods+.72*spray),0.,1.);
        vec3 earth=mix(vec3(.23,.128,.057),vec3(.084,.046,.019),wet);
        base=mix(base,earth*(.84+.25*spray),film);
        metallic*=1.-film;
        roughness=mix(roughness,.93-.49*wet,film);
    }
    if(stain>0.){
        // Larger daubs on gloves and chest, finer mist at the margins.
        float cuffs=smoothstep(.21,.32,abs(p.x))*(1.-smoothstep(1.,1.35,p.y));
        float front=smoothstep(-.21,.12,p.z);
        float amount=stain*max(.28+.72*front,cuffs);
        vec2 splash=uv+vec2(.009*sin(64.*uv.y),.006*sin(80.*uv.x));
        float paint=suitDrops(splash*vec2(9.,6.),.62*amount);
        float mist=suitDrops(uv*vec2(34.,27.)+9.3,.44*amount);
        float film=clamp((paint+.81*mist)*amount*1.38,0.,1.);
        vec3 red=mix(vec3(.18,.008,.012),vec3(.56,.019,.024),.7*stain+.3*mist);
        base=mix(base,red,film);
        metallic*=1.-film;
        f0=mix(f0,.028,film);
        roughness=mix(roughness,.68-.34*max(stain,wet),film);
    }
    if(frost>0.){
        // A dusting catches first on shoulders, boot tops and helmet crown.
        // The mottled boundary is fixed to the cloth as limbs turn.
        float facing=dot(n,radial);
        float flecks=suitDrops(uv*vec2(96.,84.)+5.2,.75);
        float drifts=sin(uv.x*77.+sin(uv.y*101.))*sin(uv.y*53.-uv.x*29.);
        float edge=facing+.17*drifts+.24*flecks+.72*frost;
        float powder=smoothstep(.58,.95,edge)*min(1.,1.8*frost);
        vec3 ice=mix(vec3(.68,.79,.88),vec3(.98,.99,1.),.5+.24*drifts+.23*flecks);
        base=mix(base,ice,powder);
        metallic*=1.-powder;
        f0=mix(f0,.028,powder);
        roughness=mix(roughness,.88-.17*flecks,powder);
    }
}
// Project a nearby round volume onto the visible hemisphere. The closest
// point on each bind-space axis gives a soft capsule approximation.
float blocked(vec3 delta,float radius,vec3 normal){
    float inv=inversesqrt(max(dot(delta,delta),.00001));
    float reach=min(1.,radius*inv);
    return reach*reach*clamp(dot(delta,normal)*inv+.22*reach,0.,1.);
}
float ambientVisibility(vec3 p,vec3 n){
    if(p.x<0.){p.x=-p.x;n.x=-n.x;}
    float shade;
    if(vehicleSize.y>0.){
        vec3 body=vec3(0.,.9*vehicleSize.y,clamp(p.z,-.61*vehicleSize.z,.61*vehicleSize.z));
        shade=blocked(body-p,.71*min(vehicleSize.x,vehicleSize.y),n)
              +(1.-smoothstep(.0,.5*vehicleSize.y,p.y))*(.64-.34*n.y);
    }else if(shipModel){
        // Cabin corners, the fuselage and the nacelle nearest this side.
        float z=clamp(p.z,-4.4,2.45);
        shade=blocked(vec3(0.,.08,z)-p,1.22,n);
        if(!wayfarer)shade+=blocked(vec3(fixtureThrust.z,.03,clamp(p.z,-4.65,1.68))-p,1.,n);
        if(finish>5.5 && finish<6.5){
            vec2 edge=abs(vec2(p.x-1.50,abs(p.y-.275)-1.30));
            shade+=.55*(1.-smoothstep(.04,.41,length(edge)));
        }
    }else{
        float y=clamp(p.y,.99,1.40);
        shade=blocked(vec3(0.,y,0.)-p,.21,n)
             +blocked(vec3(0.,1.755,0.)-p,.175,n)
             +blocked(vec3(.30,clamp(p.y,1.13,1.48),0.)-p,.105,n)
             +blocked(vec3(0.,clamp(p.y,1.13,1.46),-.26)-p,.16,n)
             +blocked(vec3(-.145,clamp(p.y,.13,.91),0.)-p,.108,n);
    }
    return 1.-min(.66,.49*shade);
}
)"+R"(
// The mesh has a solid pressure shell directly behind the glass. Trace
// the transmitted ray in helmet space instead of blending in that shell.
vec3 helmetInterior(vec3 v,vec3 n){
    vec3 p=restPosition-vec3(0.,1.755,0.);
    vec3 incident=normalize(transpose(mat3(bone))*(-v));
    vec3 ray=refract(incident,n,1./1.47);
    // Thin laminate, then air between the visor and the padded hood.
    p+=.006*ray;
    vec3 radii=vec3(.105,.139,.111);
    vec3 o=(p-vec3(0.,-.018,.009))/radii;
    vec3 d=incident/radii;
    float a=dot(d,d),b=dot(o,d);
    float disc=b*b-a*(dot(o,o)-1.);
    vec3 liner=vec3(.011,.019,.026);
    if(disc>0. && b<0.){
        vec3 q=o+d*((-b-sqrt(disc))/a);
        vec3 normal=normalize(q/radii);
        float edge=1.-max(0.,dot(normal,-incident));
        // Cold instrument light from the chin and the two side pads.
        float fill=max(0.,-normal.y+.24*normal.z);
        liner+=vec3(.032,.078,.105)*(fill+.85*edge);
        float seam=abs(length((q.xy-vec2(0.,.04))*vec2(1.12,1.28))-1.);
        liner+=vec3(.028,.048,.057)*(1.-smoothstep(.012,.065,seam));
    }
    // The seal is closer to the glass, so it moves against the hood
    // as the camera passes the helmet.
    vec3 seal=p+.026*incident;
    vec2 uv=abs((seal.xy+vec2(0.,.008))/vec2(.132,.104));
    float r=pow(dot(uv*uv,uv*uv),.25);
    float gasket=1.-smoothstep(.012,.042,abs(r-.94));
    float pads=smoothstep(.72,.93,uv.x)*(1.-smoothstep(.42,.69,uv.y));
    return liner*(1.-.68*smoothstep(.84,1.02,r))+
           vec3(.026,.047,.063)*gasket+vec3(.052,.11,.14)*pads;
}
void heatShield(vec3 p,vec3 n,inout vec3 base,inout float roughness,inout float metallic,inout vec3 emission){
    vec3 loss=max(n,vec3(0.))*burnPositive+max(-n,vec3(0.))*burnNegative;
    float ablation=clamp(loss.x+loss.y+loss.z,0.,1.);
    if(ablation<=0. && reentryFlow.w<=0.)return;
    float footprint=max(.001,length(fwidth(p)));
    float grain=sin(dot(p,vec3(7.,2.,3.))+sin(dot(p,vec3(2.,4.,9.))))*
                (1.-smoothstep(.04,.18,footprint));
    float charred=smoothstep(.015,.68,ablation*(1.+.34*grain));
    base=mix(base,base*vec3(.18,.12,.094)+vec3(.017,.011,.009),charred);
    roughness=mix(roughness,.94,charred);
    metallic*=1.-charred;
    if(reentryFlow.w>0.){
        // Travel is in world space so articulated leading edges see the
        // same flow as the hull. Only windward enamel and tiles get hot.
        vec3 flow=transpose(mat3(bone))*reentryFlow.xyz;
        flow*=inversesqrt(max(.000001,dot(flow,flow)));
        float facing=clamp(dot(n,flow),0.,1.);
        float curve=clamp(length(fwidth(n))/footprint,0.,1.);
        float exposure=smoothstep(.01,.32,facing)*(.46+.54*facing+.17*curve);
        // Keep streaks aligned to the slipstream. Fade their fine structure
        // and the temperature differences between panels at chase distance.
        vec3 crosswind=p-flow*dot(p,flow);
        float streak=sin(dot(crosswind,vec3(31.,57.,23.))+1.6*sin(dot(crosswind,vec3(8.,-18.,11.))));
        float mottling=.055*streak*(1.-smoothstep(.012,.046,footprint))+.04*grain;
        float heat=reentryFlow.w*min(1.,exposure)*(1.+mottling);
        float scorch=smoothstep(.03,.56,heat);
        base=mix(base,base*vec3(.38,.24,.18),scorch);
        roughness=mix(roughness,.91,scorch);
        metallic*=1.-scorch;
        emission+=vec3(1.9,.102,.006)*smoothstep(.12,.71,heat)
                 +vec3(2.6,1.22,.114)*smoothstep(.46,.92,heat)
                 +vec3(1.5,1.66,1.13)*smoothstep(.80,1.04,heat);
    }
}
void main(){
    if(shipModel && pressureFrame[3].w>.5){
        vec3 p=transpose(mat3(pressureFrame))*(relativeMetres-pressureFrame[3].xyz);
        // Match the pressure car shell. Cutting farther into either deck
        // leaves a slit in the walk plane when the pressure doors retract.
        if(abs(p.x)<.956 && p.y>-.02 && p.y<2.39 && p.z>1.57 && p.z<(p.y>.008?5.57:5.33))discard;
    }
    vec3 v=normalize(-relativeMetres),localNormal=normalize(N);
    // Sample before facing correction so both faces use the same grain.
    bool alloy=fleetHull && (finish==9. || finish==2. ||
        ((finish==12. || finish==23.) && abs(restPosition.x)>20.));
    vec2 grain=vec2(0.);
    if(alloy)grain=brushedAlloy(restPosition,localNormal);
    rayNormal=vec4(0.);
    if(dot(mat3(bone)*localNormal,v)<0.0)localNormal=-localNormal;
    // Only the projected grips use the emitter. Thin gaps in the scan
    // lines reveal the moving console behind the luminous silhouette.
    if(abs(projectionSide)>.5){
        float band=fract(restPosition.y*185.);
        float edge=pow(1.-clamp(dot(normalize(mat3(bone)*localNormal),v),0.,1.),2.);
        if(band<.25 && edge<.38 && finish!=3.)discard;
        vec3 hue=projectionSide>0.?vec3(1.,.36,.034):vec3(.036,.7,1.);
        float led=finish==3.?1.4:0.;
        color=vec4(hue*(.21+edge*2.2+.26*smoothstep(.55,.85,band)+led)+tint*.18,0.);
        gl_FragDepth=log2(1.0+length(relativeMetres)*(1e12/149597870700.0))/log2(1.0+20000.0*1e12);
        return;
    }
    if(shipModel && abs(finish-26.)<.5 && spaScreen.z>0.){
        vec2 uv=.5-(restPosition.xy-spaScreen.xy)*spaScreen.zw;
        vec3 video=textureLod(spaVideo,clamp(uv,vec2(0.),vec2(1.)),0.).rgb;
        color=vec4(pow(video,vec3(2.2))*1.22,1.);
        rayNormal=vec4(0.,0.,0.,-6.);
        gl_FragDepth=log2(1.0+length(relativeMetres)*(1e12/149597870700.0))/log2(1.0+20000.0*1e12);
        return;
    }
    float ao=ambientVisibility(restPosition,localNormal);
    float visibility=1.;
    if(finish>3.5 && finish<4.5)localNormal=fabricNormal(localNormal,visibility);
    vec3 n=normalize(mat3(bone)*localNormal);
    float sun=smoothstep(-.10,.13,dot(radial,light));
    vec3 hall;
    bool concourse=inConcourse(relativeMetres,hall);
    if(concourse)sun=0.;
    float sky=.5+.5*dot(n,radial);
    float rim=pow(1.-clamp(dot(n,v),0.,1.),5.);
    // Separate warm ground bounce from the blue sky. Occluded faces
    // receive less fill, leaving room for the key and nearby fixtures.
    vec3 ambient=vec3(.021,.029,.043)*(.56+sky)+sun*mix(vec3(.067,.047,.035),
                      vec3(.235,.31,.436),sky*sky);
    const vec3 sunlightColor=vec3(1.14,1.052,.931);
    float direct=sun;
    vec3 c;
    float opacity=0.;
    vec3 receiver,finishParams;
    float fixtureWeight;
    bool lens=!shipModel && finish==29.;
    if(lens || (finish>.5 && finish<1.5) || (finish>13.5 && finish<14.5)){
        // Pressure windows have their own pass. Keep the opaque-backed
        // lenses and adaptive helmet coatings on the character shader.
        vec3 ray=reflect(-v,n);
        // A directional sky/ground approximation for the curved visor.
        // The horizon and the tight solar reflection follow the viewer.
        float elevation=clamp(dot(ray,radial),-1.,1.);
        float haze=exp(-abs(elevation)*6.);
        vec3 ground=vec3(.12,.095,.077)+vec3(.23,.19,.13)*haze;
        vec3 skyLight=mix(vec3(1.35,1.24,1.12),vec3(.23,.42,.78),sqrt(max(0.,elevation)));
        vec3 environment=mix(ground,skyLight,smoothstep(-.034,.04,elevation));
        // The outer glass has IOR 1.47. The helmet's variable coating
        // progressively replaces the clear laminate with a gold reflector.
        float daylight=sun*(.34+.66*max(0.,dot(light,normalize(mat3(bone)[2]))));
        float lamp=shipModel?0.:visorLight.w/(visorLight.w+35.);
        float silver=shipModel?0.:smoothstep(.04,.66,daylight+lamp);
        vec3 reflectance=mix(vec3(.0362),tint*1.65,silver);
        if(!lens && finish>13.5){
            reflectance=vec3(.065,.085,.11);
            // Blue-tinted heat rejection film with a soft horizon band.
            environment*=.48+.52*smoothstep(-.32,.23,elevation);
            environment+=vec3(.22,.43,.66)*exp(-12.*abs(elevation-.12));
        }
        vec3 fresnel=pbrFresnel(reflectance,dot(n,v));
        float roughness=shipModel?.22:.19;
        // Use a specular-only lobe here. Transmission takes the diffuse
        // term's place, so no light should scatter off an opaque substrate.
        c=fresnel*(vec3(.024,.029,.04)+sun*environment)*ao;
        c+=sunlightColor*direct*pbrSpecular(roughness,reflectance,n,v,light);
        receiver=reflectance;
        finishParams=vec3(roughness,1.,.04);
        fixtureWeight=ao;
        if(shipModel)c+=(1.-fresnel)*tint*(.16+.68*sun)*ao;
        if(!shipModel){
            // Negative alpha distinguishes the visor from the water normals
            // sharing this target. Use the interpolated normal on both LODs.
            rayNormal=vec4(n,-mix(.025,.82,max(silver,rim)));
            if(silver<1. && !lens)c+=.84*(1.-silver)*(1.-fresnel)*helmetInterior(v,localNormal);
            if(lamp>0.)c+=lamp*(fresnel*environment*.65*ao+
                vec3(1.,.96,.86)*pbrSpecular(.26,reflectance,n,v,visorLight.xyz));
            if(lens){
                opacity=mix(.12,.91,max(.75*silver,rim));
                if(concourse)c+=fresnel*vec3(.21,.31,.41);
                c/=opacity;
                fixtureWeight/=opacity;
            }
        }
    }else{
        // Matte polymer is the default. Work on the material parameters
        // before lighting so sun, ambient and emission stay independent.
        vec3 base=tint,emission=vec3(0),panelReflection=vec3(0),scattered=vec3(0);
        float roughness=.68,metallic=0.,f0=.04;
        if(concourse && shipModel && finish>=30.){
            // Use the same azimuth and port order as HubDeck. Only the
            // inlaid markers carry these finishes, never the whole floor.
            int id=(int(floor(atan(hall.x,hall.z)*1.909859317+.5))+12)%12;
            bool full=(portGuide&(1<<id))!=0;
            bool selected=(portGuide>>12)==id+1;
            if(finish==30.){
                float wave=smoothstep(.57,1.,cos(2.06*length(hall.xz)-3.4*spaTime));
                emission=selected?vec3(1.,.55,.114)*(2.65+2.65*wave):tint*1.66;
            }else{
                bool lit=finish==31.?full:!full;
                emission=lit?tint*2.7:tint*.022;
            }
            base*=.014;
        }else if(!shipModel && finish>=27.){
            roughness=finish==27.?.53:.20;
            f0=finish==27.?.029:.025;
            // Soft, warm task lighting inside the helmet.
            ambient+=vec3(.21,.177,.148)*(.62+.38*localNormal.z);
            if(finish==27.){
                if(skinScattering && sun>0.)
                    scattered=sun*sunlightColor*skinResponse(skinDepth,base,n,v,light);
                // Lock fine pigment and roughness variation to the skin.
                // Fade it out when a pixel spans more than one pore.
                float nearSkin=1.-smoothstep(.00022,.00085,length(fwidth(restPosition)));
                vec3 h=fract(floor(restPosition*1380.)*vec3(.1031,.1030,.0973));
                h+=dot(h,h.yzx+33.33);
                float pore=(fract((h.x+h.y)*h.z)-.5)*nearSkin;
                roughness+=.12*pore;
                base*=1.+.082*pore;
            }
)"+R"(
        }else if(solenne>.5 && (finish>14.5 || abs(finish-6.)<.5)){
            vec3 cabinEye=normalize(transpose(mat3(bone))*v);
            bool grand=restPosition.y>20.40;
            bool residence=wayfarer && restPosition.y>8.17 && restPosition.y<11.7;
            float deck=residence?8.20:-1.05;
            if(wayfarer && abs(restPosition.x)<6.1 && restPosition.z> -10.8 && restPosition.z<2.1 &&
               restPosition.y>2.25 && restPosition.y<8.0)deck=restPosition.y>5.17?5.22:2.30;
            if(restPosition.y>12.6)deck=restPosition.y>16.5?16.55:12.65;
            vec3 room=restPosition+(grand?vec3(0,-20.45,6):vec3(0,-deck,0));
            base=salonSurface(tint,room,localNormal,cabinEye,finish,sun,
                              roughness,metallic,ao,direct,ambient);
            if(grand && abs(room.x)<11.6 && room.z> -8.3 && room.z<21.8 && room.y<=3.42){
                // Project the incoming ray to the first exterior wall. Only
                // the ribbon between sill and lintel admits direct daylight.
                vec3 l=transpose(mat3(bone))*light;
                float beam=room.z>8.52?11.6:7.2;
                vec2 t=(vec2(beam,l.z>0.?21.8:8.3)-sign(l.xz)*room.xz)/max(abs(l.xz),vec2(.00001));
                vec3 entry=room+l*min(t.x,t.y);
                if((room.z-8.52)*(entry.z-8.52)<0.){
                    beam=entry.z>8.52?11.6:7.2;
                    t.x=(beam-sign(l.x)*room.x)/max(.00001,abs(l.x));
                    entry=room+l*min(t.x,t.y);
                }
                // Intersect the same elliptical bow as GrandDeck::WindowZ.
                if(entry.z>15.5){
                    vec2 a=(room.xz-vec2(0.,15.5))/vec2(11.6,6.3),d=l.xz/vec2(11.6,6.3);
                    float ad=dot(a,d),dd=max(dot(d,d),1.e-12);
                    float farT=(sqrt(max(0.,ad*ad+dd*(1.-dot(a,a))))-ad)/dd;
                    entry=room+l*max(0.,farT);
                }
                float through=entry.z>8.52?smoothstep(.58,.65,entry.y)*(1.-smoothstep(2.99,3.06,entry.y)):
                    smoothstep(.8,.89,entry.y)*(1.-smoothstep(2.64,2.73,entry.y));
                float rib=entry.z>8.52?(entry.z>15.5?abs(abs(entry.x)-10.046):1.):
                    abs(fract((t.x<t.y?(entry.z+8.3)*7./16.82:entry.x/2.4)+.5)-.5)*2.4;
                through*=smoothstep(.045,.098,rib);
                if((room.z-8.52)*(entry.z-8.52)<0.){
                    vec3 arch=mix(room,entry,(8.52-room.z)/(entry.z-room.z));
                    if(abs(arch.x)+max(0.,arch.y-2.21)>1.59 || arch.y>2.61)through=0.;
                }
                // Opaque boardroom and bathroom partitions.
                if((room.x< -1.12 && room.z> -3.64 && room.z<4.10 && entry.x> -7.18) ||
                   (room.x>1.1 && room.z< -1.99 && entry.x<7.18 && entry.z> -8.28))through=0.;
                direct=sun*through;
                ambient+=vec3(.105,.115,.13)*sun*max(smoothstep(4.,7.,abs(room.x)),smoothstep(5.,8.,abs(room.z)));
                if(room.z>8.52){
                    // Projected chart light and the nearest ceiling cove.
                    vec3 chart=room-vec3(0.,1.,18.15);
                    float strip=min(abs(abs(room.x)-2.58),abs(abs(room.x)-8.12));
                    float dy=3.293-room.y;
                    float falloff=1./(1.+strip*strip+dy*dy);
                    ambient+=vec3(.025,.29,.45)/(1.+dot(chart,chart))+
                        (solenne>1.5?vec3(.21,.16,.39):vec3(.53,.45,.37))*falloff;
                    vec2 wing=vec2(abs(room.x)-4.5,room.z-14.6);
                    wing=vec2(.96*wing.x-.28*wing.y,.28*wing.x+.96*wing.y);
                    wing.y+=.072*min(wing.x*wing.x,2.25);
                    float desk=min(furnitureDistance2(room.xz-vec2(0.,14.6),vec2(1.12,.60)),
                        furnitureDistance2(wing,vec2(1.50,.60)));
                    float table=max(0.,length(chart.xz)-1.);
                    ao*=1.-.56*exp(-5.*(min(sqrt(desk),table)+abs(room.y)));
                }
            }
        }else if(finish>22.5){
            metallic=1.;roughness=.205;
        }else if(finish>21.5){
            roughness=.395;f0=.043;
            float pebble=sin(restPosition.x*634.+sin(restPosition.z*914.))*sin(restPosition.y*752.);
            roughness+=.075*pebble*(1.-smoothstep(.0008,.004,length(fwidth(restPosition))));
        }else if(finish>20.5){
            float rings=length(restPosition.xy+vec2(.009,.027)*sin(restPosition.z*8.));
            float grain=sin(rings*1360.+1.4*sin(170.*rings+restPosition.z*11.));
            grain*=1.-smoothstep(.0005,.0025,fwidth(rings));
            base*=1.+.143*grain;
            roughness=.55+.055*grain;f0=.034;
        }else if(finish>12.5){
            roughness=.91;f0=.028;
        }else if(finish>11.5){
            roughness=.245;metallic=.235;f0=.045;
            // Top-lit clear coat and dust accumulation along the sills.
            float dust=smoothstep(.18,.42,vehicleSize.y)*(1.-smoothstep(.06,.38,restPosition.y/max(.01,vehicleSize.y)));
            float facingSky=smoothstep(-.16,.55,dot(reflect(-v,n),radial));
            roughness+=.18*dust;
            base=mix(base,vec3(.25,.19,.13),.09*dust);
            ambient+=sun*vec3(.12,.16,.21)*facingSky*(1.-dust);
        }else if(finish>8.5){
            // The thermal layer stays diffuse. Alloy and enamel retain a
            // continuous specular lobe across the entire underlying mesh.
            roughness=finish>9.5?.88:.36;
            if(alloy){
                float high=max(base.r,max(base.g,base.b));
                float low=min(base.r,min(base.g,base.b));
                float silver=(1.-smoothstep(.07,.18,high-low))*smoothstep(.25,.73,high);
                base=mix(base,vec3(.90,.916,.94),.36*silver);
                metallic=mix(.86,.95,silver);
                roughness=mix(.28,.225,silver);
            }
        }else if(!shipModel && finish==8.){
            // Two-sided locks. The low, broad reflection comes from the
            // curved fibres, independent of suit paint and the lift lights.
            roughness=.44;
            f0=.025;
            float skyBand=dot(reflect(-v,n),mat3(bone)[1]);
            float sheen=exp(-15.*(skyBand-.45)*(skyBand-.45));
            base*=.87+.31*sheen+.21*rim;
        }else if(finish>7.5){
            base*=.06;roughness=.59;
            emission=(tint*2.8+vec3(.72,.89,1.))*liftPower;
        }else if(finish>6.5){
            base*=.09;roughness=.23;
            if(headlamp)emission=vec3(1.,.967,.905)*(4.+12.*max(0.,dot(v,mat3(bone)[2])));
        }else if(finish>5.5){
            float overhead=.5+.5*localNormal.y;
            ambient=mix(vec3(.046,.043,.045),vec3(.112,.141,.183),overhead);
            ambient+=sun*vec3(.059,.082,.126)*(.18+.82*overhead);
            direct*=.12;roughness=.53;
        }else if(finish>4.5){
            float radius=length(vec2(abs(restPosition.x)-fixtureThrust.z,restPosition.y-.03));
            if(fixtureType==8 && abs(restPosition.x)>.5*(fixtureThrust.z+vigilDrive.x))
                radius=length(vec2(abs(restPosition.x),restPosition.y)-vigilDrive.xy)*(.76/vigilDrive.w);
            base*=.08;roughness=.59;
            emission=(tint*1.55+vec3(.74,.94,1.)*exp(-radius*radius*11.)*5.)*enginePower;
        }else if(finish>3.5){
            roughness=.88;f0=.025;
        }else if(finish>2.5){
            base*=.04;roughness=.28;emission=2.*tint;
            if(finish==3.25){
                // A soft travelling sheen on the luminous inlay. Integer
                // cycles per hour keep the animation continuous at wrap.
                float wave=.5+.5*cos(dot(restPosition,vec3(21.,12.,7.))-spaTime*2.0943951);
                float glint=wave*wave*wave*wave;
                emission*=.74+.39*wave;
                emission+=vec3(.17,.24,.29)*glint*max(tint.r,max(tint.g,tint.b));
            }
        }else if(finish>1.5){
            roughness=vehicleSize.y>0.?.285:(shipModel?.30:.36);metallic=1.;
            float reflectedSky=.5+.5*dot(reflect(-v,n),radial);
            ambient=vec3(.024,.034,.049)+sun*mix(vec3(.14,.097,.068),vec3(.57,.74,.96),reflectedSky);
        }
)"+R"(
        if(alloy){
            roughness+=.135*grain.x;
            base*=1.+.07*grain.y;
        }
        // On the large ships the outer foils also use paint and polished
        // metal. Exclude the same finishes on seats and cabin fittings.
        if(shipModel && (finish==9. || finish==10. ||
           (abs(restPosition.x)>20. && (finish==12. || finish==23.))))
            heatShield(restPosition,localNormal,base,roughness,metallic,emission);
        if(!shipModel && suitPaint!=0 && (finish<2.5 || finish==4.)){
            int paint=suitPaint&3;
            if(paint!=0){
                vec3 cloth=paint==1?vec3(.88,.957,1.):paint==2?vec3(.86,.17,.046):vec3(.046,.44,.47);
                base=mix(base,cloth,smoothstep(.46,.73,min(tint.x,min(tint.y,tint.z)))*.86);
            }
            if(suitPaint>=4 && finish==2. && tint.r>.25 && tint.r<.7){
                base=vec3(.93,.56,.127);
                roughness=.24;
            }
        }
        bool hullPlate=shipModel && (finish==9. || finish==2. || ((finish==12. || finish==23.) && abs(restPosition.x)>20.));
        if(hullPlate && metallic>0. && !concourse){
            vec3 reflected=localReflection(relativeMetres,reflect(-v,n),radial,light,roughness);
            ambient=mix(ambient,reflected,metallic);
        }else if(vehicleSize.y>0. && metallic>0.){
            // A rough horizon reflection for the indirect specular lobe.
            // Directions are world-space, independent of the animated mount.
            vec3 r=reflect(-v,n);
            float h=dot(r,radial);
            float width=.035+.53*roughness*roughness;
            vec3 ground=mix(vec3(.038,.026,.022),vec3(.133,.093,.061),1.+min(0.,h));
            vec3 vault=mix(vec3(.51,.64,.85),vec3(.10,.212,.434),sqrt(max(0.,h)));
            vec3 indirect=mix(ground,vault,smoothstep(-width,width,h));
            float band=exp(-abs(h-.14)/width);
            float lightSide=.35+.65*max(0.,dot(r,light));
            indirect+=vec3(1.46,1.44,1.38)*band*lightSide;
            indirect+=vec3(.94,.89,.82)*pow(max(0.,dot(r,light)),16.)*(1.-roughness);
            // Brushed surfaces retain a subtle longitudinal grain up close.
            if(vehicleSize.y>0. && metallic>.9){
                float line=restPosition.y+.31*restPosition.x+.012*restPosition.z;
                float brushed=sin(3880.*line+sin(831.*line));
                float fade=1.-smoothstep(.00028,.00125,fwidth(line));
                roughness+=.028*brushed*fade;
                indirect*=1.+.07*brushed*fade;
            }
            ambient=mix(ambient,vec3(.021,.028,.039)+sun*indirect,metallic);
        }
        if(wayfarer && restPosition.y>8.17 && restPosition.y<11.7 && abs(restPosition.x)<(solenne>.5?11.55:9.05) &&
           restPosition.z>=-18. && restPosition.z<=(solenne>.5?106.:8.)){
            // Contact darkening under furniture and against the cabin lining.
            vec3 p=vec3(abs(restPosition.x),restPosition.y-8.2,restPosition.z);
            float edge=min(p.z+18.,7.*(1.-length(vec2(p.x/9.,max(0.,p.z-1.)/7.))));
            if(solenne>.5){
                float arc=length(vec2(p.x/11.5,max(0.,p.z-2.2)/8.4));
                edge=min(p.z+18.,8.4*(1.-arc));
                if(p.z>8.5){
                    float width=mix(2.97642,11.5,smoothstep(12.,22.,p.z));
                    float bow=length(vec2(p.x/11.5,max(0.,p.z-94.)/12.));
                    edge=max(edge,min(width-p.x,11.5*(1.-bow)));
                }
            }
            float toe=1.-smoothstep(.0,.36,p.y);
            float baseboard=1.-smoothstep(.0,.65,edge);
            if(toe>0.){
                // Compare squared distances, keeping each footprint intact.
                // Combining individual x/z minima cast shadows across aisles.
                float d2;
                if(p.z>=22. && p.z<94.){
                    // One pair of conversation groups every twelve metres.
                    vec2 bay=vec2(p.x,abs(mod(p.z-22.,12.)-6.));
                    d2=furnitureDistance2(bay-vec2(7.54,1.65),vec2(1.52,.445));
                    d2=min(d2,furnitureDistance2(bay-vec2(7.54,0.),vec2(.605,.27)));
                    float pot=max(length(bay-vec2(4.16,0.))-.445,0.);
                    d2=min(d2,pot*pot);
                }else if(p.z< -10.){
                    d2=furnitureDistance2(p.xz-vec2(4.86,-16.35),vec2(1.06,1.35));
                    d2=min(d2,furnitureDistance2(p.xz-vec2(4.695,-10.61),vec2(1.965,.36)));
                }else if(p.z< -5.5){
                    d2=furnitureDistance2(p.xz-vec2(4.55,-7.18),vec2(2.10,.47));
                    d2=min(d2,furnitureDistance2(p.xz-vec2(4.99,-9.46),vec2(2.54,.54)));
                }else{
                    d2=furnitureDistance2(p.xz-vec2(4.42,-3.65),vec2(2.21,.55));
                    d2=min(d2,furnitureDistance2(p.xz-vec2(6.10,-1.72),vec2(.53,1.375)));
                    d2=min(d2,furnitureDistance2(p.xz-vec2(3.67,2.02),vec2(1.625,.52)));
                }
                ao*=1.-toe*min(.66,.43*baseboard+.46*(1.-smoothstep(.0,.34,sqrt(d2))));
            }
            float windowLight=solenne>.5?max(smoothstep(5.,11.5,p.x),smoothstep(-4.,8.,p.z)):
                max(smoothstep(5.,9.,p.x),smoothstep(-6.,7.,p.z));
            vec3 warm=solenne>1.5?vec3(1.,.57,.40):vec3(1.,.76,.54);
            ambient=vec3(.18,.16,.14)+vec3(.20,.32,.44)*sun*windowLight;
            if(p.z< -10.){
                vec3 reading=vec3(abs(p.x-4.86)-1.592,p.y-1.07,p.z+17.32);
                float shelf=furnitureDistance2(p.xz-vec2(3.397,-10.61),vec2(.58,.36));
                ambient+=warm*(.29/(1.+4.*dot(reading,reading))+.18*exp(-6.*shelf));
            }
            direct*=.12+.25*windowLight;
        }
        if(vehicleSize.y>0. && max(vehicleWearDamage.x,vehicleWearDamage.y)>0.){
            // Paint chips stay fixed in model space as instances move and
            // change LOD. Fade narrow scratches before they alias.
            float damage=vehicleWearDamage.y,wear=max(vehicleWearDamage.x,damage);
            vec3 p=restPosition;
            vec2 uv=vec2(p.x+.67*p.z-.24*p.y,p.y+.23*p.x-.31*p.z);
            vec2 streaks=uv*vec2(7.,107.);
            float grain=fract(52.982*fract(dot(floor(streaks),vec2(.06711,.00584))));
            float chip=smoothstep(1.-max(.0001,.24*wear),1.,grain)*(1.-smoothstep(.32,1.3,fwidth(streaks.y)));
            float blotch=.5+.25*sin(13.*uv.x+sin(19.*uv.y))+.25*sin(24.*uv.y-3.*uv.x);
            float scorch=damage*smoothstep(.8-.66*damage,1.-.49*damage,blotch);
            base=mix(base,vec3(.38,.39,.37),chip);
            base=mix(base,vec3(.024,.016,.011),scorch)*(1.-.21*wear-.24*damage);
            roughness=mix(roughness,.87,clamp(.39*wear+scorch,0.,1.));
            metallic=mix(metallic,.72,chip)*(1.-scorch);
            emission*=1.-damage;
        }
        if(concourse){
            float h=dot(fixtureFrame[1].xyz,n)*.5+.5;
            ambient=mix(vec3(.096,.078,.067),vec3(.177,.239,.30),h);
            if(!shipModel && (finish==27. || finish==28. || finish==8.)){
                // The changing booth's two soft lights stay in the station
                // frame as the model turns. A little warm fill reaches the
                // shadow side of the cheeks and the underside of the chin.
                vec3 up=fixtureFrame[1].xyz;
                vec3 outward=mat3(fixtureFrame)*vec3(hall.x,0.,hall.z)/max(.01,length(hall.xz));
                vec3 crossAisle=cross(up,outward);
                vec3 key=normalize(outward+.58*up-.49*crossAisle);
                vec3 fill=normalize(-outward+.53*up-.39*crossAisle);
                float wrap=clamp(.28+.72*max(dot(n,key),dot(n,fill)),0.,1.);
                ambient+=vec3(.109,.082,.069)+wrap*vec3(.47,.385,.32)+rim*vec3(.21,.13,.084);
                if(skinScattering && finish==27.){
                    scattered=vec3(.83,.72,.62)*skinResponse(skinDepth,base,n,v,key)
                            +vec3(.52,.61,.68)*skinResponse(skinDepth,base,n,v,fill);
                }
                if(finish==28.){
                    // Resolve the panel reflection on each convex cornea.
                    // Widen and dim subpixel highlights at a distance.
                    vec3 r=reflect(-v,n);
                    float spread=clamp(.041*length(relativeMetres),.09,.42);
                    float offset=2.*max(0.,1.-max(dot(r,key),dot(r,fill)));
                    float spot=exp(-offset/(spread*spread))*.0081/(spread*spread);
                    panelReflection=vec3(1.25,1.42,1.56)*spot;
                }
            }
            if(metallic>.0){
                vec3 ray=transpose(mat3(fixtureFrame))*reflect(-v,n);
                float band=1.-smoothstep(.05,.12+.5*roughness,abs(ray.y-.32));
                ambient+=metallic*band*vec3(.51,.62,.76);
            }
            float edge=1.-smoothstep(.0,1.5,39.5-length(hall.xz));
            ao=1.-.26*edge*(1.-smoothstep(.0,.72,hall.y));
            if(shipModel && hall.y<.02 && h>.95){
                // Use the same sector spacing as the counters. Fade the
                // flooring joints below a pixel at shallow view angles.
                float r=length(hall.xz);
                float a=r>.001?atan(hall.x,hall.z):0.;
                float sector=floor(a*1.909859317+.5)*.523598776;
                vec2 dir=vec2(sin(sector),cos(sector));
                vec2 q=vec2(dot(hall.xz,dir.yx*vec2(1.,-1.)),dot(hall.xz,dir));
                vec2 foot=max(abs(q-vec2(0.,12.))-vec2(1.08,.76),vec2(0.));
                ao*=1.-.69*exp(-length(foot)*3.4);
                if(fittingFrame[3].w>0.){
                    // Camera-relative sole contact in the rotating deck frame.
                    vec3 delta=relativeMetres-fittingFrame[3].xyz;
                    vec2 boot=(transpose(mat3(fittingFrame))*delta).xz;
                    vec2 xy=vec2(abs(boot.x)-.145,boot.y-.055);
                    vec2 shadow=xy/vec2(.091,.187);
                    ao*=1.-.79*exp(-dot(shadow,shadow));
                    ao*=1.-.33*exp(-4.5*dot(delta,delta));
                }
                ao*=1.-.28*smoothstep(36.6,38.9,r);
                vec2 slab=hall.xz*vec2(.625,1.25);
                slab.x+=.5*mod(floor(slab.y),2.);
                vec2 seams=abs(fract(slab+.5)-.5);
                float joint=1.-smoothstep(.001,.005,min(seams.x,seams.y));
                joint*=1.-smoothstep(.002,.04,length(fwidth(restPosition.xz)));
                float grain=.5+.5*sin(2.7*slab.x+1.5*sin(3.6*slab.y));
                base*=.94+.06*grain-.44*joint;
                roughness=mix(.27+.047*grain,.78,joint);
            }
        }
        if(!shipModel && decayWear>0. && (finish<2.5 || finish==4. || finish==8. || finish==27. || finish==28.)){
            // Mottling follows the rest mesh as the limbs settle. Pressure
            // shells lose their gloss much more slowly than exposed fabric.
            vec3 q=restPosition*vec3(44.,35.,52.);
            float flecks=sin(q.x+sin(q.y*1.4))*sin(q.y+q.z)*cos(q.x*.7-q.z);
            float fade=smoothstep(0.,.98,decayWear+.16*flecks);
            float value=dot(base,vec3(.2126,.7152,.0722));
            if(finish==27. || finish==28.){
                vec3 pigment=mix(vec3(.63,.67,.45),vec3(.40,.32,.23),fade);
                base=mix(base,value*pigment,fade);
            }else{
                float dull=fade*(exposedHair?.83:.56);
                base=mix(base,value*vec3(.66,.60,.49),dull);
                base*=1.-.4*fade*smoothstep(-.2,.65,flecks);
            }
            roughness=mix(roughness,.93,fade*.85);
            f0*=1.-.46*fade;
        }
        if(!shipModel && dot(suitBlood+suitWater+suitMud+suitSnow,vec4(1))>0. &&
           (finish<2.5 || abs(finish-4.)<.5 || (finish==8. && exposedHair)))
            coatSuit(base,roughness,metallic,f0,ambient,n,v,sun);
        // DXR shares this target with water (>0) and visor coatings (-1..0).
        // Preserve the visible finish even when a whole deck is one draw.
        if(shipModel)rayNormal=vec4(base,dot(emission,emission)>.001?-6.:
                                      (metallic>.5?-4.:-2.)-roughness);
        // Finish the sunlight response before evaluating local fixtures. This
        // keeps the full material state out of the cabin lighting branches.
        c=emission+sunlightColor*direct*pbrDirect(base,roughness,metallic,f0,n,v,light);
        // In close quarters the specular environment is occluded too.
        // Keep illuminated marks, windows and the direct solar beam separate.
        ao*=mix(.68,1.,ao);
        c+=(ao*visibility)*(panelReflection+ambient*pbrAmbient(base,roughness,metallic,f0,n,v));
        c+=scattered*(ao*visibility*(1.-decayWear));
        receiver=base;
        finishParams=vec3(roughness,metallic,f0);
        fixtureWeight=ao*visibility;
    }
    // Keep one expansion of the ship lights in the translated pixel shader.
    // Two separate copies produce unstable shading on the DX12 software path.
    if(fixtureType!=0)c+=fixtureWeight*fleetLighting(relativeMetres,n,v,receiver,finishParams);
    color=vec4(c,opacity);
    gl_FragDepth=log2(1.0+length(relativeMetres)*(1e12/149597870700.0))/log2(1.0+20000.0*1e12);
})";
    program=compileShaderProgram(modelVertex,fragment.c_str());
    int linked=0;
    if(program)glGetProgramiv(program,GL_LINK_STATUS,&linked);
    if(!linked || !exhaust.Prepare() || !pulses.Prepare() || !glazingPass.Prepare() || !reflection.Prepare()){Release();return false;}
    hullProbe.Resolve(program);
    // All suit, crew, vehicle and cabin draws share the same linked program.
    const auto loc=[&](const char* name){return glGetUniformLocation(program,name);};
    drawUniform={loc("wovenNormal"),loc("viewProjection"),loc("light"),loc("radial"),loc("bone"),
        loc("solenne"),loc("spaTime"),loc("wayfarer"),loc("projectionSide"),loc("headlamp"),
        loc("visorLight"),loc("shipModel"),loc("pressureFrame"),loc("vehicleSize"),loc("fixtureType"),loc("fixtureFrame"),
        loc("fixtureThrust"),loc("fixtureGain"),loc("suitBlood"),loc("suitWater"),loc("suitMud"),loc("suitSnow"),loc("exposedHair"),loc("decayWear"),
        loc("vehicleWearDamage"),loc("enginePower"),loc("liftPower"),loc("spaVideo"),loc("spaScreen"),loc("suitPaint"),
        loc("fittingFrame"),loc("portGuide"),loc("eyeMotion"),loc("hairTurn"),loc("hairOffset"),loc("pelvisTurn"),
        loc("companionBend"),loc("reentryFlow"),loc("burnPositive"),loc("burnNegative"),loc("skinScattering"),
        loc("hullGrain"),loc("fleetHull")};
    weaveMap=CreateMaterialMap(WeaveTile(),weaveSize);
    hullMap=CreateMaterialMap(HullFinish::Tile(),HullFinish::size);
    using Vertex=AstronautMesh::Vertex;
    std::vector<Vertex> batch;
    // The two suit and fleet detail levels together use about 1.35M vertices.
    batch.reserve(1'400'000);
    std::vector<unsigned> indices;
    // Both tiers share one vertex/index allocation. Sort each suit by joint
    // once so a change of detail only selects different draw ranges.
    for(auto* model:{&closeModel,&farModel}){
        const bool detailed=model==&closeModel;
        for(unsigned type=0;type<model->suits.size();++type){
            const auto style=AstronautMesh::Style(type);
            if(!PackSuit(model->suits[type],AstronautMesh::BuildCrew(detailed,style),type,detailed,{},batch,indices)){
                Release();return false;
            }
            if(type<underlayers.size()){
                // Only the changing mirror needs the exposed base layer.
                // Keep one range per adult, without duplicating it across LODs.
                if(detailed){
                    auto& range=underlayers[type];
                    Appearance::Look baseLayer;
                    baseLayer[Appearance::Mode]=1;
                    auto inner=AstronautMesh::BuildUnderlayer(AstronautMesh::Style(type),&range.baseCount,baseLayer);
                    PackSkin(inner.vertices,type,baseLayer);
                    range.start=int(indices.size());
                    range.totalCount=int(inner.indices.size());
                    for(unsigned i:inner.indices)indices.push_back(unsigned(batch.size())+i);
                    batch.insert(batch.end(),inner.vertices.begin(),inner.vertices.end());
                }
            }
        }
        const auto gloves=AstronautMesh::BuildCompactGloves(false);
        model->compactGloves={int(indices.size()),int(gloves.indices.size()),Bounds::Fit(gloves.vertices)};
        for(auto index:gloves.indices)indices.push_back(unsigned(batch.size())+index);
        batch.insert(batch.end(),gloves.vertices.begin(),gloves.vertices.end());
        const auto fitHull=[&](ModelRanges::Hull& hull){
            // Put the few transparent triangles ahead of the opaque range
            // before indexing. Doors, ramps and the spawn preview retain
            // their original limits. Never include a moving part in a pane.
            hull.glassStart=hull.shipStart;
            std::vector<Vertex> panes;
            int seatShift=0;
            for(int i=hull.doors-3;i>=hull.shipStart;i-=3){
                if(i>=hull.rotorEnd && (i<hull.chairs || i>=hull.fridgeEnd) &&
                   batch[i].material==float(ExplorerMesh::Windscreen)){
                    panes.insert(panes.end(),batch.begin()+i,batch.begin()+i+3);
                    if(hull.fridgeEnd && i>=hull.fridgeEnd)seatShift+=3;
                }else if(!panes.empty()){
                    std::copy_n(batch.begin()+i,3,batch.begin()+i+panes.size());
                }
            }
            std::copy(panes.begin(),panes.end(),batch.begin()+hull.glassStart);
            if(!panes.empty())hull.glassBounds=Bounds::Fit(panes);
            hull.shipStart+=int(panes.size());
            if(hull.rotorEnd)hull.rotorEnd+=int(panes.size());
            hull.chairs+=seatShift;hull.chairEnd+=seatShift;hull.fridgeEnd+=seatShift;
            // Include closed doors. Moving parts get their own transforms.
            hull.fixedBounds=Bounds::Fit({batch.data()+hull.shipStart,size_t(hull.ramp-hull.shipStart)});
        };
        ShipLandingGear::Parts gear;
        const auto storeGear=[&](ModelRanges::Hull& hull){
            // Keep the rigid moving ranges outside the indexed yacht batch.
            for(int i=0;i<ShipLandingGear::Count;++i){
                hull.gear[i]=int(batch.size());
                batch.insert(batch.end(),gear[i].begin(),gear[i].end());
                gear[i].clear();
            }
            hull.gear.back()=int(batch.size());
            hull.gearBounds=Bounds::Fit({batch.data()+hull.gear.front(),size_t(hull.gear.back()-hull.gear.front())});
            // All legs swing inboard, rising at most 1.4 m above deployment.
            hull.gearBounds.center.y+=.7f;
            hull.gearBounds.extent.y+=.7f;
        };
        auto append=[&](ModelRanges::Hull& hull,auto generate,unsigned variant=0){
            hull.shipStart=int(batch.size());
            generate(batch,hull.doors,hull.ramp,detailed);
            if(ShipDocking::Bottom(false,variant) || variant==Multiplayer::EnduranceHull)
                DockingPort::Cut(batch,hull.rotorEnd?hull.rotorEnd:hull.shipStart,hull.doors,hull.ramp);
            hull.shipEnd=int(batch.size());
            fitHull(hull);
            if(detailed && Multiplayer::LuxuryTier(variant))hull.PrepareIndexed(batch,indices);
            storeGear(hull);
        };
        append(model->explorer,[&](auto& v,int& d,int& r,bool high){
            ExplorerMesh::Append(v,d,r,high,false,true,false,FleetArt::Service::Expedition,
                                 ExplorerMesh::Airframe::Standard,&gear);
        });
        append(model->fighter,[&](auto& v,int& d,int& r,bool high){FighterMesh::Append(v,d,r,high,&gear);});
        auto& carrier=model->carrier;
        carrier.shipStart=int(batch.size());
        CargoMesh::Append(batch,carrier.doors,carrier.ramp,carrier.shipEnd,detailed,0,nullptr,nullptr,&gear);
        carrier.cargoEnd=int(batch.size());
        fitHull(carrier);
        storeGear(carrier);
        Fleet::Builder fixtures{batch,detailed};
        model->platform=int(batch.size());
        Wayfarer::Platform(fixtures);
        model->console=int(batch.size());
        if(detailed){
            FlightSticks::Base(fixtures);
            model->leftGrip=int(batch.size());
            FlightSticks::Handle(fixtures,1.f);
            model->rightGrip=int(batch.size());
            FlightSticks::Handle(fixtures,-1.f);
            model->gripEnd=int(batch.size());
            ExplorerSeats::Append(batch,true,false,-1,ExplorerSeats::Helm::Plinth);
            model->seatTurn=int(batch.size());
            ExplorerSeats::Append(batch,true,false,-1,ExplorerSeats::Helm::Swivel);
            model->seatEnd=int(batch.size());
        }
        model->hall=int(batch.size());
        RingInterior::Hall(batch,detailed);
        model->hallEnd=int(batch.size());
        MissionMesh::LiftCar(fixtures);
        model->carEnd=int(batch.size());
        model->collar=int(batch.size());
        DockingPort::Frame(batch,detailed);
        model->shutter=int(batch.size());
        DockingPort::Panel(batch,detailed);
        model->sleeve=int(batch.size());
        DockingPort::Sleeve(batch,detailed);
        model->cradle=int(batch.size());
        DockingPort::Cradle(batch,detailed);
        model->cradleEnd=int(batch.size());
        model->cannon=int(batch.size());
        StationMesh::Cannon(fixtures);
        model->cannonEnd=int(batch.size());
        if(detailed){
            StationInterior::PressureCar(fixtures);
            model->pressureDoor=int(batch.size());
            StationInterior::PressureDoor(fixtures);
            model->pressureEnd=int(batch.size());
            for(int id:{HubLift::central,HubLift::express}){
                auto& lift=model->atrium[id];
                lift.start=int(batch.size());
                StationMesh::AtriumLift(fixtures,id==HubLift::express);
                lift.gate=int(batch.size());
                StationMesh::AtriumGate(fixtures,id==HubLift::express);
                lift.end=int(batch.size());
            }
        }
        for(unsigned i=0;i<model->variants.size();++i){
            if(Multiplayer::Station(i+1)){
                auto& station=model->variants[i];
                station.shipStart=int(batch.size());
                StationMesh::Append(batch,detailed,i+1);
                station.doors=station.ramp=station.shipEnd=int(batch.size());
                fitHull(station);
                // Placement holograms take the unindexed exterior range.
                if(detailed)station.PrepareIndexed(batch,indices);
                continue;
            }
            if(Multiplayer::CarrierVariant(i+1)){
                auto& yacht=model->variants[i];
                yacht.shipStart=int(batch.size());
                CargoMesh::Append(batch,yacht.doors,yacht.ramp,yacht.shipEnd,detailed,i+1,&yacht.chairs,&yacht.chairEnd,&gear,&yacht.fridgeEnd);
                yacht.cargoEnd=int(batch.size());
                fitHull(yacht);
                if(detailed)yacht.PrepareIndexed(batch,indices);
                storeGear(yacht);
                continue;
            }
            append(model->variants[i],[i,model,&gear](auto& v,int& d,int& r,bool high){
                if(Multiplayer::LightFleet(i+1))LightFleetMesh::Append(v,d,r,high,i+1,&gear);
                else if(i<2)LuxuryMesh::Append(v,d,r,high,i==1,&gear);
                else if(i<4)MiningMesh::Append(v,d,r,high,i==3,&gear);
                else MissionMesh::Append(v,d,r,high,i+1==Multiplayer::EnduranceHull,&model->variants[i].rotorEnd,&gear);
            },i+1);
        }
        for(int i=0;i<3;++i){
            auto& ore=model->deposits[i];
            ore.start=int(batch.size());
            MineField::Append(batch,i,detailed);
            ore.count=int(batch.size())-ore.start;
            ore.bounds=Bounds::Fit({batch.data()+ore.start,size_t(ore.count)});
        }
    }
    glGenVertexArrays(1,&vao);glBindVertexArray(vao);
    glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);
    glBufferData(GL_ARRAY_BUFFER,batch.size()*sizeof(Vertex),batch.data(),GL_STATIC_DRAW);
    glGenBuffers(1,&ebo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,indices.size()*sizeof(unsigned),indices.data(),GL_STATIC_DRAW);
    BindMeshAttributes();
#ifdef RENDER_ENGINE_DX12
    NativeDX12::PrepareOpaqueMesh(program);
#endif
    glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
    return true;
}

std::array<glm::vec3,2> Astronaut::Soles() const {
    return {glm::vec3(root*pose[AstronautMesh::BootX]*glm::vec4(.145f,0,0,1)),
            glm::vec3(root*pose[AstronautMesh::BootNegX]*glm::vec4(-.145f,0,0,1))};
}

void SuitShadowUniforms::Resolve(unsigned shader){
    level=glGetUniformLocation(shader,"suitShadowLevel");
    bootA=glGetUniformLocation(shader,"explorerBootA");
    bootB=glGetUniformLocation(shader,"explorerBootB");
    segments=glGetUniformLocation(shader,"suitShadowSegments");
}

void Astronaut::BindShadows(const SuitShadowUniforms& locations,const Astronaut* player,ShadowQuality quality){
    const bool casting=player && player->active && player->swim<.5f;
    glUniform1i(locations.level,casting?int(quality):-1);
    if(!casting)return;
    const auto soles=player->Soles();
    glUniform3fv(locations.bootA,1,glm::value_ptr(soles[0]));
    glUniform3fv(locations.bootB,1,glm::value_ptr(soles[1]));
    if(quality!=ShadowQuality::High)return;

    // Endpoints in the same camera-relative metre frame as the sole contacts.
    using namespace AstronautMesh;
    const float scale=Scale(player->style);
    std::array<glm::vec4,20> segments;
    int next=0;
    const auto limb=[&](int joint,glm::vec3 a,glm::vec3 b,float radius){
        const auto transform=player->root*player->pose[joint];
        segments[next++]={glm::vec3(transform*glm::vec4(a,1)),radius*scale};
        segments[next++]={glm::vec3(transform*glm::vec4(b,1)),radius*scale};
    };
    limb(Body,{0,.95f,0},{0,1.39f,0},.255f);
    limb(Head,{0,1.59f,0},{0,1.73f,0},.19f);
    for(int i=0;i<2;++i){
        const float s=i?-1.f:1.f;
        limb(ArmX+2*i,{s*.29f,1.48f,0},{s*.34f,1.16f,0},.10f);
        limb(ForearmX+2*i,{s*.34f,1.16f,0},{s*.34f,.76f,.025f},.09f);
        limb(ThighX+2*i,{s*.145f,.91f,0},{s*.145f,.49f,0},.125f);
        limb(ShinX+2*i,{s*.145f,.49f,0},{s*.145f,.08f,0},.105f);
    }
    glUniform4fv(locations.segments,int(segments.size()),glm::value_ptr(segments.front()));
}

void Astronaut::Export(Multiplayer::Pose& target)const {
    target.axes=glm::mat3(root);
    target.position+=glm::dvec3(root[3])/Astronomy::metresPerAu;
    target.bones=pose;
    target.style=unsigned(style);
    target.haircut=Haircut(target.style);
    target.look=look;
    target.weather=weather;
    target.vitality=vitality;
    target.outfit=outfit;
    target.visorRaised=visorRaised;
    target.inventory=inventory;
    target.prop.wornMods=wornMods;
    target.mode=Multiplayer::Pose::Suit;
}

void ShipLifts::Sample(glm::vec3 pelvis,glm::vec2 signal){
    using C=ExplorerCabin;
    if(signal.x==C::helmTurn && signal.y>=0 && signal.y<=1){
        const bool upper=pelvis.y>GrandDeck::floor;
        const auto offset=upper?GrandDeck::helmOffset:glm::vec3(0);
        if(glm::distance(pelvis,offset+PilotSeat::pelvis)<2.f)
            helmYaw[upper?1:0]=(2*signal.y-1)*PilotSeat::turnout;
        return;
    }
    if(signal.x==ShipDocking::Lift::signal || signal.x==ShipDocking::Lift::signal+1){
        arriving=signal.x>ShipDocking::Lift::signal;
        floorCycle=glm::clamp(signal.y,0.f,1.f);
        cradle=pelvis;
        return;
    }
    if(!(signal.y>=0 && signal.y<=1))return;
    if(signal.x==C::crewCar)crewOffset=(C::deck-C::upperDeck)*(1.f-signal.y);
    else if(signal.x==C::skyCar)skyOffset=(C::upperDeck-GrandDeck::floor)*(1.f-signal.y);
    else if(signal.x>=C::passengerCar && signal.x<=C::passengerCar+.2f){
        passengerHeight=glm::mix(CruiseDeck::levels[6].floor,CruiseDeck::levels[3].floor,signal.y);
        passengerDoors=glm::clamp((signal.x-C::passengerCar)*5.f,0.f,1.f);
    }
    else if(signal.x==C::tramCar)tramZ=glm::mix(CargoDeck::landing,-2.5f,signal.y);
    else if(std::abs(signal.x-C::ringCar)<=.5f && glm::length(pelvis)<RingDrive::envelope){
        ringActive=true;
        car=RingDeck::CarTransform(signal.y*RingDeck::duration,C::deck,(signal.x-C::ringCar)*RingDrive::turn);
    }
}

void Astronaut::AddFittingModel(glm::mat4 transform,AstronautMesh::Style body,unsigned haircut){
    if(unsigned(body)>=underlayers.size() || !Prepare())return;
    // The local mirror uses a neutral stance. It never replaces the network
    // pose or inherits equipment, accessories and held props from the suit.
    auto& guest=visitors.emplace_back();
    guest.transform=glm::scale(transform,glm::vec3(AstronautMesh::Scale(body,look)));
    guest.style=unsigned(body);
    guest.haircut=CrewStyles::Valid(haircut);
    guest.underlayer=true;
    if(look!=Appearance::Look{}){
        guest.look=look;
        guest.look[Appearance::Mode]=1;
        // Leave the head uncovered at the barber.
        guest.look[Appearance::Hat]=guest.look[Appearance::Accessory]=0;
        guest.player=Multiplayer::MaxPlayers+1;
    }
    guest.joints.fill(glm::mat4(1));
}

void Astronaut::AddCrew(const Multiplayer::Pose& visitor,glm::vec3 relative,unsigned player,float gravity,bool hideHead){
    const auto before=visitors.size();
    AddVisitor(visitor,relative,hideHead);
    if(visitors.size()>before){
        visitors[before].player=player;
        visitors[before].gravity=gravity;
    }
}

void Astronaut::AddVisitor(const Multiplayer::Pose& visitor,glm::vec3 relative,bool self,
                           glm::vec3 thrust,float density,float groundDistance,float cargoRamp,
                           glm::vec4 sticks,bool holographic,ShipLifts lifts,bool access,float spin,bool tunnel,
                           glm::vec4 swivel,unsigned video,float gearUp,bool dockRequest,bool activeShower,
                           glm::vec3 hubTarget,glm::vec2 shutters,glm::vec3 airVelocity,float moisture,
                           unsigned wakeId,unsigned generation,AtmosphericFlight::Coating coating,
                           HelmTelemetry::State instruments){
    if(visitor.mode!=Multiplayer::Pose::Suit && visitor.mode!=Multiplayer::Pose::Ship)return;
    if(!Prepare())return;
    auto transform=glm::translate(glm::mat4(1),relative)*glm::mat4(visitor.axes);
    const auto serving=[&](const glm::mat4& occupant){
        const int item=(visitor.propMotion&15)-1;
        if(!visitor.walking || visitor.ragdoll ||
           visitor.prop.driver<Multiplayer::MaxPlayers || item<0 || item>=LuxuryAmenities::bed)return;
        const bool casual=visitor.style<2 && visitor.look[Appearance::Mode] && visitor.look.Valid();
        const bool woman=visitor.style==1;
        const auto bones=casual?Appearance::CasualPose(visitor.bones,woman):visitor.bones;
        QueueMesh(firstServing+item,occupant*LuxuryAmenities::InHand(bones,visitor.propMotion,casual,woman),0,1);
    };
    if(visitor.mode==Multiplayer::Pose::Ship){
        if(Multiplayer::Station(visitor.variant)){
            ships.push_back({transform,visitor.radial,0,0,0,0,{},0,0,false,false,0,visitor.variant});
            return;
        }
        // Reader meshes share two immutable LOD pairs across the entire fleet.
        // Keep the shrouds on the stationary jambs, independent of door travel.
        if(glm::dot(relative,relative)<130.f*130.f){
            auto addReader=[&](ShipReaders::Panel panel){
                const auto mounted=transform*panel.Transform();
                const glm::vec3 delta(mounted[3]);
                if(glm::dot(delta,delta)<65.f*65.f)
                    QueueMesh(firstReader+unsigned(access),mounted,0,1,nullptr,visitor.radial);
            };
            addReader(ShipReaders::Hull(false));
            addReader(ShipReaders::Hull(true));
            auto display=[&](const ShipReaders::Panel& panel,HatchDisplay::State state,float width){
                const auto mount=transform*panel.Transform();
                const glm::vec3 delta(mount[3]);
                if(glm::dot(delta,delta)<36.f*36.f && glm::dot(delta,glm::vec3(mount[2]))<0)
                    QueueMesh(firstDisplay+unsigned(state),glm::scale(mount,{width,1,1}),0,1,nullptr,visitor.radial);
            };
            for(bool inside:{false,true})for(float side:{-1.f,1.f}){
                const auto center=ExplorerCabin::HatchPad(side,inside);
                auto panel=ShipReaders::Aft(center);
                if(inside){panel.normal=-panel.normal;panel.right=-panel.right;}
                display(panel,HatchDisplay::Action(visitor.hatch,access,inside,dockRequest),inside?.76f:1.f);
            }
            if(visitor.carrier){
                addReader(ShipReaders::Cargo());
                auto panel=ShipReaders::Cargo();
                panel.center.x=-panel.center.x;
                panel.center+=panel.normal*.055f;
                display(panel,HatchDisplay::State::Cargo,1);
            }
        }
        ships.push_back({transform,visitor.radial,visitor.throttle,visitor.hatch,visitor.ramp,visitor.rampFoot,
                         thrust,density,groundDistance,visitor.fighter!=0,visitor.carrier!=0,cargoRamp,visitor.variant,sticks,holographic,lifts,spin,tunnel,swivel,video,gearUp,activeShower,hubTarget,shutters});
        auto& ship=ships.back();
        ship.wakeId=wakeId;
        ship.generation=generation;
        ship.coating=coating;
        ship.instruments=instruments;
        const float speed=glm::length(airVelocity);
        if(speed>1.f && std::isfinite(speed) && density>0 && !Multiplayer::Station(visitor.variant)){
            ship.airSpeed=speed;
            ship.airflow=airVelocity/speed;
            const float nose=AtmosphericFlight::NoseRadius(ship.variant,ship.carrier,ship.fighter);
            const auto effects=AtmosphericFlight::Sample(speed,density*1.225f,moisture,nose,std::abs(ship.airflow.y));
            ship.heat=effects.heat;
            ship.trail=effects.trail;
        }
        if(!self && visitor.walking){
            const auto occupant=glm::translate(transform,visitor.crew);
            visitors.push_back({occupant,visitor.bones,false,{},false,visitor.style,Multiplayer::MaxPlayers,visitor.outfit});
            visitors.back().weather=visitor.weather;
            visitors.back().vitality=visitor.vitality;
            visitors.back().haircut=CrewStyles::Valid(visitor.haircut);
            visitors.back().look=visitor.look;
            visitors.back().visorRaised=visitor.visorRaised!=0;
            AddWorn(visitor.inventory,visitor.prop.wornMods,occupant,visitor.bones,visitor.style,visitor.look);
            serving(occupant);
            if(visitor.companion)WearCompanion(visitor.companion,occupant*visitor.bones[AstronautMesh::Body]);
        }
    }
    else{
        const auto wearer=visitor.prop.driver<Multiplayer::MaxPlayers && Fleet::Portable(visitor.prop.model)?
            visitor.prop.driver:Multiplayer::MaxPlayers;
        visitors.push_back({transform,visitor.bones,visitor.candela>0,{},self,visitor.style,wearer,visitor.outfit});
        visitors.back().weather=visitor.weather;
        visitors.back().vitality=visitor.vitality;
        visitors.back().haircut=CrewStyles::Valid(visitor.haircut);
        visitors.back().look=visitor.look;
        visitors.back().visorRaised=visitor.visorRaised!=0;
        visitors.back().sleeping=visitor.sleepSlot!=0;
        const auto helmLocal=visitor.crew.y>GrandDeck::floor?visitor.crew-GrandDeck::helmOffset:visitor.crew;
        if(!visitor.ragdoll && visitor.look[Appearance::Mode] && PilotSeat::NearSeat(helmLocal) &&
           visitor.rampFoot!=ExplorerCabin::helmTurn)
            visitors.back().helm=Guest::Helm{visitor.PilotSticks(),helmLocal};
        if(!self || wearer==Multiplayer::MaxPlayers)
            AddWorn(visitor.inventory,visitor.prop.wornMods,transform,visitor.bones,visitor.style,visitor.look,self);
        serving(transform);
        if(visitor.prop.driver<Multiplayer::MaxPlayers && PickupMesh::Pair(visitor.prop.model))
            AddPair(visitor.prop.model,transform,visitor.bones);
        if(!self && visitor.companion)WearCompanion(visitor.companion,transform*visitor.bones[AstronautMesh::Body]);
    }
}

void Astronaut::AddRock(int material,glm::vec3 relative,glm::mat3 axes,float radius){
    if(material<0 || material>=3 || radius<=0 || !Prepare())return;
    rocks.push_back({glm::translate(glm::mat4(1),relative)*glm::mat4(axes*radius),material,radius});
}

void Astronaut::ExtractBeam(glm::vec3 origin,glm::mat3 axes,glm::vec3 end,unsigned variant,float age){
    const auto nozzle=[&](float side){
        const auto mount=variant==Multiplayer::MantaHull?LightFleetMesh::Collector(side):
                         variant==Multiplayer::SundiverHull?SundiverMesh::Collector(side):
                                                        MiningMesh::Collector(side,variant==4);
        return origin+axes*mount;
    };
    if(Prepare())pulses.Add(nozzle(-1),nozzle(1),end,age,true);
}

void Astronaut::AddPulse(glm::vec3 origin,glm::mat3 axes,glm::vec3 endpoint,float age,bool hit,bool turret){
    if(!Prepare())return;
    if(turret)pulses.Add(origin-.07f*axes[0],origin+.07f*axes[0],endpoint,age,hit);
    else pulses.Add(origin+axes*FighterMesh::Glow(-1),origin+axes*FighterMesh::Glow(1),endpoint,age,hit);
}

void Astronaut::AddExplosion(glm::vec3 relativeMetres,float ageSeconds,float hullRadius){
    if(Prepare())pulses.AddExplosion(relativeMetres,ageSeconds,hullRadius);
}

bool Astronaut::ShipFootprint(glm::vec3 delta,float radius)const{
    for(const auto& ship:ships){
        if(Multiplayer::Station(ship.variant))continue;
        auto p=glm::transpose(glm::mat3(ship.transform))*(delta-glm::vec3(ship.transform[3]));
        if(std::abs(p.y)<3+radius && std::abs(p.x)<1.65f+radius &&
           p.z>ExplorerCabin::edge-radius && p.z<3+radius)return true;
    }
    return false;
}

void Astronaut::LightVisors(const glm::mat3& view,std::span<const CameraOptics::Flashlight> lights){
    // Sample the incident beams once per helmet. Add their illuminance
    // and use the brightest source for the small specular highlight.
    const auto sample=[&](const glm::mat4& head){
        const glm::vec3 lens=view*glm::vec3(head*glm::vec4(0,1.745f,.197f,1));
        const auto forward=view*glm::vec3(head[2]);
        float total=0,strongest=0;
        glm::vec3 direction(0);
        for(const auto& beam:lights){
            if(beam.redSpot)continue;
            const bool camera=glm::dot(beam.axis,beam.axis)<.5f;
            const auto axis=camera?glm::vec3(-.0613f,-.1736f,-.9829f):beam.axis;
            const auto delta=(camera?glm::vec3(.48f,.22f,-.10f):beam.mount)-lens;
            const float d2=glm::dot(delta,delta);
            if(d2<.01f)continue; // The wearer's own lights point away from the glass.
            const auto incoming=delta/std::sqrt(d2);
            const float facing=glm::max(0.f,glm::dot(forward,incoming));
            const float cosine=glm::dot(-incoming,axis);
            const float cone=beam.adaptive?.34f*glm::smoothstep(.91355f,.99619f,cosine)
                +.66f*glm::smoothstep(.74314f,.97437f,cosine):glm::smoothstep(.78801f,.96126f,cosine);
            const float lux=beam.candela*cone*facing/glm::max(.09f,d2);
            total+=lux;
            if(lux>strongest){strongest=lux;direction=incoming;}
        }
        return glm::vec4(glm::transpose(view)*direction,total);
    };
    if(active)visorLight=sample(root*pose[AstronautMesh::Head]);
    for(auto& guest:visitors)guest.visorLight=sample(guest.transform*guest.joints[AstronautMesh::Head]);
}

void Astronaut::Draw(const glm::mat4& vp,glm::vec3 light,double animationTime,
                     ExplorerExhaust::View* foregroundExhaust,glm::vec4 waterPlane) const {
#ifdef RENDER_SANDBOX
    struct RestoreFill {
        bool wire=false;
        ~RestoreFill(){if(wire)glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);}
    } fill;
    if(const auto* frame=PreviewFrame::current;frame && animationTime<0){
        animationTime=frame->seconds;
        light=PreviewFrame::Key(light);
        if(frame->wire){
            fill.wire=true;
            glPolygonMode(GL_FRONT_AND_BACK,GL_LINE);
        }
        if(frame->wildlife){frame->wildlife(vp,light);return;}
    }
#endif
    if(!HasModels() || !program)return;
    if(animationTime<0)animationTime=glfwGetTime();
    const bool blend=glIsEnabled(GL_BLEND),cull=glIsEnabled(GL_CULL_FACE),test=glIsEnabled(GL_DEPTH_TEST);
    glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glEnable(GL_DEPTH_TEST);
    glBindVertexArray(vao);
    int unit=0,previous=0;
    glGetIntegerv(GL_ACTIVE_TEXTURE,&unit);
    int viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);
    glActiveTexture(GL_TEXTURE3);
    int previousHull=0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&previousHull);
    glActiveTexture(GL_TEXTURE2);
    int previousProbe=0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&previousProbe);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&previous);
    // Capture the environment before the opaque fleet and crew. Its
    // texture stays independent of the later underwater refraction copy.
    const bool nearby=std::any_of(ships.begin(),ships.end(),[](const auto& ship){
        const glm::vec3 p(ship.transform[3]);
        return glm::dot(p,p)<1800.f*1800.f;
    });
    const auto radiance=nearby?reflection.Capture(vp,viewport,glfwGetTime()):0u;
    glUseProgram(program);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D,hullMap);
    glUniform1i(drawUniform.hullGrain,3);
    glUniform1i(drawUniform.fleetHull,0);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D,radiance?radiance:weaveMap);
    glUniform1i(hullProbe.map,2);
    hullProbe.Apply({});
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,weaveMap);
    glUniform1i(drawUniform.wovenNormal,0);
    glUniform1i(drawUniform.skinScattering,skinScattering?1:0);
    glUniform1i(drawUniform.spaVideo,0);
    glUniform4f(drawUniform.spaScreen,0,0,0,0);
    glUniform4f(drawUniform.companionBend,0,0,0,0);
    glUniform4f(drawUniform.reentryFlow,0,0,0,0);
    glUniform3f(drawUniform.burnPositive,0,0,0);
    glUniform3f(drawUniform.burnNegative,0,0,0);
    glUniformMatrix4fv(drawUniform.viewProjection,1,GL_FALSE,glm::value_ptr(vp));
    glUniform3fv(drawUniform.light,1,glm::value_ptr(light));
    glUniform3fv(drawUniform.radial,1,glm::value_ptr(upAxis));
    const auto location=drawUniform.bone;
    const auto solenne=drawUniform.solenne;
    glUniform1f(solenne,0.f);
    glUniform1f(drawUniform.spaTime,float(std::fmod(animationTime,3600.)));
    const auto wayfarer=drawUniform.wayfarer;
    glUniform1i(wayfarer,0);
    const auto projectionSide=drawUniform.projectionSide;
    glUniform1f(projectionSide,0);
    const auto rows=glm::transpose(vp);
    const float focalPixels=.5f*viewport[3]*glm::length(glm::vec3(rows[1]));
    const auto detail=[&](const glm::mat4& transform,float size,float threshold)->const ModelRanges&{
        const float metres=std::abs(glm::dot(glm::vec3(rows[3]),glm::vec3(transform[3])));
        return metres<=size || metres*threshold<=size*focalPixels ? closeModel : farModel;
    };
#ifdef RENDER_ENGINE_DX12
    const NativeDX12::RayMaterial suit{NativeDX12::RayKind::Solid,NativeDX12::RaySpace::RelativeMetres,
        {.69f,.71f,.7f},.085f,true,false,0,.78f,.04f};
    NativeDX12::SetRayMaterial(suit);
    const bool captureRays=NativeDX12::CapturingRayScene();
#else
    constexpr bool captureRays=false;
#endif
    // Test the posed joint boxes against the side planes in metres. The
    // helmet view often sees only the hands. Offscreen limbs still cast
    // shadows and appear in reflections during a ray geometry capture.
    const glm::vec4 planes[]={rows[3]+rows[0],rows[3]-rows[0],rows[3]+rows[1],rows[3]-rows[1]};
    const auto outsideView=[&](const Bounds& box,const glm::mat4& pose){
        if(captureRays)return false;
        const auto center=glm::vec3(pose*glm::vec4(box.center,1));
        const auto transpose=glm::transpose(glm::mat3(pose));
        for(const auto& plane:planes){
            const glm::vec3 n(plane);
            const float distance=glm::dot(n,center)+plane.w*float(Astronomy::metresPerAu);
            if(distance<0 && distance+glm::dot(glm::abs(transpose*n),box.extent)<0)return true;
        }
        return false;
    };
    const auto drawGloves=[&](const ModelRanges& model,const glm::mat4& socket){
        const auto& range=model.compactGloves;
        if(outsideView(range.bounds,socket))return;
        glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(socket));
        glDrawElements(GL_TRIANGLES,range.count,GL_UNSIGNED_INT,
            reinterpret_cast<void*>(size_t(range.start)*sizeof(unsigned)));
    };
    int oldSrc=0,oldDst=0,oldSrcA=0,oldDstA=0;
    bool glazing=false;
    const DressedSuit* custom=nullptr;
    const auto stream=[&](std::span<const AstronautMesh::Vertex> mesh){
        int oldBuffer=0;
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&oldBuffer);
        if(!streamVao){
            glGenVertexArrays(1,&streamVao);
            glGenBuffers(1,&streamVbo);
            glBindVertexArray(streamVao);
            glBindBuffer(GL_ARRAY_BUFFER,streamVbo);
            BindMeshAttributes();
        }else{
            glBindVertexArray(streamVao);
            glBindBuffer(GL_ARRAY_BUFFER,streamVbo);
        }
        glBufferData(GL_ARRAY_BUFFER,mesh.size_bytes(),mesh.data(),GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES,0,int(mesh.size()));
        glBindVertexArray(custom?custom->vao:vao);
        glBindBuffer(GL_ARRAY_BUFFER,oldBuffer);
    };
    const auto locks=[&](unsigned id,unsigned form,unsigned cut,bool helmet,const glm::mat4& head,
                         const glm::mat4& body,float gravity,const CrewWeather::Exposure& exposure){
        const glm::vec3 crown(head*glm::vec4(0,1.75f,0,1));
        // Keep long silhouettes right through the handoff to the far
        // mesh. Short styles can use the cap below 24 pixels per face.
        const bool woman=form==unsigned(AstronautMesh::Style::Woman);
        const bool longCut=!helmet && ((woman && cut) || cut==4 || cut==7 || cut==9);
        if(!longCut && glm::dot(crown,crown)>std::pow(focalPixels*.008f,2.f))return;
        const auto offset=crown-glm::vec3(body*glm::vec4(0,1.75f,0,1));
        auto styleLook=custom?custom->look:Appearance::Look{};
        if(!helmet)styleLook[Appearance::Mode]=1; // The mirror also wears the civilian base layer.
        const glm::vec3 wind=exposure.wind.x*glm::vec3(body[0])+exposure.wind.y*glm::vec3(body[2]);
        auto mesh=hair.Strands({id,woman,helmet,glm::mat3(head),-gravity*glm::vec3(body[1]),
                                offset,cut,styleLook,false,wind,exposure.water.w,exposure.snow.w,glm::length(crown)});
        if(mesh.empty())return;
        stream(mesh);
    };
    const auto join=[&](const glm::mat4& body,const SuitPhysics::Pose& joints,bool hideHead,const Guest* guest=nullptr){
        if(!custom)return;
        const int count=hideHead?custom->bodyCount:custom->seamCount;
        // All flexible rings lie within arm's reach of the pelvis, even
        // during a seated pose. Leave secondary-ray culling to outsideView.
        const Bounds reach{{0,.91f,0},glm::vec3(1.55f)};
        if(count && !outsideView(reach,body*joints[AstronautMesh::Body])){
            animatedSeams.resize(hideHead?custom->bodyVertices:custom->seams.size());
            std::optional<Appearance::NeckRig> rig;
            if(custom->look[Appearance::Mode]){
                const auto& exposure=guest?guest->weather:weather;
                rig.emplace(joints,exposure.wind,float(animationTime),exposure.water.y);
            }
            std::optional<Appearance::HandGrip> grip;
            if(rig && guest && guest->helm)
                grip.emplace(joints,custom->style==1,guest->helm->sticks,guest->helm->crew,glm::length(glm::vec3(body[1])));
            else if(rig && (!guest || guest->wearer<Multiplayer::MaxPlayers)){
                const auto& held=guest?handSockets[guest->wearer]:handSockets.back();
                if(held)grip.emplace(joints,custom->style==1,held->model,glm::inverse(body)*held->frame);
            }
            SoftTissue::Rig* soft=nullptr;
            if(!custom->tissueFit.empty() && (!guest || (!guest->underlayer && guest->player<softBodies.size()))){
                soft=&softBodies[guest?guest->player:Multiplayer::MaxPlayers];
                const auto walk=physics.Velocity();
                const glm::vec3 motion=guest || limp || Carried()?glm::vec3(0):
                    glm::vec3(walk.x,physics.VerticalSpeed(),walk.y);
                soft->Advance(joints,custom->look,custom->style,animationTime,motion);
            }
            for(size_t i=0;i<animatedSeams.size();++i){
                const auto& v=custom->seams[i];
                auto bone=rig?(*rig)(v):joints[int(v.joint)];
                if(grip)bone=grip->Apply(v,custom->digits[i],bone);
                auto p=v.position,n=v.normal;
                if(soft)soft->Apply(custom->tissueFit[i],p,n);
                const auto normal=grip && Appearance::HandGrip::Affects(v)?
                    grip->Normal(v,custom->digits[i],bone):glm::mat3(bone)*n;
                animatedSeams[i]={glm::vec3(bone*glm::vec4(p,1)),normal};
            }
            glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(body));
            int oldBuffer=0;
            glGetIntegerv(GL_ARRAY_BUFFER_BINDING,&oldBuffer);
            glBindVertexArray(custom->seamVao);
            glBindBuffer(GL_ARRAY_BUFFER,seamMotion);
            glBufferData(GL_ARRAY_BUFFER,animatedSeams.size()*sizeof(SeamMotion),animatedSeams.data(),GL_STREAM_DRAW);
            glDrawElements(GL_TRIANGLES,count,GL_UNSIGNED_INT,nullptr);
            glBindBuffer(GL_ARRAY_BUFFER,oldBuffer);
        }
        glBindVertexArray(vao);
        custom=nullptr;
    };
    const auto draw=[&](const ModelRanges& tier,unsigned form,int j,const glm::mat4& body,const SuitPhysics::Pose& bones,
                        bool sign,bool gloves,unsigned equipment,unsigned player,float gravity,unsigned cut,bool raised,
                        const CrewWeather::Exposure& exposure){
        auto pose=body*bones[j];
        // The older baked suits have their dark plate fused to a solid
        // dome. Use an open shell and face only for their lifted head joint.
        using Style=AstronautMesh::Style;
        if(j==AstronautMesh::Head && raised && !tier.suits[form].parts.back()){
            const bool youth=form==unsigned(Style::Boy) || form==unsigned(Style::Girl);
            const glm::vec3 seal(0,1.59f,0);
            const auto fit=youth?glm::vec3(1.29f,1.27f,1.22f):glm::vec3(.968f,1.f,.982f);
            pose=glm::translate(glm::scale(glm::translate(pose,seal),fit),-seal);
            form=unsigned(form==unsigned(Style::Boy)?Style::Man:Style::Woman);
        }
        const auto& model=custom?custom->ranges:tier.suits[form];
        const bool casual=custom && custom->look[Appearance::Mode];
        const auto& starts=model.joints;
        if(outsideView(model.bounds[j],pose))return;
        int start=starts[j],end=starts[j+1];
        if(j==AstronautMesh::ForearmX || j==AstronautMesh::ForearmNegX){
            const int side=j==AstronautMesh::ForearmNegX;
            if(gloves && !casual)end=model.sleeveEnd[side];
            else if(sign && model.signGloves[2]){
                start=model.signGloves[side];
                end=model.signGloves[side+1];
            }
        }
#ifdef RENDER_ENGINE_DX12
        if(j==AstronautMesh::Head && captureRays && !raised && !casual){
            auto helmet=suit;
            helmet.roughness=.47f;
            helmet.metallic=.15f;
            // Include the shell radius. The shader clips individual pixels.
            const glm::vec3 center=glm::vec3(pose*glm::vec4(0,1.755f,0,1));
            constexpr float limit=NativeDX12::visorRangeMetres+.25f;
            if(glm::dot(center,center)<limit*limit)helmet.kind=NativeDX12::RayKind::Helmet;
            else helmet.reflectivity=0;
            NativeDX12::SetRayMaterial(helmet);
        }
#endif
        glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(pose));
        const bool uncovered=casual && j==AstronautMesh::Head;
        const bool loose=uncovered && form==unsigned(Style::Woman) && cut!=0;
        const bool waist=j==AstronautMesh::Body && (form==unsigned(Style::Man) || form==unsigned(Style::Woman));
        if(waist){
            const Appearance::Pelvis pelvis(bones,casual);
            glUniform4fv(drawUniform.pelvisTurn,1,glm::value_ptr(pelvis.turn));
        }
        if(loose){
            const Appearance::HairAnchor anchor(bones);
            glUniform4fv(drawUniform.hairTurn,1,glm::value_ptr(anchor.turn));
            glUniform3fv(drawUniform.hairOffset,1,glm::value_ptr(anchor.offset));
        }
        glDrawElements(GL_TRIANGLES,end-start,GL_UNSIGNED_INT,
            reinterpret_cast<void*>(size_t(start)*sizeof(unsigned)));
        if(uncovered && &tier==&closeModel)locks(player,form,cut,false,pose,body,gravity,exposure);
        if(loose)glUniform4f(drawUniform.hairTurn,0,0,0,0);
        if(waist)glUniform4f(drawUniform.pelvisTurn,0,0,0,0);
        if(model.parts.back()){
            using P=AstronautMesh::Part;
            const auto add=[&](P part){
                const unsigned i=unsigned(part);
                glDrawElements(GL_TRIANGLES,model.parts[i+1]-model.parts[i],GL_UNSIGNED_INT,
                    reinterpret_cast<void*>(size_t(model.parts[i])*sizeof(unsigned)));
            };
            const unsigned helmet=(equipment>>1)&3;
            const unsigned armour=custom && custom->look[Appearance::Armor]?0:(equipment>>3)&3;
            if(j==AstronautMesh::Head && &tier==&closeModel)
                locks(player,form,cut,true,pose,body,gravity,exposure);
            if(j==AstronautMesh::Head){
                if(helmet==1)add(P::Survey);
                if(helmet==2)add(P::Elite);
                if(raised)add(P::RaisedVisor);
            }
            if(j==AstronautMesh::Head && !raised){
                // The opaque head and shell already cover the opening. Depth
                // writes keep any subsequent, more distant surfaces behind it.
                if(!glazing){
                    glGetIntegerv(GL_BLEND_SRC_RGB,&oldSrc);glGetIntegerv(GL_BLEND_DST_RGB,&oldDst);
                    glGetIntegerv(GL_BLEND_SRC_ALPHA,&oldSrcA);glGetIntegerv(GL_BLEND_DST_ALPHA,&oldDstA);
                    glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);
                    glazing=true;
                }
                glEnable(GL_BLEND);
                add(P::Glazing);
                glDisable(GL_BLEND);
            }
            if(j==AstronautMesh::Body && (equipment&128))add(P::Insignia);
            if(armour && j==AstronautMesh::ArmX)add(armour==1?P::ScoutX:P::HeavyX);
            if(armour && j==AstronautMesh::ArmNegX)add(armour==1?P::ScoutNegX:P::HeavyNegX);
        }
#ifdef RENDER_ENGINE_DX12
        if(j==AstronautMesh::Head)NativeDX12::SetRayMaterial(suit);
#endif
    };
    const auto lamp=drawUniform.headlamp;
    const auto visor=drawUniform.visorLight;
    const auto shipModel=drawUniform.shipModel;
    const auto vehicleSize=drawUniform.vehicleSize;
    const auto fixtureType=drawUniform.fixtureType;
    const auto fixtureFrame=drawUniform.fixtureFrame;
    const auto fixtureThrust=drawUniform.fixtureThrust;
    glUniform1f(drawUniform.fixtureGain,captureRays?.65f:1.f);
    const auto bindLights=[&](const Ship* ship){
        if(!ship || (Multiplayer::Station(ship->variant) && ship->variant!=Multiplayer::StationHub)){
            glUniform3f(fixtureThrust,0,0,ExplorerNozzles::podX);
            glUniform1i(fixtureType,0);return;
        }
        const int rig=ship->variant==Multiplayer::StationHub?6:
                      ship->variant==Multiplayer::SolsticeHull?7:
                      ship->variant==Multiplayer::VigilHull?8:
                      ship->carrier?2:ship->fighter?5:ship->variant==1?3:ship->variant==2?4:1;
        glUniform1i(fixtureType,rig);
        glUniformMatrix4fv(fixtureFrame,1,GL_FALSE,glm::value_ptr(ship->transform));
        glUniform3f(fixtureThrust,ship->throttle*std::max(0.f,ship->thrust.z),
                    ship->throttle*std::max(0.f,ship->thrust.y),
                    ExplorerNozzles::podX+ExplorerNozzles::PodOffset(ship->variant));
    };
    const auto lightOccupant=[&](const glm::mat4& object){
        const Ship* nearest=nullptr;
        float best=1e9f;
        for(const auto& ship:ships){
            if(Multiplayer::Station(ship.variant) && ship.variant!=Multiplayer::StationHub)continue;
            const auto p=glm::transpose(glm::mat3(ship.transform))*glm::vec3(object[3]-ship.transform[3]);
            if(ship.variant==Multiplayer::StationHub){
                if(p.y>=-2 && p.y<HubLift::crown+7 && p.x*p.x+p.z*p.z<(p.y<8?1600:420)){nearest=&ship;break;}
                continue;
            }
            const auto delta=Multiplayer::GrandYacht(ship.variant)?
                p-glm::clamp(p,glm::vec3(-20,-2,-59),glm::vec3(20,16,106)):
                ship.carrier?p-glm::clamp(p,glm::vec3(-20,-2,-59),glm::vec3(20,11,6)):p;
            float distance2=glm::dot(delta,delta);
            // EVA near a Vigil wing drive can be outside the normal 10 m
            // hull-centre search even while standing right at its outlet.
            if(ship.variant==Multiplayer::VigilHull && ship.throttle*ship.thrust.z>.001f){
                const auto offset=p-VigilWing::Outlet(p.x<0?-1.f:1.f);
                distance2=std::min(distance2,glm::dot(offset,offset));
            }
            if(distance2<100.f && distance2<best){nearest=&ship;best=distance2;}
        }
        bindLights(nearest);
    };
    glUniform3f(vehicleSize,0,0,0);
    glUniform1i(shipModel,0);
    const glm::mat4 noCar(0);
    glUniformMatrix4fv(drawUniform.pressureFrame,1,GL_FALSE,glm::value_ptr(noCar));
    glUniform1i(lamp,headlamp);
    glUniform4fv(visor,1,glm::value_ptr(visorLight));
    const auto paint=[](const Appearance::Look& chosen,unsigned gear){
        if(chosen[Appearance::Mode])return 0u;
        // Keep the station insignia bit when an explicit suit color wins.
        return (gear>>5)&(chosen[Appearance::Suit] || chosen[Appearance::FabricColor]?4u:7u);
    };
    // The civilian leg solver and cloth blends work in bind-pose metres.
    // Move uniform stature to the outer transform so the solver sees the
    // original segment lengths, including on replicated and seated poses.
    const auto dress=[](glm::mat4& frame,const SuitPhysics::Pose& source,unsigned form,bool casual){
        if(!casual)return source;
        const float scale=glm::length(glm::vec3(source[AstronautMesh::Body][1]));
        if(scale<.7f || std::abs(scale-1.f)<.0001f)return Appearance::CasualPose(source,form==1);
        frame=glm::scale(frame,glm::vec3(scale));
        auto joints=source;
        const auto inverse=glm::scale(glm::mat4(1),glm::vec3(1.f/scale));
        for(auto& joint:joints)joint=inverse*joint;
        return Appearance::CasualPose(joints,form==1);
    };
    // Bind once per wearer, including first-person arms. The mirror and
    // all subsequent vehicles and props share this shader with the crew.
    const auto bindWeather=[&](const CrewWeather::Exposure& e,bool civilian,std::uint8_t state=0){
        glUniform1f(drawUniform.decayWear,CrewRemains::Wear(state));
        if(showBlood)glUniform4fv(drawUniform.suitBlood,1,glm::value_ptr(e.blood));
        else glUniform4f(drawUniform.suitBlood,0,0,0,0);
        glUniform4fv(drawUniform.suitWater,1,glm::value_ptr(e.water));
        glUniform4fv(drawUniform.suitMud,1,glm::value_ptr(e.mud));
        glUniform4fv(drawUniform.suitSnow,1,glm::value_ptr(e.snow));
        glUniform1i(drawUniform.exposedHair,civilian);
    };
    const auto& local=detail(root,1.94f,150.f);
    if(active){
        lightOccupant(root);
        const auto cut=Haircut(unsigned(style));
        custom=Outfit(unsigned(style),cut,&local==&closeModel,look);
        if(custom)glBindVertexArray(custom->vao);
        const bool casual=custom && look[Appearance::Mode];
        glUniform1i(drawUniform.suitPaint,paint(look,outfit));
        const auto eyes=AstronautMesh::Blink::Motion(animationTime,Multiplayer::MaxPlayers,vitality!=0);
        glUniform3fv(drawUniform.eyeMotion,1,glm::value_ptr(eyes));
        bindWeather(weather,casual,vitality);
        const bool sign=Signing(pose);
        auto frame=root;
        const auto bones=dress(frame,pose,unsigned(style),casual);
        const auto& socket=handSockets.back();
        const bool gloves=socket && !casual && PickupView::Compact(socket->model);
        for(int j=0;j<AstronautMesh::JointCount;++j){
            if(helmetView && j==AstronautMesh::Head)continue;
            draw(local,unsigned(style),j,frame,bones,sign,gloves,outfit,Multiplayer::MaxPlayers,
                 localGravity,cut,visorRaised,weather);
        }
        join(frame,bones,helmetView);
        if(gloves)drawGloves(local,socket->frame);
    }
    glm::mat4 fittingFrame(0);
    for(const auto& guest:visitors){
        lightOccupant(guest.transform);
        bindWeather(guest.weather,guest.look[Appearance::Mode]!=0,guest.vitality);
        glUniform1i(drawUniform.suitPaint,paint(guest.look,guest.outfit));
        const auto eyes=AstronautMesh::Blink::Motion(animationTime,guest.player,guest.sleeping || guest.vitality!=0);
        glUniform3fv(drawUniform.eyeMotion,1,glm::value_ptr(eyes));
        glUniform1i(lamp,guest.headlamp);
        glUniform4fv(visor,1,glm::value_ptr(guest.visorLight));
        glUniform3fv(drawUniform.radial,1,glm::value_ptr(guest.transform[1]));
        if(guest.underlayer)fittingFrame=guest.transform;
        if(guest.underlayer && guest.look==Appearance::Look{}){
            const auto range=underlayers[guest.style];
            glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(guest.transform));
            glDrawElements(GL_TRIANGLES,guest.haircut?range.baseCount:range.totalCount,GL_UNSIGNED_INT,
                           reinterpret_cast<void*>(size_t(range.start)*sizeof(unsigned)));
            locks(Multiplayer::MaxPlayers+1,guest.style,guest.haircut,false,guest.transform,guest.transform,guest.gravity,guest.weather);
            continue;
        }
        const auto& model=detail(guest.transform,1.94f,150.f);
        custom=Outfit(guest.style,guest.haircut,&model==&closeModel,guest.look);
        if(custom)glBindVertexArray(custom->vao);
        const bool casual=custom && guest.look[Appearance::Mode];
        auto frame=guest.transform;
        const auto bones=dress(frame,guest.joints,guest.style,casual);
        const bool sign=Signing(guest.joints);
        const bool gloves=!casual && guest.wearer<Multiplayer::MaxPlayers && handSockets[guest.wearer] &&
                          PickupView::Compact(handSockets[guest.wearer]->model);
        // The first-person eye can pass inside the suit collar as the player
        // looks down. Keep the same arm pose without drawing through the chest.
        const bool armsOnly=guest.hideHelmet && guest.wearer<Multiplayer::MaxPlayers;
        for(int j=0;j<AstronautMesh::JointCount;++j){
            if(armsOnly && (j<AstronautMesh::ArmX || j>=AstronautMesh::ThighX))continue;
            if(guest.hideHelmet && j==AstronautMesh::Head)continue;
            draw(model,guest.style,j,frame,bones,sign,gloves,guest.outfit,
                 guest.player,guest.gravity,guest.haircut,guest.visorRaised,guest.weather);
        }
        if(!armsOnly || casual)join(frame,bones,guest.hideHelmet,&guest);
        if(gloves)drawGloves(model,handSockets[guest.wearer]->frame);
    }
    if(active || !visitors.empty())bindWeather({},false);
    glUniformMatrix4fv(drawUniform.fittingFrame,1,GL_FALSE,glm::value_ptr(fittingFrame));
    glUniform1i(drawUniform.portGuide,portGuide);
    if(glazing)glBlendFuncSeparate(oldSrc,oldDst,oldSrcA,oldDstA);
#ifdef RENDER_ENGINE_DX12
    NativeDX12::SetRayMaterial({NativeDX12::RayKind::Solid,NativeDX12::RaySpace::RelativeMetres,
        {.45f,.53f,.62f},.17f,true,false,0,.49f,.32f,true});
#endif
    glUniform1i(shipModel,1);
    if(parkedCount){
        const auto radial=drawUniform.radial;
        const auto condition=drawUniform.vehicleWearDamage;
        for(size_t index=0;index<vehicleMeshes.size();++index){
            const auto& mesh=vehicleMeshes[index];
            if(!mesh.count)continue;
            const auto size=mesh.halfSize;
            glUniform3fv(vehicleSize,1,glm::value_ptr(size));
            glBindVertexArray(mesh.vao);
            for(unsigned i=0;i<mesh.count;++i){
                const auto& instance=mesh.instances[i];
                const auto& pose=instance.transform;
                if(outsideView(mesh.bounds,pose))continue;
                lightOccupant(pose);
                const bool nearView=!mesh.farCount || &detail(pose,2.f*std::max(size.x,size.z),165.f)==&closeModel;
                glUniform2f(condition,instance.wear,instance.damage);
                glUniform3fv(radial,1,glm::value_ptr(instance.up));
                if(index>=Fleet::models.size() && index<riddenBikes && nearView){
                    const unsigned form=unsigned(index-Fleet::models.size());
                    const auto parts=HybridMesh::Pose(form%Hybrid::speciesCount,form>=Hybrid::speciesCount,
                                                       instance.companionGait,float(animationTime));
                    if(i>=mesh.companionMotion.size())mesh.companionMotion.resize(mesh.count);
                    const auto bend=mesh.companionMotion[i].Advance(form%Hybrid::speciesCount,
                        form>=Hybrid::speciesCount,glm::mat3(pose),parts[HybridMesh::Body],
                        instance.companionGait,animationTime);
                    for(const auto& part:mesh.sections[0]){
                        const auto moved=pose*parts[part.slot];
                        if(part.slot==HybridMesh::Body)glUniform4fv(drawUniform.companionBend,1,glm::value_ptr(bend));
                        glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(moved));
                        glDrawArrays(GL_TRIANGLES,part.first,part.count);
                        if(part.slot==HybridMesh::Body)glUniform4f(drawUniform.companionBend,0,0,0,0);
                    }
                    if(!mesh.companionFur.empty()){
                        const auto face=pose*parts[HybridMesh::Skull];
                        const auto axes=glm::mat3(face)/glm::length(glm::vec3(face[0]));
                        const auto guides=hair.Fur({0x40000000u+form*256u+i,false,false,axes,
                                                   -instance.up*localGravity,glm::vec3(face[3]-pose[3])});
                        animatedFur=mesh.companionFur;
                        HybridMesh::BendFur(animatedFur,guides);
                        glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(face));
                        stream(animatedFur);
                        glBindVertexArray(mesh.vao);
                    }
                }else if(instance.wheels<0 && instance.door==0){
                    const int start=nearView?0:mesh.nearCount,end=mesh.nearCount+(nearView?0:mesh.farCount);
                    const int split=instance.propMotion>0?mesh.shellStart[nearView?0:1]:end;
                    glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(pose));
                    glDrawArrays(GL_TRIANGLES,start,split-start);
                    if(split<end){
                        const auto moved=glm::translate(pose,glm::vec3(0,0,-instance.propMotion));
                        glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(moved));
                        glDrawArrays(GL_TRIANGLES,split,end-split);
                    }
                }else for(const auto& part:mesh.sections[nearView?0:1]){
                    static const WheelRig::Poses parked{};
                    const auto& wheels=instance.wheels<0?parked:wheelPoses[instance.wheels];
                    const auto moved=part.Transform(pose,wheels,instance.door);
                    glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(moved));
                    glDrawArrays(GL_TRIANGLES,part.first,part.count);
                }
            }
        }
        glBindVertexArray(vao);
        glUniform3f(vehicleSize,0,0,0);
    }
    for(unsigned i=0;i<gameCount;++i){
        const auto& mesh=gameMeshes[i];
        if(!mesh.vertices)continue;
        lightOccupant(mesh.transform);
        glUniform3fv(drawUniform.radial,1,glm::value_ptr(mesh.transform[1]));
        glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(mesh.transform));
        glBindVertexArray(mesh.vao);
        glDrawArrays(GL_TRIANGLES,0,mesh.vertices);
    }
    if(gameCount)glBindVertexArray(vao);
    hair.Submit(animationTime);
    bindLights(nullptr);
    for(const auto& rock:rocks){
        const auto& range=detail(rock.transform,rock.radius*2,175.f).deposits[rock.material];
        if(outsideView(range.bounds,rock.transform))continue;
        glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(rock.transform));
        glDrawArrays(GL_TRIANGLES,range.start,range.count);
    }
    if(pressureCar[3].w>0){
        glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(pressureCar));
        glDrawArrays(GL_TRIANGLES,closeModel.cannonEnd,closeModel.pressureDoor-closeModel.cannonEnd);
        for(int end=0;end<2;++end)for(float side:{-1.f,1.f}){
            if(pressureDoors[end]<=0)continue;
            const auto panel=glm::translate(pressureCar,{side*(1.43f-.96f*pressureDoors[end]),0,end?5.24f:1.66f});
            glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(panel));
            glDrawArrays(GL_TRIANGLES,closeModel.pressureDoor,closeModel.pressureEnd-closeModel.pressureDoor);
        }
        glUniformMatrix4fv(drawUniform.pressureFrame,1,GL_FALSE,glm::value_ptr(pressureCar));
    }
    glazingPass.panes.clear();
    for(const auto& ship:ships){
        bindLights(&ship);
        const bool station=Multiplayer::Station(ship.variant);
        glUniform1i(drawUniform.fleetHull,!station);
        const auto& burn=ship.coating.charred;
        const float unit=station?0.f:1.f/65535.f;
        glUniform3f(drawUniform.burnPositive,burn[0]*unit,burn[1]*unit,burn[2]*unit);
        glUniform3f(drawUniform.burnNegative,burn[3]*unit,burn[4]*unit,burn[5]*unit);
        if(!station && ship.heat>0.f){
            const auto travel=glm::mat3(ship.transform)*ship.airflow;
            glUniform4f(drawUniform.reentryFlow,travel.x,travel.y,travel.z,ship.heat);
        }else glUniform4f(drawUniform.reentryFlow,0,0,0,0);
#ifdef RENDER_ENGINE_DX12
        const auto origin=glm::vec3(ship.transform[3]);
        if(ship.variant==Multiplayer::StationHub && captureRays && glm::dot(origin,origin)<96.f*96.f)
            NativeDX12::ShipEmitters{origin,glm::mat3(ship.transform)}.concourse();
        if(!station && captureRays && glm::dot(origin,origin)<800.f*800.f)
            NativeDX12::ShipEmitters{origin,glm::mat3(ship.transform)}.fleet(ship.carrier,ship.fighter,
                ship.variant,ship.throttle*ship.thrust.z,ship.throttle*ship.thrust.y);
#endif
        const float span=station?float(2*(ship.variant==Multiplayer::StationHub?Multiplayer::HubRadius:Multiplayer::ModuleReach)):
            Multiplayer::CarrierVariant(ship.variant) || Multiplayer::LightFleet(ship.variant)?
                float(FleetShapes::Hull(ship.variant).Length()):ship.carrier?70.f:ship.fighter?16.4f:
            ship.variant==Multiplayer::EnduranceHull?2.f*RingDrive::outerRadius:ship.variant==Multiplayer::RangerHull?15.f:13.4f;
        const auto& lod=detail(ship.transform,span,station?420.f:220.f);
        const auto& model=Multiplayer::CarrierVariant(ship.variant)?lod.variants[ship.variant-1]:
            ship.carrier?lod.carrier:ship.fighter?lod.fighter:
            ship.variant && ship.variant<=lod.variants.size()?lod.variants[ship.variant-1]:lod.explorer;
        const int doors=model.doors,ramp=model.ramp;
        const auto centre=glm::vec3(ship.transform*glm::vec4(model.fixedBounds.center,1));
        const float extent=std::max(14.f,2.5f*glm::length(model.fixedBounds.extent));
        const bool captured=radiance && glm::dot(centre,centre)<1800.f*1800.f;
        const ShipProbe::Site site{{centre,captured?1.f/extent:0.f},glm::smoothstep(.001f,.18f,ship.density)};
        hullProbe.Apply(site);
        if(model.glassStart<model.shipStart && !outsideView(model.glassBounds,ship.transform))
            glazingPass.panes.push_back({ship.transform,ship.radial,model.glassStart,model.shipStart-model.glassStart,
                                         model.glassBounds.center,model.glassBounds.extent,site});
        glUniform3fv(drawUniform.radial,1,glm::value_ptr(ship.radial));
        auto instruments=ship.instruments;
        instruments.main=ship.throttle*std::max(0.f,ship.thrust.z);
        instruments.lift=ship.throttle*std::max(0.f,ship.thrust.y);
        glUniform1f(drawUniform.enginePower,instruments.main);
        glUniform1f(drawUniform.liftPower,instruments.lift);
        auto part=[&](const glm::mat4& m,int start,int end){
            glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(m));
            glDrawArrays(GL_TRIANGLES,start,end-start);
        };
        const bool indexed=model.firstIndex>=0;
        auto indexedPart=[&](int start,int end){
            const auto first=size_t(model.firstIndex+start-model.shipStart);
            glDrawElements(GL_TRIANGLES,end-start,GL_UNSIGNED_INT,reinterpret_cast<void*>(first*sizeof(unsigned)));
        };
        auto hullPart=[&](const glm::mat4& m,int start,int end){
            if(!indexed)return part(m,start,end);
            glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(m));
            indexedPart(start,end);
        };
        // All stationary fittings share one transform. Pull the side
        // planes into hull space once, leaving two dot products per box.
        struct LocalPlane {glm::vec3 normal,extent;float offset;};
        LocalPlane hullPlanes[4];
        if(indexed && !captureRays){
            const auto inverse=glm::transpose(glm::mat3(ship.transform));
            for(int i=0;i<4;++i){
                const glm::vec3 normal(planes[i]);
                const auto local=inverse*normal;
                hullPlanes[i]={local,glm::abs(local),
                    glm::dot(normal,glm::vec3(ship.transform[3]))+planes[i].w*float(Astronomy::metresPerAu)};
            }
        }
        auto hidden=[&](const Bounds& box){
            for(const auto& p:hullPlanes){
                const float distance=glm::dot(p.normal,box.center)+p.offset;
                if(distance<0 && distance+glm::dot(p.extent,box.extent)<0)return true;
            }
            return false;
        };
        // Keep adjacent visible sections in one draw. Ray capture also needs
        // the hidden geometry, in its original unsplit submission ranges.
        auto section=model.sections.begin();
        auto fixed=[&](int start,int end){
            if(!indexed || captureRays)return hullPart(ship.transform,start,end);
            glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(ship.transform));
            for(;section!=model.sections.end() && section->start<end;++section){
                if(!hidden(section->bounds))continue;
                if(start<section->start)indexedPart(start,section->start);
                start=section->end;
            }
            if(start<end)indexedPart(start,end);
        };
        glUniform1f(solenne,ship.variant<=2?float(ship.variant):0.f);
        glUniform1i(wayfarer,ship.carrier);
        if(station){
            if(outsideView(model.fixedBounds,ship.transform))continue;
            fixed(model.shipStart,model.shipEnd);
            if(ship.variant==Multiplayer::StationHub){
                if(&lod==&closeModel)for(int id:{HubLift::central,HubLift::express}){
                    const auto& mesh=lod.atrium[id];
                    const auto centre=HubLift::centres[id];
                    const auto car=HubLift::Sample(id,stationSeconds);
                    const auto frame=[&](double y){
                        return glm::translate(ship.transform,glm::vec3(centre.x,y,centre.y));
                    };
                    const float radius=float(HubLift::radii[id])+.22f;
                    const auto moving=frame(car.y);
                    if(!outsideView({{},glm::vec3(radius,2.5f,radius)},moving))
                        part(moving,mesh.start,mesh.gate);
                    // Each floor has its own barrier even while the car is away.
                    for(int level=0;level<=3;++level){
                        if(!HubLift::Serves(id,level))continue;
                        const auto landing=frame(HubLift::Height(level));
                        if(outsideView({{},glm::vec3(radius,1.4f,radius)},landing))continue;
                        const float open=level==car.floor?float(car.open):0.f;
                        for(int face=0;face<4;++face)for(int side:{-1,1})
                            part(landing*StationMesh::GatePose(id==HubLift::express,face,side,open),mesh.gate,mesh.end);
                    }
                }
                const glm::dvec3 target(ship.hubTarget);
                const int active=glm::length(target)>Multiplayer::HubRadius?HubCommand::Battery(target):-1;
                for(int i=0;i<HubCommand::mounts;++i){
                    const auto p=HubCommand::pivots[i];
                    const auto mount=glm::translate(ship.transform,glm::vec3(p));
                    if(outsideView({{},glm::vec3(11)},mount))continue;
                    const auto aim=HubCommand::Aim(i==active?target-p:p);
                    part(mount*glm::mat4(aim),lod.cannon,lod.cannonEnd);
                }
            }
            continue;
        }
        // Shut leaves are adjacent to the hull with exactly the same transform.
        // Preserve the individual stream ranges during ray scene capture.
        const bool batchDoors=ship.hatch==0.f && !captureRays;
        if(model.chairEnd && !outsideView(model.fixedBounds,ship.transform)){
            glUniform1f(solenne,float(ship.variant-6));
            int savedVideo=0;
            if(ship.video){
                glActiveTexture(GL_TEXTURE1);
                glGetIntegerv(GL_TEXTURE_BINDING_2D,&savedVideo);
                glBindTexture(GL_TEXTURE_2D,ship.video);
                glUniform1i(drawUniform.spaVideo,1);
                glUniform4f(drawUniform.spaScreen,GrandDeck::television.x,GrandDeck::television.y,
                            1.f/GrandDeck::tvWidth,16.f/(9.f*GrandDeck::tvWidth));
            }
            fixed(model.shipStart,model.chairs);
            if(ship.video){
                glUniform4f(drawUniform.spaScreen,0,0,0,0);
                glUniform1i(drawUniform.spaVideo,0);
                glBindTexture(GL_TEXTURE_2D,savedVideo);
                glActiveTexture(GL_TEXTURE0);
            }
            const auto count=(model.chairEnd-model.chairs)/4;
            for(int i=0;i<4;++i){
                const auto pivot=GrandDeck::Seat(i);
                auto turn=glm::rotate(glm::translate(ship.transform,pivot),ship.swivel[i],glm::vec3(0,1,0));
                const auto chair=glm::translate(turn,-pivot);
                if(!indexed || !outsideView(model.chairBounds[i],chair))
                    hullPart(chair,model.chairs+i*count,model.chairs+(i+1)*count);
            }
            // Each leaf slides on a separate rail and stacks behind its
            // header. Closed doors can share a single draw.
            const int leafSize=(model.fridgeEnd-model.chairEnd)/4;
            if(ship.shutters==glm::vec2(0))hullPart(ship.transform,model.chairEnd,model.fridgeEnd);
            else for(int i=0;i<4;++i){
                const float rise=GrandDeck::fridgePanel*(2-i%2)*ship.shutters[i/2];
                const auto transform=glm::translate(ship.transform,glm::vec3(0,rise,0));
                hullPart(transform,model.chairEnd+i*leafSize,model.chairEnd+(i+1)*leafSize);
            }
            glUniform1f(solenne,0.f);
            fixed(model.fridgeEnd,batchDoors?ramp:doors);
        }else if(model.rotorEnd){
            const auto rotor=glm::rotate(ship.transform,-ship.spin,glm::vec3(0,1,0));
            part(rotor,model.shipStart,model.rotorEnd-RingInterior::glassVertices);
            glazingPass.panes.push_back({rotor,ship.radial,model.rotorEnd-RingInterior::glassVertices,
                                         RingInterior::glassVertices,{},glm::vec3(RingDrive::outerRadius),site});
            part(ship.transform,model.rotorEnd,batchDoors?ramp:doors);
        }else if(!outsideView(model.fixedBounds,ship.transform))
            fixed(model.shipStart,batchDoors?ramp:doors);
        if(!outsideView(model.gearBounds,ship.transform)){
            if(ship.gearUp<=0.f)part(ship.transform,model.gear.front(),model.gear.back());
            else for(int i=0;i<ShipLandingGear::Count;++i)if(model.gear[i]!=model.gear[i+1]){
            const auto motion=ShipLandingGear::Transform(i,ship.gearUp,&lod==&closeModel,
                                                         ship.variant,ship.fighter,ship.carrier);
                part(ship.transform*motion,model.gear[i],model.gear[i+1]);
            }
        }
        const bool ventral=ShipDocking::Bottom(ship.carrier,ship.variant) || ship.lifts.stationFloor;
        if(ventral || ship.variant==Multiplayer::EnduranceHull){
            part(ship.transform,lod.collar,lod.shutter);
            const auto& lift=ship.lifts;
            const float opening=ShipDocking::Lift::Door(lift.floorCycle);
            const float slide=DockingPort::Slide(opening);
            for(float side:{-1.f,1.f}){
                auto panel=glm::translate(ship.transform,{side*slide,DockingPort::Drop(opening),0});
                if(side<0)panel=glm::rotate(glm::translate(panel,{0,0,2*DockingPort::z}),
                                          glm::pi<float>(),glm::vec3(0,1,0));
                part(panel,lod.shutter,lod.sleeve);
            }
            if(ship.tunnel && ventral){
                part(ship.transform,lod.sleeve,lod.cradle);
                if(lift.floorCycle>=.24f){
                    const auto frame=ShipDocking::Lift::Basis(lift.floorCycle,lift.arriving);
                    part(glm::translate(ship.transform,lift.cradle)*glm::mat4(frame),lod.cradle,lod.cradleEnd);
                }
            }
        }
        if(ship.tunnel && !ventral){
            const auto hall=ExplorerCabin::HallTransform(ship.carrier,ship.rampFoot);
            part(ship.transform*hall,lod.hall,lod.hallEnd);
        }
        // The primary yacht bridge and the lower docking helm share the
        // same live input state. Cull each console in its own frame.
        const auto controls=[&](const glm::mat4& frame,float yaw){
            const auto helm=glm::vec3(frame*glm::vec4(0,.2f,2.3f,1));
            if(glm::dot(helm,helm)<1600.f){
                if(yaw==0)part(frame,closeModel.gripEnd,closeModel.seatEnd);
                else{
                    part(frame,closeModel.gripEnd,closeModel.seatTurn);
                    part(frame*PilotSeat::Turn(yaw),closeModel.seatTurn,closeModel.seatEnd);
                }
            }
            if(glm::dot(helm,helm)>=144.f)return;
            part(frame,closeModel.console,closeModel.leftGrip);
            // The console draw leaves this helm's transform bound. Keep
            // the screens in the opaque depth pass behind hands and sticks.
            if(instruments.powered && !outsideView({{0,.216f,2.566f},{.93f,.16f,.12f}},frame)){
                displayVertices.clear();
                HelmDisplay::Append(displayVertices,instruments);
                stream(displayVertices);
            }
            for(float side:{1.f,-1.f}){
                const auto pivot=FlightSticks::Pivot(side);
                const auto grip=frame*PilotSeat::GripFrame(side,ship.sticks);
                glUniform1f(projectionSide,ship.holographic?side:0);
                part(glm::translate(grip,-pivot),side>0?closeModel.leftGrip:closeModel.rightGrip,
                     side>0?closeModel.rightGrip:closeModel.gripEnd);
            }
            glUniform1f(projectionSide,0);
        };
        controls(ship.transform,ship.lifts.helmYaw.x);
        if(Multiplayer::GrandYacht(ship.variant))controls(glm::translate(ship.transform,GrandDeck::helmOffset),ship.lifts.helmYaw.y);
        if(Multiplayer::GrandYacht(ship.variant)){
            displayVertices.clear();
            const auto eye=glm::transpose(glm::mat3(ship.transform))*(-glm::vec3(ship.transform[3]));
            HelmDisplay::PassengerDeck(displayVertices,instruments,eye);
            Fleet::Builder car{displayVertices,false};
            PassengerLift::Live(car,eye,ship.lifts.passengerHeight,ship.lifts.passengerDoors);
            if(eye.y>16.f && eye.y<20.4f && std::abs(eye.x)<11 && eye.z>-14 && eye.z<17){
                Fleet::Builder live{displayVertices,false};
                CruiseGunnery::Readouts(live,instruments);
            }
            if(!displayVertices.empty()){
                glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(ship.transform));
                stream(displayVertices);
            }
        }
        const auto& lifts=ship.lifts;
        if(model.rotorEnd && lifts.ringActive)
            part(ship.transform*lifts.car,lod.hallEnd,lod.carEnd);
        if(ship.carrier){
            const auto elevator=[&](float lower,float floor,float z,float half,float offset){
                const auto plate=[&](float height,float width){
                    const auto base=glm::translate(ship.transform,{half*(1-width),height,z});
                    const auto car=glm::scale(base,{half*width/.98f,1,half/.98f});
                    part(glm::translate(car,{0,-ExplorerCabin::upperDeck,2.5f}),lod.platform,lod.console);
                };
                const float height=floor+offset;
                plate(height,1);
                // Close the landing behind the car once the helmet clears
                // the hatch. The closed cover stays visible at the lower stop.
                const float cover=glm::smoothstep(2.58f,4.1f,-offset);
                if(cover>.001f)plate(floor,cover);
                const float closed=glm::smoothstep(.24f,.96f,height-lower);
                if(closed>.001f)plate(lower,closed);
                if(Multiplayer::GrandYacht(ship.variant)){
                    const int first=lower<0?5:2;
                    for(int i=first;i<=first+1;++i){
                        const float landing=CruiseDeck::levels[i].floor;
                        const float delta=height-landing;
                        const float shutter=delta<0?glm::smoothstep(2.27f,2.83f,-delta):glm::smoothstep(.24f,.96f,delta);
                        if(shutter>.001f)plate(landing,shutter);
                    }
                }
            };
            elevator(ExplorerCabin::deck,ExplorerCabin::upperDeck,-2.5f,.962f,lifts.crewOffset);
            if(Multiplayer::GrandYacht(ship.variant))
                elevator(ExplorerCabin::upperDeck,GrandDeck::floor,GrandDeck::origin,.80f,lifts.skyOffset);
            if(lifts.tramZ<0)
                part(ship.transform*Wayfarer::TramTransform(lifts.tramZ),lod.platform,lod.console);
            auto hinge=glm::translate(ship.transform,{0,CargoDeck::floor,CargoDeck::rear});
            const float angle=CargoDeck::GateAngle(ship.cargoRamp,ship.variant);
            const auto gate=glm::rotate(hinge,angle,glm::vec3(1,0,0));
            if(!indexed || !outsideView(model.gateBounds,gate)){
                const int tip=model.cargoEnd-CargoDeck::toeVertices;
                hullPart(gate,model.shipEnd,tip);
                hullPart(glm::translate(gate,CargoDeck::ToeOffset(ship.cargoRamp)),tip,model.cargoEnd);
            }
        }
        if(ship.variant==Multiplayer::LyraHull){
            const auto pose=LyraRamp::Sample(ship.hatch,ship.rampTravel,ship.rampFoot);
            if(!batchDoors)hullPart(ship.transform*pose.leaf,doors,ramp);
            if(pose.extended){
                const int middle=ramp+(model.shipEnd-ramp)/2;
                hullPart(ship.transform*pose.panels[0],ramp,middle);
                hullPart(ship.transform*pose.panels[1],middle,model.shipEnd);
            }
            continue;
        }
        const int leafSize=(ramp-doors)/ExplorerCabin::leafCount;
        if(!batchDoors)for(int leaf=0;leaf<ExplorerCabin::leafCount;++leaf){
            const int start=doors+leaf*leafSize;
            const float x=ExplorerCabin::LeafOffset(leaf,ship.hatch);
            hullPart(glm::translate(ship.transform,{x,0,0}),start,start+leafSize);
        }
        const float extension=ExplorerCabin::RampExtension(ship.rampTravel);
        if(extension>0.f){
            auto slope=glm::mat4(1);
            slope[2][1]=extension*(ship.carrier?CargoDeck::passageSlope:
                (ExplorerCabin::deck-ship.rampFoot)/(ExplorerCabin::sill-ExplorerCabin::edge));
            slope[2][2]=extension;
            hullPart(glm::translate(ship.transform,{0,ExplorerCabin::deck,ExplorerCabin::sill})*slope,ramp,model.shipEnd);
        }
    }
#ifdef RENDER_ENGINE_DX12
    NativeDX12::SetRayMaterial({});
#endif
    glUniform4f(drawUniform.reentryFlow,0,0,0,0);
    glUniform3f(drawUniform.burnPositive,0,0,0);
    glUniform3f(drawUniform.burnNegative,0,0,0);
    // Draw glass and water after all opaque ships and crew. Depth testing
    // keeps the bezels and rims solid while showing people behind the surface.
    if(!glazingPass.panes.empty() || std::any_of(ships.begin(),ships.end(),[](const auto& s){
        return Multiplayer::GrandYacht(s.variant);
    })){
        int src,dst,srcA,dstA;
        GLboolean write;
        glGetIntegerv(GL_BLEND_SRC_RGB,&src);glGetIntegerv(GL_BLEND_DST_RGB,&dst);
        glGetIntegerv(GL_BLEND_SRC_ALPHA,&srcA);glGetIntegerv(GL_BLEND_DST_ALPHA,&dstA);
        glGetBooleanv(GL_DEPTH_WRITEMASK,&write);
        glDepthMask(GL_FALSE);glEnable(GL_BLEND);
        glazingPass.Draw(vp,light,waterPlane,viewport);
        glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);
        for(const auto& ship:ships)if(Multiplayer::GrandYacht(ship.variant))
            spaWater.Draw(vp,ship.transform,animationTime,ship.shower,ship.variant==Multiplayer::VesperaHull);
        glDepthMask(write);glBlendFuncSeparate(src,dst,srcA,dstA);glDisable(GL_BLEND);
    }
    // Transparent, depth-tested emissions never enter the opaque ray scene.
    if(!ships.empty()){
        const ExplorerExhaust::View jets{vp,focalPixels,animationTime};
        if(foregroundExhaust)*foregroundExhaust=jets;
        exhaust.Draw(ships,jets,foregroundExhaust?ExplorerExhaust::Pass::BeforeAir:ExplorerExhaust::Pass::Complete);
        for(const auto& ship:ships)if(ship.shower && Multiplayer::GrandYacht(ship.variant))
            shower.Shower(vp,glm::vec3(ship.transform*glm::vec4(GrandDeck::showerPlate,1)),
                          glm::mat3(ship.transform),animationTime);
        glUseProgram(program);
    }
    if(!pulses.Empty())pulses.Draw(vp,focalPixels);
    if(preview.count)DrawPreview(vp);
    glBindTexture(GL_TEXTURE_2D,previous);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D,previousProbe);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D,previousHull);
    glActiveTexture(unit);
    glBindVertexArray(0);
    if(blend)glEnable(GL_BLEND);
    if(cull)glEnable(GL_CULL_FACE);
    if(!test)glDisable(GL_DEPTH_TEST);
}

void Astronaut::VehicleMesh::Release(){
    companionMotion.clear();
    if(vao)glDeleteVertexArrays(1,&vao);
    if(vbo)glDeleteBuffers(1,&vbo);
    vao=vbo=count=0;
}

void Astronaut::Release(){
    softBodies={};
    for(auto& model:dressed)model.Release();
    dressed.clear();
    hair.Release();
    if(streamVao)glDeleteVertexArrays(1,&streamVao);
    if(streamVbo)glDeleteBuffers(1,&streamVbo);
    if(seamMotion)glDeleteBuffers(1,&seamMotion);
    seamMotion=0;
    streamVao=streamVbo=0;
    for(auto& mesh:vehicleMeshes)mesh.Release();
    vehicleMeshes.clear();
    for(auto& game:gameMeshes){
        if(game.vao)glDeleteVertexArrays(1,&game.vao);
        if(game.vbo)glDeleteBuffers(1,&game.vbo);
    }
    gameMeshes.clear();gameCount=0;
    sharedProps={};
    propLooks.clear();
    wheelPoses.clear();
    preview={};
    if(previewProgram)glDeleteProgram(previewProgram);
    previewProgram=0;
    weather={};
    parkedCount=0;
    exhaust.Release();
    shower.Release();
    spaWater.Release();
    glazingPass.Release();
    reflection.Release();
    pulses.Release();
    if(weaveMap)glDeleteTextures(1,&weaveMap);
    if(hullMap)glDeleteTextures(1,&hullMap);
    if(vao)glDeleteVertexArrays(1,&vao);
    if(ebo)glDeleteBuffers(1,&ebo);
    if(vbo)glDeleteBuffers(1,&vbo);
    if(program)glDeleteProgram(program);
    vao=vbo=ebo=program=weaveMap=hullMap=0;active=false;
}
