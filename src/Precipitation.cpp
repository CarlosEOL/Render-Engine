#include "Precipitation.h"
#include "GrandDeck.h"
#include "glad/glad.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/gtc/type_ptr.hpp>

unsigned int compileShaderProgram(const char*,const char*);

namespace Precipitation {
namespace {
constexpr unsigned maxRain=3200,maxSnow=2600;
}

void Volume::Clear(){
    particles.clear();
    active=false;
    impacts=0;
}

float Volume::Random(){
    random+=0x9e3779b9u;
    return PlanetWeather::Unit(random);
}

float Volume::GroundAt(float x,float z) const {
    const auto grid=glm::clamp((glm::vec2(x,z)+radius)*((groundSamples-1)/(2*radius)),
        glm::vec2(0),glm::vec2(groundSamples-1));
    const auto cell=glm::min(glm::ivec2(grid),glm::ivec2(groundSamples-2));
    const auto f=grid-glm::vec2(cell);
    const int i=cell.y*groundSamples+cell.x;
    return glm::mix(glm::mix(ground[i],ground[i+1],f.x),
        glm::mix(ground[i+groundSamples],ground[i+groundSamples+1],f.x),f.y);
}

void Volume::Spawn(bool snow,bool fill,const glm::vec3& wind,float gravity){
    const float angle=Random()*glm::two_pi<float>();
    const float distance=radius*std::sqrt(Random());
    glm::vec2 horizontal=distance*glm::vec2(std::cos(angle),std::sin(angle));
    float height=top-.15f;
    const auto horizontalWind=glm::vec2(wind.x,wind.z);
    const float speed=glm::length(horizontalWind);
    // A crosswind also carries particles in through the upwind side.
    const bool fromSide=!fill && speed>.25f && Random()<speed/(speed+(snow?1.8f:8.f));
    if(fromSide){
        const auto upstream=-horizontalWind/speed;
        const float sideAngle=(Random()-.5f)*2.6f;
        horizontal=(upstream*std::cos(sideAngle)+glm::vec2(-upstream.y,upstream.x)*std::sin(sideAngle))*(radius-.35f);
    }
    const float floor=std::max(bottom,GroundAt(horizontal.x,horizontal.y)+.02f);
    if(floor>=height)return;
    if(fill || fromSide)height=glm::mix(floor,height,Random());
    const float scale=std::sqrt(gravity/9.80665f);
    const float fall=(snow?glm::mix(.48f,1.9f,Random()):glm::mix(5.2f,10.2f,Random()))*scale;
    const float size=snow?glm::mix(.006f,.026f,Random()):glm::mix(.0022f,.0065f,Random());
    const auto velocity=wind-glm::vec3(0,fall*(fill || fromSide?1.f:.55f),0);
    particles.push_back({{horizontal.x,height,horizontal.y},velocity,size,fall,Random()*glm::two_pi<float>(),snow});
}

void Volume::Update(const PlanetWeather::State& weather,const PlanetWeather::LocalConditions& conditions,
    const glm::dvec3& eye,double planetRadius,float gravity,double seconds){
    if(conditions.rain+conditions.snow<=.012f || !std::isfinite(seconds)){
        Clear();
        return;
    }
    const auto up=glm::normalize(eye);
    const auto movement=eye-previousEye;
    const double elapsed=seconds-previousTime;
    const bool refill=!active || seed!=weather.climate.seed || elapsed<0 || elapsed>.6 ||
        glm::dot(movement,movement)>16.0*16.0 || glm::dot(up,frame[1])<.9999;
    if(refill){
        particles.clear();
        const auto reference=std::abs(up.y)<.96?glm::dvec3(0,1,0):glm::dvec3(0,0,1);
        const auto east=glm::normalize(glm::cross(reference,up));
        frame=glm::dmat3(east,up,glm::cross(east,up));
        seed=weather.climate.seed;
        random=seed+static_cast<unsigned>(glm::mod(std::floor(seconds*2),16777216.0));
        active=true;
    }
    const glm::vec3 shift=refill?glm::vec3(0):glm::vec3(glm::transpose(frame)*movement);
    const float dt=refill?0.f:static_cast<float>(elapsed);
    previousEye=eye;
    previousTime=seconds;
    const auto& climate=weather.climate;
    const float season=climate.mappedEarth?PlanetTerrain::ArcticWinter(seconds):0.f;
    const float phase=static_cast<float>(std::remainder(seconds,glm::two_pi<double>()));
    const float gustPhase=static_cast<float>(std::remainder(seconds*1.6,glm::two_pi<double>()));
    const float curlPhase=static_cast<float>(std::remainder(seconds*1.1,glm::two_pi<double>()));
    if(refill || dt>0 || glm::dot(shift,shift)>.000001f){
        for(int z=0;z<groundSamples;++z)for(int x=0;x<groundSamples;++x){
            const auto sample=eye+frame*glm::dvec3(glm::mix(-radius,radius,x/float(groundSamples-1)),0,
                glm::mix(-radius,radius,z/float(groundSamples-1)));
            const auto normal=glm::normalize(sample);
            const double relief=planetRadius*PlanetTerrain::SurfaceElevation(glm::vec3(normal),climate.seed,phase,
                climate.seaLevel,.003f,static_cast<float>(2.0/planetRadius),climate.oceanOnly,&weather,
                climate.mappedEarth,season,climate.layeredTerrain);
            ground[z*groundSamples+x]=static_cast<float>(glm::dot(normal*(planetRadius+relief)-eye,frame[1]));
        }
    }
    gravity=glm::clamp(gravity,.5f,60.f);
    const auto wind3=glm::vec3(glm::transpose(frame)*glm::dvec3(conditions.wind));
    const glm::vec3 wind(wind3.x,0,wind3.z);
    // Gravity balanced by drag gives different terminal speeds for flakes
    // and drops. The closed-form step stays stable at uneven frame rates.
    unsigned rain=0,snow=0;
    const unsigned rainTarget=unsigned(maxRain*conditions.rain);
    const unsigned snowTarget=unsigned(maxSnow*conditions.snow);
    const auto airFlow=wind*.44f;
    std::erase_if(particles,[&](Particle& particle){
        particle.position-=shift;
        if(dt>0){
            const float gust=std::sin(gustPhase+particle.phase+particle.position.x*.12f);
            const float curl=std::cos(curlPhase+particle.phase+particle.position.z*.12f);
            const float flutter=particle.snow?.95f:.23f;
            const auto air=airFlow+glm::vec3(gust,0,curl)*flutter;
            const float drag=gravity/std::max(.1f,particle.terminalSpeed);
            const float passing=std::exp(-drag*dt);
            const auto target=air-glm::vec3(0,particle.terminalSpeed,0);
            const auto difference=particle.velocity-target;
            particle.position+=target*dt+difference*((1.f-passing)/drag);
            particle.velocity=target+difference*passing;
        }
        const auto& p=particle.position;
        if(p.x*p.x+p.z*p.z>radius*radius || p.y<bottom || p.y>top)return true;
        if(p.y<=GroundAt(p.x,p.z)){
            ++impacts;
            return true;
        }
        auto& count=particle.snow?snow:rain;
        if(count>=(particle.snow?snowTarget:rainTarget))return true;
        ++count;
        return false;
    });
    for(;rain<rainTarget;++rain)Spawn(false,refill,airFlow,gravity);
    for(;snow<snowTarget;++snow)Spawn(true,refill,airFlow,gravity);
}

bool Renderer::Initialize(){
    const auto vertex=R"(#version 330 core
layout(location=0) in vec3 positionMetres;
layout(location=1) in vec2 shape;
layout(location=2) in vec2 appearance;
uniform mat4 viewProjection;
out vec3 relativeMetres;
out vec2 coordinate, material;
void main(){
    relativeMetres=positionMetres;
    coordinate=shape;
    material=appearance;
    gl_Position=viewProjection*vec4(positionMetres/149597870700.0,1);
}
)";
    const auto fragment=std::string("#version 330 core\n")+PlanetWeather::LightningShaderFunctions()+R"(
in vec3 relativeMetres;
in vec2 coordinate,material;
out vec4 color;
uniform float daylight;
uniform bool logarithmicDepth;
void main(){
    float snow=max(0.,material.x);
    float profile=mix(abs(coordinate.x),length(coordinate),snow);
    float alpha=(1.0-smoothstep(.08,1.0,profile))*(1.0-smoothstep(.37,1.0,abs(coordinate.y)));
    if(alpha<.004)discard;
    vec3 base=mix(vec3(.54,.69,.84),vec3(.81,.89,1.0),snow);
    if(material.x<0.){
        // Cool rim light on the droplets and a warm sliver of the brass
        // ceiling fixture. A negative tag is reserved for indoor showers.
        float glint=exp(-62.*pow(abs(coordinate.x+.29),2.));
        base=vec3(.57,.83,.97)+glint*vec3(.88,.63,.38);
    }
    vec3 delta=weatherLightning.xyz-relativeMetres;
    // A flake/drop scatters the flash over a wide range of angles.
    float flash=weatherLightning.w*16e6/(dot(delta,delta)+1.8e6);
    vec3 light=vec3(.13+.66*daylight)+vec3(.69,.80,1.)*flash;
    color=vec4(base*light*alpha*material.y,0);
    gl_FragDepth=logarithmicDepth?log2(1.0+length(relativeMetres)*(1e12/149597870700.0))
        /log2(1.0+20000.0*1e12):gl_FragCoord.z;
}
)";
    program=compileShaderProgram(vertex,fragment.c_str());
    GLint linked=0;
    glGetProgramiv(program,GL_LINK_STATUS,&linked);
    if(!linked){Release();return false;}
    glGenVertexArrays(1,&vao);
    glGenBuffers(1,&buffer);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER,buffer);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,position)));
    glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,shape)));
    glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,appearance)));
    for(unsigned i=0;i<3;++i)glEnableVertexAttribArray(i);
    glBindVertexArray(0);
    return true;
}

void Renderer::Render(const glm::mat4& viewProjection,bool logarithmic,const glm::dvec3& offsetAu,
    double radiusAu,const glm::dmat3& rotation,const glm::vec3& towardLight,float gravity,double seconds,
    const PlanetWeather::State& weather,const PlanetWeather::LocalConditions& conditions){
    const auto eye=glm::transpose(rotation)*offsetAu*Astronomy::metresPerAu;
    volume.Update(weather,conditions,eye,radiusAu*Astronomy::metresPerAu,gravity,seconds);
    const auto frame=glm::mat3(rotation*volume.Frame());
    vertices.clear();
    // Cull only the draw. Keep off-screen particles moving and colliding so
    // a camera turn reveals the same storm. Each plane is in camera metres.
    const auto rows=glm::transpose(viewProjection);
    std::array<glm::vec4,4> planes{rows[3]+rows[0],rows[3]-rows[0],rows[3]+rows[1],rows[3]-rows[1]};
    for(auto& plane:planes){
        plane.w*=static_cast<float>(Astronomy::metresPerAu);
        plane/=std::max(1e-12f,glm::length(glm::vec3(plane)));
    }
    for(const auto& particle:volume.Particles()){
        const auto p=frame*particle.position;
        const float halfLength=particle.snow?particle.size:std::max(particle.size,glm::length(particle.velocity)*.006f);
        const auto center=glm::vec4(p,1.f);
        const float margin=halfLength+particle.size;
        if(glm::dot(planes[0],center)<-margin || glm::dot(planes[1],center)<-margin ||
           glm::dot(planes[2],center)<-margin || glm::dot(planes[3],center)<-margin)continue;
        const float distance=glm::length(p);
        if(distance<.25f || shelters.Covers(p,margin))continue;
        const float edge=(1-glm::smoothstep(radius-3.f,radius,glm::length(glm::vec2(particle.position.x,particle.position.z))))
            *glm::smoothstep(.25f,.70f,distance)
            *glm::smoothstep(bottom,bottom+2.f,particle.position.y)
            *(1-glm::smoothstep(top-2.f,top,particle.position.y));
        if(edge<=.001f)continue;
        const auto toward=p/distance;
        glm::vec3 along=particle.snow?frame[1]:glm::normalize(frame*particle.velocity);
        glm::vec3 across=glm::cross(toward,along);
        const float acrossLength=glm::length(across);
        if(acrossLength<.025f){
            across=glm::cross(toward,frame[0]);
            along=glm::normalize(glm::cross(across,toward));
        }
        across=glm::normalize(across)*particle.size;
        along*=halfLength;
        const glm::vec2 look(particle.snow?1.f:0.f,edge*(particle.snow?.66f:.49f));
        const Vertex a{p-across-along,{-1,-1},look},b{p+across-along,{1,-1},look};
        const Vertex c{p+across+along,{1,1},look},d{p-across+along,{-1,1},look};
        vertices.insert(vertices.end(),{a,b,c,a,c,d});
    }
    const auto flash=glm::vec4(glm::vec3(rotation*glm::dvec3(conditions.bolt)),conditions.flash);
    Draw(viewProjection,logarithmic,flash,glm::smoothstep(-.16f,.20f,glm::dot(frame[1],towardLight)));
}

// A short pressurised fall from each ceiling nozzle, in the ship frame.
// Batched separately from outdoor precipitation so it also works in space.
void Renderer::Shower(const glm::mat4& viewProjection,glm::vec3 plate,const glm::mat3& axes,double seconds){
    if(glm::dot(plate,plate)>30.f*30.f || (!program && !Initialize()))return;
    vertices.clear();
    const auto streak=[&](glm::vec3 p,glm::vec3 along,float size,float alpha){
        auto side=glm::cross(p,along);
        const float length=glm::length(side);
        if(length<1e-6f)return;
        side*=size/length;
        const glm::vec2 look(-1,alpha*glm::smoothstep(.035f,.20f,glm::length(p)));
        const Vertex a{p-side-along,{-1,-1},look},b{p+side-along,{1,-1},look};
        const Vertex c{p+side+along,{1,1},look},d{p-side+along,{-1,1},look};
        vertices.insert(vertices.end(),{a,b,c,a,c,d});
    };
    constexpr float fall=GrandDeck::showerPlate.y-GrandDeck::floor-GrandDeck::waterHeight,gravity=9.81f;
    constexpr int n=GrandDeck::nozzleRadius;
    for(int z=-n;z<=n;++z)for(int x=-n;x<=n;++x){
        const unsigned seed=unsigned((z+n)*(2*n+1)+x+n);
        const auto nozzle=plate+(axes[0]*float(x)+axes[2]*float(z))*GrandDeck::nozzleSpacing;
        const float speed=1.8f+.64f*PlanetWeather::Unit(seed+91);
        const float duration=(std::sqrt(speed*speed+2.f*gravity*fall)-speed)/gravity;
        const float start=static_cast<float>(glm::mod(seconds/duration+PlanetWeather::Unit(seed+17),1.));
        // Smooth pencil jets separate into droplets as gravity accelerates them.
        const float jetLength=.24f+.29f*PlanetWeather::Unit(seed+43);
        streak(nozzle-axes[1]*(.5f*jetLength),axes[1]*(.5f*jetLength),.0034f,.32f);
        for(int i=0;i<14;++i){
            const float t=glm::fract(start+float(i)/14.f)*duration;
            const float distance=t*(speed+.5f*gravity*t);
            const float half=std::min({distance,fall-distance,.011f*(speed+gravity*t)});
            const auto spray=axes[0]*(PlanetWeather::Unit(seed*14+i+281)-.5f)+
                             axes[2]*(PlanetWeather::Unit(seed*14+i+2117)-.5f);
            const auto point=nozzle+spray*(.11f*t)-axes[1]*distance;
            const float size=PlanetWeather::Unit(seed*14+i+157);
            streak(point,(axes[1]-spray*(.11f/(speed+gravity*t)))*half,
                   .0024f+.0021f*size,.26f+.29f*size);
        }
        // Short arcs of spray at the surface of the bath.
        const float splash=glm::fract(start*5.f);
        const auto contact=nozzle-axes[1]*fall;
        const auto jet=axes[0]*(PlanetWeather::Unit(seed+161)-.5f)+axes[2]*(PlanetWeather::Unit(seed+353)-.5f);
        streak(contact+.13f*splash*jet+axes[1]*(.24f*splash*(1.f-splash)),
               .007f*(jet+axes[1]*(1.f-2.f*splash)),.005f,.7f);
    }
    Draw(viewProjection,true,{},1.f);
}

void Renderer::Draw(const glm::mat4& viewProjection,bool logarithmic,glm::vec4 flash,float daylight){
    if(vertices.empty())return;
    const bool blend=glIsEnabled(GL_BLEND),cull=glIsEnabled(GL_CULL_FACE);
    GLint src,dst,srcA,dstA;
    glGetIntegerv(GL_BLEND_SRC_RGB,&src);glGetIntegerv(GL_BLEND_DST_RGB,&dst);
    glGetIntegerv(GL_BLEND_SRC_ALPHA,&srcA);glGetIntegerv(GL_BLEND_DST_ALPHA,&dstA);
    glEnable(GL_BLEND);glBlendFuncSeparate(GL_ONE,GL_ONE,GL_ZERO,GL_ONE);
    glDisable(GL_CULL_FACE);glDepthMask(GL_FALSE);
    glUseProgram(program);
    glUniform4fv(glGetUniformLocation(program,"weatherLightning"),1,glm::value_ptr(flash));
    glUniform1f(glGetUniformLocation(program,"daylight"),daylight);
    glUniform1i(glGetUniformLocation(program,"logarithmicDepth"),logarithmic);
    glUniformMatrix4fv(glGetUniformLocation(program,"viewProjection"),1,GL_FALSE,glm::value_ptr(viewProjection));
    glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,buffer);
    glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(vertices.size()));
    glBindVertexArray(0);glDepthMask(GL_TRUE);
    glBlendFuncSeparate(src,dst,srcA,dstA);
    if(!blend)glDisable(GL_BLEND);
    if(cull)glEnable(GL_CULL_FACE);
}

void Renderer::Release(){
    if(buffer)glDeleteBuffers(1,&buffer);
    if(vao)glDeleteVertexArrays(1,&vao);
    if(program)glDeleteProgram(program);
    program=vao=buffer=0;
    volume.Clear();
}
}
