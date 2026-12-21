#pragma once

#include "Astronomy.h"
#include "Wildlife.h"
#include "WildlifeContacts.h"
#include "WildlifeTissue.h"
#include "MarineAnimalGeometry.h"
#include "MarineAnimalShaders.h"
#ifdef RENDER_ENGINE_DX12
#include "dx12/Dx12SceneBridge.h"
#endif
#include "glad/glad.h"
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <cstddef>
#include <array>
#include <cstdint>
#include <limits>
#include <cmath>
#include <vector>

unsigned int compileShaderProgram(const char*,const char*);

class OceanFish {
#ifdef RENDER_SANDBOX
    friend struct SandboxWildlife;
#endif
public:
    // Keep these indices in sync with the animalKind shader uniform.
    using Kind=Wildlife::Kind;
    using enum Wildlife::Kind;
    static constexpr unsigned BatchCount=2*KindCount;
    bool Initialize(){
        const auto fragment=MarineAnimalShaders::Fragment();
        program=compileShaderProgram(MarineAnimalShaders::Vertex,fragment.c_str());
        GLint linked=0;
        glGetProgramiv(program,GL_LINK_STATUS,&linked);
        if(!linked){Release();return false;}
        std::vector<Vertex> mesh;
        for(unsigned i=0;i<BatchCount;++i){
            const auto animal=i%KindCount;
            const bool close=i<KindCount;
            using namespace MarineAnimalGeometry;
            const auto model=animal==Turtle?SeaTurtle(close):
                animal==Fish?FishMesh(FishType::Silver,close):
                animal>=BlueTang?FishMesh(static_cast<FishType>(animal-BlueTang+1),close):
                Build(animal==Dolphin,close);
            vertexStart[i]=static_cast<int>(mesh.size());
            vertexCount[i]=static_cast<int>(model.size());
            mesh.insert(mesh.end(),model.begin(),model.end());
        }
        glGenVertexArrays(1,&vao);
        glGenBuffers(1,&vertices);
        glGenBuffers(1,&instances);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER,vertices);
        glBufferData(GL_ARRAY_BUFFER,mesh.size()*sizeof(Vertex),mesh.data(),GL_STATIC_DRAW);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);
        glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,normal)));
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,color)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(6,1,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,part)));
        glEnableVertexAttribArray(6);
        glBindBuffer(GL_ARRAY_BUFFER,instances);
        for(unsigned i=0;i<3;++i){
            glVertexAttribPointer(3+i,4,GL_FLOAT,GL_FALSE,sizeof(Instance),reinterpret_cast<void*>(i*sizeof(glm::vec4)));
            glEnableVertexAttribArray(3+i);
            glVertexAttribDivisor(3+i,1);
        }
        glVertexAttribPointer(7,4,GL_FLOAT,GL_FALSE,sizeof(Instance),reinterpret_cast<void*>(offsetof(Instance,inertia)));
        glEnableVertexAttribArray(7);
        glVertexAttribDivisor(7,1);
        glBindVertexArray(0);
        return true;
    }

    template<class WaterDepth>
    void Render(const glm::mat4& viewProjection,const glm::dmat3& rotation,const glm::dvec3& relativeCameraAu,
        double surfaceRadiusMetres,const glm::vec3& toLight,double seconds,unsigned seed,
        bool submerged,bool earth,WaterDepth waterDepth,Wildlife::Scope sync={}){
        const auto cameraLocal=glm::transpose(rotation)*relativeCameraAu*Astronomy::metresPerAu;
        const float depth=static_cast<float>(surfaceRadiusMetres-glm::length(cameraLocal));
        if(depth>155.f || depth< -85.f)return;
        const auto up=glm::normalize(cameraLocal);
        if(shared!=bool(sync.view) || (!sync.view && haveTime && (seconds<lastTime || seconds-lastTime>10.0)))Reset();
        shared=sync.view!=nullptr;
        stepRemainder+=!shared && haveTime?std::min(seconds-lastTime,.24):0.0;
        haveTime=true;
        lastTime=seconds;
#ifdef RENDER_ENGINE_DX12
        const bool rayAnimals=NativeDX12::CapturingRayScene();
#else
        constexpr bool rayAnimals=false;
#endif
        if(submerged || rayAnimals)
            Populate(submerged?cameraLocal:up*(surfaceRadiusMetres-5.),surfaceRadiusMetres,seed,earth,waterDepth);
        constexpr double step=.025;
        while(stepRemainder>=step){
            for(auto& school:schools){
                const auto before=school.caught;
                Wildlife::Swim(school,static_cast<float>(step));
                caught+=school.caught-before;
            }
            stepRemainder-=step;
        }
        for(auto& batch:visible)batch.clear();
        // A small fish under a zoom lens needs the same detail as one at arm's length.
        GLint viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);
        const float focalPixels=.5f*viewport[3]*glm::length(glm::vec3(
            viewProjection[0][1],viewProjection[1][1],viewProjection[2][1]));
        const auto queue=[&](Kind animal,const glm::dvec3& location,const glm::vec3& heading,float scale,float phase,float tint,
                             glm::vec3 velocity,WildlifeTissue::Motion* tissue,unsigned member=0,float life=0,float roll=0,float bend=0){
            const auto relative=glm::vec3(rotation*(location-cameraLocal));
            // Share a single shoulder pose with the scanner and the shader.
            // These two instance channels are otherwise used by drifting prey.
            if(animal==Turtle)TurtleStroke(phase,tint,bend,roll);
            // 12 m scanner plus the third-person boom and a large animal's tail.
            if(glm::dot(relative,relative)<24.f*24.f)
                AddBody(animal,location,glm::dvec3(heading),up,scale,phase,tint,life<=0,bend,roll);
            if(life>0 && (!drift.length || glm::length(relative)<glm::length(drift.offset)))
                drift={relative,glm::vec3(rotation*glm::dvec3(heading)),scale};
            const auto clip=viewProjection*glm::vec4(relative/static_cast<float>(Astronomy::metresPerAu),1);
            const float size=focalPixels*scale;
            const float margin=1.7f*size/(std::max(1,viewport[3])*float(Astronomy::metresPerAu));
            const bool onScreen=clip.w+margin>0 && std::max(std::abs(clip.x),std::abs(clip.y))<=clip.w+margin;
            if(!rayAnimals && !onScreen)return;
            if(onScreen && life>0)++drifting;
            const bool close=onScreen && size>78.f*std::max(0.f,clip.w)*float(Astronomy::metresPerAu);
            glm::vec4 inertia{};
            if(close && life<=0){
                // Pod members and grazing turtles travel on analytic paths.
                // Keep only their visible histories, keyed by spawn identity.
                if(!tissue){
                    const auto it=std::find_if(visitors.begin(),visitors.end(),[&](const auto& v){
                        return v.kind==animal && v.member==member;
                    });
                    tissue=it==visitors.end()?&visitors.emplace_back(Visitor{animal,member}).motion:&it->motion;
                }
                const auto delay=tissue->Swim(seconds,velocity,animal,scale);
                const auto fade=1.f-glm::smoothstep(.52f*size,size,78.f*std::max(0.f,clip.w)*float(Astronomy::metresPerAu));
                inertia=glm::vec4(glm::mat3(rotation)*delay*(fade/scale),fade);
            }
            visible[animal+(close?0:KindCount)].push_back({glm::vec4(relative,scale),glm::vec4(glm::vec3(rotation*glm::dvec3(heading)),bend),
                glm::vec4(life,phase,tint,roll),inertia});
        };
        if(submerged || rayAnimals){
            for(auto& school:schools){
                if(glm::length(school.origin-cameraLocal)>39)continue;
                float residual=static_cast<float>(stepRemainder);
                if(sync.view){
                    Wildlife::Site site{{sync.system,sync.body,seed,school.cell},school.depth,school.maxDepth,school.tropical};
                    const auto before=school.caught;
                    if(!sync.view->Observe(site,seconds,school,residual))continue;
                    if(school.caught>before)caught+=school.caught-before;
                }
                for(std::size_t i=0;i<school.count;++i){
                    const auto& fish=school.members[i];
                    const glm::vec3 p=fish.position+fish.velocity*residual;
                    const auto location=school.origin+school.frame*glm::dvec3(p);
                    const double water=waterDepth(glm::vec3(glm::normalize(location)));
                    if(surfaceRadiusMetres-glm::length(location)>water-.20 || water<1)continue;
                    queue(fish.kind,location,glm::vec3(school.frame*glm::dvec3(FlockSteering::Direction(fish.velocity))),
                        fish.scale,fish.phase+residual*StrokeRate(fish),fish.tint,
                        glm::mat3(school.frame)*fish.velocity,&school.tissue[fish.id]);
                }
                const auto& dead=school.dead;
                if(dead.remaining>0){
                    const auto& fish=dead.prey;
                    const auto location=school.origin+school.frame*glm::dvec3(dead.joint[1]+dead.velocity[1]*residual);
                    const auto forward=FlockSteering::Direction(dead.joint[0]-dead.joint[1]);
                    const auto side=FlockSteering::Direction(glm::cross(forward,glm::vec3(0,1,0)));
                    const auto tail=FlockSteering::Direction(dead.joint[2]-dead.joint[1]);
                    if(surfaceRadiusMetres-glm::length(location)<waterDepth(glm::vec3(glm::normalize(location)))-.12)
                        queue(fish.kind,location,glm::vec3(school.frame*glm::dvec3(forward)),fish.scale,
                            glm::dot(tail,side),fish.tint,{},nullptr,0,dead.remaining,dead.roll,glm::dot(tail,glm::cross(side,forward)));
                }
                if(school.hasShark){
                    const auto& shark=school.shark;
                    const auto location=school.origin+school.frame*glm::dvec3(shark.position+shark.velocity*residual);
                    const double water=waterDepth(glm::vec3(glm::normalize(location)));
                    if(surfaceRadiusMetres-glm::length(location)<water-.6 && water>3)
                        queue(Shark,location,glm::vec3(school.frame*glm::dvec3(FlockSteering::Direction(shark.velocity))),
                            shark.scale,shark.phase+residual*StrokeRate(shark),shark.tint,
                            glm::mat3(school.frame)*shark.velocity,&school.sharkTissue);
                }
            }
            if(earth && std::abs(up.y)<.57 && depth<52.f)
                AddTurtles(cameraLocal,surfaceRadiusMetres,seconds,seed,waterDepth,queue);
        }
        AddDolphins(cameraLocal,surfaceRadiusMetres,seconds,seed,submerged || rayAnimals,waterDepth,queue);
        std::erase_if(visitors,[&](const auto& v){return v.motion.last!=seconds;});
        if(std::all_of(visible.begin(),visible.end(),[](const auto& batch){return batch.empty();}))return;
        const bool blend=glIsEnabled(GL_BLEND),cull=glIsEnabled(GL_CULL_FACE);
        glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
        glUseProgram(program);
        glUniformMatrix4fv(glGetUniformLocation(program,"viewProjection"),1,GL_FALSE,glm::value_ptr(viewProjection));
        const auto worldUp=glm::vec3(rotation*up);
        glUniform3fv(glGetUniformLocation(program,"localUp"),1,glm::value_ptr(worldUp));
        glUniform3fv(glGetUniformLocation(program,"lightDirection"),1,glm::value_ptr(toLight));
        glUniform1f(glGetUniformLocation(program,"daylight"),glm::smoothstep(-.16f,.25f,glm::dot(worldUp,toLight)));
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER,instances);
        for(unsigned i=0;i<BatchCount;++i){
            if(visible[i].empty())continue;
            const unsigned animal=i%KindCount;
            glUniform1i(glGetUniformLocation(program,"animalKind"),animal);
            glBufferData(GL_ARRAY_BUFFER,visible[i].size()*sizeof(Instance),visible[i].data(),GL_DYNAMIC_DRAW);
#ifdef RENDER_ENGINE_DX12
            constexpr glm::vec3 colors[KindCount]={{.18f,.31f,.31f},{.47f,.49f,.50f},{.25f,.36f,.43f},
                {.26f,.24f,.09f},{.04f,.22f,.84f},{.98f,.26f,.065f},{.86f,.71f,.25f}};
            if(rayAnimals){
                NativeDX12::RayMaterial finish{animal==Dolphin?NativeDX12::RayKind::Solid:NativeDX12::RayKind::Submerged,
                    NativeDX12::RaySpace::RelativeMetres,colors[animal],.06f};
                finish.roughness=animal==Dolphin?.32f:animal==Shark?.43f:animal==Turtle?.48f:.36f;
                NativeDX12::SetRayMaterial(finish,animal!=Dolphin && !submerged);
            }
#endif
            glDrawArraysInstanced(GL_TRIANGLES,vertexStart[i],vertexCount[i],static_cast<int>(visible[i].size()));
            if(submerged || animal==Dolphin)lastDrawn[animal]+=visible[i].size();
        }
#ifdef RENDER_ENGINE_DX12
        if(rayAnimals)NativeDX12::SetRayMaterial({});
#endif
        glBindVertexArray(0);
        if(blend)glEnable(GL_BLEND);
        if(cull)glEnable(GL_CULL_FACE);
    }

    size_t LastDrawn() const {return lastDrawn[Fish]+LastTropicalFish();}
    size_t LastDrifting() const {return drifting;}
    size_t LastSharks() const {return lastDrawn[Shark];}
    size_t LastDolphins() const {return lastDrawn[Dolphin];}
    size_t LastSeaTurtles() const {return lastDrawn[Turtle];}
    size_t LastTropicalFish() const {return lastDrawn[BlueTang]+lastDrawn[Clownfish]+lastDrawn[Pennant];}
    // Camera-relative metres for framing a real, visible animal in render checks.
    struct Sighting {glm::vec3 offset{},heading{};float length=0;};
    Sighting NearestAnimal(Kind species) const {
        Sighting nearest{};
        if(species>=KindCount || !lastDrawn[species])return nearest;
        float distance=std::numeric_limits<float>::max();
        for(unsigned i=species;i<BatchCount;i+=KindCount){
            for(const auto& animal:visible[i]){
                const glm::vec3 offset(animal.centreScale);
                if(glm::length(offset)<distance){
                    distance=glm::length(offset);
                    nearest={offset,glm::vec3(animal.heading),animal.centreScale.w};
                }
            }
        }
        return nearest;
    }
    unsigned FishCaught() const {return caught;}
    Sighting NearestDrifting() const {return drift;}
    void ClearCount(){lastDrawn.fill(0);drifting=0;drift={};bodies.Clear();}
    void SuitContacts(SurfaceCollision& contacts)const{bodies.Collect(contacts);}
    void PressPlants(GrassPressure& pressure,int planet)const{bodies.PressPlants(pressure,planet);}
    unsigned Scan(glm::dvec3 origin,glm::dvec3 direction,double& reach)const{
        return bodies.Sample(origin,direction,reach);
    }
    void Reset(){schools.clear();visitors.clear();haveTime=haveCell=false;stepRemainder=0;caught=0;ClearCount();}
    void Release(){
        if(program)glDeleteProgram(program);
        if(vao)glDeleteVertexArrays(1,&vao);
        if(vertices)glDeleteBuffers(1,&vertices);
        if(instances)glDeleteBuffers(1,&instances);
        program=vao=vertices=instances=0;
        Reset();
    }

private:
    static void TurtleStroke(float& phase,float tint,float& bend,float& roll){
        // Linger in a shallow glide with both paddles extended.
        // The periodic timing stays continuous across phase wraps.
        phase-=.39f*std::sin(phase+tint*.38f-.19f);
        const float beat=phase+tint*.38f;
        bend=.72f*std::sin(beat)-.11f*std::cos(2.f*beat)-.054f;
        roll=.21f*std::cos(beat)+.033f;
    }
    WildlifeContacts bodies;
    void AddBody(unsigned animal,glm::dvec3 centre,glm::dvec3 forward,glm::dvec3 up,
                 double scale,double phase,double tint,bool live,double lift,double roll){
        const auto capsule=[&](glm::dvec3 a,glm::dvec3 b,double radius){
            bodies.Add(a,b,radius,live?animal+1:0);
        };
        if(animal!=Shark && animal!=Dolphin && animal!=Turtle){
            // Small schooling fish, including drifting prey.
            capsule(centre-forward*(.21*scale),centre+forward*(.24*scale),.115*scale);
            return;
        }
        if(std::abs(glm::dot(forward,up))>.995)
            up=std::abs(forward.y)<.995?glm::dvec3(0,1,0):glm::dvec3(1,0,0);
        const auto across=glm::normalize(glm::cross(forward,up));
        const auto vertical=glm::cross(across,forward);
        if(animal==Turtle){
            for(double z:{-.12,.12}){
                const auto line=centre+(across*z+vertical*.045)*scale;
                capsule(line-forward*(.25*scale),line+forward*(.15*scale),.145*scale);
            }
            capsule(centre+forward*(.19*scale),centre+forward*(.44*scale),.085*scale);
            // Trace the leading arm and the flexible outer paddle separately.
            // Positive lift moves both sides upward in the swim frame.
            const double wrist=lift-.32*std::cos(phase+tint*.38-.31);
            const auto lateral=across*std::cos(roll);
            const auto drag=forward*std::sin(roll);
            for(double side:{-1.,1.}){
                const auto root=centre+(forward*.225+across*(side*.123)-vertical*.02)*scale;
                const auto reach=lateral*side-drag;
                const auto elbow=root+(reach*std::cos(lift)+vertical*std::sin(lift))*(.222*scale);
                const auto tip=elbow+(reach*(.262*std::cos(wrist))+
                    vertical*(.262*std::sin(wrist)-.052)-forward*.109)*scale;
                capsule(root,elbow,.073*scale);
                capsule(elbow,tip,.064*scale);
            }
            return;
        }
        // Use the same body sections and swimming phase as the model. The
        // shark's tail sweeps sideways and the dolphin's moves vertically.
        const bool dolphin=animal==Dolphin;
        glm::dvec3 previous{};
        double previousRadius=0;
        for(float x:{-.436f,-.257f,-.07f,.13f,.30f,.458f}){
            const auto shape=MarineAnimalGeometry::Detail::Shape(dolphin,x);
            const auto spine=MarineAnimalGeometry::Detail::CaudalOffset(x,phase,.238*(dolphin?1-.76*roll:1.));
            const auto shift=(dolphin?vertical:across)*spine.y;
            const auto point=centre+(forward*spine.x+vertical*double(shape.x)+shift)*scale;
            const double radius=.5*(shape.y+shape.z)*scale;
            if(previousRadius>0)capsule(previous,point,.5*(previousRadius+radius));
            previous=point;
            previousRadius=radius;
        }
    }
    using Vertex=MarineAnimalGeometry::Vertex;
    struct Instance {glm::vec4 centreScale,heading,motion,inertia{};};
    struct Visitor {Kind kind;unsigned member;WildlifeTissue::Motion motion{};};
    struct School : Wildlife::Group {
        glm::ivec3 cell;
        glm::dvec3 origin;
        glm::dmat3 frame;
        unsigned tropical=0;
        std::array<WildlifeTissue::Motion,12> tissue{};
        WildlifeTissue::Motion sharkTissue{};
    };
    static glm::dmat3 Frame(const glm::dvec3& up){
        const auto reference=std::abs(up.y)<.94?glm::dvec3(0,1,0):glm::dvec3(1,0,0);
        const auto across=glm::normalize(glm::cross(reference,up));
        return glm::dmat3(across,up,glm::cross(across,up));
    }

    template<class WaterDepth>
    void Populate(const glm::dvec3& camera,double surfaceRadius,unsigned seed,bool earth,WaterDepth waterDepth){
        constexpr double cellSize=14.0;
        const glm::ivec3 current(glm::floor(camera/cellSize));
        if(haveCell && current==cameraCell)return;
        haveCell=true;
        cameraCell=current;
        if(shared)schools.clear();
        schools.erase(std::remove_if(schools.begin(),schools.end(),[&](const School& school){
            return glm::length(school.origin-camera)>54;
        }),schools.end());
        for(int z=-2;z<=2;++z)for(int y=-2;y<=2;++y)for(int x=-2;x<=2;++x){
            if(schools.size()>=(shared?12u:8u))return;
            const auto cell=current+glm::ivec3(x,y,z);
            const auto key=Wildlife::Hash(seed,cell);
            if(Wildlife::Unit(key)<(shared?.82f:.33f))continue;
            const auto centre=(glm::dvec3(cell)+glm::dvec3(.25+.5*Wildlife::Unit(key+1),.25+.5*Wildlife::Unit(key+2),.25+.5*Wildlife::Unit(key+3)))*cellSize;
            if(glm::length(centre-camera)>36)continue;
            const double depth=surfaceRadius-glm::length(centre);
            if(depth<1.45 || depth>150)continue;
            if(std::any_of(schools.begin(),schools.end(),[&](const School& s){return s.cell==cell;}))continue;
            const auto up=glm::normalize(centre);
            const double bottom=waterDepth(glm::vec3(up));
            if(bottom<depth+1.0)continue;
            School school{};
            school.cell=cell;
            school.origin=centre;
            school.frame=Frame(up);
            school.tropical=earth && std::abs(up.y)<.50 && depth<35 && (bottom<90 || Wildlife::Unit(key+27)<.20f);
            school.depth=static_cast<float>(depth);
            school.maxDepth=static_cast<float>(bottom);
            if(!shared){
                const bool shark=bottom>7 && depth>2.2 && Wildlife::Unit(key+9)<.32f
                    && std::none_of(schools.begin(),schools.end(),[](const School& s){return s.hasShark;});
                static_cast<Wildlife::Group&>(school)=Wildlife::School(key,school.depth,school.maxDepth,school.tropical!=0,shark);
            }
            schools.push_back(school);
        }
    }

    template<class WaterDepth,class Queue>
    static void AddTurtles(const glm::dvec3& camera,double surfaceRadius,double seconds,unsigned seed,
        WaterDepth waterDepth,Queue queue){
        // Anchor each grazing circuit to a fixed patch of ocean, independent of camera motion.
        constexpr double spacing=24;
        const auto surface=glm::normalize(camera)*surfaceRadius;
        const glm::ivec3 current(glm::floor(surface/spacing));
        for(int z=-2;z<=2;++z)for(int y=-2;y<=2;++y)for(int x=-2;x<=2;++x){
            const auto cell=current+glm::ivec3(x,y,z);
            const auto sample=(glm::dvec3(cell)+glm::dvec3(.5))*spacing;
            if(std::abs(glm::length(sample)-surfaceRadius)>spacing*.5 || glm::length(sample-surface)>44.)continue;
            const unsigned key=Wildlife::Hash(seed+3877,cell);
            const auto up=glm::normalize(sample);
            const double bottom=waterDepth(glm::vec3(up));
            if(bottom<3.5 || (bottom>95 && Wildlife::Unit(key+1)>.10f))continue;
            const auto frame=Frame(up);
            const double a=std::remainder(seconds*.095+Wildlife::Unit(key+2)*glm::two_pi<double>(),glm::two_pi<double>());
            const double radius=6.+3.*Wildlife::Unit(key+3);
            const auto direction=glm::normalize(up*surfaceRadius+frame*glm::dvec3(radius*std::cos(a),0,radius*.68*std::sin(a)));
            const double mean=1.8+Wildlife::Unit(key+4)*std::min(bottom-3.4,10.);
            const double depth=mean+.69*std::sin(2*a);
            const auto location=direction*(surfaceRadius-depth);
            if(glm::length(location-camera)>35. || waterDepth(glm::vec3(direction))<depth+1.)continue;
            const auto travel=frame*glm::dvec3(-radius*std::sin(a),-1.38*std::cos(2*a),radius*.68*std::cos(a));
            const double phase=std::remainder(seconds*(2.1+.8*Wildlife::Unit(key+5))+6.*Wildlife::Unit(key+6),glm::two_pi<double>());
            queue(Turtle,location,glm::vec3(glm::normalize(travel)),1.03f+.37f*Wildlife::Unit(key+7),
                  static_cast<float>(phase),Wildlife::Unit(key+8),glm::vec3(.095*travel),nullptr,key);
        }
    }

    template<class WaterDepth,class Queue>
    void AddDolphins(const glm::dvec3& camera,double surfaceRadius,double seconds,unsigned seed,
        bool submerged,WaterDepth waterDepth,Queue queue){
        if(surfaceRadius-glm::length(camera)>47)return;
        const auto surface=glm::normalize(camera)*surfaceRadius;
        constexpr double cellSize=68.0;
        const glm::ivec3 current(glm::floor(surface/cellSize));
        int pods=0;
        for(int z=-2;z<=2;++z)for(int y=-2;y<=2;++y)for(int x=-2;x<=2;++x){
            if(!shared && pods>=3)return;
            const auto cell=current+glm::ivec3(x,y,z);
            const auto key=Wildlife::Hash(seed+1949,cell);
            const auto sample=(glm::dvec3(cell)+glm::dvec3(.5))*cellSize;
            if(Wildlife::Unit(key)<.63f || std::abs(glm::length(sample)-surfaceRadius)>cellSize*.54
                || glm::length(sample-surface)>124)continue;
            const auto up=glm::normalize(sample);
            if(waterDepth(glm::vec3(up))<5.5 || std::abs(up.y)>.93)continue;
            ++pods;
            const auto frame=Frame(up);
            for(unsigned i=0;i<3;++i){
                const unsigned member=key+37*i;
                const double period=22+16*Wildlife::Unit(member+4);
                double cycle=std::fmod(seconds+period*Wildlife::Unit(member+5),period);
                if(cycle<0)cycle+=period;
                const double angle=std::remainder(seconds*.27+6.28*Wildlife::Unit(member+6),glm::two_pi<double>());
                const double r=15+9*Wildlife::Unit(member+7);
                const auto [height,rise,airborne]=MarineAnimalGeometry::Detail::DolphinDive(cycle,period);
                const auto direction=glm::normalize(up+frame*glm::dvec3(r*std::cos(angle),0,r*std::sin(angle))/surfaceRadius);
                const double depth=waterDepth(glm::vec3(direction));
                if(depth<5.4 || (!submerged && height< -1.55))continue;
                const auto location=direction*(surfaceRadius+height);
                const auto velocity=frame*glm::dvec3(-r*.27*std::sin(angle),rise,r*.27*std::cos(angle));
                queue(Dolphin,location,glm::vec3(glm::normalize(velocity)),2.15f+.67f*Wildlife::Unit(member+8),
                    static_cast<float>(std::remainder(seconds*3.7+Wildlife::Unit(member+9)*6.28,glm::two_pi<double>())),
                    Wildlife::Unit(member+10),glm::vec3(velocity),nullptr,member,0,airborne);
            }
        }
    }

    unsigned int program=0,vao=0,vertices=0,instances=0;
    std::array<int,BatchCount> vertexStart{},vertexCount{};
    std::array<size_t,KindCount> lastDrawn{};
    std::array<std::vector<Instance>,BatchCount> visible;
    std::vector<School> schools;
    std::vector<Visitor> visitors;
    glm::ivec3 cameraCell{};
    double lastTime=0,stepRemainder=0;
    unsigned caught=0,drifting=0;
    Sighting drift{};
    bool haveTime=false,haveCell=false,shared=false;
};
