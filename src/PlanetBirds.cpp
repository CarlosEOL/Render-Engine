#include "PlanetBirds.h"
#include "Astronomy.h"
#include "FlockSteering.h"
#include "PlanetTerrain.h"
#include "PlanetWeather.h"
#include "SurfaceMaterial.h"
#include "glad/glad.h"
#ifdef RENDER_ENGINE_DX12
#include "dx12/Dx12SceneBridge.h"
#endif
#include <glm/gtc/constants.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <cmath>
#include <string>

unsigned int compileShaderProgram(const char*, const char*);

namespace {
constexpr double cellSize = 210, viewRange = 585, fixedStep = 1.0 / 60.0;
}

// Evaluate the stroke once per bird, independently of frame rate and LOD.
// The hand lags the shoulder, closing on recovery and spreading under load.
glm::vec4 PlanetBirds::FlightPose(unsigned species,const Wildlife::Agent& bird,float age){
    constexpr float frequency[]={3.7f,8.f,3.1f};
    constexpr float lift[]={.56f,.73f,.62f};
    constexpr float flex[]={.49f,.76f,.41f};
    const float rate=frequency[species]*(1.f+.38f*(1.f-bird.scale));
    const float phase=age*rate*glm::two_pi<float>()+bird.phase;
    const float cycle=std::sin(age*(species==1?2.3f:1.05f)+bird.phase);
    const float effort=glm::smoothstep(-.63f,.42f,cycle);
    const float cruise=species==2?.68f:species==1?.39f:0.f;
    const float climbing=glm::smoothstep(.2f,2.8f,bird.velocity.y);
    const float flap=glm::mix(std::max(cruise,climbing),1.f,effort);
    const float stroke=std::sin(phase)*flap,recovery=std::cos(phase)*flap;
    return {.095f+lift[species]*stroke,-.09f+flex[species]*(.17f*stroke-recovery),
            .86f+.14f*bird.scale,recovery};
}

namespace {
// Same two pivots as the shader, in unscaled flight coordinates.
glm::dvec3 WingPoint(glm::dvec3 p,glm::vec4 pose){
    const double fraction=glm::clamp((p.z-.065)/.435,0.,1.);
    const double fold=std::max(0.f,pose.w)*fraction*fraction;
    p.x-=.084*fold;
    auto bend=[&](double y,double z,double angle){
        const double c=std::cos(angle),s=std::sin(angle);
        const auto q=p;
        p.y=y+c*(q.y-y)+s*(q.z-z);
        p.z=z+c*(q.z-z)-s*(q.y-y);
    };
    if(p.z>.255)bend(.032,.255,pose.y*glm::smoothstep(.255,.334,p.z));
    bend(0,.065,pose.x);
    return p;
}

}

bool PlanetBirds::Initialize() {
    const char* vertex = R"(#version 330 core
layout(location=0) in vec3 point;
layout(location=1) in vec3 pointNormal;
layout(location=2) in vec3 plumage;
layout(location=3) in vec2 wingFinish;
layout(location=4) in vec4 positionScale;
layout(location=5) in vec4 headingBank;
layout(location=6) in vec4 wingPose;
layout(location=7) in vec4 inertia;
uniform mat4 viewProjection;
uniform vec3 localUp;
out vec3 normal, material, relativeMetres;
out float ambientVisibility,roughness;
void main(){
    // Model-space recesses follow the shoulders and throat through each bank.
    vec3 shoulder=(vec3(point.xy,abs(point.z))-vec3(-.035,.010,.058))*vec3(6.,19.,13.);
    vec3 throat=(point-vec3(.110,.018,0.))*vec3(15.,25.,21.);
    ambientVisibility=1.-.44*max(1.-dot(shoulder,shoulder),0.)
                        -.28*max(1.-dot(throat,throat),0.);
    vec3 p=point,n=pointNormal;
    float wing=wingFinish.x;
    if(abs(wing)>1.5){
        // The fanned tail counters a bank; the root stays in the rump.
        float extent=abs(wing)-2.;
        p.z*=1.+extent*(.20*abs(headingBank.w)-.07*wingPose.w);
        p.y+=extent*(.011*wingPose.w+.25*p.z*headingBank.w);
    }else if(abs(wing)>.001){
        float side=sign(wing), root=side*.065;
        float reach=clamp((abs(p.z)-.065)/.435,0.,1.);
        float fold=max(0.,wingPose.w);
        p.x-=.084*fold*reach*reach;
        n.z+=side*.386*fold*reach*n.x;
        if(abs(p.z)>.255){
            float bend=side*wingPose.y*smoothstep(.255,.334,abs(p.z));
            mat2 wrist=mat2(cos(bend),-sin(bend),sin(bend),cos(bend));
            vec2 pivot=vec2(.032,side*.255);
            p.yz=wrist*(p.yz-pivot)+pivot;
            n.yz=wrist*n.yz;
        }
        float angle=side*wingPose.x;
        mat2 flap=mat2(cos(angle),-sin(angle),sin(angle),cos(angle));
        p.yz=flap*vec2(p.y,p.z-root)+vec2(0,root);
        n.yz=flap*n.yz;
    }
    vec3 forward=normalize(headingBank.xyz), across=normalize(cross(forward,localUp));
    vec3 up=cross(across,forward);
    float c=cos(headingBank.w),s=sin(headingBank.w);
    mat3 frame=mat3(forward,up*c+across*s,across*c-up*s);
    // Only the underside of the breast moves. Leave the wing hinges, keel
    // crest, tail and face on the flight rig.
    if(inertia.w>0. && abs(wing)<.001){
        float u=(point.x+.012)/.105, h=clamp(-point.y/.052,0.,1.);
        float k=max(0.,1.-u*u), f=h*h*(3.-2.*h);
        vec3 shift=transpose(frame)*inertia.xyz;
        vec3 gradient=vec3(-4.*u*k*f/.105,-6.*h*(1.-h)*k*k/.052,0.);
        p+=shift*(k*k*f);
        n-=gradient*(dot(n,shift)/(1.+dot(gradient,shift)));
    }
    relativeMetres=positionScale.xyz+frame*p*positionScale.w;
    normal=frame*n;material=plumage*wingPose.z;
    roughness=mix(wingFinish.y,.62,min(1.,abs(wing)));
    gl_Position=viewProjection*vec4(relativeMetres/149597870700.0,1);
}
)";
    const auto fragment=std::string("#version 330 core\n")+SurfaceMaterial::GLSL+R"(
in vec3 normal,material,relativeMetres;
in float ambientVisibility,roughness;
uniform vec3 light,localUp;
out vec4 color;
void main(){
    vec3 n=normalize(normal);
    if(!gl_FrontFacing)n=-n;
    float elevation=dot(light,localUp);
    float day=smoothstep(-.16,.20,elevation);
    float sky=.5+.5*dot(n,localUp);
    vec3 indirect=mix(vec3(.18,.155,.127),vec3(.26,.31,.38),sky);
    vec3 sun=mix(vec3(1.,.59,.34),vec3(1.,.98,.93),smoothstep(.0,.39,elevation));
    vec3 view=normalize(-relativeMetres);
    vec3 direct=sun*(.73*smoothstep(-.025,.095,elevation));
    vec3 reflected=direct*pbrDirect(material,roughness,0.,.04,n,view,light);
    reflected+=ambientVisibility*(.019+day*indirect)*pbrAmbient(material,roughness,0.,.04,n,view);
    color=vec4(reflected,0);
    gl_FragDepth=log2(1.0+length(relativeMetres)*(1e12/149597870700.0))/log2(1.0+20000.0*1e12);
}
)";
    program = compileShaderProgram(vertex, fragment.c_str());
    GLint linked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) { Release(); return false; }
    std::vector<Vertex> mesh;
    for (unsigned i = 0; i < batchCount; ++i) {
        const auto part = BuildMesh(static_cast<Species>(i%speciesCount),i<speciesCount);
        vertexStart[i] = static_cast<int>(mesh.size());
        vertexCount[i] = static_cast<int>(part.size());
        mesh.insert(mesh.end(), part.begin(), part.end());
    }
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vertices);
    glGenBuffers(1, &instances);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vertices);
    glBufferData(GL_ARRAY_BUFFER, mesh.size() * sizeof(Vertex), mesh.data(), GL_STATIC_DRAW);
    static constexpr std::array offsets{offsetof(Vertex, position), offsetof(Vertex, normal),
        offsetof(Vertex, color), offsetof(Vertex, wing)};
    static_assert(offsetof(Vertex,roughness)==offsetof(Vertex,wing)+sizeof(float));
    for (unsigned i = 0; i < offsets.size(); ++i) {
        glVertexAttribPointer(i, i == 3 ? 2 : 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
            reinterpret_cast<void*>(offsets[i]));
        glEnableVertexAttribArray(i);
    }
    glBindBuffer(GL_ARRAY_BUFFER, instances);
    for (unsigned i = 0; i < 4; ++i) {
        glVertexAttribPointer(4 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Instance),
            reinterpret_cast<void*>(i * sizeof(glm::vec4)));
        glEnableVertexAttribArray(4 + i);
        glVertexAttribDivisor(4 + i, 1);
    }
    glBindVertexArray(0);
    return true;
}

std::vector<PlanetBirds::Vertex> PlanetBirds::BuildMesh(Species species, bool close) {
    const bool gull = species == Species::Gull;
    const bool goose = species == Species::Goose;
    const glm::vec3 breast = gull ? glm::vec3(.91f,.91f,.85f)
        : goose ? glm::vec3(.49f,.39f,.27f) : glm::vec3(.71f,.60f,.41f);
    const glm::vec3 back = gull ? glm::vec3(.45f,.50f,.56f)
        : goose ? glm::vec3(.28f,.23f,.17f) : glm::vec3(.028f,.055f,.092f);
    const glm::vec3 dark = {.021f,.026f,.031f};
    std::vector<Vertex> mesh;
    mesh.reserve(close ? 6400 : 400);
    const auto ellipsoid = [&](glm::vec3 centre, glm::vec3 size, glm::vec3 upper, glm::vec3 lower,
        int rings, int sides, float roughness=.78f) {
        if (!close) {
            rings=std::max(2,rings/2);
            sides=std::max(4,sides/2);
        }
        const auto point = [&](int ring, int side) {
            const float theta = glm::pi<float>() * ring / rings, phi = glm::two_pi<float>() * side / sides;
            const glm::vec3 v(-std::cos(theta), std::sin(theta)*std::cos(phi), std::sin(theta)*std::sin(phi));
            return Vertex{centre+size*v, glm::normalize(v/size), glm::mix(lower,upper,glm::smoothstep(-.45f,.65f,v.y)), 0, roughness};
        };
        for (int ring = 0; ring < rings; ++ring) for (int side = 0; side < sides; ++side) {
            const auto a=point(ring,side), b=point(ring+1,side), c=point(ring+1,side+1), d=point(ring,side+1);
            if (ring) mesh.insert(mesh.end(),{a,d,b});
            if (ring+1<rings) mesh.insert(mesh.end(),{d,c,b});
        }
    };
    const float head = goose ? .330f : gull ? .137f : .117f;
    const float headY = goose ? .062f : .043f;
    const glm::vec3 headUpper = goose ? dark : gull ? breast : back;
    const glm::vec3 throat = gull ? breast : goose ? dark : glm::vec3(.33f,.11f,.043f);
    if(close){
        // A continuous keel, nape and crown keep the head in line with
        // the body. Each ring has its own centre height and cross section.
        struct Section {float x,y,h,w;glm::vec3 upper,lower;};
        const float length=goose?1.31f:1.f, depth=goose?1.27f:1.f;
        const std::array<Section,17> profile{{
            {-.183f*length,.006f,0,0,back,breast},
            {-.155f*length,.007f,.019f*depth,.026f*depth,back,breast},
            {-.122f*length,.009f,.032f*depth,.041f*depth,back,breast},
            {-.073f*length,.010f,.048f*depth,.056f*depth,back,breast},
            {-.015f,.006f,.059f*depth,.066f*depth,back,breast},
            {.032f*length,.003f,.061f*depth,.066f*depth,back,breast},
            {goose?.086f:.054f,.004f,.058f*depth,.059f*depth,back,breast},
            {goose?.126f:head*.53f,.008f,.054f*depth,.054f*depth,goose?dark:glm::mix(back,headUpper,.32f),breast},
            {goose?.158f:head*.63f,goose?.024f:.015f,goose?.042f:.050f,goose?.043f:.048f,headUpper,glm::mix(breast,throat,.3f)},
            {goose?.200f:head*.73f,goose?.036f:.024f,goose?.035f:.045f,goose?.037f:.043f,headUpper,throat},
            {goose?.254f:head*.82f,goose?.047f:.034f,goose?.031f:.042f,.040f,headUpper,throat},
            {head-.013f,headY-.002f,.041f,.040f,headUpper,throat},
            {head+.007f,headY,.042f,.040f,headUpper,throat},
            {head+.024f,headY,.038f,.036f,headUpper,throat},
            {head+.039f,headY-.003f,.030f,.028f,headUpper,throat},
            {head+.048f,headY-.007f,.018f,.019f,headUpper,throat},
            {head+.052f,headY-.009f,0,0,headUpper,throat}}};
        constexpr int sides=16;
        auto surface=[&](int i,int j){
            const auto& s=profile[i];
            const float a=glm::two_pi<float>()*(j%sides)/sides;
            return glm::vec3(s.x,s.y+s.h*std::cos(a),s.w*std::sin(a));
        };
        std::array<Vertex,sides> last;
        for(int i=0;i<int(profile.size());++i){
            const auto& s=profile[i];
            std::array<Vertex,sides> row;
            for(int j=0;j<sides;++j){
                const glm::vec3 p=surface(i,j);
                const float y=std::cos(glm::two_pi<float>()*j/sides);
                glm::vec3 normal(-1.f,0,0);
                if(i+1==int(profile.size()))normal.x=1;
                else if(i)normal=glm::normalize(glm::cross(surface(i,j+1)-surface(i,j+sides-1),
                                                          surface(i+1,j)-surface(i-1,j)));
                const float cap=glm::smoothstep(-.25f,.53f,y);
                row[j]={p,normal,glm::mix(s.lower,s.upper,cap),0};
            }
            if(i)for(int j=0;j<sides;++j){
                const int k=(j+1)%sides;
                if(i>1)mesh.insert(mesh.end(),{last[j],last[k],row[j]});
                if(i+1<int(profile.size()))mesh.insert(mesh.end(),{last[k],row[k],row[j]});
            }
            last=row;
        }
    }else{
        ellipsoid({-.015f,0,0},{goose?.209f:.158f,goose?.090f:.065f,goose?.083f:.066f},back,breast,8,12);
        if (goose) ellipsoid({.228f,.039f,0},{.143f,.043f,.035f},dark,dark,5,9);
        ellipsoid({head,headY,0},{.054f,.043f,.040f},headUpper,throat,6,10);
    }
    const float billLength = gull ? .057f : goose ? .040f : .020f;
    const auto bill=gull?glm::vec3(.85f,.51f,.063f):dark;
    if(!close){
        ellipsoid({head+.040f+billLength*.35f,headY-.012f,0},{billLength,.013f,.015f},
            bill,bill*.66f,4,8,.41f);
    }else{
        // Broad, flattened goose bill, hooked gull tip or short pointed
        // swallow bill. Darken the narrow line between the mandibles.
        auto point=[&](int i,int j){
            constexpr float taper[]={1,.86f,.62f,.42f,0};
            const float t=.25f*i,a=glm::two_pi<float>()*(j%12)/12;
            const float y=std::cos(a),z=std::sin(a);
            const float width=i==4?0.f:goose?.86f+.14f*t:taper[i];
            const float depth=taper[i]*(goose?.011f:gull?.016f:.010f);
            const float length=goose?.057f:gull?.079f:.035f;
            const float curve=gull?.009f*t*t*t*t:.004f*t;
            const glm::vec3 p(head+.039f+t*length,headY-.011f-curve+depth*y,
                              z*(goose?.021f:.016f)*width);
            const glm::vec3 n=i==4?glm::vec3(1,0,0):glm::normalize(glm::vec3(.12f,y,z*.75f));
            const float shade=std::abs(y)<.01f?.31f:y<0?.69f:1.f;
            return Vertex{p,n,bill*shade,0,.43f};
        };
        for(int i=0;i<4;++i)for(int j=0;j<12;++j){
            const auto a=point(i,j),b=point(i,j+1),c=point(i+1,j),d=point(i+1,j+1);
            mesh.insert(mesh.end(),{a,b,c});
            if(i<3)mesh.insert(mesh.end(),{b,d,c});
        }
    }
    if (close) for (float side : {-1.f,1.f}) {
        if (goose) ellipsoid({head-.010f,headY-.013f,side*.033f},{.029f,.019f,.008f},
            glm::vec3(.80f,.81f,.73f),glm::vec3(.64f,.67f,.61f),4,8);
        const glm::vec3 eye(head+.019f,headY+.009f,side*.0345f);
        const glm::vec3 iris=gull?glm::vec3(.54f,.34f,.095f):glm::vec3(.16f,.091f,.036f);
        ellipsoid(eye,{.009f,.008f,.005f},iris,iris,4,8,.31f);
        ellipsoid(eye+glm::vec3(.001f,0,.0035f*side),{.0055f,.0055f,.003f},dark,dark,4,8,.16f);
    }

    // Bury the stationary shoulder in the breast. The moving span pivots
    // around z = +/- .065, so starting the mesh there left a gap on upstrokes.
    struct WingSection {float span, leading, trailing, rise, camber;};
    const std::array<WingSection,6> gullWing{{
        {.026f,.066f,-.135f,.005f,.024f}, {.17f,.095f,-.146f,.021f,.025f},
        {.29f,.055f,-.131f,.034f,.021f}, {.40f,-.009f,-.140f,.029f,.013f},
        {.455f,-.073f,-.170f,.018f,.007f}, {.481f,-.116f,-.190f,.010f,0}}};
    const std::array<WingSection,6> swallowWing{{
        {.026f,.066f,-.112f,.004f,.019f}, {.16f,.071f,-.118f,.021f,.023f},
        {.265f,.018f,-.123f,.033f,.018f}, {.385f,-.074f,-.175f,.029f,.012f},
        {.46f,-.179f,-.248f,.020f,.006f}, {.50f,-.275f,-.283f,.015f,0}}};
    const std::array<WingSection,6> gooseWing{{
        {.026f,.068f,-.154f,.007f,.031f}, {.171f,.095f,-.177f,.025f,.032f},
        {.286f,.079f,-.181f,.034f,.027f}, {.390f,.018f,-.190f,.031f,.022f},
        {.435f,-.014f,-.185f,.020f,.014f}, {.467f,-.049f,-.188f,.010f,0}}};
    const auto& sections = gull ? gullWing : goose ? gooseWing : swallowWing;
    // Keep the same profile landmarks at both LODs. Split the close
    // wing at each feather shaft and vane, rounding the wrist between them.
    const int cuts=close?5:1, last=4*cuts+1;
    std::array<WingSection,22> rows{};
    for(int i=0;i<last-1;++i){
        const int k=i/cuts;
        const float t=float(i%cuts)/cuts;
        auto curve=[&](float WingSection::*member){
            const float a=sections[std::max(0,k-1)].*member,b=sections[k].*member;
            const float c=sections[k+1].*member,d=sections[k+2].*member;
            return glm::mix(b,c,t)+.5f*t*(1-t)*((2*b-a-c)*(1-t)+(2*c-b-d)*t);
        };
        rows[i]={curve(&WingSection::span),curve(&WingSection::leading),curve(&WingSection::trailing),
                 curve(&WingSection::rise),curve(&WingSection::camber)};
    }
    rows[last-1]=sections[4];
    rows[last]=sections[5];
    const auto triangle = [&](Vertex a, Vertex b, Vertex c, float surfaceSide) {
        auto normal = glm::cross(b.position-a.position,c.position-a.position);
        if (normal.y*surfaceSide < 0) { std::swap(b,c); normal = -normal; }
        if (glm::dot(normal,normal) < 1e-14f) return;
        normal=glm::normalize(normal);
        for(auto v:{a,b,c}){
            if(!close || glm::dot(v.normal,normal)<.1f)v.normal=normal;
            mesh.push_back(v);
        }
    };
    constexpr float chord[]={0,.105f,.30f,.52f,.697f,.869f,1.f};
    const int strips=close?6:2;
    for(float side:{-1.f,1.f}){
        for(float skin:{-1.f,1.f}){
            if(!close && skin<0)continue;
            // Coincident outer edges seal the two skins. The trailing
            // edge has shallow scallops and the leading edge is rounded.
            std::array<std::array<Vertex,7>,22> wing{};
            for(int i=0;i<=last;++i){
                const auto& section=rows[i];
                const float reach=std::max(0.f,(section.span-.065f)/.435f);
                const float primary=glm::smoothstep(goose?.42f:.57f,.91f,reach);
                const float shaft=close && i<last && (i&1)?1.f:0.f;
                const float fan=goose?.008f:gull?.005f:.003f;
                for(int j=0;j<=strips;++j){
                    const float t=chord[j*(6/strips)];
                    const float vane=glm::smoothstep(.39f,.94f,t);
                    const float x=glm::mix(section.leading,section.trailing,t)-fan*shaft*vane;
                    const float arch=1.85f*std::sqrt(t)*(1-t)*section.camber;
                    const float ridge=.0017f*shaft*vane*(1.f-t)*skin;
                    const float h=section.rise+arch*(skin>0?1.27f:-.48f)+ridge;
                    const glm::vec3 coverts=skin>0?back:gull?breast:glm::mix(breast,back,.64f);
                    const glm::vec3 flight=glm::mix(back,dark,gull?.59f:.47f);
                    auto color=glm::mix(glm::mix(coverts,flight,vane),dark,primary);
                    if(gull && j==strips && reach<.73f)color=breast;
                    if(gull && i==last-1 && j*2==strips)color=glm::mix(color,breast,.74f);
                    if(goose && j*2==strips)color*=1.29f;
                    if(close){
                        const float fringe=glm::smoothstep(.24f,.59f,t);
                        color*=1.f+fringe*(shaft-.5f)*.38f;
                        // Scalloped band of lighter covert edges over the
                        // darker primary and secondary flight feathers.
                        if(j==3 || j==4)color=glm::mix(color,breast,
                            (j==3?.18f:.05f)*(1.f-primary)*(.68f+.32f*shaft));
                    }
                    wing[i][j]={{x,h,side*section.span},{},color,
                                i==0?0.f:side*(.12f+.88f*reach)};
                }
            }
            if(close)for(int i=0;i<=last;++i)for(int j=0;j<=strips;++j){
                const auto along=wing[std::min(last,i+1)][j].position-wing[std::max(0,i-1)][j].position;
                const auto across=wing[i][std::min(strips,j+1)].position-wing[i][std::max(0,j-1)].position;
                wing[i][j].normal=glm::normalize(glm::cross(across,along))*(skin*side);
            }
            for(int i=0;i<last;++i)for(int j=0;j<strips;++j){
                const auto& a=wing[i][j];const auto& b=wing[i+1][j];
                const auto& c=wing[i+1][j+1];const auto& d=wing[i][j+1];
                triangle(a,b,d,skin);
                if(i+1<last || j+1<strips || skin>0)triangle(d,b,c,skin);
                if((goose || gull) && i+1==last && skin>0){
                    // Separated primary tips emerge from the shared distal
                    // edge. Keep a broad vane at the base and a narrow end.
                    constexpr float gooseTip[]={.483f,.496f,.500f,.496f,.489f,.481f};
                    constexpr float gullTip[]={.494f,.500f,.497f,.493f,.489f,.484f};
                    const int feather=close?j:j?4:1;
                    const float span=goose?gooseTip[feather]:gullTip[feather];
                    const float x=(b.position.x+c.position.x)*.5f-
                        (span-rows[last].span)*(goose?.49f:1.23f);
                    const auto distal=[&](float t,float width){
                        const float z=glm::mix(rows[last].span,span,t);
                        const float y=rows[last].rise+(goose?.006f:-.004f)*t*t;
                        const float mid=glm::mix((b.position.x+c.position.x)*.5f,x,t);
                        const auto tint=gull && feather<2?glm::mix(dark,breast,t):dark;
                        return Vertex{{mid+(b.position.x-c.position.x)*width,y,side*z},glm::vec3(0),tint,side};
                    };
                    const auto end=distal(1,0);
                    if(close){
                        const auto e=distal(.78f,.27f),f=distal(.78f,-.27f);
                        triangle(b,c,e,1);triangle(c,f,e,1);triangle(e,f,end,1);
                    }else triangle(b,c,end,1);
                }
            }
        }
        // A shallow cupped fan with narrow outer streamers on the swallow.
        constexpr float gullTail[]={.273f,.272f,.269f,.261f,.248f};
        constexpr float gooseTail[]={.300f,.298f,.293f,.284f,.269f};
        constexpr float swallowTail[]={.221f,.229f,.249f,.288f,.385f};
        const auto& length=gull?gullTail:goose?gooseTail:swallowTail;
        const int rays=close?12:2;
        const auto tail = [&](int i, float along) {
            const float t=float(i)/rays;
            const int k=std::min(3,int(4*t));
            const float feather=close && i%2?.005f:0.f;
            const float extent=glm::mix(length[k],length[k+1],4*t-k)+feather;
            const glm::vec3 root{-.117f,.006f-.011f*t*t,side*.038f*t};
            const glm::vec3 end{-extent,-.010f-.017f*t*t+.4f*feather,side*(goose?.078f:.088f)*t};
            const glm::vec3 rump=goose ? glm::vec3(.78f,.76f,.68f) : back;
            auto color=glm::mix(rump,gull?breast:dark,along);
            if(close && i%2)color*=.84f;
            if(!gull && !goose && t>.26f && t<.9f && along==.72f)
                color=glm::mix(color,breast,.52f);
            return Vertex{glm::mix(root,end,along),glm::vec3(0),color,along>0?side*(2.f+along):0.f};
        };
        constexpr float layers[]={0,.57f,.72f,.83f,1};
        for (int i=0;i<rays;++i)for(int j=0;j<4;j+=close?1:4) {
            const float a=layers[j],b=layers[close?j+1:4];
            triangle(tail(i,a),tail(i,b),tail(i+1,b),1);
            triangle(tail(i,a),tail(i+1,b),tail(i+1,a),1);
        }
    }
    return mesh;
}

float PlanetBirds::GroundElevation(const Habitat& h, const glm::vec3& normal) {
    return PlanetTerrain::SurfaceElevation(normal,h.seed,0,h.seaLevel,.003f,0,
        false,nullptr,h.earth,0,h.layeredTerrain)*static_cast<float>(h.radiusMetres);
}

void PlanetBirds::Reset() {
    flocks.clear();
    haveCell = haveTime = false;
    stepRemainder = 0;
    ClearCounts();
}

void PlanetBirds::UpdateFlocks(const Habitat& h, const glm::dvec3& cameraLocal) {
    const auto surface = glm::normalize(cameraLocal)*h.radiusMetres;
    const glm::ivec3 current(glm::floor(surface/cellSize));
    if (haveCell && current==cameraCell) return;
    cameraCell=current;
    haveCell=true;
    if(shared)flocks.clear();
    flocks.erase(std::remove_if(flocks.begin(),flocks.end(),[&](const Flock& flock){
        return glm::length(glm::normalize(flock.origin)*h.radiusMetres-surface)>viewRange+110;
    }),flocks.end());
    for (int z=-3; z<=3; ++z) for (int y=-3; y<=3; ++y) for (int x=-3; x<=3; ++x) {
        if(flocks.size()>=(shared?12:maxFlocks)) return;
        const auto cell=current+glm::ivec3(x,y,z);
        const auto key=Wildlife::Hash(h.seed,cell);
        if(PlanetWeather::Unit(key)<(shared?.59f:.36f)) continue;
        const glm::dvec3 sample=(glm::dvec3(cell)+glm::dvec3(.5))*cellSize;
        if(std::abs(glm::length(sample)-h.radiusMetres)>cellSize*.51 || glm::length(sample-surface)>viewRange-70)continue;
        if(std::any_of(flocks.begin(),flocks.end(),[&](const Flock& flock){return flock.cell==cell;}))continue;
        const auto up=glm::normalize(sample);
        const float elevation=GroundElevation(h,glm::vec3(up));
        const float depth=PlanetTerrain::WaterDepthMetres(glm::vec3(up),h.seed,h.seaLevel,h.radiusMetres,
            h.earth,0,h.layeredTerrain);
        const double air=h.temperature+10.0-38.0*up.y*up.y-std::max(0.f,elevation)*.005;
        if(air<248 || air>322 || depth>190 || elevation>4400)continue;
        const float type=PlanetWeather::Unit(key+1);
        const Species species=depth>4?(type<.70f?Species::Gull:Species::Goose)
            :type<.55f?Species::Swallow:type<.86f?Species::Goose:Species::Gull;
        const auto east=glm::normalize(glm::cross(std::abs(up.y)>.95?glm::dvec3(1,0,0):glm::dvec3(0,1,0),up));
        Flock flock{};
        flock.cell=cell;
        flock.origin=up*(h.radiusMetres+elevation);
        flock.frame=glm::dmat3(east,up,glm::cross(east,up));
        flock.species=species;
        static_cast<Wildlife::Group&>(flock)=Wildlife::Flock(key,1+static_cast<unsigned>(species));
        flocks.push_back(flock);
    }
}

Wildlife::Site PlanetBirds::Sample(const Flock& flock,const Habitat& h,const PlanetWeather::State& weather,Wildlife::Scope sync){
    Wildlife::Site site{{sync.system,sync.body,h.seed,flock.cell,1+static_cast<unsigned>(flock.species)}};
    const auto wind=PlanetWeather::SurfaceWind(weather,glm::vec3(flock.frame[1]));
    site.wind=FlockSteering::Limit(glm::vec3(glm::transpose(flock.frame)*glm::dvec3(wind))*.15f,3.f);
    const float altitude=static_cast<float>(glm::length(flock.origin)-h.radiusMetres);
    for(unsigned i=0;i<flock.count;++i){
        const auto p=flock.members[i].position;
        const auto projected=flock.origin+flock.frame*glm::dvec3(p.x,0,p.z);
        site.floor[i]=GroundElevation(h,glm::vec3(glm::normalize(projected)))-altitude;
    }
    return site;
}

void PlanetBirds::Render(const Habitat& h, const glm::dmat3& rotation,
    const glm::dvec3& cameraFromPlanetAu,const glm::mat4& viewProjection,
    const glm::vec3& light,double seconds,const PlanetWeather::State& weather,Wildlife::Scope sync) {
    const auto cameraLocal=glm::transpose(rotation)*cameraFromPlanetAu*Astronomy::metresPerAu;
    const double radius=glm::length(cameraLocal);
    if(radius<h.radiusMetres-550 || radius>h.radiusMetres+5300) return;
    const auto localUp=glm::vec3(cameraLocal/radius);
    if(radius-h.radiusMetres-GroundElevation(h,localUp)>viewRange) return;
    const auto up=glm::vec3(rotation*glm::dvec3(localUp));
    if(glm::dot(up,light)<-.16f) return;
    if(shared!=bool(sync.view) || (!sync.view && haveTime && (seconds<lastTime || seconds-lastTime>10)))Reset();
    shared=sync.view!=nullptr;
    UpdateFlocks(h,cameraLocal);
    stepRemainder+=!shared && haveTime?std::min(seconds-lastTime,.25):0;
    haveTime=true;
    lastTime=seconds;
    while(stepRemainder>=fixedStep){
        for(auto& flock:flocks)Wildlife::Fly(flock,Sample(flock,h,weather,{}),static_cast<float>(fixedStep));
        stepRemainder-=fixedStep;
    }
    for(auto& batch:visible)batch.clear();
    // Approximately 30 pixels of wingspan at 1080p. Include lens zoom.
    const float focal=glm::length(glm::vec3(viewProjection[0][1],viewProjection[1][1],viewProjection[2][1]));
#ifdef RENDER_ENGINE_DX12
    const bool rayBirds=NativeDX12::CapturingRayScene();
#else
    constexpr bool rayBirds=false;
#endif
    for(auto& flock:flocks){
        float residual=static_cast<float>(stepRemainder);
        if(sync.view && !sync.view->Observe(Sample(flock,h,weather,sync),seconds,flock,residual))continue;
        const auto index=static_cast<unsigned>(flock.species);
        const glm::dmat3 orientation=rotation*flock.frame;
        const auto centre=rotation*(flock.origin-cameraLocal);
        const float birdTime=flock.age+residual;
        for(std::size_t i=0;i<flock.count;++i){
            const auto& bird=flock.members[i];
            const auto local=glm::dvec3(bird.position+bird.velocity*residual);
            const auto relative=glm::vec3(centre+orientation*local);
            if(glm::dot(relative,relative)>viewRange*viewRange)continue;
            const auto clip=viewProjection*glm::vec4(relative/static_cast<float>(Astronomy::metresPerAu),1);
            const bool culled=!rayBirds && (clip.w<=0 || std::abs(clip.x)>clip.w*1.06f || std::abs(clip.y)>clip.w*1.06f);
            const bool nearby=WildlifeContacts::Nearby(relative);
            if(culled && !nearby)continue;
            const float span=spans[index]*bird.scale;
            const auto heading=glm::dvec3(FlockSteering::Direction(bird.velocity));
            // Birds cruise far above the short-range suit collision volume.
            // Keep a single torso target in the same planet frame as the aim ray.
            if(!culled && glm::dot(relative,relative)<192.f*192.f){
                const auto base=flock.origin+flock.frame*local;
                const auto axis=flock.frame*heading*double(span);
                targets.Add(base-axis*.13,base+axis*.17,.16*span,index+1);
            }
            const glm::vec4 pose=FlightPose(index,bird,birdTime);
            if(nearby){
                const auto base=flock.origin+flock.frame*local;
                const auto forward=flock.frame*heading;
                const auto side=glm::cross(forward,glm::dvec3(localUp));
                const auto across=glm::dot(side,side)>1e-10?glm::normalize(side):flock.frame[2];
                const auto vertical=glm::cross(across,forward);
                const double c=std::cos(bird.bank),s=std::sin(bird.bank),scale=span;
                const auto top=vertical*c+across*s,wing=across*c-vertical*s;
                const bool goose=flock.species==Species::Goose;
                bodies.Add(base-forward*(.1*scale),base+forward*(.075*scale),(goose?.09:.066)*scale);
                bodies.Add(base+forward*(.08*scale),base+(forward*(goose?.33:.13)+top*.05)*scale,.05*scale);
                // Two sections per wing follow the same shoulder pivot and
                // feather flex as the vertex shader, including banking.
                glm::dvec3 prev(0,0,.065);
                for(double z:{.25,.45}){
                    const double x=z>.3?(index==1?-.20:-.115):-.03;
                    const auto tip=WingPoint({x,.03,z},pose);
                    for(double sign:{-1.,1.})
                        bodies.Add(base+(top*prev.y+wing*(sign*prev.z)+forward*prev.x)*scale,
                                   base+(top*tip.y+wing*(sign*tip.z)+forward*tip.x)*scale,.043*scale);
                    prev=tip;
                }
            }
            if(culled)continue;
            const float nearRange=focal*span/.055f;
            const bool close=glm::dot(relative,relative)<nearRange*nearRange;
            glm::vec4 inertia{};
            if(close){
                const auto delay=flock.tissue[bird.id].Fly(seconds,bird.velocity,index+1,span);
                const auto fade=1.f-glm::smoothstep(.54f*nearRange,nearRange,glm::length(relative));
                inertia=glm::vec4(glm::mat3(orientation)*delay*(fade/span),fade);
            }
            visible[index+(close?0:speciesCount)].push_back({glm::vec4(relative,span),
                glm::vec4(glm::vec3(orientation*heading),bird.bank),pose,inertia});
        }
    }
    if(std::all_of(visible.begin(),visible.end(),[](const auto& batch){return batch.empty();}))return;
    const bool blend=glIsEnabled(GL_BLEND),cull=glIsEnabled(GL_CULL_FACE);
    glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
    glUseProgram(program);
    glUniformMatrix4fv(glGetUniformLocation(program,"viewProjection"),1,GL_FALSE,glm::value_ptr(viewProjection));
    glUniform3fv(glGetUniformLocation(program,"light"),1,glm::value_ptr(light));
    glUniform3fv(glGetUniformLocation(program,"localUp"),1,glm::value_ptr(up));
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER,instances);
    for(unsigned i=0;i<batchCount;++i){
        if(visible[i].empty())continue;
#ifdef RENDER_ENGINE_DX12
        const glm::vec3 colors[]={{.58f,.63f,.69f},{.11f,.15f,.21f},{.39f,.32f,.24f}};
        if(rayBirds)NativeDX12::SetRayMaterial({NativeDX12::RayKind::Solid,NativeDX12::RaySpace::RelativeMetres,colors[i%speciesCount],.025f});
#endif
        glBufferData(GL_ARRAY_BUFFER,visible[i].size()*sizeof(Instance),visible[i].data(),GL_DYNAMIC_DRAW);
        glDrawArraysInstanced(GL_TRIANGLES,vertexStart[i],vertexCount[i],static_cast<int>(visible[i].size()));
        visibleCount+=visible[i].size();
        visibleSpecies|=1u<<(i%speciesCount);
    }
#ifdef RENDER_ENGINE_DX12
    if(rayBirds)NativeDX12::SetRayMaterial({});
#endif
    glBindVertexArray(0);
    if(blend)glEnable(GL_BLEND);
    if(cull)glEnable(GL_CULL_FACE);
}

void PlanetBirds::Release() {
    if(program)glDeleteProgram(program);
    if(vao)glDeleteVertexArrays(1,&vao);
    if(vertices)glDeleteBuffers(1,&vertices);
    if(instances)glDeleteBuffers(1,&instances);
    program=vao=vertices=instances=0;
    Reset();
}
