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
constexpr std::array<float, 3> spans{1.55f, .49f, 1.86f};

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
    if(abs(wing)>.001){
        float side=sign(wing), root=side*.065;
        float angle=side*(wingPose.x+wingPose.y*abs(wing));
        mat2 flap=mat2(cos(angle),-sin(angle),sin(angle),cos(angle));
        p.yz=flap*vec2(p.y,p.z-root)+vec2(0,root);
        n.yz=flap*n.yz;
    }
    vec3 forward=normalize(headingBank.xyz), across=normalize(cross(forward,localUp));
    vec3 up=cross(across,forward);
    float c=cos(headingBank.w),s=sin(headingBank.w);
    mat3 frame=mat3(forward,up*c+across*s,across*c-up*s);
    relativeMetres=positionScale.xyz+frame*p*positionScale.w;
    normal=frame*n;material=plumage*wingPose.z;
    roughness=mix(wingFinish.y,.62,abs(wing));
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
    for (unsigned i = 0; i < 3; ++i) {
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
    mesh.reserve(close ? (goose ? 2200 : 1700) : 400);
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
    ellipsoid({-.015f,0,0},{goose?.209f:.158f,goose?.090f:.065f,goose?.083f:.066f},back,breast,8,12);
    const float head = goose ? .330f : gull ? .137f : .117f;
    const float headY = goose ? .062f : .043f;
    const glm::vec3 headUpper = goose ? dark : gull ? breast : back;
    const glm::vec3 throat = gull ? breast : goose ? dark : glm::vec3(.33f,.11f,.043f);
    if (goose) ellipsoid({.228f,.039f,0},{.143f,.043f,.035f},dark,dark,5,9);
    ellipsoid({head,headY,0},{.054f,.043f,.040f},headUpper,throat,6,10);
    const float billLength = gull ? .057f : goose ? .040f : .020f;
    ellipsoid({head+.040f+billLength*.35f,headY-.012f,0},{billLength,.013f,.015f},
        gull?glm::vec3(.82f,.54f,.089f):dark,gull?glm::vec3(.60f,.32f,.049f):dark,4,8,.41f);
    if (close) for (float side : {-1.f,1.f}) {
        if (goose) ellipsoid({head-.010f,headY-.013f,side*.033f},{.029f,.019f,.008f},
            glm::vec3(.80f,.81f,.73f),glm::vec3(.64f,.67f,.61f),4,8);
        ellipsoid({head+.019f,headY+.013f,side*.034f},{.009f,.008f,.007f},dark,dark,3,7,.21f);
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
    constexpr std::array<float,5> chord{0.f,.24f,.52f,.81f,1.f};
    const auto triangle = [&](Vertex a, Vertex b, Vertex c, float surfaceSide) {
        auto normal = glm::cross(b.position-a.position,c.position-a.position);
        if (normal.y*surfaceSide < 0) { std::swap(b,c); normal = -normal; }
        if (glm::dot(normal,normal) < 1e-14f) return;
        a.normal = b.normal = c.normal = glm::normalize(normal);
        mesh.insert(mesh.end(),{a,b,c});
    };

    // A distant wing uses one two-sided skin and half the chord strips.
    // Keep every span station so that its animated silhouette still matches.
    const int step=close ? 1 : 2;
    for (float side : {-1.f,1.f}) {
        for (float skin : {-1.f,1.f}) {
            if (!close && skin<0) continue;
            const auto wing = [&](std::size_t station, std::size_t strip) {
                const auto& section=sections[station];
                const float t=chord[strip];
                const float arch=4.f*t*(1.f-t)*section.camber;
                const float sweep=std::max(0.f,(section.span-.065f)/.435f);
                const float primary=glm::smoothstep(goose?.53f:.65f,.91f,sweep);
                const glm::vec3 coverts=skin>0?back:gull?breast:glm::mix(breast,back,.64f);
                const glm::vec3 flight=glm::mix(back,dark,gull?.65f:.47f);
                glm::vec3 plumage=glm::mix(coverts,flight,glm::smoothstep(.49f,1.f,t));
                plumage=glm::mix(plumage,dark,primary);
                if (gull && station==4 && strip==2) plumage=glm::mix(plumage,breast,.64f);
                return Vertex{{glm::mix(section.leading,section.trailing,t),
                    section.rise+arch*(skin>0?1.f:-.45f),side*section.span},{},plumage,
                    station==0 ? 0.f : side*(.12f+.88f*sweep)};
            };
            for (std::size_t station=0; station+1<sections.size(); ++station) {
                for (std::size_t strip=0; strip+step<chord.size(); strip+=step) {
                    const auto a=wing(station,strip), b=wing(station+1,strip);
                    const auto c=wing(station+1,strip+step), d=wing(station,strip+step);
                    // Both skins meet on one scalloped edge. Geese spread
                    // their outer primaries, swallows keep a continuous blade.
                    if ((goose || gull) && station+2==sections.size()) {
                        constexpr float gooseTips[]={.488f,.500f,.497f,.482f};
                        constexpr float gullTips[]={.494f,.500f,.494f,.486f};
                        const auto feather=(!close && strip==0) ? 1 : strip;
                        const float span=goose?gooseTips[feather]:gullTips[feather];
                        const float reach=(span-sections[station+1].span)/
                            (sections[station+1].span-sections[station].span);
                        const float x=glm::mix(.5f*(a.position.x+d.position.x),
                            .5f*(b.position.x+c.position.x),1.f+reach);
                        const Vertex tip{{x,goose?.016f:.006f,side*span},{},
                            gull && strip<2 ? breast : dark,side*(.12f+.88f*(span-.065f)/.435f)};
                        // At the leading and trailing edges all three vertices
                        // are shared, so emit those two-sided faces just once.
                        if (strip!=0 || skin>0) triangle(a,b,tip,skin);
                        triangle(a,tip,d,skin);
                        if (strip+2<chord.size() || skin>0) triangle(d,tip,c,skin);
                        continue;
                    }
                    triangle(a,b,d,skin);
                    if (station+2<sections.size() || strip+2<chord.size() || skin>0)
                        triangle(d,b,c,skin);
                }
            }
        }
        // A shallow cupped fan with narrow outer streamers on the swallow.
        constexpr float gullTail[]={.273f,.272f,.269f,.261f,.248f};
        constexpr float gooseTail[]={.300f,.298f,.293f,.284f,.269f};
        constexpr float swallowTail[]={.221f,.229f,.249f,.288f,.385f};
        const auto& length=gull?gullTail:goose?gooseTail:swallowTail;
        const auto tail = [&](int i, bool tip) {
            const float t=.25f*i;
            const glm::vec3 root{-.117f,.006f-.011f*t*t,side*.038f*t};
            const glm::vec3 end{-length[i],-.010f-.017f*t*t,side*(goose?.078f:.088f)*t};
            const glm::vec3 rump=goose ? glm::vec3(.78f,.76f,.68f) : back;
            return Vertex{tip?end:root,{},tip?(gull?breast:dark):rump,0};
        };
        for (int i=0;i<4;i+=step) {
            triangle(tail(i,false),tail(i,true),tail(i+step,true),1);
            triangle(tail(i,false),tail(i+step,true),tail(i+step,false),1);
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
            const float flutter=index==1?8.f:index==2?3.1f:3.7f;
            const float glide=index==1?.9f:glm::smoothstep(-.60f,.4f,std::sin(birdTime*1.05f+bird.phase));
            const float stroke=std::sin(birdTime*flutter*glm::two_pi<float>()+bird.phase);
            const float span=spans[index]*bird.scale;
            const auto heading=glm::dvec3(FlockSteering::Direction(bird.velocity));
            // Birds cruise far above the short-range suit collision volume.
            // Keep a single torso target in the same planet frame as the aim ray.
            if(!culled && glm::dot(relative,relative)<192.f*192.f){
                const auto base=flock.origin+flock.frame*local;
                const auto axis=flock.frame*heading*double(span);
                targets.Add(base-axis*.13,base+axis*.17,.16*span,index+1);
            }
            const glm::vec4 pose(stroke*.46f*glide+.08f,stroke*.30f*glide,.86f+.14f*bird.scale,0);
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
                double prevWidth=.065,prevY=0,prevX=0;
                for(double z:{.25,.45}){
                    const double angle=pose.x+pose.y*(.12+.88*(z-.065)/.435);
                    const double y=.03*std::cos(angle)+(z-.065)*std::sin(angle);
                    const double width=.065+(z-.065)*std::cos(angle)-.03*std::sin(angle);
                    const double x=z>.3?.115:.03;
                    for(double sign:{-1.,1.})
                        bodies.Add(base+(top*prevY+wing*(sign*prevWidth)-forward*prevX)*scale,
                                   base+(top*y+wing*(sign*width)-forward*x)*scale,.043*scale);
                    prevWidth=width;prevY=y;prevX=x;
                }
            }
            if(culled)continue;
            const float nearRange=focal*span/.055f;
            const bool close=glm::dot(relative,relative)<nearRange*nearRange;
            visible[index+(close?0:speciesCount)].push_back({glm::vec4(relative,span),
                glm::vec4(glm::vec3(orientation*heading),bird.bank),pose});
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
