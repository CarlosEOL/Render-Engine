// Included by WindowManager.cpp. The projector belongs to the middle helm
// display. Work in metres relative to each focus until projection, and share
// the same alpha texture and hit geometry between the two renderers.
#include "HelmOrbit.h"

namespace HelmChart {
using namespace SuitPanel;
using V=glm::dvec3;
constexpr float width=880,height=321;
constexpr double au=Astronomy::metresPerAu;
constexpr double earthRadius=Astronomy::earthRadiusAu*au;
constexpr double solarMu=Astronomy::solarGravityAu*au*au*au;
constexpr double tau=2.*std::numbers::pi;
const RectF localTab(550,17,149,40),systemTab(704,17,155,40);
const Color aqua(100,241,227),ice(226,249,252),muted(141,188,206),gold(255,189,97);
struct Body {
    V position;
    OrbitalMechanics::Orbit orbit;
    glm::vec3 color;
    bool selected;
};
struct Scene {
    std::wstring title,nearby;
    HelmOrbit::Arc arc;
    std::vector<Body> bodies;
    glm::dmat3 systemFrame{1};
    double radius=0,altitude=0,speed=0;
    bool system=false,hole=false,coMoving=false;
};
std::wstring Number(double value,int digits=1){
    std::wostringstream text;
    text<<std::fixed<<std::setprecision(digits)<<value;
    return text.str();
}
std::wstring Distance(double metres){
    const double d=std::abs(metres);
    if(!std::isfinite(d))return L"Open";
    if(d>au*.01)return Number(metres/au,3)+L" AU";
    if(d<1000)return Number(metres,0)+L" m";
    return Number(metres*.001,d<1.e6?1:0)+L" km";
}
void Line(Graphics& g,PointF a,PointF b,Color color,float stroke=1){
    Pen pen(color,stroke);
    g.DrawLine(&pen,a,b);
}
void Dot(Graphics& g,PointF p,float radius,Color color){
    SolidBrush brush(color);
    g.FillEllipse(&brush,p.X-radius,p.Y-radius,2*radius,2*radius);
}
void Ring(Graphics& g,PointF p,float radius,Color color,float stroke=1){
    Pen pen(color,stroke);
    g.DrawEllipse(&pen,p.X-radius,p.Y-radius,2*radius,2*radius);
}
// Oblique projection. Keep the reference plane stable when a ship passes
// periapsis. The depth coordinate separates the rear and front arcs.
struct Projection {
    V x,y,z;
    double scale,soft;
    Projection(const Scene& scene,glm::vec2 angles){
        auto normal=scene.system?scene.systemFrame[2]:scene.arc.normal;
        if(glm::dot(normal,normal)<.5)normal={0,1,0};
        if(normal.y<0)normal=-normal;
        const auto east=glm::normalize(glm::cross(normal,std::abs(normal.z)<.9?V(0,0,1):V(0,1,0)));
        const auto north=glm::cross(normal,east);
        const double yaw=angles.x+.52,tilt=angles.y+.61;
        x=std::cos(yaw)*east+std::sin(yaw)*north;
        const auto forward=glm::cross(normal,x);
        y=forward*std::sin(tilt)+normal*std::cos(tilt);
        z=glm::cross(x,y);
        double r=std::max(1.,scene.arc.extent);
        for(const auto& body:scene.bodies)
            r=std::max(r,body.orbit.semiMajorAxis*(1.+body.orbit.eccentricity)*au);
        soft=scene.system?std::max(1.,r*.002):0.;
        const double extent=scene.system?std::log1p(r/soft):r;
        scale=std::min(196.,124./std::max(.1,std::abs(std::sin(tilt))))/extent;
        if(!scene.system)scale=std::min(scale,106./std::max(1.,scene.radius));
    }
    glm::vec3 operator()(V p)const{
        const double d=glm::length(p);
        if(soft && d>0)p*=std::log1p(d/soft)/d;
        return glm::vec3(glm::dvec3(266.,164.,0.)+V(glm::dot(p,x),-glm::dot(p,y),glm::dot(p,z))*scale);
    }
};
PointF XY(glm::vec3 p){return {p.x,p.y};}
void Globe(Graphics& g,const Scene& scene,const Projection& project){
    const PointF center(266,164);
    if(scene.system){
        for(int i=6;i>0;--i)Dot(g,center,6.f+i*3,Color(13,255,187,95));
        Dot(g,center,8,scene.hole?Color(1,6,12):Color(255,235,177));
        Ring(g,center,9,gold,1.5f);
        return;
    }
    // A translucent globe keeps low orbits visible on the far side.
    const float r=std::clamp(float(scene.radius*project.scale),3.f,107.f);
    for(int i=5;i>0;--i)Dot(g,center,r+i*2.f,Color(10,35,192,255));
    Dot(g,center,r,Color(175,6,65,90));
    const auto point=[&](double latitude,double lon){
        const double a=std::cos(latitude);
        return project(V(a*std::cos(lon),std::sin(latitude),a*std::sin(lon))*(r/project.scale));
    };
    const auto meridian=[&](bool vertical,double fixed){
        auto p=point(vertical?-tau*.25:fixed,vertical?fixed:0.);
        for(int j=1;j<=48;++j){
            const double a=tau*j/48.;
            const auto q=point(vertical?a*.5-tau*.25:fixed,vertical?fixed:a);
            if(p.z+q.z>=0)Line(g,XY(p),XY(q),Color(92,104,216,246),1.1f);
            p=q;
        }
    };
    if(r>14){
        for(int i=0;i<12;++i)meridian(true,i*tau/12.);
        for(int i=-3;i<=3;++i)meridian(false,i*tau/16.);
    }
    Ring(g,center,r,Color(180,89,217,255),1.5f);
    Ring(g,center,r+3,Color(86,111,224,255));
}
void DrawScene(Graphics& g,const Scene& s,glm::vec2 angles){
    const Projection project(s,angles);
    const auto saved=g.Save();
    g.SetClip(RectF(8,32,520,258));
    // Project each catalogue orbit in its own plane. Logarithmic radii
    // separate the inner planets on systems spanning dozens of AU.
    for(const auto& body:s.bodies){
        auto orbit=body.orbit;
        std::array<PointF,81> ring;
        for(int j=0;j<=80;++j){
            orbit.initialMeanAnomaly=j*tau/80;
            const auto p=OrbitalMechanics::PositionAtTimeDouble(orbit,1.,0.);
            ring[j]=XY(project(s.systemFrame*p*au));
        }
        Pen pen(body.selected?Color(165,96,174,213):Color(115,87,141,167),1.3f);
        g.DrawLines(&pen,ring.data(),int(ring.size()));
    }
    const auto& arc=s.arc;
    const auto trajectory=[&](bool front){
        for(int i=1;i<arc.count;++i){
            const auto a=project(arc.points[i-1]),b=project(arc.points[i]);
            if((a.z+b.z>=0)!=front)continue;
            const auto color=front?aqua:Color(188,80,172,204);
            Line(g,XY(a),XY(b),Color(40,47,232,250),6);
            Line(g,XY(a),XY(b),color,front?2.8f:2.f);
            if(i%12==0)Dot(g,XY(b),2.5f,color);
        }
    };
    trajectory(false);
    Globe(g,s,project);
    trajectory(true);
    for(const auto& b:s.bodies){
        const auto p=XY(project(b.position));
        const auto c=glm::clamp(b.color,glm::vec3(0),glm::vec3(1))*175.f+80.f;
        Dot(g,p,b.selected?6.f:4.f,Color(BYTE(c.r),BYTE(c.g),BYTE(c.b)));
        if(b.selected)Ring(g,p,11,ice);
    }
    if(arc.count>0){
        const auto p=XY(project(arc.points[0]));
        // The pointer follows the direction of travel in the displayed plane.
        PointF arrow[3];
        float a=-1.57f;
        if(arc.count>1){
            const auto q=XY(project(arc.points[1]));
            a=std::atan2(q.Y-p.Y,q.X-p.X);
        }
        for(int i=0;i<3;++i){
            const float b=a+(i==0?0.f:i==1?2.42f:-2.42f);
            arrow[i]=PointF(p.X+10*std::cos(b),p.Y+10*std::sin(b));
        }
        Dot(g,p,14,Color(230,6,26,38));
        Ring(g,p,14,gold,1.6f);
        SolidBrush marker(gold);g.FillPolygon(&marker,arrow,3);
        if(arc.status==HelmOrbit::Status::Impact && arc.count>1){
            const auto end=XY(project(arc.points[arc.count-1]));
            Ring(g,end,6,Color(255,119,89),2);
        }
    }
    g.Restore(saved);
}
void Paint(Graphics& g,const Scene& s,glm::vec2 angles,const std::wstring& hint,int hot){
    Box(g,{1,1,width-2,height-2},17,Color(217,3,17,31),Color(174,78,182,206));
    Box(g,{3,3,525,315},14,Color(78,3,20,34));
    Line(g,{529,19},{529,302},Color(126,81,161,188));
    for(int i=0;i<=16;++i){
        const float x=25.f+30*i;
        Line(g,{x,42},{x,43.f+(i%4?2:6)},Color(144,95,167,192));
        Line(g,{x,279},{x,278.f-(i%4?2:6)},Color(144,95,167,192));
    }
    DrawScene(g,s,angles);
    Dot(g,{26,24},4,aqua);
    Text(g,s.system?L"SYSTEM   /   LOG SCALE":L"LOCAL   /   COAST",40,23,225,17,muted);
    Text(g,s.title,264,23,244,20,ice,StringAlignmentFar);
    Line(g,{23,299},{46,299},aqua,3);
    Text(g,s.coMoving?L"Planet track":L"Trajectory",55,298,132,17,ice);
    Dot(g,{196,299},5,gold);
    Text(g,L"You",208,298,60,17,ice);
    Text(g,hint,270,298,238,17,muted,StringAlignmentFar);
    for(int i=0;i<2;++i){
        const auto r=i?systemTab:localTab;
        const bool selected=bool(i)==s.system;
        Box(g,r,7,selected?aqua:Color(205,17,48,66),hot==i?ice:Color(90,86,154,178));
        Text(g,i?L"System":L"Planet",r.X,r.Y+r.Height*.5f,r.Width,21,
             selected?Color(5,29,38):hot==i?ice:muted,StringAlignmentCenter);
    }
    Text(g,s.nearby,552,84,306,19,muted);
    const auto& arc=s.arc;
    const bool caution=arc.status==HelmOrbit::Status::Impact || arc.status==HelmOrbit::Status::Aerobraking;
    Text(g,ChatPanel::Wide(arc.Label()),550,115,307,31,caution?gold:aqua);
    const auto row=[&](int index,const wchar_t* label,const std::wstring& value){
        const float y=161+40.f*index;
        Line(g,{551,y-20},{857,y-20},Color(100,76,138,161));
        Text(g,label,552,y,112,19,muted);
        Text(g,value,661,y,196,21,ice,StringAlignmentFar);
    };
    row(0,s.system?L"Radius":L"Altitude",Distance(s.altitude));
    row(1,L"Speed",s.speed>=1000?Number(s.speed*.001,2)+L" km/s":Number(s.speed)+L" m/s");
    if(arc.count>1){
        row(2,L"Periapsis",Distance(arc.elements.periapsis));
        row(3,L"Apoapsis",Distance(arc.elements.apoapsis));
    }else{
        row(2,L"Periapsis",L"—");
        row(3,L"Apoapsis",L"—");
    }
}
}

bool WindowManager::SuitMapAvailable()const{
    if(fallingSuit.Active())return true;
    if(pilot.Active())return cabin.walking && !cabin.helmSeated;
    return astronaut.active && !driving && !eva.active &&
        (inStarSystem?starSystem.LandingBody()>=0:landed && landedPlanet>=0);
}

WindowManager::ShipAction WindowManager::OrbitPanel(const ExplorerInteraction::Glass& glass,bool draw,bool suit){
    using namespace HelmChart;
    auto& map=suit?suitMap:helmMap;
    const glm::vec2 units(HelmChart::width,HelmChart::height);
    const auto p=(shipCursor-glass.origin)*units/glass.size;
    const int hot=suit?-1:localTab.Contains(p.x,p.y)?0:systemTab.Contains(p.x,p.y)?1:-1;
    const auto action=hot==0?ShipAction::PlanetMap:hot==1?ShipAction::SystemMap:
        glass.Contains(shipCursor) && p.x<529?ShipAction::RotateMap:ShipAction::None;
    if(!draw)return action;
    const bool drop=suit && fallingSuit.Active();
    const bool surface=suit && !drop && !pilot.Active();
    const int body=drop?fallingSuit.body:surface?(inStarSystem?starSystem.LandingBody():landedPlanet):pilot.body;
    const int host=inStarSystem?activeSystemTarget:0;
    const bool stellar=body<0 || body==Multiplayer::StellarBody;
    if(!suit && map.body!=body && stellar)map.system=true;
    auto& tag=shipPrompts[suit?4:3];
    const auto now=glfwGetTime();
    if(map.dragging && shipCursor!=map.last){
        const auto delta=(shipCursor-map.last)/glass.size.y;
        map.angles.x=std::remainder(map.angles.x-delta.x*3.5f,float(tau));
        map.angles.y=glm::clamp(map.angles.y+delta.y*2.5f,-1.96f,.74f);
        map.last=shipCursor;
        map.refresh=0;
    }
    if(tag.texture && map.body==body && map.host==host && map.hot==hot && map.refresh>now)return action;
    // The ephemeris already caches this instant. Velocity queries must not
    // evict it by evaluating the whole system at a different time.
    const auto& planets=starSystem.Planets();
    const int count=inStarSystem?int(planets.size()):3;
    const auto valid=[&](int i){return i>=0 && i<count && i!=Multiplayer::StellarBody && (!inStarSystem || !planets[i].wormhole);};
    const auto radius=[&](int i){return earthRadius*(inStarSystem?planets[i].radiusEarth:InterstellarWorlds::Get(i).radiusEarth);};
    const auto bodyVelocity=[&](int i)->V{
        if(i<0 || i==Multiplayer::StellarBody)return {};
        if(i==WormholeTransit::MouthBody)
            return (ShipCenter(i,simulationTime+.5)-ShipCenter(i,simulationTime-.5))*au;
        if(inStarSystem)return starSystem.OrbitalVelocity(i,simulationTime)*au;
        return InterstellarWorlds::Orientation()*OrbitalMechanics::StateAtTime(
            InterstellarWorlds::Get(i).orbit,Astronomy::gargantuaGravityAu,simulationTime).velocity*au;
    };
    if(surface && !valid(body))return action;
    const auto frame=stellar?glm::dmat3(1.):ShipFrame(body,simulationTime);
    const auto parent=stellar?V(0):ShipCenter(body,simulationTime)*au;
    const V offset=surface?(inStarSystem?starSystem.LandingAnchor().direction:planetLanding.direction)*radius(body):
        frame*(drop?fallingSuit.position:pilot.position);
    const V velocity=surface?V(0):frame*(drop?fallingSuit.velocity:pilot.velocity);
    const auto position=parent+offset;
    int nearest=-1;
    double distance=std::numeric_limits<double>::infinity();
    for(int i=0;i<count;++i)if(valid(i)){
        const double d=glm::length(position-ShipCenter(i,simulationTime)*au)-radius(i);
        if(d<distance){distance=d;nearest=i;}
    }
    Scene scene;
    const auto hostName=inStarSystem?ChatPanel::Wide(starSystem.Host().name):L"Gargantua";
    const auto name=nearest<0?hostName:inStarSystem?ChatPanel::Wide(planets[nearest].name):
                    ChatPanel::Wide(InterstellarWorlds::Get(nearest).name);
    const bool system=map.system || nearest<0;
    scene.system=system;
    scene.hole=!inStarSystem;
    scene.title=system?hostName:name;
    scene.nearby=system?L"Near "+name:L"Relative to "+name;
    const double starMu=solarMu*(inStarSystem?starSystem.Host().massSolar:Astronomy::gargantuaMassSolar);
    if(!system){
        // Keep the subtraction in the original local frame near a surface.
        const bool own=nearest==body;
        const V r=own?offset:position-ShipCenter(nearest,simulationTime)*au;
        const V v=own?velocity:velocity+bodyVelocity(body)-bodyVelocity(nearest);
        const double mu=solarMu*(inStarSystem?planets[nearest].massEarth:
            InterstellarWorlds::Get(nearest).massEarth)/332946.0487;
        scene.radius=radius(nearest);
        scene.altitude=glm::length(r)-scene.radius;
        scene.speed=glm::length(v);
        const bool atmosphere=!inStarSystem || planets[nearest].atmosphere;
        scene.arc=HelmOrbit::Predict(r,v,mu,scene.radius,own && (surface || (!drop && pilot.grounded)),
                                    atmosphere?ExplorerFlight::atmosphereTop:0.);
    }else{
        scene.systemFrame=inStarSystem?glm::dmat3(V(1,0,0),V(0,0,-1),V(0,1,0)):InterstellarWorlds::Orientation();
        scene.radius=au*(inStarSystem?starSystem.Host().radiusSolar*Astronomy::solarRadiusAu:Astronomy::gargantuaHorizonAu);
        const auto v=velocity+bodyVelocity(body);
        scene.altitude=glm::length(position);
        scene.speed=glm::length(v);
        // On a bound local orbit the craft travels with its planet. Avoid
        // mistaking the instantaneous local orbital speed for a solar burn.
        scene.coMoving=valid(body) && (surface || glm::dot(velocity,velocity)*glm::length(offset)<
            2.*(drop?fallingSuit.mu:pilot.mu));
        if(scene.coMoving){
            scene.arc=HelmOrbit::Predict(parent,bodyVelocity(body),starMu,scene.radius);
            if(scene.arc.count)scene.arc.points[0]=position;
        }else scene.arc=HelmOrbit::Predict(position,v,starMu,scene.radius);
        for(int i=0;i<count;++i){
            if(!valid(i) || (inStarSystem && planets[i].parent>=0))continue;
            const auto& orbit=inStarSystem?planets[i].orbit:InterstellarWorlds::Get(i).orbit;
            scene.bodies.push_back({ShipCenter(i,simulationTime)*au,orbit,
                inStarSystem?planets[i].color:InterstellarWorlds::Get(i).color,i==nearest});
        }
    }
    std::vector<unsigned char> pixels;
    const std::wstring hint=suit?engineMenu.bindings.Name(GLFW_KEY_M,GLFW_MOD_ALT)+L" View   "+
        engineMenu.bindings.Name(GLFW_KEY_M)+L" Close":DockControlWhole()?
        Number((pilot.load.fixedKg+pilot.fuel)*.001)+L" t   /   "+Number(pilot.AvailableAcceleration(1./60.))+L" m/s²":
        L"Drag to rotate";
    if(Render(int(units.x),int(units.y),pixels,[&](Graphics& g){Paint(g,scene,map.angles,hint,hot);})){
        UploadPanel(tag.texture,int(units.x),int(units.y),pixels);
        map.body=body;map.host=host;map.hot=hot;
        map.refresh=now+.10;
    }
    return action;
}
