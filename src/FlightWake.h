#pragma once
#include "Multiplayer.h"
#include "Kite.h"
#include "Cirrus.h"
#include "Ibex.h"
#include "Sirocco.h"
#include <glad/glad.h>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <vector>

unsigned int compileShaderProgram(const char*,const char*);

// Trail samples live in metres relative to the ship, with inertial axes.
// This keeps an old wingtip position independent of camera motion and roll.
class FlightWake {
    using V=glm::vec3;
    struct Point {V left,right;float age,opacity;};
    struct Track {
        std::vector<Point> path;
        double last=-1;
        V velocity{};
        unsigned generation=0,variant=0;
    };
    struct Vertex {glm::vec4 point,colour;};
    std::vector<Track> tracks;
    std::vector<Vertex> batch;
    unsigned program=0,vao=0,buffer=0;

    // Origins sit on the outer foil or drive shoulder. A station never
    // generates an airflow sample, even if its reference frame is moving.
    static V Tip(unsigned type,bool fighter,bool carrier){
        using namespace Multiplayer;
        switch(type){
        case VigilHull:return {14.08f,.44f,-10.82f};
        case LyraHull:return {8.39f,1.76f,-10.47f};
        case KingfisherHull:return {16.6f,1.12f,-8.24f};
        case ShrikeHull:return {7.f,.3f,-5.2f};
        case NacreHull:return {17.8f,.77f,-.4f};
        case WrenHull:return {3.70f,.70f,-6.39f};
        case KiteHull:return Kite::Wake(1);
        case CirrusHull:return Cirrus::Wake();
        case IbexHull:return Ibex::Wake();
        case SiroccoHull:return Sirocco::Wake();
        case PetrelHull:return {9,.54f,1.44f};
        case SundiverHull:return {11.91f,.27f,6.17f};
        case AlbatrossHull:return {26,3.19f,-6.86f};
        case KestrelHull:return {8.5f,.395f,-8};
        case PeregrineHull:return {10.2f,.46f,-6.69f};
        case MantaHull:return {13.4f,.85f,-8.53f};
        case EnduranceHull:return {RingDrive::moduleRadius,RingDrive::axisHeight,0};
        case RangerHull:return {6.38f,-.26f,-3.20f};
        case HalcyonHull:return {38,10,-56.17f};
        case SolsticeHull:return {33,9.5f,-57.17f};
        case ZenithHull:case ZenithOnyxHull:return {34.65f,5.35f,-54};
        case MeridianHull:return {23.7f,7.48f,-55.9f};
        case VesperaHull:return {32.5f,7.48f,-55.9f};
        case 1:return {8.61f,1.245f,-4.51f};
        case 2:return {9.17f,.79f,-6};
        default:break;
        }
        if(carrier)return {24.8f,1.2f,-63};
        return fighter?V(8.2f,.08f,-6.45f):V(6.61f,.374f,-4.90f);
    }
    struct Edge {V a,b; glm::vec4 colour;};
    void Span(Edge p,Edge q){
        if(p.colour==glm::vec4(0) && q.colour==glm::vec4(0))return;
        const Vertex a{{p.a,-1},p.colour},b{{p.b,1},p.colour},c{{q.b,1},q.colour},d{{q.a,-1},q.colour};
        batch.insert(batch.end(),{a,b,c,c,d,a});
    }
    static V Across(V position,V tangent,V fallback){
        const V d=glm::cross(position,tangent);
        return glm::dot(d,d)>1.e-7f?glm::normalize(d):fallback;
    }
    template<class Ship>
    void Append(const Ship& ship,float weight,double time,float pixels){
        const V centre(ship.transform[3]);
        const glm::mat3 axes(ship.transform);
        const auto tip=Tip(ship.variant,ship.fighter,ship.carrier);
        const V velocity=axes*ship.airflow*ship.airSpeed;
        const bool live=ship.wakeId<Multiplayer::MaxShips;
        if(live && tracks.size()<=ship.wakeId)tracks.resize(ship.wakeId+1);
        Track preview;
        auto& t=live?tracks[ship.wakeId]:preview;
        const float dt=float(time-t.last);
        if(dt<0 || dt>.35f || t.generation!=ship.generation || t.variant!=ship.variant || ship.density<=0){
            t.path.clear();
            t.velocity=velocity;
        }
        t.generation=ship.generation;t.variant=ship.variant;
        const float scale=glm::clamp(tip.x*.085f,.55f,2.4f);
        constexpr float lifetime=1.24f;
        const V left=axes*V(-tip.x,tip.y,tip.z),right=axes*tip;
        if(dt>0 && !t.path.empty()){
            const V delta=.5f*dt*(velocity+t.velocity);
            for(auto& p:t.path){p.left-=delta;p.right-=delta;p.age+=dt;}
            while(!t.path.empty() && t.path.back().age>lifetime)t.path.pop_back();
        }
        t.last=time;t.velocity=velocity;
        if(!live && ship.trail>0){
            // Static model viewer uses a steady flight path without a history.
            for(int i=1;i<=40;++i){
                const float age=lifetime*i/40;
                t.path.push_back({left-velocity*age,right-velocity*age,age,ship.trail});
            }
        }
        // Terminate the ribbon at the cloud boundary. Keep zeroes between
        // banks so a turn in dry air cannot pull an old streak along with it.
        if((ship.trail>.003f || !t.path.empty()) && (t.path.empty() || t.path.front().age>=.03f))
            t.path.insert(t.path.begin(),{left,right,0,ship.trail});
        if(ship.trail<=.003f && std::none_of(t.path.begin(),t.path.end(),
                                             [](const Point& p){return p.opacity>.003f;}))t.path.clear();
        if(weight<=0 || pixels*scale<.32f)return;
        const float clock=float(std::fmod(time,512.));
        const V wind=axes*ship.airflow;
        for(float side:{-1.f,1.f}){
            const V source=side<0?left:right;
            Edge prior{};
            V prev=source;
            for(const auto& p:t.path){
                const float age=p.age/lifetime;
                const float phase=age*16.f-clock*3.4f+side;
                const V offset=scale*age*age*(axes[0]*(side*.85f*std::sin(phase))+
                                                    axes[1]*(.5f*std::cos(phase)-1.3f));
                const V point=(side<0?p.left:p.right)+offset;
                const V along=point-prev;
                if(glm::dot(along,along)<.00001f)continue;
                const V across=Across(centre+point,along,axes[0]);
                if(prior.a==prior.b){
                    prior.a=centre+source-across*.075f;
                    prior.b=centre+source+across*.075f;
                }
                const float width=scale*(.115f+1.7f*age+.18f*std::sin(phase)*age);
                const float a=weight*p.opacity*glm::smoothstep(0.f,.038f,age)*
                    (1.f-glm::smoothstep(.14f,1.f,age))*(.51f+.06f*std::sin(phase*3.f))*
                    glm::smoothstep(0.f,1.f,ship.groundDistance+glm::dot(point,ship.radial));
                const Edge current{centre+point-width*across,centre+point+width*across,
                                   a*glm::vec4(.78f,.88f,1.f,1.f)};
                Span(prior,current);
                prior=current;prev=point;
            }
            // Hot gas separates at the two shoulders and outer extremities.
            // It travels with the incoming air even with engines cut.
            if(ship.heat<=.005f)continue;
            for(int band=0;band<3;++band){
                const V start=band==0?source:axes*V(side*(band==1?2.97f:1.43f),band==1?.58f:.06f,band==1?1.24f:3.2f);
                const float extent=(18.f+ship.heat*32.f)*scale;
                const V tangent=glm::normalize(-wind+axes[0]*side*(band==0?.1f:.18f));
                const V across=Across(centre+start,tangent,axes[1]);
                for(int i=0;i<=24;++i){
                    const float f=i/24.f;
                    const float phase=30.f*f-19.f*clock+side*band;
                    const V point=centre+start+extent*f*tangent+across*scale*f*.62f*std::sin(phase);
                    const V width=across*scale*(.37f+2.74f*std::sqrt(f)+.28f*std::sin(phase));
                    const float a=weight*ship.heat*ship.heat*(1.f-f)*(1.f-f)*
                                  (.72f+.14f*std::sin(phase*1.64f))*glm::smoothstep(0.f,.08f,f);
                    const V tint=glm::mix(V(1.9f,.64f,.16f),V(.66f,.047f,.012f),std::sqrt(f));
                    const Edge current{point-width,point+width,{a*tint,0}};
                    if(i)Span(prior,current);
                    prior=current;
                }
            }
        }
    }
public:
    bool Prepare(){
        program=compileShaderProgram(R"(#version 330 core
layout(location=0) in vec4 pointSide;
layout(location=1) in vec4 shade;
uniform mat4 viewProjection;
out vec3 metres;
out vec4 tint;
out float across;
void main(){
    metres=pointSide.xyz;
    gl_Position=viewProjection*vec4(metres/149597870700.,1.);
    tint=shade;
    across=pointSide.w;
})",R"(#version 330 core
in vec3 metres;
in vec4 tint;
in float across;
layout(location=0) out vec4 color;
void main(){
    float a=across*across;
    color=tint*(exp(-4.8*a)*(1.-smoothstep(.6,1.,a)));
    gl_FragDepth=log2(1.+length(metres)*(1e12/149597870700.0))/log2(1.+20000.*1e12);
})");
        int linked=0;
        if(program)glGetProgramiv(program,GL_LINK_STATUS,&linked);
        if(!linked)return false;
        glGenVertexArrays(1,&vao);glBindVertexArray(vao);
        glGenBuffers(1,&buffer);glBindBuffer(GL_ARRAY_BUFFER,buffer);
        for(unsigned i=0;i<2;++i){
            glVertexAttribPointer(i,4,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(i*sizeof(glm::vec4)));
            glEnableVertexAttribArray(i);
        }
        glBindVertexArray(0);
        return true;
    }
    template<class Ships,class View,class Opacity>
    bool Queue(const Ships& ships,const View& view,Opacity opacity){
        batch.clear();
        for(const auto& ship:ships){
            if(ship.heat<=0 && ship.trail<=0 &&
               (ship.wakeId>=tracks.size() || tracks[ship.wakeId].path.empty()))continue;
            const float pixels=view.focalPixels/std::max(1.f,glm::length(V(ship.transform[3])));
            Append(ship,opacity(ship),view.time,pixels);
        }
        return !batch.empty();
    }
    void Draw(const glm::mat4& vp)const{
        glUseProgram(program);
        glUniformMatrix4fv(glGetUniformLocation(program,"viewProjection"),1,GL_FALSE,glm::value_ptr(vp));
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER,buffer);
        glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(batch.size()*sizeof(Vertex)),batch.data(),GL_STREAM_DRAW);
        glBlendFuncSeparate(GL_ONE,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);
        glDrawArrays(GL_TRIANGLES,0,GLsizei(batch.size()));
    }
    void Release(){
        if(vao)glDeleteVertexArrays(1,&vao);
        if(buffer)glDeleteBuffers(1,&buffer);
        if(program)glDeleteProgram(program);
        program=vao=buffer=0;
        tracks.clear();
    }
};
