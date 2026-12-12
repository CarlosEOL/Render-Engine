#include "Astronaut.h"
#include "AstronautMesh.h"
#include "ExplorerMesh.h"
#include "Astronomy.h"
#include <glad/glad.h>
#ifdef RENDER_ENGINE_DX12
#include "dx12/Dx12SceneBridge.h"
#endif
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <cmath>
#include <cstddef>

unsigned int compileShaderProgram(const char*,const char*);

namespace {
glm::vec3 Tangent(glm::vec3 v,glm::vec3 up){
    v-=up*glm::dot(v,up);
    if(glm::dot(v,v)<1e-8f)v=glm::cross(up,std::abs(up.y)<.95f?glm::vec3(0,1,0):glm::vec3(1,0,0));
    return glm::normalize(v);
}
float Swimming(double water){return glm::smoothstep(.82f,1.48f,float(water));}

// Periodic basket weave. The two yarns trade height at every crossing.
// Normal RGB is linear data. Alpha stores visibility between the yarns.
unsigned CreateWeaveMap(){
    constexpr int threads=16,samples=16,size=threads*samples;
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

bool Astronaut::Begin(glm::vec3 front,glm::vec3 up,double water,double initialDepth,double radiusAu){
    if(!Prepare())return false;
    const auto z=Tangent(front,up);
    basis={glm::cross(up,z),up,z};
    physics=SuitPhysics{};
    datumAu=radiusAu;
    phase=effort=sprint=vertical=0;
    swim=Swimming(water);
    depth=glm::clamp(initialDepth,0.0,std::max(0.0,water-1.15));
    active=true;
    return true;
}

glm::vec3 Astronaut::Step(glm::vec3 input,bool hurry,float seconds,glm::vec3 front,
                         glm::vec3 up,double water,float gravity,const std::function<float(glm::vec3)>& floor){
    const float dt=glm::clamp(seconds,0.f,.1f);
    const bool wasSwimming=swim>=.99f;
    swim=Swimming(water);
    if(water<1.48)input.y=0;
    input/=std::max(1.f,glm::length(input));
    const auto z=Tangent(basis[2],up);
    basis={glm::cross(up,z),up,z};
    const auto view=glm::transpose(basis)*Tangent(front,up);
    auto local=[&](glm::vec2 p){return basis*glm::vec3(p.x,0,p.y);};
    auto delta=physics.Advance(dt,{input.x,input.z},{view.x,view.z},hurry,gravity,swim,
        [&](glm::vec2 p){return floor(local(p));});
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

float Astronaut::Speed() const {return std::hypot(glm::length(physics.Velocity()),vertical);}
const char* Astronaut::Activity() const {
    if(swim>.5f)return depth>.1?"Diving":"Swimming";
    if(physics.Airborne())return physics.VerticalSpeed()>0?"Jumping":"Falling";
    return Speed()<.05f?"Standing":sprint>.5f?"Running":"Walking";
}

glm::dvec3 Astronaut::Follow(glm::vec3& front,glm::vec3 up,const glm::mat3& frame,
                             double water,double descent,double anchorRadiusAu){
    upAxis=up;
    float elevation=float((anchorRadiusAu-datumAu)*Astronomy::metresPerAu+descent-Astronomy::observerLengthMetres*.5);
    float targetHeight=glm::mix(cameraHeight-elevation+.11f,.055f-float(depth),swim);
    float bob=glm::mix(physics.Height()-cameraHeight-.11f,.045f*std::sin(phase),swim);
    float divePitch=glm::smoothstep(.1f,1.2f,float(depth))*.29f+.24f*vertical;
    pose=physics.Bones(swim,phase,effort,divePitch);
    const auto axes=glm::mat4(frame*basis);
    glm::vec3 offset;
    if(firstPerson){
        // Rotate around the neck so the wearer's aim is visible to peers.
        auto& head=pose[AstronautMesh::Head];
        const glm::vec3 neck(0,1.59f,0);
        const auto pivot=glm::vec3(head*glm::vec4(neck,1));
        const auto x=glm::cross(up,Tangent(front,up));
        const auto aim=glm::transpose(glm::mat3(axes))*glm::mat3(x,glm::cross(front,x),front);
        head=glm::translate(glm::mat4(1),pivot)*glm::mat4(aim)*glm::translate(glm::mat4(1),-neck);
        offset=up*bob+glm::vec3(axes*head*glm::vec4(0,1.75f,.1f,1));
    }else{
        // Ease the boom back during a sprint. Keep it clear of the surface
        // and seabed without changing where the player is standing.
        const float boom=range*(1.f+.14f*sprint*(1.f-swim));
        const auto horizontal=Tangent(front,up);
        float rise=glm::clamp(-glm::dot(front,up)*boom,-.95f*boom,.95f*boom);
        if(swim>.9f){
            float surfaceView=std::max(rise,1.10f);
            float submerged=std::min(rise,float(-.45-targetHeight));
            rise=glm::mix(surfaceView,submerged,glm::smoothstep(.45f,1.2f,float(depth)));
        }
        rise=std::max(rise,.32f-float(water)-targetHeight);
        offset=up*rise-horizontal*std::sqrt(std::max(.02f,boom*boom-rise*rise));
        front=-glm::normalize(offset);
    }
    root=glm::translate(glm::mat4(1),-offset+up*bob)*axes;
    return glm::dvec3(offset)+glm::dvec3(up)*(targetHeight+descent-Astronomy::observerLengthMetres*.5);
}

bool Astronaut::Prepare(){
    if(program)return true;
    program=compileShaderProgram(R"(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 albedo;
layout(location=3) in float surface;
uniform mat4 viewProjection;
uniform mat4 bone;
out vec3 relativeMetres,N,tint,restPosition;
flat out float finish;
void main(){
    relativeMetres=(bone*vec4(position,1)).xyz;
    restPosition=position;
    N=normal;
    tint=albedo;
    finish=surface;
    gl_Position=viewProjection*vec4(relativeMetres/149597870700.0,1);
})",R"(#version 330 core
in vec3 relativeMetres,N,tint,restPosition;
flat in float finish;
uniform vec3 light,radial;
uniform float enginePower;
uniform bool headlamp;
uniform bool shipModel;
uniform vec4 visorLight;
uniform mat4 bone;
uniform sampler2D wovenNormal;
layout(location=0) out vec4 color;
layout(location=1) out vec4 rayNormal;

// Project in bind space so the cloth pattern stays attached to the
// individual limbs. Blend surface gradients instead of three unit normals.
vec3 fabricNormal(vec3 n,out float visibility){
    vec3 p=restPosition*5.0;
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
    return normalize(n+1.1*(g-n*dot(n,g)));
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
    if(shipModel){
        // Cabin corners, the fuselage and the nacelle nearest this side.
        float z=clamp(p.z,-4.4,2.45);
        shade=blocked(vec3(0.,.08,z)-p,1.22,n)
             +blocked(vec3(2.52,.03,clamp(p.z,-4.65,1.68))-p,1.,n);
        if(finish>5.5){
            vec2 edge=abs(vec2(p.x-1.23,abs(p.y-.06)-1.13));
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
void main(){
    vec3 v=normalize(-relativeMetres),localNormal=normalize(N);
    rayNormal=vec4(0.);
    if(dot(mat3(bone)*localNormal,v)<0.0)localNormal=-localNormal;
    float ao=ambientVisibility(restPosition,localNormal);
    float visibility=1.;
    if(finish>3.5 && finish<4.5)localNormal=fabricNormal(localNormal,visibility);
    vec3 n=normalize(mat3(bone)*localNormal);
    float sun=smoothstep(-.10,.13,dot(radial,light));
    float sky=.5+.5*dot(n,radial);
    float diffuse=max(0.,dot(n,light))*sun;
    float rim=pow(1.-clamp(dot(n,v),0.,1.),4.);
    float gloss=max(dot(reflect(-light,n),v),0.);
    vec3 ambient=vec3(.024,.034,.049)*(.6+sky)+sun*mix(vec3(.095,.074,.059),vec3(.3,.38,.5),sky);
    vec3 c=tint*(ambient*ao+vec3(1.02,.94,.83)*diffuse);
    c+=vec3(.48,.65,.86)*rim*(.046+.16*sun)*ao;
    if(finish>.5 && finish<1.5){
        vec3 ray=reflect(-v,n);
        // A directional sky/ground approximation for the curved visor.
        // The horizon and the tight solar reflection follow the viewer.
        float elevation=clamp(dot(ray,radial),-1.,1.);
        float haze=exp(-abs(elevation)*6.);
        vec3 ground=vec3(.12,.095,.077)+vec3(.23,.19,.13)*haze;
        vec3 skyLight=mix(vec3(1.35,1.24,1.12),vec3(.23,.42,.78),sqrt(max(0.,elevation)));
        vec3 environment=mix(ground,skyLight,smoothstep(-.034,.04,elevation));
        vec3 coating=mix(tint*1.65,vec3(.94,.95,1.),rim);
        c=coating*(vec3(.024,.029,.04)+sun*environment)*ao;
        c+=sun*vec3(1.,.85,.59)*(.32*pow(gloss,14.)+3.*pow(gloss,180.));
        c+=vec3(.15,.18,.23)*rim*(.08+sun);
        if(!shipModel){
            // The coating responds to incident light, independent of the
            // observer's exposure. Keep a Fresnel reflection at grazing angles.
            float daylight=sun*(.34+.66*max(0.,dot(light,normalize(mat3(bone)[2]))));
            float lamp=visorLight.w/(visorLight.w+35.);
            float silver=smoothstep(.04,.66,daylight+lamp);
            // Negative alpha distinguishes the visor from the water normals
            // sharing this target. Use the interpolated normal on both LODs.
            rayNormal=vec4(n,-mix(.025,.82,max(silver,rim)));
            float transmission=.84*(1.-silver)*(1.-rim);
            if(transmission>0.){
                // A faint sky reflection on the outer laminate keeps the
                // curved glass visible even with the sun below the horizon.
                vec3 sheen=environment*vec3(.009,.016,.025)*(.5+1.5*rim);
                c=mix(c,helmetInterior(v,localNormal)+sheen,transmission);
            }
            float glint=max(0.,dot(ray,visorLight.xyz));
            c+=lamp*(coating*environment*.65+vec3(1.,.96,.86)*
                (.15*pow(glint,16.)+2.8*pow(glint,160.)));
        }
    }else if(finish>6.5){
        c=headlamp?vec3(1.,.967,.905)*(4.+12.*max(0.,dot(v,mat3(bone)[2]))):
                   .09*c+vec3(.18,.22,.25)*sun*pow(gloss,48.);
    }else if(finish>5.5){
        float strip=exp(-3.*abs(restPosition.y-1.21))+.46*exp(-4.*abs(restPosition.y+.94));
        float bay=pow(.5+.5*cos((restPosition.z+4.13)*4.833),2.);
        c=tint*((vec3(.22,.31,.42)+.24*sky)*ao+diffuse*.18+(.38+.6*bay)*strip);
        c+=vec3(.24,.66,.96)*(.067*rim+strip*(.019+.057*bay));
    }else if(finish>4.5){
        float radius=length(vec2(abs(restPosition.x)-2.52,restPosition.y-.03));
        c=tint*(.08+enginePower*1.55)+vec3(.74,.94,1.)*enginePower*exp(-radius*radius*11.)*5.;
    }else if(finish>3.5){
        float sheen=pow(1.-clamp(dot(n,v),0.,1.),3.);
        c=(c+tint*sun*(.065*sheen+.026*pow(gloss,9.)))*visibility;
    }else if(finish>2.5)c=2.0*tint;
    else if(finish>1.5){
        float reflectedSky=.5+.5*dot(reflect(-v,n),radial);
        vec3 reflection=mix(vec3(.14,.097,.068),vec3(.39,.59,.84),reflectedSky);
        c+=ao*sun*reflection*(.065+.29*rim)+sun*pow(gloss,66.)*.57;
    }else c+=sun*pow(gloss,22.)*.055;
    color=vec4(c,0);
    gl_FragDepth=log2(1.0+length(relativeMetres)*(1e12/149597870700.0))/log2(1.0+20000.0*1e12);
})");
    int linked=0;
    if(program)glGetProgramiv(program,GL_LINK_STATUS,&linked);
    if(!linked){Release();return false;}
    weaveMap=CreateWeaveMap();
    using Vertex=AstronautMesh::Vertex;
    std::vector<Vertex> batch;
    std::vector<unsigned> indices;
    // Both tiers share one vertex/index allocation. Sort each suit by joint
    // once so a change of detail only selects different draw ranges.
    for(auto* model:{&closeModel,&farModel}){
        const bool detailed=model==&closeModel;
        auto mesh=AstronautMesh::Build(detailed);
        auto& starts=model->joints;
        starts.fill(0);
        starts.front()=int(indices.size());
        if(mesh.indices.empty()){Release();return false;}
        std::array<glm::vec3,AstronautMesh::JointCount> low{},high{};
        for(unsigned i:mesh.indices){
            const auto& vertex=mesh.vertices[i];
            const int joint=int(vertex.joint);
            if(joint<0 || joint>=AstronautMesh::JointCount){Release();return false;}
            if(!starts[joint+1])low[joint]=high[joint]=vertex.position;
            low[joint]=glm::min(low[joint],vertex.position);
            high[joint]=glm::max(high[joint],vertex.position);
            ++starts[joint+1];
        }
        for(int j=0;j<AstronautMesh::JointCount;++j){
            model->bounds[j]={(high[j]+low[j])*.5f,(high[j]-low[j])*.5f+glm::vec3(.001f)};
            starts[j+1]+=starts[j];
        }
        auto cursor=starts;
        indices.resize(starts.back());
        const unsigned base=static_cast<unsigned>(batch.size());
        for(unsigned i:mesh.indices)indices[cursor[int(mesh.vertices[i].joint)]++]=base+i;
        batch.insert(batch.end(),mesh.vertices.begin(),mesh.vertices.end());
        model->shipStart=int(batch.size());
        ExplorerMesh::Append(batch,model->doors,model->ramp,detailed);
        model->shipEnd=int(batch.size());
    }
    glGenVertexArrays(1,&vao);glBindVertexArray(vao);
    glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);
    glBufferData(GL_ARRAY_BUFFER,batch.size()*sizeof(Vertex),batch.data(),GL_STATIC_DRAW);
    glGenBuffers(1,&ebo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,indices.size()*sizeof(unsigned),indices.data(),GL_STATIC_DRAW);
    const size_t offsets[]={offsetof(Vertex,position),offsetof(Vertex,normal),offsetof(Vertex,color),offsetof(Vertex,material)};
    for(unsigned i=0;i<4;++i){
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,i==3?1:3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsets[i]));
    }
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

void Astronaut::BindShadows(unsigned shader,const Astronaut* player){
    const auto soles=player && player->active && player->swim<.5f?player->Soles():std::array<glm::vec3,2>{};
    glUniform3fv(glGetUniformLocation(shader,"explorerBootA"),1,glm::value_ptr(soles[0]));
    glUniform3fv(glGetUniformLocation(shader,"explorerBootB"),1,glm::value_ptr(soles[1]));
}

void Astronaut::Export(Multiplayer::Pose& target)const {
    target.axes=glm::mat3(root);
    target.position+=glm::dvec3(root[3])/Astronomy::metresPerAu;
    target.bones=pose;
    target.mode=Multiplayer::Pose::Suit;
}

void Astronaut::AddVisitor(const Multiplayer::Pose& visitor,glm::vec3 relative,bool self){
    if(visitor.mode!=Multiplayer::Pose::Suit && visitor.mode!=Multiplayer::Pose::Ship)return;
    if(!Prepare())return;
    auto transform=glm::translate(glm::mat4(1),relative)*glm::mat4(visitor.axes);
    if(visitor.mode==Multiplayer::Pose::Ship){
        ships.push_back({transform,visitor.radial,visitor.throttle,visitor.hatch,visitor.rampFoot});
        if(!self && visitor.walking)visitors.push_back({glm::translate(transform,visitor.crew),visitor.bones});
    }
    else visitors.push_back({transform,visitor.bones,visitor.candela>0});
}

bool Astronaut::ShipFootprint(glm::vec3 delta,float radius)const{
    for(const auto& ship:ships){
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

void Astronaut::Draw(const glm::mat4& vp,glm::vec3 light) const {
    if(!HasModels() || !program)return;
    const bool blend=glIsEnabled(GL_BLEND),cull=glIsEnabled(GL_CULL_FACE),test=glIsEnabled(GL_DEPTH_TEST);
    glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glEnable(GL_DEPTH_TEST);
    glUseProgram(program);glBindVertexArray(vao);
    int unit=0,previous=0;
    glGetIntegerv(GL_ACTIVE_TEXTURE,&unit);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&previous);
    glBindTexture(GL_TEXTURE_2D,weaveMap);
    glUniform1i(glGetUniformLocation(program,"wovenNormal"),0);
    glUniformMatrix4fv(glGetUniformLocation(program,"viewProjection"),1,GL_FALSE,glm::value_ptr(vp));
    glUniform3fv(glGetUniformLocation(program,"light"),1,glm::value_ptr(light));
    glUniform3fv(glGetUniformLocation(program,"radial"),1,glm::value_ptr(upAxis));
    const auto location=glGetUniformLocation(program,"bone");
    int viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);
    const auto rows=glm::transpose(vp);
    const float focalPixels=.5f*viewport[3]*glm::length(glm::vec3(rows[1]));
    const auto detail=[&](const glm::mat4& transform,float size,float threshold)->const ModelRanges&{
        const float metres=std::abs(glm::dot(glm::vec3(rows[3]),glm::vec3(transform[3])));
        return metres<=size || metres*threshold<=size*focalPixels ? closeModel : farModel;
    };
#ifdef RENDER_ENGINE_DX12
    const NativeDX12::RayMaterial suit{NativeDX12::RayKind::Solid,NativeDX12::RaySpace::RelativeMetres,{.69f,.71f,.7f},.085f};
    NativeDX12::SetRayMaterial(suit);
    const bool captureRays=NativeDX12::CapturingRayScene();
#else
    constexpr bool captureRays=false;
#endif
    // Test the posed joint boxes against the side planes in metres. The
    // helmet view often sees only the hands. Offscreen limbs still cast
    // shadows and appear in reflections during a ray geometry capture.
    const glm::vec4 planes[]={rows[3]+rows[0],rows[3]-rows[0],rows[3]+rows[1],rows[3]-rows[1]};
    const auto draw=[&](const ModelRanges& model,int j,const glm::mat4& pose){
        const auto& starts=model.joints;
        if(!captureRays){
            const auto& box=model.bounds[j];
            const auto center=glm::vec3(pose*glm::vec4(box.center,1));
            const auto transpose=glm::transpose(glm::mat3(pose));
            for(const auto& plane:planes){
                const glm::vec3 n(plane);
                const float distance=glm::dot(n,center)+plane.w*float(Astronomy::metresPerAu);
                if(distance<0 && distance+glm::dot(glm::abs(transpose*n),box.extent)<0)return;
            }
        }
#ifdef RENDER_ENGINE_DX12
        if(j==AstronautMesh::Head && captureRays){
            auto helmet=suit;
            // Include the shell radius. The shader clips individual pixels.
            const glm::vec3 center=glm::vec3(pose*glm::vec4(0,1.755f,0,1));
            constexpr float limit=NativeDX12::visorRangeMetres+.25f;
            if(glm::dot(center,center)<limit*limit)helmet.kind=NativeDX12::RayKind::Helmet;
            else helmet.reflectivity=0;
            NativeDX12::SetRayMaterial(helmet);
        }
#endif
        glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(pose));
        glDrawElements(GL_TRIANGLES,starts[j+1]-starts[j],GL_UNSIGNED_INT,
            reinterpret_cast<void*>(size_t(starts[j])*sizeof(unsigned)));
#ifdef RENDER_ENGINE_DX12
        if(j==AstronautMesh::Head)NativeDX12::SetRayMaterial(suit);
#endif
    };
    const auto lamp=glGetUniformLocation(program,"headlamp");
    const auto visor=glGetUniformLocation(program,"visorLight");
    const auto shipModel=glGetUniformLocation(program,"shipModel");
    glUniform1i(shipModel,0);
    glUniform1i(lamp,headlamp);
    glUniform4fv(visor,1,glm::value_ptr(visorLight));
    const auto& local=detail(root,1.94f,150.f);
    if(active)for(int j=0;j<AstronautMesh::JointCount;++j){
        if(firstPerson && j==AstronautMesh::Head)continue;
        draw(local,j,root*pose[j]);
    }
    for(const auto& guest:visitors){
        glUniform1i(lamp,guest.headlamp);
        glUniform4fv(visor,1,glm::value_ptr(guest.visorLight));
        glUniform3fv(glGetUniformLocation(program,"radial"),1,glm::value_ptr(guest.transform[1]));
        const auto& model=detail(guest.transform,1.94f,150.f);
        for(int j=0;j<AstronautMesh::JointCount;++j)draw(model,j,guest.transform*guest.joints[j]);
    }
#ifdef RENDER_ENGINE_DX12
    NativeDX12::SetRayMaterial({NativeDX12::RayKind::Solid,NativeDX12::RaySpace::RelativeMetres,{.45f,.53f,.62f},.17f});
#endif
    glUniform1i(shipModel,1);
    for(const auto& ship:ships){
        const auto& model=detail(ship.transform,13.4f,220.f);
        const int doors=model.doors,ramp=model.ramp;
        glUniform3fv(glGetUniformLocation(program,"radial"),1,glm::value_ptr(ship.radial));
        glUniform1f(glGetUniformLocation(program,"enginePower"),ship.throttle);
        auto part=[&](const glm::mat4& m,int start,int end){
            glUniformMatrix4fv(location,1,GL_FALSE,glm::value_ptr(m));
            glDrawArrays(GL_TRIANGLES,start,end-start);
        };
        part(ship.transform,model.shipStart,doors);
        int mid=(doors+ramp)/2;
        float gap=.99f*ship.hatch;
        part(glm::translate(ship.transform,{-gap,0,0}),doors,mid);
        part(glm::translate(ship.transform,{gap,0,0}),mid,ramp);
        if(ship.hatch>.001f){
            auto slope=glm::mat4(1);
            slope[2][1]=(ExplorerCabin::deck-ship.rampFoot)*ship.hatch/6.f;
            slope[2][2]=ship.hatch;
            part(glm::translate(ship.transform,{0,ExplorerCabin::deck,ExplorerCabin::sill})*slope,ramp,model.shipEnd);
        }
    }
#ifdef RENDER_ENGINE_DX12
    NativeDX12::SetRayMaterial({});
#endif
    glBindTexture(GL_TEXTURE_2D,previous);
    glActiveTexture(unit);
    glBindVertexArray(0);
    if(blend)glEnable(GL_BLEND);
    if(cull)glEnable(GL_CULL_FACE);
    if(!test)glDisable(GL_DEPTH_TEST);
}

void Astronaut::Release(){
    if(weaveMap)glDeleteTextures(1,&weaveMap);
    if(vao)glDeleteVertexArrays(1,&vao);
    if(ebo)glDeleteBuffers(1,&ebo);
    if(vbo)glDeleteBuffers(1,&vbo);
    if(program)glDeleteProgram(program);
    vao=vbo=ebo=program=weaveMap=0;active=false;
}
