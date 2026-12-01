#pragma once

#include "PlanetVegetation.h"
#ifdef RENDER_ENGINE_DX12
#include "dx12/Dx12SceneBridge.h"
#endif

class OceanPlants {
public:
    bool Initialize() {
        const char* vertex=R"(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 color;
layout(location=3) in vec4 rootScale;
layout(location=4) in vec4 variation;
uniform mat4 viewProjection;
uniform mat3 tangentFrame;
uniform vec2 current;
uniform float swayPhase;
out vec3 relativeMetres,leafNormal,leafColor;
void main(){
    float c=cos(variation.x),s=sin(variation.x);
    mat2 turn=mat2(c,-s,s,c);
    vec3 p=position,n=normal;
    p.xz=turn*p.xz;
    n.xz=turn*n.xz;
    float pulse=swayPhase+variation.y;
    vec2 bend=current*(.72+.38*sin(pulse))+vec2(sin(pulse+p.y*.69),cos(pulse+p.y*.58))*.15;
    float flex=p.y/(.65+p.y);
    p.xz+=bend*p.y*flex;
    n.y-=dot(bend,n.xz)*flex*(2.0-flex);
    relativeMetres=rootScale.xyz+tangentFrame*(p*rootScale.w);
    leafNormal=tangentFrame*n;
    leafColor=color*variation.z;
    gl_Position=viewProjection*vec4(relativeMetres/149597870700.0,1);
}
)";
        const char* fragment=R"(#version 330 core
in vec3 relativeMetres,leafNormal,leafColor;
uniform vec3 lightDirection;
uniform float daylight;
out vec4 result;
void main(){
    vec3 normal=normalize(leafNormal)*(gl_FrontFacing?1.0:-1.0);
    float incidence=dot(normal,lightDirection);
    vec3 light=vec3(.044,.060,.075)+daylight*(vec3(.21,.31,.36)+max(incidence,0.0)*vec3(.62,.70,.62));
    light+=daylight*max(-incidence,0.0)*vec3(.25,.52,.20);
    result=vec4(leafColor*light,0);
    gl_FragDepth=log2(1.0+length(relativeMetres)*(1e12/149597870700.0))/log2(1.0+20000.0*1e12);
}
)";
        program=compileShaderProgram(vertex,fragment);
        GLint linked=0;
        glGetProgramiv(program,GL_LINK_STATUS,&linked);
        if(!linked){Release();return false;}

        std::vector<Vertex> mesh;
        for(int kind=0;kind<3;++kind){
            first[kind]=static_cast<GLint>(mesh.size());
            GrowMesh(mesh,kind);
            count[kind]=static_cast<GLsizei>(mesh.size())-first[kind];
        }
        glGenVertexArrays(1,&vao);
        glGenBuffers(1,&vertices);
        glGenBuffers(1,&instances);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER,vertices);
        glBufferData(GL_ARRAY_BUFFER,mesh.size()*sizeof(Vertex),mesh.data(),GL_STATIC_DRAW);
        const std::array<std::size_t,3> offsets{offsetof(Vertex,position),offsetof(Vertex,normal),offsetof(Vertex,color)};
        for(unsigned i=0;i<offsets.size();++i){
            glVertexAttribPointer(i,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsets[i]));
            glEnableVertexAttribArray(i);
        }
        glBindBuffer(GL_ARRAY_BUFFER,instances);
        for(unsigned i=0;i<2;++i){
            glVertexAttribPointer(3+i,4,GL_FLOAT,GL_FALSE,sizeof(Instance),reinterpret_cast<void*>(i*sizeof(glm::vec4)));
            glEnableVertexAttribArray(3+i);
            glVertexAttribDivisor(3+i,1);
        }
        glBindVertexArray(0);
        return true;
    }

    void Render(const glm::mat4& vp,const glm::dmat3& rotation,const glm::dvec3& relativeCameraAu,
        const glm::vec3& light,const glm::vec3& front,double radius,unsigned seed,double seconds,const PlanetWeather::State& weather) {
        const auto localCamera=glm::transpose(rotation)*relativeCameraAu*Astronomy::metresPerAu;
        const auto up=glm::normalize(localCamera);
        if(std::abs(up.y)>.88)return;
        const auto surface=up*radius;
        if(glm::length(surface-cacheCentre)>11.0){
            Populate(up,radius,seed);
            cacheCentre=surface;
        }
        for(auto& batch:batches)batch.clear();
        for(const auto& plant:plants){
            const auto relative=rotation*(plant.root-localCamera);
            const auto limit=plant.kind==2?54.0:42.0;
            if(glm::dot(relative,relative)>limit*limit || glm::dot(relative,glm::dvec3(front)) < -5.0)continue;
            auto& batch=batches[plant.kind];
            if(batch.size()<320)batch.push_back({glm::vec4(glm::vec3(relative),plant.scale),plant.variation});
        }
        if(std::all_of(batches.begin(),batches.end(),[](const auto& batch){return batch.empty();}))return;
        const auto east=glm::normalize(glm::cross(glm::dvec3(0,1,0),up));
        const auto north=glm::cross(up,east);
        const glm::mat3 frame(rotation*glm::dmat3(east,up,north));
        const auto wind=glm::dvec3(PlanetWeather::SurfaceWind(weather,glm::vec3(up)));
        const glm::vec2 flow(glm::dot(wind,east),glm::dot(wind,north));
        const auto current=flow*(.036f/(1.f+glm::length(flow)*.065f));

        const bool culling=glIsEnabled(GL_CULL_FACE)==GL_TRUE;
        glDisable(GL_CULL_FACE);
        glUseProgram(program);
        glUniformMatrix4fv(glGetUniformLocation(program,"viewProjection"),1,GL_FALSE,glm::value_ptr(vp));
        glUniformMatrix3fv(glGetUniformLocation(program,"tangentFrame"),1,GL_FALSE,glm::value_ptr(frame));
        glUniform3fv(glGetUniformLocation(program,"lightDirection"),1,glm::value_ptr(light));
        glUniform2fv(glGetUniformLocation(program,"current"),1,glm::value_ptr(current));
        glUniform1f(glGetUniformLocation(program,"swayPhase"),static_cast<float>(std::remainder(seconds*1.13,glm::two_pi<double>())));
        glUniform1f(glGetUniformLocation(program,"daylight"),glm::smoothstep(-.12f,.26f,glm::dot(glm::vec3(rotation*up),light)));
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER,instances);
        for(unsigned kind=0;kind<batches.size();++kind){
            auto& batch=batches[kind];
            if(batch.empty())continue;
            glBufferData(GL_ARRAY_BUFFER,batch.size()*sizeof(Instance),batch.data(),GL_DYNAMIC_DRAW);
#ifdef RENDER_ENGINE_DX12
            NativeDX12::SetRayMaterial({NativeDX12::RayKind::Submerged,NativeDX12::RaySpace::RelativeMetres,
                {0.18f,.31f,.08f},0.02f});
#endif
            glDrawArraysInstanced(GL_TRIANGLES,first[kind],count[kind],static_cast<GLsizei>(batch.size()));
            drawn+=batch.size();
        }
#ifdef RENDER_ENGINE_DX12
        NativeDX12::SetRayMaterial({});
#endif
        glBindVertexArray(0);
        if(culling)glEnable(GL_CULL_FACE);
    }

    void ClearCount(){drawn=0;}
    std::size_t Drawn() const {return drawn;}
    void Release(){
        if(program)glDeleteProgram(program);
        if(vao)glDeleteVertexArrays(1,&vao);
        if(vertices)glDeleteBuffers(1,&vertices);
        if(instances)glDeleteBuffers(1,&instances);
        program=vao=vertices=instances=0;
        cacheCentre=glm::dvec3(0);
        plants.clear();
        ClearCount();
    }

private:
    struct Vertex{glm::vec3 position,normal,color;};
    struct Instance{glm::vec4 rootScale,variation;};
    struct Plant{glm::dvec3 root;glm::vec4 variation;float scale;unsigned kind;};

    void Populate(const glm::dvec3& up,double radius,unsigned seed){
        plants.clear();
        constexpr double spacing=3.5;
        const double theta=std::atan2(up.z,up.x),latitude=std::asin(up.y);
        const int columns=static_cast<int>(std::round(glm::two_pi<double>()*radius/spacing));
        const double longitudeStep=glm::two_pi<double>()/columns;
        const int centreX=static_cast<int>(std::floor(theta/longitudeStep));
        const int centreY=static_cast<int>(std::floor(latitude*radius/spacing));
        const int extent=static_cast<int>(std::ceil(68.0/(spacing*std::cos(latitude))));
        for(int dy=-20;dy<=20;++dy)for(int dx=-extent;dx<=extent;++dx){
            const int column=((centreX+dx)%columns+columns)%columns,row=centreY+dy;
            const unsigned key=seed^(static_cast<unsigned>(column)*73856093u)^(static_cast<unsigned>(row)*19349663u);
            const double lon=(column+.12+.76*PlanetVegetation::Unit(key+7))*longitudeStep;
            const double lat=(row+.12+.76*PlanetVegetation::Unit(key+13))*spacing/radius;
            const glm::dvec3 radial(std::cos(lat)*std::cos(lon),std::sin(lat),std::cos(lat)*std::sin(lon));
            const auto offset=(radial-up)*radius;
            if(glm::dot(offset,offset)>68.0*68.0)continue;
            const auto n=glm::vec3(radial);
            const auto geography=PlanetTerrain::EarthGeography(n,false);
            if(geography.y<=.5f || geography.z>=.5f)continue;
            const float depth=PlanetTerrain::WaterDepthMetres(n,seed,0.f,radius,true);
            if(depth<.75f || depth>32.f)continue;

            const auto metres=radial*radius;
            const float bed=static_cast<float>(.5+.5*std::sin(glm::dot(metres,glm::dvec3(.076,.049,-.107)))
                *std::sin(glm::dot(metres,glm::dvec3(-.159,.087,.052))));
            const float latitudeWeight=std::abs(n.y);
            const float placement=PlanetVegetation::Unit(key+23);
            unsigned kind=0;
            if(latitudeWeight>.26f && depth>3.5f && placement<.16f+.26f*bed)kind=2;
            else if((placement<.35f || depth>17.f) && depth<25.f)kind=1;
            else if(depth>17.f || placement>.35f+.60f*bed)continue;
            const float scale=std::min(.65f+.84f*PlanetVegetation::Unit(key+29),depth/(kind==2?4.8f:1.2f));
            plants.push_back({radial*(radius-depth-.045),
                {PlanetVegetation::Unit(key+31)*glm::two_pi<float>(),PlanetVegetation::Unit(key+37)*glm::two_pi<float>(),
                 .79f+.43f*PlanetVegetation::Unit(key+41),0},scale,kind});
        }
    }

    static void Ribbon(std::vector<Vertex>& mesh,const glm::vec3& start,const glm::vec3& end,
        const glm::vec3& bow,const glm::vec3& side,float width,const glm::vec3& color,int segments){
        const auto sample=[&](float u,float edge){
            const auto tangent=end-start+bow*(1.0f-2.0f*u);
            const auto point=glm::mix(start,end,u)+bow*(u*(1.0f-u));
            const float taper=glm::mix(.64f,1.0f,std::sin(u*glm::pi<float>()))*(1.0f-.95f*u*u);
            const auto normal=glm::normalize(glm::cross(side,tangent));
            return Vertex{point+side*(edge*width*taper*(1.f+.16f*std::sin(u*19.0f))),normal,
                color*(.58f+.53f*u)};
        };
        for(int segment=0;segment<segments;++segment){
            const float a=static_cast<float>(segment)/segments,b=static_cast<float>(segment+1)/segments;
            const auto left=sample(a,-1.f),right=sample(a,1.f),leftNext=sample(b,-1.f),rightNext=sample(b,1.f);
            mesh.insert(mesh.end(),{left,right,leftNext,right,rightNext,leftNext});
        }
    }

    static void GrowMesh(std::vector<Vertex>& mesh,int kind){
        if(kind==2){
            const glm::vec3 olive(.25f,.34f,.064f);
            Ribbon(mesh,{0,0,0},{.25f,3.65f,-.14f},{.07f,0,.24f},{1,0,0},.044f,olive,13);
            for(int j=0;j<9;++j){
                const float h=.62f+.31f*j,angle=2.4f*j;
                const glm::vec3 outward(std::cos(angle),0,std::sin(angle)),side(-outward.z,0,outward.x);
                const glm::vec3 root(.25f*h/3.65f,h,-.14f*h/3.65f+.24f*(h/3.65f)*(1.f-h/3.65f));
                Ribbon(mesh,root,root+outward*(.82f-.043f*j)+glm::vec3(0,.64f,0),
                    side*.31f+glm::vec3(0,.42f,0),side,.145f,olive*(.84f+.12f*(j%3)),7);
            }
            return;
        }
        const bool grass=kind==0;
        const glm::vec3 tint=grass?glm::vec3(.16f,.39f,.063f):glm::vec3(.34f,.25f,.065f);
        for(int j=0;j<(grass?8:5);++j){
            const float angle=j*2.399963f;
            const glm::vec3 outward(std::cos(angle),0,std::sin(angle)),side(-outward.z,0,outward.x);
            const float height=.38f+.45f*PlanetVegetation::Unit(437u+j*37u),spread=.11f+.20f*PlanetVegetation::Unit(761u+j*11u);
            const auto root=outward*.035f,end=outward*spread+glm::vec3(0,height,0);
            Ribbon(mesh,root,end,outward*-.21f+side*.13f,side,grass?.027f:.056f,tint,6);
            if(!grass){
                const auto leaf=glm::mix(root,end,.46f);
                Ribbon(mesh,leaf,leaf+outward*.18f+side*.22f+glm::vec3(0,.25f,0),outward*.19f,side,.052f,tint*1.16f,4);
            }
        }
    }

    GLuint program=0,vao=0,vertices=0,instances=0;
    std::array<GLint,3> first{};
    std::array<GLsizei,3> count{};
    std::array<std::vector<Instance>,3> batches;
    std::vector<Plant> plants;
    glm::dvec3 cacheCentre{0};
    std::size_t drawn=0;
};
