#define GLM_ENABLE_EXPERIMENTAL
#include "MarsRocks.h"
#include "EarthExcavation.h"
#include "SurfaceCollision.h"
#include "Astronaut.h"
#include "PlanetTerrain.h"
#include "Atmosphere.h"
#include "SurfaceMaterial.h"
#include <string>
#include <glad/glad.h>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/intersect.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#ifdef RENDER_ENGINE_DX12
#include "dx12/Dx12SceneBridge.h"
#endif

unsigned int compileShaderProgram(const char*,const char*);

// Representative Gusev APXS compositions from McSween et al. (2008), table 1.
// The procedural placement makes no claim about the geology at this coordinate.
const char* MarsRocks::Composition(int kind){
    static constexpr const char* samples[]={
        "Mars   /   Adirondack class\nSimulated major oxides (wt %)\nSiO2  45.7     FeO  15.6     Al2O3  10.9\nMgO  10.8     CaO  7.75     Fe2O3  3.55",
        "Mars   /   Irvine class\nSimulated major oxides (wt %)\nSiO2  47.0     FeO  12.3     Al2O3  8.29\nMgO  10.6     CaO  6.03     Fe2O3  7.68",
        "Mars   /   Wishstone class\nSimulated major oxides (wt %)\nSiO2  43.8     FeO  6.96     Al2O3  15.0\nMgO  4.50     CaO  8.89     Fe2O3  5.16"
    };
    return samples[kind];
}

namespace {
    float randomUnit(uint32_t& seed){
        seed=seed*1664525u+1013904223u;
        uint32_t n=seed;
        n=(n^(n>>16))*0x7feb352du;
        n=(n^(n>>15))*0x846ca68bu;
        return float(n>>8)*(1.f/16777216.f);
    }
    constexpr glm::vec3 pigment[]={{.235f,.143f,.097f},{.116f,.087f,.073f},{.395f,.238f,.157f}};
}

bool MarsRocks::Initialize(){
    const std::string vertex=std::string("#version 330 core\n")+Atmosphere::SunlightShaderFunctions()+R"(
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec4 origin;
layout(location=3) in vec4 variation;
uniform mat4 viewProjection;
uniform mat3 frame;
uniform vec3 light;
uniform float elevation;
// The DX12 translator assigns interpolator slots in declaration order.
out vec3 relativeMetres,local,worldNormal,sunlight;
out float tint;
void main(){
    vec3 p=position,n=normal;
    p.y*=variation.z;
    n.y/=variation.z;
    mat2 turn=mat2(variation.x,variation.y,-variation.y,variation.x);
    p.xz=turn*p.xz;
    n.xz=turn*n.xz;
    worldNormal=frame*n;
    sunlight=surfaceSunlight(2,3389.5,elevation,dot(frame[1],light));
    tint=variation.w;
    local=position;
    relativeMetres=origin.xyz+frame*(p*origin.w);
    gl_Position=viewProjection*vec4(relativeMetres/149597870700.0,1);
})";
    const auto fragment=std::string("#version 330 core\n")+SurfaceMaterial::GLSL+R"(
in vec3 relativeMetres,local,worldNormal,sunlight;
in float tint;
uniform vec3 albedo,light;
uniform mat3 frame;
out vec4 result;
float hash(vec3 p){
    p=fract(p*.1031);
    p+=dot(p,p.yzx+33.33);
    return fract((p.x+p.y)*p.z);
}
float stone(vec3 p){
    vec3 q=floor(p),f=fract(p);
    f=f*f*(3.0-2.0*f);
    vec3 x=vec3(1,0,0),y=x.zxy,z=x.yzx;
    return mix(mix(mix(hash(q),hash(q+x),f.x),mix(hash(q+y),hash(q+y+x),f.x),f.y),
               mix(mix(hash(q+z),hash(q+z+x),f.x),mix(hash(q+y+z),hash(q+y+z+x),f.x),f.y),f.z);
}
void main(){
    vec3 n=normalize(worldNormal),up=frame[1];
    float grain=stone(local*9.0+tint*22.0);
    float fine=mix(stone(local*69.0),.5,smoothstep(.004,.025,length(fwidth(local))));
    float dust=smoothstep(.32,1.4,dot(n,up)+grain*.5);
    float flecks=stone(local*32.0+grain);
    float veins=smoothstep(.40,.49,abs(flecks-.5));
    vec3 color=mix(albedo,vec3(.46,.216,.098),dust*.42)*tint*(.55+grain*.47+fine*.37-veins*.32);
    // Reconstruct a bounded tangent gradient from the same mineral pattern.
    // All input positions are camera-relative metres, including at planetary scale.
    float relief=(.0015*grain+.00033*fine-.00066*veins)*(1.-.67*dust);
    vec3 dx=dFdx(relativeMetres),dy=dFdy(relativeMetres);
    vec3 a=cross(dy,n),b=cross(n,dx);
    float det=dot(dx,a);
    vec3 gradient=(dFdx(relief)*a+dFdy(relief)*b)*sign(det)/max(abs(det),1.e-10);
    float fade=1.-smoothstep(.012,.058,length(fwidth(local)));
    n=normalize(n-gradient*fade*min(1.,.30/max(.001,length(gradient))));
    vec3 view=normalize(-relativeMetres);
    float roughness=mix(.81+.10*grain,.98,dust);
    float f0=mix(.038,.021,dust);
    vec3 ambient=vec3(.012)+sunlight*vec3(.22,.16,.13);
    vec3 reflected=ambient*pbrAmbient(color,roughness,0.,f0,n,view)*smoothstep(-.48,.29,local.y);
    reflected+=sunlight*pbrDirect(color,roughness,0.,f0,n,view,light);
    result=vec4(reflected,0);
    gl_FragDepth=log2(1.0+length(relativeMetres)*(1e12/149597870700.0))/log2(1.0+20000.0*1e12);
})";
    program=compileShaderProgram(vertex.c_str(),fragment.c_str());
    int linked=0;
    glGetProgramiv(program,GL_LINK_STATUS,&linked);
    if(!linked)return false;
    // Shared, fractured rings with a shallow, buried base and beveled crests.
    for(uint32_t kind=0;kind<3;++kind){
        uint32_t seed=1267+kind;
        constexpr int sides=9;
        glm::vec3 rings[3][sides];
        for(int i=0;i<sides;++i){
            const float angle=6.2831853f*(i+.33f*randomUnit(seed))/sides;
            const glm::vec3 side(std::cos(angle),0,.82f*std::sin(angle));
            for(int j=0;j<3;++j){
                const float r=(j==2?.59f:j==1?1.f:.8f)*(.73f+.36f*randomUnit(seed));
                rings[j][i]=side*r+glm::vec3(j*.065f,-.54f+.54f*j+.24f*randomUnit(seed),0);
            }
        }
        const auto face=[&](glm::vec3 a,glm::vec3 b,glm::vec3 c){
            const auto n=glm::normalize(glm::cross(b-a,c-a));
            for(auto p:{a,b,c})mesh.push_back({p,glm::normalize(n+.45f*p)});
        };
        for(int i=0;i<sides;++i){
            int k=(i+1)%sides;
            for(int j=0;j<2;++j){
                face(rings[j][i],rings[j+1][i],rings[j][k]);
                face(rings[j][k],rings[j+1][i],rings[j+1][k]);
            }
            face(rings[2][i],{.08f,.78f,0},rings[2][k]);
            face(rings[0][k],{0,-.55f,0},rings[0][i]);
        }
    }
    glGenVertexArrays(1,&vao);
    glBindVertexArray(vao);
    glGenBuffers(1,&vertices);
    glBindBuffer(GL_ARRAY_BUFFER,vertices);
    glBufferData(GL_ARRAY_BUFFER,mesh.size()*sizeof(Vertex),mesh.data(),GL_STATIC_DRAW);
    glGenBuffers(1,&instances);
    for(unsigned i=0;i<4;++i){
        if(i==2)glBindBuffer(GL_ARRAY_BUFFER,instances);
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,i<2?3:4,GL_FLOAT,GL_FALSE,i<2?sizeof(Vertex):sizeof(Instance),
            reinterpret_cast<void*>((i%2)*(i<2?sizeof(glm::vec3):sizeof(glm::vec4))));
        if(i>=2)glVertexAttribDivisor(i,1);
    }
    glBindVertexArray(0);
    return true;
}

void MarsRocks::Populate(glm::dvec3 surface,double radius){
    anchor=surface;
    Generate(field,surface,radius,0.);
}

void MarsRocks::Generate(std::vector<Rock>& output,glm::dvec3 surface,double radius,double reach){
    output.clear();
    // Jitter a planet-fixed lattice, retaining only a one-cell-thick shell.
    // It is continuous across the longitude seam and both poles.
    for(double spacing:{3.8,.88}){
        auto center=glm::ivec3(glm::floor(surface/spacing));
        double range=spacing>1?68:20;
        // A wheel patch needs only the swept footprint plus protruding rocks.
        // Include radial jitter before projecting accepted cells onto the shell.
        const double extent=reach>0?reach+1.3*(spacing>1?1.09:.183)+.5*spacing:range;
        const int limit=int(extent/spacing)+1;
        for(int z=-limit;z<=limit;++z)for(int y=-limit;y<=limit;++y)for(int x=-limit;x<=limit;++x){
            auto cell=center+glm::ivec3(x,y,z);
            glm::dvec3 p=(glm::dvec3(cell)+.5)*spacing;
            if(std::abs(glm::length(p)-radius)>spacing*1.4)continue;
            uint32_t seed=cell.x*73856093u^cell.y*19349663u^cell.z*83492791u;
            for(int i=0;i<3;++i)p[i]+=(randomUnit(seed)-.5)*spacing;
            if(std::abs(glm::length(p)-radius)>.5*spacing || glm::length(p-surface)>extent)continue;
            auto up=glm::normalize(p);
            float u=randomUnit(seed),size=spacing>1?.11f+.98f*u*u*u:.023f+.16f*u*u;
            if(reach>0 && glm::length(up*radius-surface)>reach+1.3*size)continue;
            float turn=randomUnit(seed)*6.2831853f;
            output.push_back({up*(radius+PlanetTerrain::MarsElevationMetres(up)),size,float(range-4),
                {std::cos(turn),std::sin(turn),.39f+.84f*randomUnit(seed),.71f+.56f*randomUnit(seed)},
                int(randomUnit(seed)*3)});
        }
    }
}

void MarsRocks::PrepareContacts(glm::dvec3 direction,double radius){
    auto p=direction*radius;
    if(glm::length(p-contactOrigin)<1.5)return;
    // The render patch follows the chase camera. Keep a separate short list
    // of colliders around the player even when the camera orbits behind them.
    if(glm::length(anchor-p)>12)Populate(p,radius);
    nearby.clear();
    for(const auto& rock:field){
        if(glm::length(glm::normalize(rock.center)*radius-p)<3.5+rock.size*1.3)
            nearby.push_back(rock);
    }
    contactOrigin=p;
}

void MarsRocks::PreparePatch(Patch& patch,glm::dvec3 start,glm::dvec3 motion,double radius)const{
    // Cover the frame's sweep and all wheel normal probes with a little room
    // to travel before refilling. Bound the work even after a large impulse.
    const auto up=glm::normalize(start);
    motion-=up*glm::dot(motion,up);
    const double distance=glm::length(motion);
    const auto centre=glm::normalize(start+motion*(distance>12.?6./distance:.5))*radius;
    const double required=3.+std::min(6.,.5*distance);
    if(glm::distance(centre,patch.centre)+required<=patch.reach)return;
    patch.centre=centre;
    patch.reach=std::max(6.,required+2.);
    Generate(patch.rocks,centre,radius,patch.reach);
}

void MarsRocks::SuitContacts(SurfaceCollision& contacts,const Patch* patch)const{
    const auto& terrain=EarthExcavation::Local({-2,3});
    const auto up=contacts.up;
    const auto east=glm::normalize(glm::cross(std::abs(up.y)<.99?glm::dvec3(0,1,0):glm::dvec3(1,0,0),up));
    const glm::dmat3 frame(east,up,glm::cross(east,up));
    const int count=int(mesh.size()/3);
    for(const auto& rock:patch?patch->rocks:nearby){
        const auto offset=rock.center-contacts.centre;
        // The sole probes already cover gravel. Sweep the sides of boulders
        // with the same per-instance scale and rotation as the vertex shader.
        if(rock.size<.3f || glm::length(offset)>contacts.reach+rock.size*1.3)continue;
        if(terrain.Contains(rock.center))continue;
        const auto v=rock.variation;
        auto point=[&](int i){
            const auto p=mesh[i].position;
            return offset+frame*glm::dvec3(v.x*p.x-v.y*p.z,v.z*p.y,v.y*p.x+v.x*p.z)*double(rock.size);
        };
        for(int i=count*rock.kind;i<count*(rock.kind+1);i+=3){
            const auto a=point(i),b=point(i+1),c=point(i+2);
            if(contacts.IsSuit()){contacts.Triangle(a,b,c);continue;}
            // Horizontal chassis sweeps use edges. Intersect the rendered
            // triangle with this plane so low stones remain wheel contacts.
            glm::dvec3 edge[2];
            int n=0;
            const auto slice=[&](glm::dvec3 p,glm::dvec3 q){
                const double h=glm::dot(p,up),k=glm::dot(q,up);
                if((h<0)!=(k<0))edge[n++]=p+(q-p)*(h/(h-k));
            };
            slice(a,b);slice(b,c);slice(c,a);
            if(n==2)contacts.Edge(edge[0],edge[1]);
        }
    }
}

float MarsRocks::ContactHeight(glm::dvec3 direction,double radius,const Patch* patch) const {
    const auto& terrain=EarthExcavation::Local({-2,3});
    float height=PlanetTerrain::MarsElevationMetres(direction);
    const auto east=glm::normalize(glm::cross(std::abs(direction.y)<.99?glm::dvec3(0,1,0):glm::dvec3(1,0,0),direction));
    const auto north=glm::cross(east,direction);
    const int count=int(mesh.size()/3);
    for(const auto& rock:patch?patch->rocks:nearby){
        const auto v=rock.variation;
        const auto delta=direction*radius-rock.center;
        float x=float(glm::dot(delta,east))/rock.size,z=float(glm::dot(delta,north))/rock.size;
        if(x*x+z*z>1.69f || terrain.Contains(rock.center))continue;
        const glm::vec3 origin(v.x*x+v.y*z,2,-v.y*x+v.x*z);
        // Intersect the very same triangles and instance transform used by Render.
        for(int i=count*rock.kind;i<count*(rock.kind+1);i+=3){
            glm::vec2 bary;
            float hit;
            if(glm::intersectRayTriangle(origin,glm::vec3(0,-1,0),mesh[i].position,mesh[i+1].position,
                                        mesh[i+2].position,bary,hit) && hit>0)
                height=std::max(height,float(glm::length(rock.center)-radius)+(2-hit)*v.z*rock.size);
        }
    }
    return height;
}

void MarsRocks::Render(const glm::mat4& vp,const glm::dmat3& rotation,const glm::dvec3& camera,
                       double radius,const glm::vec3& front,const glm::vec3& light,const Astronaut* player){
    if(std::abs(glm::length(camera)-radius)>26000)return;
    const auto up=glm::normalize(camera);
    if(std::abs(glm::length(camera)-radius-PlanetTerrain::MarsElevationMetres(up))>64)return;
    if(glm::length(anchor-up*radius)>4)Populate(up*radius,radius);
    const auto east=glm::normalize(glm::cross(std::abs(up.y)<.99?glm::dvec3(0,1,0):glm::dvec3(1,0,0),up));
    const glm::mat3 frame(rotation*glm::dmat3(east,up,glm::cross(east,up)));
    for(auto& batch:batches)batch.clear();
    float best=0,nearest=65;
    const int count=int(mesh.size()/3);
    const auto& terrain=EarthExcavation::Local({-2,3});
    for(const auto& rock:field){
        const glm::vec3 delta(rotation*(rock.center-camera));
        float distance=glm::length(delta);
        float limit=rock.range;
        float size=rock.size*(1-glm::smoothstep(.8f*limit,limit,distance));
        float along=glm::dot(delta,front);
        if(size<.002f || along<-size*1.5f || terrain.Contains(rock.center))continue;
        if(player && player->ShipFootprint(delta,size))continue;
        auto v=rock.variation;
        batches[rock.kind].push_back({glm::vec4(delta,size),v});
        float score=size*along/glm::max(.1f,distance*distance);
        if(distance>2 && distance<10 && score>best){
            best=score;target=delta+frame[1]*(size*v.z*.32f);
        }
        if(along>nearest+size*1.5f || glm::length(delta-along*front)>size*1.5f)continue;
        // Inverse of the instance transform. Keep ray parameter in metres.
        const glm::mat3 turn({v.x,0,v.y},{0,v.z,0},{-v.y,0,v.x});
        const auto inverse=glm::inverse(frame*turn*size);
        for(int i=count*rock.kind;i<count*(rock.kind+1);i+=3){
            glm::vec2 bary;
            float hit;
            if(glm::intersectRayTriangle(inverse*(-delta),inverse*front,mesh[i].position,mesh[i+1].position,
                mesh[i+2].position,bary,hit) && hit>0 && hit<nearest){
                nearest=hit;focus=rock.kind;
            }
        }
    }
    if(focus>=0){
        auto direction=glm::transpose(rotation)*glm::dvec3(front);
        for(int i=1;i<=8;++i){
            auto p=camera+direction*(nearest*i/8.0);
            if(glm::length(p)<radius+PlanetTerrain::MarsElevationMetres(glm::normalize(p)) && !terrain.Contains(p)){
                focus=-1;break;
            }
        }
    }
    glUseProgram(program);
    glUniformMatrix4fv(glGetUniformLocation(program,"viewProjection"),1,GL_FALSE,glm::value_ptr(vp));
    glUniformMatrix3fv(glGetUniformLocation(program,"frame"),1,GL_FALSE,glm::value_ptr(frame));
    glUniform3fv(glGetUniformLocation(program,"light"),1,glm::value_ptr(light));
    glUniform1f(glGetUniformLocation(program,"elevation"),float(PlanetTerrain::MarsElevationMetres(up)/radius));
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER,instances);
    for(int i=0;i<3;++i){
        auto& batch=batches[i];
        if(batch.empty())continue;
        glUniform3fv(glGetUniformLocation(program,"albedo"),1,glm::value_ptr(pigment[i]));
        glBufferData(GL_ARRAY_BUFFER,batch.size()*sizeof(Instance),batch.data(),GL_DYNAMIC_DRAW);
#ifdef RENDER_ENGINE_DX12
        NativeDX12::RayMaterial finish{NativeDX12::RayKind::Solid,NativeDX12::RaySpace::RelativeMetres,pigment[i],0.f};
        finish.roughness=.91f;
        NativeDX12::SetRayMaterial(finish);
#endif
        glDrawArraysInstanced(GL_TRIANGLES,i*count,count,static_cast<GLsizei>(batch.size()));
    }
#ifdef RENDER_ENGINE_DX12
    NativeDX12::SetRayMaterial({});
#endif
    glBindVertexArray(0);
}

void MarsRocks::Release(){
    if(program)glDeleteProgram(program);
    if(vao)glDeleteVertexArrays(1,&vao);
    if(vertices)glDeleteBuffers(1,&vertices);
    if(instances)glDeleteBuffers(1,&instances);
    *this=MarsRocks{};
}
