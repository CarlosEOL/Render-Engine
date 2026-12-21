#pragma once

#include "PlanetVegetation.h"
#include "GrassPressure.h"
#include "SurfaceMaterial.h"
#include "WildlifeContacts.h"
#include <string>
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
layout(location=5) in vec2 bladeUv;
layout(location=6) in vec4 deflection;
uniform mat4 viewProjection;
uniform mat3 tangentFrame;
uniform vec2 current;
uniform float swayPhase;
uniform bool rock;
out vec3 relativeMetres,leafNormal,leafColor;
out vec2 leafUv;
void main(){
    float c=cos(variation.x),s=sin(variation.x);
    mat2 turn=mat2(c,-s,s,c);
    vec3 p=position,n=normal;
    p.xz=turn*p.xz;
    n.xz=turn*n.xz;
    if(rock){
        p.y*=variation.y;
        n.y/=variation.y;
    }else{
        float pulse=swayPhase+variation.y;
        vec2 wave=pulse+vec2(.69,.58)*p.y;
        vec2 bend=current*(.72+.38*sin(pulse))+vec2(sin(wave.x),cos(wave.y))*.15;
        vec2 slope=vec2(.69*cos(wave.x),-.58*sin(wave.y))*.15;
        float flex=p.y/(.65+p.y);
        // Bend above a short pinned root. Current is damped under load.
        // Apply the inverse transpose of both offsets to ribbon normals.
        float root=max(0.,p.y)/(.055+max(0.,p.y));
        float gradient=root*(2.-root);
        vec2 shear=deflection.xy*gradient+
            deflection.w*flex*(bend*(2.-flex)+slope*p.y);
        n.y=(n.y-dot(shear,n.xz))/(1.-deflection.z*gradient);
        p.xz+=p.y*(deflection.xy*root+deflection.w*bend*flex);
        p.y*=1.-deflection.z*root;
    }
    relativeMetres=rootScale.xyz+tangentFrame*(p*rootScale.w);
    leafNormal=tangentFrame*n;
    leafColor=color*variation.z*mix(vec3(1.0),vec3(1.27,.86,.71),variation.w);
    leafUv=bladeUv;
    gl_Position=viewProjection*vec4(relativeMetres/149597870700.0,1);
}
)";
        const auto fragment=std::string("#version 330 core\n")+SurfaceMaterial::GLSL+R"(
in vec3 relativeMetres,leafNormal,leafColor;
in vec2 leafUv;
uniform vec3 lightDirection;
uniform float daylight;
uniform bool rock;
out vec4 result;
void main(){
    vec3 normal=normalize(leafNormal)*(gl_FrontFacing?1.0:-1.0);
    vec3 view=normalize(-relativeMetres);
    float incidence=dot(normal,lightDirection);
    gl_FragDepth=log2(1.0+length(relativeMetres)*(1e12/149597870700.0))/log2(1.0+20000.0*1e12);
    if(rock){
        float grain=sin(leafUv.x*51.0+cos(leafUv.y*29.0))*sin(leafUv.y*77.0-leafUv.x*34.0);
        float detail=1.0-smoothstep(.014,.058,max(fwidth(leafUv.x),fwidth(leafUv.y)));
        float contact=mix(.41,1.0,smoothstep(-.08,.53,leafUv.y));
        vec3 stone=leafColor*(1.0+.11*grain*detail);
        float roughness=.79-.09*grain*detail;
        vec3 indirect=pbrAmbient(stone,roughness,0.,.014,normal,view);
        vec3 direct=pbrDirect(stone,roughness,0.,.014,normal,view,lightDirection);
        vec3 fill=vec3(.033,.048,.054)+daylight*vec3(.12,.19,.23);
        result=vec4(indirect*fill*contact+daylight*direct*vec3(.67,.70,.66),0);
        return;
    }
    float edge=abs(leafUv.x);
    float detail=1.0-smoothstep(.18,.65,max(fwidth(leafUv.x),fwidth(leafUv.y)*16.0));
    float vein=(1.0-smoothstep(.04,.17,edge))*(1.0-.55*leafUv.y);
    float mottling=sin(leafUv.y*83.0+leafUv.x*4.0)*sin(leafUv.y*27.0-leafUv.x*7.0);
    float wear=.27*smoothstep(.72,1.0,leafUv.y)+.14*smoothstep(.72,1.0,edge);
    vec3 pigment=mix(leafColor,leafColor*vec3(1.18,.67,.54)+vec3(.018,.007,0),wear);
    pigment*=.94+detail*(.12*vein+.085*mottling);
    float rim=1.-abs(dot(normal,view));
    float tip=smoothstep(.23,.98,leafUv.y);
    vec3 transmitted=daylight*(.18+.82*tip)*(.25+.75*max(-incidence,0.))*
        (vec3(.082,.17,.046)+vec3(.035,.13,.072)*rim*rim);
    pigment*=vec3(1.25,1.38,1.07);
    float roughness=.43+.39*wear-.06*vein*detail;
    vec3 ambient=vec3(.044,.060,.075)+daylight*vec3(.21,.28,.33);
    vec3 light=ambient*pbrAmbient(pigment,roughness,0.,.015,normal,view);
    light+=daylight*vec3(.66,.70,.65)*pbrDirect(pigment,roughness,0.,.015,normal,view,lightDirection);
    light+=daylight*pigment*max(-incidence,0.0)*vec3(.30,.42,.20);
    result=vec4(light+transmitted,0);
}
)";
        program=compileShaderProgram(vertex,fragment.c_str());
        GLint linked=0;
        glGetProgramiv(program,GL_LINK_STATUS,&linked);
        if(!linked){Release();return false;}

        std::vector<Vertex> mesh;
        for(unsigned kind=0;kind<first.size();++kind){
            first[kind]=static_cast<GLint>(mesh.size());
            if(kind==rockKind)RockMesh(mesh);
            else GrowMesh(mesh,kind);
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
        glVertexAttribPointer(5,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,uv)));
        glEnableVertexAttribArray(5);
        glBindBuffer(GL_ARRAY_BUFFER,instances);
        for(unsigned i=0;i<2;++i){
            glVertexAttribPointer(3+i,4,GL_FLOAT,GL_FALSE,sizeof(Instance),reinterpret_cast<void*>(i*sizeof(glm::vec4)));
            glEnableVertexAttribArray(3+i);
            glVertexAttribDivisor(3+i,1);
        }
        glVertexAttribPointer(6,4,GL_FLOAT,GL_FALSE,sizeof(Instance),reinterpret_cast<void*>(offsetof(Instance,deflection)));
        glEnableVertexAttribArray(6);
        glVertexAttribDivisor(6,1);
        glBindVertexArray(0);
        return true;
    }

    void Render(const glm::mat4& vp,const glm::dmat3& rotation,const glm::dvec3& relativeCameraAu,
        const glm::vec3& light,const glm::vec3& front,double radius,unsigned seed,double seconds,
        const PlanetWeather::State& weather,bool vegetationEnabled,const GrassPressure& pressure) {
        const auto localCamera=glm::transpose(rotation)*relativeCameraAu*Astronomy::metresPerAu;
        const auto up=glm::normalize(localCamera);
        if(std::abs(up.y)>.88)return;
        const auto surface=up*radius;
        if(glm::length(surface-cacheCentre)>11.0){
            Populate(up,radius,seed);
            cacheCentre=surface;
        }
        const auto east=glm::normalize(glm::cross(glm::dvec3(0,1,0),up));
        const auto north=glm::cross(up,east);
        const glm::dmat3 localFrame(east,up,north);
        const auto wind=glm::dvec3(PlanetWeather::SurfaceWind(weather,glm::vec3(up)));
        const glm::vec2 flow(glm::dot(wind,east),glm::dot(wind,north));
        const auto current=flow*(.036f/(1.f+glm::length(flow)*.065f));
        const auto sway=static_cast<float>(std::remainder(seconds*1.13,glm::two_pi<double>()));
        for(auto& batch:batches)batch.clear();
        for(const auto& object:bedObjects){
            if(!vegetationEnabled && object.kind!=rockKind)continue;
            const auto relative=rotation*(object.root-localCamera);
            const double limit=object.kind==rockKind?34.0:object.kind==2?54.0:42.0;
            auto& batch=batches[object.kind];
            const bool nearby=WildlifeContacts::Nearby(glm::vec3(relative));
            const bool visible=batch.size()<320 && glm::dot(relative,relative)<=limit*limit &&
                glm::dot(relative,glm::dvec3(front))>=-5.;
            if(!visible && !nearby)continue;
            glm::vec4 deflection(0,0,0,1);
            if(object.kind!=rockKind){
                const bool kelp=object.kind==2;
                const auto push=pressure.Sample(object.root,localFrame,(kelp?3.74f:.83f)*object.scale,
                                                (kelp?.86f:.31f)*object.scale);
                const float load=glm::length(push);
                if(load>.0001f){
                    // Rotate the upright stem almost flat at full pressure,
                    // preserving its length and leaving a little water motion.
                    const float angle=1.45f*std::min(1.f,load);
                    deflection={push*(std::sin(angle)/load),1.f-std::cos(angle),1.f-.92f*std::min(1.f,load)};
                }
            }
            if(nearby)AddBody(object,localFrame,current,sway,deflection);
            if(visible)batch.push_back({glm::vec4(glm::vec3(relative),object.scale),object.variation,deflection});
        }
        if(std::all_of(batches.begin(),batches.end(),[](const auto& batch){return batch.empty();}))return;
        const glm::mat3 frame(rotation*localFrame);

        const bool culling=glIsEnabled(GL_CULL_FACE)==GL_TRUE;
        glDisable(GL_CULL_FACE);
        glUseProgram(program);
        glUniformMatrix4fv(glGetUniformLocation(program,"viewProjection"),1,GL_FALSE,glm::value_ptr(vp));
        glUniformMatrix3fv(glGetUniformLocation(program,"tangentFrame"),1,GL_FALSE,glm::value_ptr(frame));
        const glm::vec3 worldUp(rotation*up);
        const float sunElevation=glm::dot(worldUp,light);
        const auto submergedLight=-glm::refract(-light,worldUp,1.0f/1.333f);
        glUniform3fv(glGetUniformLocation(program,"lightDirection"),1,glm::value_ptr(submergedLight));
        glUniform2f(glGetUniformLocation(program,"current"),current.x,current.y);
        glUniform1f(glGetUniformLocation(program,"swayPhase"),sway);
        glUniform1f(glGetUniformLocation(program,"daylight"),glm::smoothstep(-.12f,.26f,sunElevation));
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER,instances);
        const GLint rockUniform=glGetUniformLocation(program,"rock");
        for(unsigned kind=0;kind<batches.size();++kind){
            auto& batch=batches[kind];
            if(batch.empty())continue;
            glUniform1i(rockUniform,kind==rockKind);
            glBufferData(GL_ARRAY_BUFFER,batch.size()*sizeof(Instance),batch.data(),GL_DYNAMIC_DRAW);
#ifdef RENDER_ENGINE_DX12
            constexpr glm::vec3 pigments[]={{.083f,.171f,.062f},{.203f,.125f,.048f},{.217f,.147f,.054f},{.26f,.25f,.22f}};
            NativeDX12::RayMaterial finish{NativeDX12::RayKind::Submerged,NativeDX12::RaySpace::RelativeMetres,
                pigments[kind],0.02f};
            finish.roughness=kind==rockKind?.79f:.46f;
            NativeDX12::SetRayMaterial(finish);
#endif
            glDrawArraysInstanced(GL_TRIANGLES,first[kind],count[kind],static_cast<GLsizei>(batch.size()));
            if(kind==rockKind)drawnRocks+=batch.size();
            else{
                drawn+=batch.size();
                drawnKinds|=1u<<kind;
            }
        }
#ifdef RENDER_ENGINE_DX12
        NativeDX12::SetRayMaterial({});
#endif
        glBindVertexArray(0);
        if(culling)glEnable(GL_CULL_FACE);
    }

    void ClearCount(){drawn=0;drawnKinds=0;drawnRocks=0;bodies.Clear();}
    void SuitContacts(SurfaceCollision& contacts)const{bodies.Collect(contacts);}
    std::size_t Drawn() const {return drawn;}
    unsigned DrawnKinds() const {return drawnKinds;}
    std::size_t DrawnRocks() const {return drawnRocks;}
    void Release(){
        if(program)glDeleteProgram(program);
        if(vao)glDeleteVertexArrays(1,&vao);
        if(vertices)glDeleteBuffers(1,&vertices);
        if(instances)glDeleteBuffers(1,&instances);
        program=vao=vertices=instances=0;
        cacheCentre=glm::dvec3(0);
        bedObjects.clear();
        ClearCount();
    }

private:
    static constexpr unsigned rockKind=3;
    struct Vertex{glm::vec3 position,normal,color;glm::vec2 uv;};
    struct Instance{glm::vec4 rootScale,variation,deflection;};
    struct BedObject{glm::dvec3 root;glm::vec4 variation;float scale;unsigned kind;};
    WildlifeContacts bodies;

    void AddBody(const BedObject& object,const glm::dmat3& frame,glm::dvec2 current,double sway,glm::dvec4 deflection){
        const double c=std::cos(object.variation.x),s=std::sin(object.variation.x);
        const double scale=object.scale;
        const glm::dmat2 turn(c,-s,s,c);
        auto add=[&](glm::dvec2 horizontal,double height,double radius){
            bodies.Add(object.root+frame*glm::dvec3(horizontal.x,height,horizontal.y)*scale,radius*scale);
        };
        if(object.kind==rockKind){
            // Flattened, randomly rotated stones. Keep a low shoulder at the
            // perimeter so the suit can clear the crest from above.
            const double h=object.variation.y;
            for(double x:{-.49,.11,.71})for(double z:{-.235,.235})
                add(turn*glm::dvec2(x,z),.17*h,std::min(.36,.42*h));
            add(turn*glm::dvec2(.14,-.09),.39*h,.37*h);
            return;
        }
        // Follow the current-driven stem. Thin ribbon leaves can bend aside.
        const bool kelp=object.kind==2;
        const double height=kelp?3.65:.63;
        const int samples=kelp?5:1;
        const double pulse=sway+object.variation.y;
        auto previous=object.root;
        for(int i=1;i<=samples;++i){
            const double t=double(i)/samples,y=height*t;
            const auto centre=kelp?turn*(glm::dvec2(.25,-.14)*t+glm::dvec2(.07,.24)*(t*(1.-t))):glm::dvec2(0);
            const auto bend=current*(.72+.38*std::sin(pulse))
                +glm::dvec2(std::sin(pulse+y*.69),std::cos(pulse+y*.58))*.15;
            // Use the same displacement as the vertex shader so a flattened
            // kelp stem does not leave an upright collision capsule behind.
            const double root=y/(.055+y);
            const auto offset=centre+glm::dvec2(deflection)*(root*y)+bend*(deflection.w*y*y/(.65+y));
            const double pressed=y*(1.-deflection.z*root);
            const auto point=object.root+frame*glm::dvec3(offset.x,pressed,offset.y)*scale;
            bodies.Add(previous,point,(kelp?.046:.092)*scale);
            previous=point;
        }
    }

    void Populate(const glm::dvec3& up,double radius,unsigned seed){
        bedObjects.clear();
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
            if(depth<.50f || depth>56.f)continue;

            const auto metres=radial*radius;
            const float bed=static_cast<float>(.5+.5*std::sin(glm::dot(metres,glm::dvec3(.076,.049,-.107)))
                *std::sin(glm::dot(metres,glm::dvec3(-.159,.087,.052))));
            if(PlanetVegetation::Unit(key+67u)<.20f+.38f*glm::smoothstep(.52f,.84f,bed)){
                const float size=.17f+1.50f*std::pow(PlanetVegetation::Unit(key+71u),3.2f);
                bedObjects.push_back({radial*(radius-depth-.12*size),
                    {glm::two_pi<float>()*PlanetVegetation::Unit(key+73u),.52f+.56f*PlanetVegetation::Unit(key+79u),
                     .69f+.48f*PlanetVegetation::Unit(key+83u),.48f*PlanetVegetation::Unit(key+89u)},size,rockKind});
            }
            if(depth<.75f || depth>32.f)continue;
            const float latitudeWeight=std::abs(n.y);
            const float placement=PlanetVegetation::Unit(key+23);
            unsigned kind=0;
            if(latitudeWeight>.39f && depth>3.5f && placement<.16f+.26f*bed)kind=2;
            else if((placement<.35f || depth>17.f) && depth<25.f)kind=1;
            else if(depth>17.f || placement>.35f+.60f*bed)continue;
            const auto plantAt=[&](const glm::dvec3& site,float atDepth,unsigned plantSeed){
                const float naturalSize=.32f+(kind==2?1.72f:1.51f)*std::pow(PlanetVegetation::Unit(plantSeed+29),1.42f);
                const float scale=std::min(naturalSize,atDepth/(kind==2?4.8f:1.16f));
                bedObjects.push_back({site*(radius-atDepth-.045),
                    {PlanetVegetation::Unit(plantSeed+31)*glm::two_pi<float>(),PlanetVegetation::Unit(plantSeed+37)*glm::two_pi<float>(),
                     .72f+.46f*PlanetVegetation::Unit(plantSeed+41),PlanetVegetation::Unit(plantSeed+59)},scale,kind});
            };
            plantAt(radial,depth,key);
            const double crowd=glm::smoothstep(.34,.78,static_cast<double>(bed));
            const int neighbours=static_cast<int>(crowd*(kind==0?4.8:kind==1?2.8:1.8));
            if(neighbours==0)continue;
            const auto east=glm::normalize(glm::cross(glm::dvec3(0,1,0),radial)),north=glm::cross(radial,east);
            for(int index=0;index<neighbours;++index){
                const unsigned neighbourSeed=key+941u*(index+1);
                const double angle=PlanetVegetation::Unit(neighbourSeed+2)*glm::two_pi<double>();
                const double spacing=.38+1.28*PlanetVegetation::Unit(neighbourSeed+3);
                const auto neighbour=glm::normalize(radial+(east*std::cos(angle)+north*std::sin(angle))*(spacing/radius));
                const auto direction=glm::vec3(neighbour);
                const auto habitat=PlanetTerrain::EarthGeography(direction,false);
                if(habitat.y<=.5f || habitat.z>=.5f)continue;
                const float bedDepth=PlanetTerrain::WaterDepthMetres(direction,seed,0.f,radius,true);
                if(bedDepth>=(kind==2?3.5f:.75f) && bedDepth<=32.f)plantAt(neighbour,bedDepth,neighbourSeed);
            }
        }
        const auto centre=up*radius;
        std::sort(bedObjects.begin(),bedObjects.end(),[&](const BedObject& a,const BedObject& b){
            const auto da=a.root-centre,db=b.root-centre;
            return glm::dot(da,da)<glm::dot(db,db);
        });
    }

    static void RockMesh(std::vector<Vertex>& mesh){
        constexpr int sides=8;
        constexpr float height[]{-.22f,.16f,.55f};
        constexpr float widths[]{.75f,1.f,.61f};
        const auto point=[&](int ring,int index){
            const float angle=(index+.33f*ring)*glm::two_pi<float>()/sides;
            const auto key=917u+43u*ring+17u*(index%sides);
            const float radius=widths[ring]*(.78f+.37f*PlanetVegetation::Unit(key));
            return glm::vec3(radius*std::cos(angle)+.11f*ring,height[ring]+
                .15f*(PlanetVegetation::Unit(key+3u)-.5f),.67f*radius*std::sin(angle));
        };
        const auto triangle=[&](const glm::vec3& a,const glm::vec3& b,const glm::vec3& c){
            const auto normal=glm::normalize(glm::cross(b-a,c-a));
            const glm::vec3 tint(.36f,.34f,.30f);
            for(const auto& p:{a,b,c})
                mesh.push_back({p,normal,tint,{p.x+.56f*p.z,p.y}});
        };
        for(int index=0;index<sides;++index){
            for(int ring=0;ring<2;++ring){
                const auto a=point(ring,index),b=point(ring,index+1);
                const auto c=point(ring+1,index),d=point(ring+1,index+1);
                triangle(a,c,b);
                triangle(b,c,d);
            }
            triangle(point(2,index),glm::vec3(.14f,.76f,-.09f),point(2,index+1));
        }
    }

    static void Ribbon(std::vector<Vertex>& mesh,const glm::vec3& start,const glm::vec3& end,
        const glm::vec3& bow,const glm::vec3& side,float width,const glm::vec3& color,int segments){
        const auto sample=[&](float u,float edge){
            const auto tangent=end-start+bow*(1.0f-2.0f*u);
            const auto point=glm::mix(start,end,u)+bow*(u*(1.0f-u));
            const float taper=glm::mix(.36f,1.0f,glm::smoothstep(0.f,.24f,u))*(1.0f-.93f*u*u);
            const auto axis=glm::normalize(tangent);
            const auto lateral=glm::normalize(side-axis*glm::dot(side,axis));
            const auto bend=glm::cross(axis,lateral);
            const float twist=.51f*std::sin(u*4.65f+start.y);
            const auto spread=lateral*std::cos(twist)+bend*std::sin(twist);
            const auto normal=glm::normalize(glm::cross(spread,axis));
            return Vertex{point+spread*(edge*width*taper*(1.f+.17f*std::sin(u*19.0f))),normal,
                color*(.55f+.56f*u),{edge,u}};
        };
        for(int segment=0;segment<segments;++segment){
            const float a=static_cast<float>(segment)/segments,b=static_cast<float>(segment+1)/segments;
            const auto left=sample(a,-1.f),right=sample(a,1.f),leftNext=sample(b,-1.f),rightNext=sample(b,1.f);
            mesh.insert(mesh.end(),{left,right,leftNext,right,rightNext,leftNext});
        }
    }

    static void GrowMesh(std::vector<Vertex>& mesh,int kind){
        if(kind==2){
            const glm::vec3 olive(.237f,.169f,.057f);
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
        const glm::vec3 tint=grass?glm::vec3(.093f,.194f,.057f):glm::vec3(.258f,.153f,.055f);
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
    std::array<GLint,rockKind+1> first{};
    std::array<GLsizei,rockKind+1> count{};
    std::array<std::vector<Instance>,rockKind+1> batches;
    std::vector<BedObject> bedObjects;
    glm::dvec3 cacheCentre{0};
    std::size_t drawn=0;
    std::size_t drawnRocks=0;
    unsigned drawnKinds=0;
};
