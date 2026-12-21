#include "KiteRecovery.h"
#include "CirrusWeather.h"
#include "IbexTerrain.h"
#include "SiroccoEntry.h"

// Project two inward-turned instrument panes from the helm. A single atlas
// and one dynamic draw serve the glyphs, gauge strokes and targeting cues.
namespace FlightGlass {
using P=glm::vec2;
using V=glm::vec3;
using Ink=glm::vec4;
constexpr Ink cyan(.23f,.93f,1,.95f),ice(.86f,.99f,1,1),line(.31f,.81f,1,.60f),
    amber(1,.72f,.24f,1),hot(1,.32f,.18f,1),green(.37f,1,.76f,1);
constexpr int cell=48,columns=16,rows=6;
constexpr float em=36.f;
inline std::array<float,95> advances{};

inline bool Font(unsigned& atlas){
    if(atlas)return true;
    std::vector<unsigned char> pixels;
    if(!SuitPanel::Render(cell*columns,cell*rows,pixels,[](Gdiplus::Graphics& g){
        using namespace Gdiplus;
        auto font=UiFont::Face(em,true);
        StringFormat format(StringFormat::GenericTypographic());
        format.SetAlignment(StringAlignmentCenter);
        format.SetLineAlignment(StringAlignmentCenter);
        SolidBrush brush(Color(255,255,255,255));
        g.FillRectangle(&brush,0,0,cell,cell);
        advances[0]=.38f;
        float digit=0;
        for(int i=1;i<95;++i){
            const wchar_t c=wchar_t(32+i);
            RectF bounds;
            g.MeasureString(&c,1,&font,PointF(),&format,&bounds);
            advances[i]=std::max(.2f,bounds.Width/em);
            if(c>=L'0' && c<=L'9')digit=std::max(digit,advances[i]);
            g.DrawString(&c,1,&font,PointF((i%columns+.5f)*cell,(i/columns+.5f)*cell),&format,&brush);
        }
        // Keep telemetry aligned when 111 becomes 888 or the speed changes.
        for(int c='0';c<='9';++c)advances[c-32]=digit;
    }))return false;
    UploadPanel(atlas,cell*columns,cell*rows,pixels);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    return atlas!=0;
}

struct Projector {
    std::vector<PanelVertex>& mesh;
    const glm::mat3 view;
    const P bounds;
    const float focal;
    // Coordinates are relative to the eye, in thousandths of viewport height.
    // View space is right/down/forward, including roll and pilot free look.
    bool panel=false;
    float visibility=1;
    P project(V p)const{return P(p)*focal/std::max(1.f,p.z);}
    P clip(P p)const{
        if(panel){
            const float depth=710.f-.25f*std::max(0.f,std::abs(p.x)-280.f);
            const auto v=view*V(p,depth);
            p=project(v);
        }
        return p/P(bounds.x,-bounds.y);
    }
    void quad(P a,P b,P c,P d,Ink color,int glyph=0){
        constexpr P tile(1.f/columns,1.f/rows);
        P uv(float(glyph%columns),float(glyph/columns));
        const P size=glyph?tile:P(0);
        uv=(uv+(glyph?0.f:.5f))*tile;
        color.a*=visibility;
        const PanelVertex v[]={ {clip(a),uv,color},{clip(b),uv+P(0,size.y),color},
                                {clip(c),uv+size,color},{clip(d),uv+P(size.x,0),color} };
        mesh.insert(mesh.end(),{v[0],v[1],v[2],v[0],v[2],v[3]});
    }
    void stroke(P a,P b,Ink color,float width=1.7f){
        const P d=b-a;
        const P n=P(-d.y,d.x)*(.5f*width/std::max(.01f,glm::length(d)));
        quad(a-n,a+n,b+n,b-n,color);
    }
    void arc(P p,float radius,float start,float sweep,Ink color,float width=1.9f){
        const int n=std::max(3,int(std::abs(sweep)*radius/4));
        P a=p+P(std::cos(start),std::sin(start))*radius;
        for(int i=1;i<=n;++i){
            const float angle=start+sweep*i/n;
            const P b=p+P(std::cos(angle),std::sin(angle))*radius;
            stroke(a,b,color,width);a=b;
        }
    }
    // A gate is a circle fixed in the launch frame. Project its rim point
    // by point so the ellipse and apparent opening follow a banked approach.
    void ring(V centre,V left,V up,bool active){
        const Ink colour=active?green:cyan;
        const P limit=bounds-P(48,63);
        const auto mark=project(centre);
        if(centre.z<1 || std::abs(mark.x)>limit.x || std::abs(mark.y)>limit.y){
            if(!active)return;
            const P d=glm::length(P(centre))>.001f?glm::normalize(P(centre)):P(0,-1);
            const auto p=d/std::max(std::abs(d.x)/limit.x,std::abs(d.y)/limit.y);
            for(float s:{-1.f,1.f})stroke(p,p-19.f*d+s*12.f*P(-d.y,d.x),amber,4);
            return;
        }
        constexpr int n=80;
        const auto point=[&](int i){
            const float t=glm::two_pi<float>()*i/n;
            return centre+float(ShrikeSlalom::aperture)*(left*std::cos(t)+up*std::sin(t));
        };
        auto p=point(0);
        for(int i=1;i<=n;++i){
            const auto q=point(i);
            if(p.z>1 && q.z>1 && (active?i%20!=0:i%4<2)){
                const P a=project(p),c=project(q);
                if(active)stroke(a,c,{.01f,.09f,.08f,.64f},7);
                stroke(a,c,colour,active?3.2f:1.5f);
                if(active && i%20==1 && glm::distance(a,mark)>.01f)
                    stroke(a,a+glm::normalize(a-mark)*12.f,ice,4);
            }
            p=q;
        }
    }
    void text(P p,std::string_view label,float height,Ink color,float align=0){
        auto advance=[](char c){return advances[c>32 && c<127?c-32:0];};
        float width=0;
        for(char ch:label)width+=advance(ch);
        if(width<=0)return;
        // Scale complete runs into their original slots so wide glyphs
        // retain their spacing and the edges stay inside the glass.
        const float scale=height*std::min(1.f,.60f*float(label.size())/width);
        p.x-=align*scale*width;
        const float rx=scale*(.5f*cell/em),ry=height*(.5f*cell/em);
        for(char ch:label){
            const float half=.5f*advance(ch)*scale;
            p.x+=half;
            if(ch>32 && ch<127)quad(p-P(rx,ry),p+P(-rx,ry),p+P(rx,ry),p+P(rx,-ry),color,ch-32);
            p.x+=half;
        }
    }
    void frame(float s){
        const Ink tint(.008f,.075f,.118f,.69f);
        const float inner=312*s,outer=542*s;
        quad({inner,-64},{inner,136},{outer,136},{outer,-64},tint);
        quad({inner,-80},{inner,-64},{outer,-64},{outer-16*s,-80},tint);
        quad({inner,136},{inner+14*s,150},{outer,150},{outer,136},tint);
        stroke({inner,-80},{outer-16*s,-80},line);
        stroke({outer-16*s,-80},{outer,-64},line);
        stroke({inner,136},{inner+14*s,150},cyan);
        stroke({inner+14*s,150},{outer,150},line);
        stroke({inner,-80},{inner,-50},cyan,3);
        stroke({inner,-80},{inner+66*s,-80},cyan,3);
        stroke({inner+12*s,42},{outer-12*s,42},line,1);
        for(int i=0;i<3;++i){
            const P a(outer-(15+7*i)*s,134);
            stroke(a,a+P(-4*s,7),line,3);
        }
    }
    void bar(P p,float value,Ink color){
        for(int i=0;i<20;++i){
            const P a=p+P(i*10.f,0);
            stroke(a,a+P(7.6f,0),i+.5f<=20*value?color:Ink(.26f,.51f,.63f,.44f),6);
        }
    }
};
inline std::string number(double x){return std::to_string(std::llround(x));}
inline std::string percent(double x){return number(100*x)+"%";}
inline std::string range(double metres){
    if(std::abs(metres)<1000)return number(metres)+" M";
    if(std::abs(metres)>1.e7)return number(metres*1.e-6)+" MM";
    std::ostringstream s;s<<std::fixed<<std::setprecision(metres<100000?1:0)<<metres*.001<<" KM";
    return s.str();
}

// Mount the two panes above the normal flight instruments, clear of the
// pitch ladder, velocity vector and centre-line approach warnings.
inline void EntryDirector(Projector& g,const SiroccoEntry::Reading& scan){
    using SiroccoEntry::State;
    const Ink heat=scan.Scorching()?amber:cyan;
    const Ink backing(.008f,.065f,.105f,.81f);
    for(float s:{-1.f,1.f}){
        const float inner=312*s,outer=542*s;
        g.quad({inner,-210},{inner,-95},{outer,-95},{outer,-210},backing);
        g.stroke({inner,-210},{outer,-210},line);
        g.stroke({inner,-210},{inner+s*56,-210},heat,3);
        g.stroke({inner,-95},{outer,-95},line);
    }
    static constexpr const char* faces[]={"PORT","TOP","NOSE","STBD","BELLY","STERN"};
    std::ostringstream pressure;
    pressure<<std::fixed<<std::setprecision(scan.pressureKPa<10.?2:1);
    if(scan.pressureKPa>=1000.)pressure<<scan.pressureKPa*.001<<" MPA";
    else pressure<<scan.pressureKPa<<" KPA";
    g.text({-526,-190},"Q",17,cyan);
    g.text({-328,-190},pressure.str(),19,ice,1);
    g.text({-526,-160},scan.Scorching()?"HEAT  /  BRAKE":"HEAT",17,heat);
    g.text({-328,-160},percent(scan.heat),19,heat,1);
    g.bar({-526,-139},scan.heat,heat);
    const float onset=-526.f+200.f*float(AtmosphericFlight::coatingOnset);
    g.stroke({onset,-146},{onset,-132},amber,2);
    g.text({-526,-114},std::string(faces[scan.face])+" COAT",16,cyan);
    g.text({-328,-114},percent(scan.remaining),18,scan.remaining<.2?amber:ice,1);

    if(scan.state!=State::Tracking){
        const bool bare=scan.state==State::Bare;
        g.text({427,-181},"ENTRY",16,cyan,.5f);
        g.text({427,-151},bare?std::string(faces[scan.face])+" BARE":"TAIL FIRST",22,amber,.5f);
        g.text({427,-119},bare?"SLOW DOWN":"TURN NOSE FORWARD",17,ice,.5f);
        return;
    }
    const double error=scan.pitch-scan.target;
    const bool slip=std::abs(scan.slip)>SiroccoEntry::tolerance;
    const bool pitch=std::abs(error)>SiroccoEntry::tolerance;
    const Ink cue=slip || pitch?amber:green;
    const char* action=slip?(scan.slip>0?"YAW RIGHT":"YAW LEFT"):
                       pitch?(error>0?"PITCH DOWN":"PITCH UP"):"BALANCED";
    g.text({406,-185},"AOA "+number(scan.pitch)+" DEG",17,ice);
    g.text({406,-153},"AIM "+number(scan.target)+" DEG",17,cyan);
    g.text({406,-120},action,17,cue);
    const P centre(359,-152);
    g.arc(centre,34,0,glm::two_pi<float>(),line);
    for(float s:{-1.f,1.f}){
        g.stroke(centre+P(18*s,0),centre+P(36*s,0),line);
        g.stroke(centre+P(0,18*s),centre+P(0,36*s),line);
    }
    g.arc(centre,8,0,glm::two_pi<float>(),green);
    const P delta(float(scan.slip),float(error));
    const P mark=centre+delta*std::min(2.f,29.f/std::max(.01f,glm::length(delta)));
    g.stroke(centre,mark,cue);
    g.arc(mark,2,0,glm::two_pi<float>(),cue,4);
}
}

bool WindowManager::DrawFlightGlass(int width,int height){
    using namespace FlightGlass;
    if(!FlightGlass::Font(glass.atlas) || !BindPanelBatch())return false;
    auto& mesh=glass.mesh;
    mesh.clear();
    const auto right=glm::normalize(glm::cross(cameraFront,cameraUp));
    const auto view=glm::transpose(glm::mat3(right,glm::cross(cameraFront,right),cameraFront));
    const float focal=500.f/std::tan(.5f*glm::radians(fieldOfView));
    const float halfWidth=500.f*width/height;
    const bool chase=InChaseView(),gunner=GunnerView();
    const bool masked=gunner && !Multiplayer::TurretAim(GunnerAim(),shipVariant,cabin.passenger);
    const auto helm=gunner?glm::mat3(1):view*glm::mat3(-shipAxes[0],-shipAxes[1],shipAxes[2]);
    // Chase uses the same avionics repeater in the external camera frame.
    const float fit=std::min({1.f,halfWidth/625.f,halfWidth*640.f/(590.f*focal)});
    Projector g{mesh,(chase?glm::mat3(1):helm)*glm::mat3(V(fit,0,0),V(0,fit,0),V(0,0,1)),
                P(halfWidth,500),focal};
    const auto now=glfwGetTime();
    const auto& ui=fighterView;
    const auto& track=ui.track;
    const bool armed=HasPulseBank() && !flight.active && !pilot.passage.Active();
    const bool target=armed && track.id<Multiplayer::MaxShips;
    const float fuel=float(pilot.fuel/ExplorerFlight::capacityKg);
    const float health=hullCondition.Health();
    const bool deep=pilot.body==WormholeTransit::MouthBody;
    const double radius=glm::length(pilot.position);
    const auto up=pilot.position/std::max(radius,1.);
    const auto water=SurveyWater(pilot,shipVariant);
    const bool submerged=water.Wet(radius);
    const double depth=std::max(0.,water.surface-radius);
    const double altitude=deep?radius-WormholePhysics::ThroatRadiusKm*1000.:
        radius-(submerged?water.Floor():FlightSurface(pilot.body,shipFrame*up));
    const double bottom=std::max(0.,altitude-ExplorerFlight::clearance);
    glass.power=int(std::lround(shipPower*100));
    const Ink safety=health<.4f?hot:green;
    const float glow=chase?1.f:glm::smoothstep(.60f,.93f,helm[2].z);
    if(glow>0){
        g.panel=true;g.visibility=glow;
        g.frame(-1);g.frame(1);
        // Left pane, propulsion and wheel authority.
        const char* mode=submerged?(pilot.grounded?"SEABED":pilot.assist==ExplorerFlight::Assist::Landing?
            "LANDING":pilot.Speed()<.1?"HOVER":"DIVE"):pilot.grounded?"LANDED":pilot.braking?"BRAKE":pilot.boost?"BOOST":
            pilot.assist==ExplorerFlight::Assist::Orbit?"ORBIT":pilot.assist==ExplorerFlight::Assist::Escape?"ESCAPE":
            pilot.landingMode || pilot.assist==ExplorerFlight::Assist::Landing?"APPROACH":pilot.inertial?"DRIFT":"ASSIST";
        g.text({-524,-55},"VEL",17,cyan);
        g.text({-328,-55},mode,17,pilot.inertial?amber:cyan,1);
        const double speed=pilot.Speed();
        g.text({-525,-5},number(speed>999999?speed*.001:speed),37,ice);
        g.text({-328,0},speed>999999?"KM/S":"M/S",17,cyan,1);
        g.text({-525,63},"THRUST",18,cyan);
        g.text({-328,63},percent(shipPower),23,ice,1);
        g.bar({-526,88},float(shipPower),shipPower>0?cyan:amber);
        g.text({-524,119},submerged?"CTRL DOWN / SPACE UP":gunner?"DORSAL GUNNER":pilot.inertial?"FREE DRIFT":
            "LIMIT "+number(pilot.landingMode?std::min(30.,pilot.speedLimit):pilot.speedLimit),16,line);
        // Right pane, surface clearance and remaining reserves.
        g.text({329,-55},submerged?"BED GAP":deep?"THROAT":"ALT / AGL",17,cyan);
        g.text({526,-55},pilot.gearUp?"GEAR UP":"GEAR DN",16,pilot.gearUp?cyan:amber,1);
        g.text({329,-5},range(submerged?bottom:altitude),30,(submerged?bottom<4:altitude<80) && !pilot.grounded?amber:ice);
        g.text({329,65},"HULL",17,cyan);
        g.text({526,65},percent(health),19,safety,1);
        g.bar({329,86},health,safety);
        g.text({329,118},"FUEL",17,cyan);
        g.text({526,118},percent(fuel),19,fuel<.16f?hot:ice,1);

        // Projected weapons strip above the bore leaves the glass clear.
        const bool racing=shipVariant==Multiplayer::ShrikeHull && slalom.phase!=ShrikeSlalom::Phase::Idle;
        const float top=chase && racing?247.f:chase && armed?302.f:chase?-322.f:-249.f;
        auto strip=[&](float y,std::string label,Ink color){
            const float span=std::max(79.f,5.4f*float(label.size())+21.f);
            g.quad({-span-13,y-16},{-span,y+16},{span,y+16},{span+13,y-16},{.012f,.068f,.107f,.74f});
            g.stroke({-span,y+16},{span,y+16},line);
            g.stroke({-span-13,y-16},{-span,y+16},color,2.7f);
            g.stroke({span+13,y-16},{span,y+16},color,2.7f);
            g.text({0,y},label,18,color,.5f);
        };
        if(shipVariant==Multiplayer::ShrikeHull && !deep && !flight.active){
            using Phase=ShrikeSlalom::Phase;
            if(slalom.Running()){
                std::ostringstream score;
                score<<"GATE "<<slalom.gate+1<<"/"<<slalom.course.size()<<"    ";
                if(slalom.phase==Phase::Ready)score<<"START";
                else score<<std::fixed<<std::setprecision(2)<<slalom.time<<" S";
                score<<"    "<<range(glm::length(slalom.origin-pilot.position+
                                                    slalom.axes*slalom.course[slalom.gate]));
                strip(top,score.str(),green);
            }else if(slalom.phase==Phase::Finished){
                std::ostringstream result;
                result<<"FINISH   "<<std::fixed<<std::setprecision(3)<<slalom.time<<" S    I  RETRY";
                strip(top,result.str(),green);
            }else if(slalom.phase==Phase::Missed)strip(top,"MISSED GATE "+number(slalom.gate+1)+"    I  RETRY",amber);
            else if(SlalomAvailable())strip(top+40,"I   ORBITAL SLALOM",green);
        }
        if(racing){
            if(slalom.Running())strip(top+40,"REL  "+number(glm::length(pilot.velocity-slalom.drift))+" M/S    I  CANCEL",cyan);
        }else if(armed){
            const auto hullName=[](int id){
                std::string name=SpawnCatalog::ShipName(id);
                for(auto& c:name)if(c>='a' && c<='z')c=char(c-'a'+'A');
                return name;
            };
            if(target){
                const auto name=hullName(track.model);
                const bool drill=!session.Active() && track.id==ui.practice.owner;
                const auto state=drill?"DRILL  ":track.pinned?"LOCK  ":"SCAN  ";
                strip(top,state+name+"   "+range(track.distance)+"   "+
                    (track.closing>=0?"+":"")+number(track.closing)+" M/S   "+percent(track.hull),
                    track.onTarget?green:track.seconds>0?amber:ice);
                std::string cue=track.pinned?"T  RELEASE":"T  PIN TARGET";
                if(track.seconds==0)cue+="    /    OUT OF RANGE";
                else if(track.onTarget)cue+="    /    ON TARGET";
                g.text({0,top+37},cue,16,track.onTarget?green:cyan,.5f);
            }else{
                const auto model=hullName(SpawnCatalog::HullId(shipVariant,fighterHull,carrierHull));
                strip(top,model+(gunner?"   /   DORSAL GUNNER":session.Active() || ui.practice.body>=0?
                                "   /   SCAN":"   /   TAB  PRACTICE"),cyan);
            }
            if(gunner){
                const int bearing=(360-int(std::lround(glm::degrees(turretAngles.x))))%360;
                if(masked)strip(239,Multiplayer::GrandYacht(shipVariant)?"HULL IN LINE OF FIRE    /    RAISE AIM":
                                "WING IN LINE OF FIRE    /    RAISE AIM",hot);
                else strip(239,"AZ "+std::to_string(bearing)+"    EL "+number(glm::degrees(turretAngles.y)),
                           turretAngles.y<=-.05f?amber:cyan);
            }
            if(now<ui.incomingUntil)strip(top+80,session.Active()?"HULL HIT":"SIMULATED FIRE",hot);
            g.text({0,top-41},masked?"FIRE INHIBITED":gunner?"TURRET    J / LMB":"PULSE    J / LMB",16,masked?hot:cyan,.5f);
        }else if(submerged){
            const auto rate=glm::dot(pilot.velocity,up);
            const std::string trim=std::abs(rate)<.1?"LEVEL":
                std::string(rate<0.?"DOWN ":"UP ")+number(std::abs(rate))+" M/S";
            strip(top,"DEPTH  "+range(depth)+"   /   "+(pilot.grounded?"ON BED   SPACE RISE":
                pilot.assist==ExplorerFlight::Assist::Landing?trim+"    L CANCEL":trim+"    L LAND"),cyan);
        }else if(!deep && !pilot.grounded && altitude<=ExplorerFlight::terrainBand){
            const double vertical=glm::dot(pilot.velocity,up);
            const double lateral=glm::length(pilot.velocity-up*vertical);
            const double height=std::max(0.,altitude-ExplorerFlight::clearance);
            const bool fast=vertical<-4. && height<-vertical*3.;
            const bool gear=pilot.gearUp && vertical<0 && height<30;
            strip(top,std::string(fast?"PULL UP    ":gear?"GEAR UP    ":"")+
                (vertical<0?"DOWN ":"UP ")+number(std::abs(vertical))+" M/S    HORIZ "+number(lateral)+" M/S",
                fast?hot:gear?amber:cyan);
        }else if(!deep && altitude>ExplorerFlight::terrainBand){
            const auto orbit=pilot.Orbit();
            strip(top,"PE "+range(orbit.periapsis)+(std::isfinite(orbit.apoapsis)?"    AP "+range(orbit.apoapsis):"    ESCAPE"),cyan);
        }
        // The research instrument samples the local field, independent
        // of weightlessness in the cabin and of height above terrain.
        if(shipVariant==Multiplayer::NacreHull && !submerged && !deep && pilot.body!=Multiplayer::StellarBody &&
           !flight.active && !pilot.passage.Active() && radius>1.){
            const double rho=pilot.AmbientDensity(radius);
            std::ostringstream reading;
            reading<<std::fixed<<std::setprecision(2)<<"FIELD  "<<pilot.mu/(radius*radius*RingDrive::earthG)<<" G    ";
            if(rho>0){
                if(rho<.001)reading<<std::scientific<<std::uppercase;
                reading<<"DENSITY  "<<std::setprecision(3)<<rho<<" KG/M3";
            }else reading<<"VACUUM";
            strip(top+40,reading.str(),green);
        }
        if(shipVariant==Multiplayer::SiroccoHull && !deep && !flight.active && !pilot.passage.Active()){
            using State=SiroccoEntry::State;
            const auto scan=OrbitalBody(pilot.body) || radius<=1.?
                SiroccoEntry::Reading{}:SiroccoEntry::Sample(glm::transpose(heading)*pilot.velocity,
                                                            pilot.AmbientDensity(radius),hullCoating,pilot.grounded);
            if(scan.state==State::Vacuum)strip(top+40,"ENTRY    /    VACUUM",line);
            else if(scan.state==State::NoSignal)strip(top+40,"ENTRY    /    NO SIGNAL",line);
            else if(scan.state==State::Grounded || scan.state==State::Standby)
                strip(top+40,"ENTRY    /    STANDBY BELOW 900 M/S",line);
            else EntryDirector(g,scan);
        }
        if(shipVariant==Multiplayer::IbexHull && !deep && !flight.active && !pilot.passage.Active()){
            using State=IbexTerrain::State;
            const auto scan=OrbitalBody(pilot.body)?IbexTerrain::Reading{}:
                IbexTerrain::Sample(pilot.position,heading,altitude,[&](glm::dvec3 n){return ShipWater(pilot.body,n);});
            const float y=top+40;
            if(scan.state==State::OutOfRange)strip(y,"LIDAR    /    OUT OF RANGE",line);
            else if(scan.state==State::Tilted)strip(y,"LIDAR    /    LEVEL HULL",amber);
            else{
                const bool wet=scan.state==State::Water,rough=scan.state==State::Rough;
                const Ink tint=wet?hot:rough?amber:green;
                std::ostringstream label;
                label<<"LIDAR    ";
                if(wet)label<<"WATER    DEPTH  "<<(scan.depth<1.?"<1 M":range(scan.depth));
                else label<<(rough?"ROUGH":"LEVEL")<<"    RELIEF  "<<std::fixed<<std::setprecision(2)
                          <<scan.relief<<" M    GAP  "<<std::setprecision(scan.gap<10.?1:0)
                          <<std::max(0.,scan.gap)<<" M";
                strip(y,label.str(),tint);
                // Top view, nose up. Highlight wet feet or high spots.
                const P centre(-316,y);
                for(int i=0;i<4;++i){
                    const auto foot=IbexTerrain::Foot(i);
                    const auto p=centre-P(float(foot.x)*5.f,float(foot.z+.89)*4.f);
                    g.stroke(centre,p,line,2);
                    g.arc(p,3,0,glm::two_pi<float>(),scan.hazard[i]?tint:ice,4);
                }
                g.stroke(centre,centre-P(0,15),cyan,2);
            }
        }
        if(shipVariant==Multiplayer::CirrusHull && !deep && !flight.active && !pilot.passage.Active() &&
           pilot.body!=Multiplayer::StellarBody && radius>1.){
            const double metres=radius-pilot.radius;
            if(!weatherEnabled)strip(top+40,"WIND    /    WEATHER OFF",line);
            else if(pilot.AmbientDensity(radius)<=0.)strip(top+40,"WIND    /    VACUUM",line);
            else if(metres>=CirrusWeather::ceiling || OrbitalBody(pilot.body) || (!inStarSystem && pilot.body!=0))
                strip(top+40,"WIND    /    OUT OF RANGE",line);
            else{
                const auto sky=inStarSystem?starSystem.WeatherState(pilot.body,simulationTime):
                                            blackHole.MillerWeather(simulationTime);
                const auto reading=CirrusWeather::Sample(sky,up,heading[2],metres,simulationTime);
                const auto& wind=reading.wind;
                std::string label;
                if(wind.speed<.5)label="WIND CALM";
                else if(!wind.oriented)label="WIND "+number(wind.speed)+" M/S    NO HEADING";
                else{
                    if(std::abs(wind.head)>=.5)
                        label=(wind.head>0?"HEAD ":"TAIL ")+number(std::abs(wind.head));
                    if(std::abs(wind.right)>=.5){
                        if(!label.empty())label+="   /   ";
                        label+=wind.right>0?"FROM LEFT ":"FROM RIGHT ";
                        label+=number(std::abs(wind.right));
                    }
                    if(label.empty())label="WIND "+number(wind.speed);
                    label+=" M/S";
                }
                if(*reading.conditions)label+="    "+std::string(reading.conditions);
                const auto tint=reading.severe?amber:cyan;
                strip(top+40,label,tint);
                if(wind.oriented && wind.speed>=.5){
                    // The text names the source. The arrow shows drift,
                    // with the nose at twelve o'clock.
                    const P centre(-291,top+40);
                    const P flow=P(wind.right,wind.head)/float(wind.speed);
                    const P across(-flow.y,flow.x);
                    g.arc(centre,18,0,glm::two_pi<float>(),line);
                    g.stroke(centre-P(0,18),centre-P(0,23),ice,3);
                    g.stroke(centre-flow*12.f,centre+flow*12.f,tint,3);
                    for(float s:{-1.f,1.f})g.stroke(centre+flow*12.f,centre+flow*4.f+across*(s*6.f),tint,3);
                }
            }
        }
        if(shipVariant==Multiplayer::KiteHull && !deep && !flight.active && !pilot.passage.Active() && !pilot.grounded){
            KiteRecovery::Contact fix;
            if(session.Connected()){
                const auto centre=ShipCenter(pilot.body,simulationTime)+shipFrame*pilot.position/Astronomy::metresPerAu;
                fix=KiteRecovery::Nearest(renderVisitors,session.Self(),ShipOwner(),
                    inStarSystem?activeSystemTarget:0,pilot.body,centre,shipFrame*heading);
            }
            const auto hatch=cabin.door>=.999f?"OPEN":cabin.open?"OPENING":cabin.door>0?"CLOSING":"SEALED";
            const bool found=fix.id<Multiplayer::MaxPlayers;
            const bool close=fix.distance<10.;
            const auto color=found?green:cyan;
            std::ostringstream scan;
            scan<<"EVA  ";
            if(found)scan<<std::fixed<<std::setprecision(close?1:0)<<fix.distance<<" M";
            else if(session.Connected())scan<<"SCAN  "<<range(KiteRecovery::reach);
            else scan<<"STANDBY";
            scan<<"    /    STERN HATCH  "<<hatch;
            strip(top+40,scan.str(),color);
            if(found){
                // In the helm view +X is port. Show offsets from the hatch,
                // not the eye, so the pilot can back up to a waiting suit.
                std::ostringstream offsets;
                offsets<<std::fixed<<std::setprecision(close?1:0);
                const char* separator="";
                const auto axis=[&](double value,const char* positive,const char* negative){
                    if(std::abs(value)<(close?.05:.5))return;
                    offsets<<separator<<(value>0?positive:negative)<<' '<<std::abs(value)<<" M";
                    separator="   ";
                };
                axis(fix.offset.x,"PORT","STBD");
                axis(fix.offset.y,"UP","DOWN");
                axis(fix.offset.z,"FWD","AFT");
                const auto label=offsets.str();
                strip(top+80,label.empty()?"AT HATCH":label,ice);
                const P dial(-280,top+60);
                g.arc(dial,31,0,glm::two_pi<float>(),line);
                g.stroke(dial-P(0,30),dial-P(0,38),ice,3);
                const auto mark=dial-P(fix.offset.x,fix.offset.z)*float(26./std::max(fix.distance,.1));
                g.stroke(dial,mark,color,2.f);
                g.arc(mark,4,0,glm::two_pi<float>(),color,4);
            }
        }
        if((shipVariant==Multiplayer::KingfisherHull || submerged) && !deep && !flight.active && !pilot.passage.Active() &&
           pilot.body!=Multiplayer::StellarBody && radius>1. && altitude<=Kingfisher::ceiling){
            const auto profile=Kingfisher::Profile(up,heading[2],pilot.radius,[&](glm::dvec3 direction){
                if(!inStarSystem)return pilot.body==0?BlackHole::MillerOceanDepthMetres:0.;
                return starSystem.WaterDepth(pilot.body,glm::vec3(direction),simulationTime);
            });
            const auto& depths=profile.depth;
            const auto label=[](double d){return d<=0.?std::string("DRY"):d<1.?std::string("<1 M"):range(d);};
            const double least=*std::min_element(depths.begin()+1,depths.end());
            const double deepest=*std::max_element(depths.begin(),depths.end());
            const std::string sounding=(submerged?"WATER COLUMN  ":"DEPTH  ")+label(depths.front());
            if(!profile.ahead)strip(top+40,sounding+"    NO HEADING",cyan);
            else if(deepest<=0.)strip(top+40,"DRY    /    NO WATER TO 2 KM",cyan);
            else{
                strip(top+40,sounding+"    MIN TO 2 KM  "+label(least),least<10.?amber:green);
                // Surface at the top, bed below. The left edge is directly
                // under the keel, the right edge is eight samples ahead.
                const float y=top+62;
                g.quad({-146,y},{-146,y+39},{146,y+39},{146,y},{.008f,.045f,.08f,.76f});
                g.stroke({-144,y},{144,y},line);
                for(int i=0;i<9;++i){
                    const float x=-144.f+i*36.f;
                    const auto depth=depths[i];
                    const float bed=y+34.f*float(depth/deepest);
                    if(i>0){
                        const float prev=y+34.f*float(depths[i-1]/deepest);
                        g.quad({x-36,y},{x-36,prev},{x,bed},{x,y},{.04f,.58f,.89f,.43f});
                        g.stroke({x-36,prev},{x,bed},cyan,2.f);
                    }
                    g.stroke({x-2,bed},{x+2,bed},depth<10.?amber:ice,4.f);
                }
                if(submerged){
                    const float mark=y+34.f*float(depth/deepest);
                    g.stroke({-152,mark},{-136,mark},amber,4.f);
                }
            }
        }
        if(shipVariant==Multiplayer::LongwaveHull && !deep && !flight.active && !pilot.passage.Active()){
            // A top view of the receiving plane. The dishes are fixed so
            // the pilot rolls and pitches the whole hull to aim the array.
            const auto inverse=glm::transpose(heading);
            const auto body=inverse*(-pilot.position);
            const auto primary=body-inverse*glm::transpose(shipFrame)*ShipCenter(pilot.body,simulationTime)*
                                         Astronomy::metresPerAu;
            const auto fix=Longwave::Measure(primary,body,pilot.body==Multiplayer::StellarBody?0.:pilot.radius);
            const auto color=fix.occulted?amber:fix.angle<3.?green:cyan;
            std::ostringstream signal;
            signal<<(inStarSystem?"STAR   ":"CORE   ")<<std::fixed<<std::setprecision(1)
                  <<fix.angle<<" DEG   ";
            if(fix.occulted)signal<<"OCCULTED";
            else if(fix.seconds>3600.)signal<<fix.seconds/3600.<<" LIGHT H";
            else signal<<fix.seconds<<" LIGHT S";
            strip(top+40,signal.str(),color);
            if(!fix.occulted){
                std::ostringstream lag;
                lag<<"48 M    "<<(fix.delayNs>=0?"PORT":"STBD")<<" LEAD   "
                   <<std::fixed<<std::setprecision(2)<<std::abs(fix.delayNs)<<" NS";
                strip(top+80,lag.str(),color);
            }
            const P centre(-240,top+59);
            g.arc(centre,31,0,glm::two_pi<float>(),line);
            g.stroke(centre-P(0,33),centre-P(0,42),ice,3);
            g.stroke(centre-P(7,0),centre+P(7,0),ice);
            g.stroke(centre-P(0,7),centre+P(0,7),ice);
            const P toward(-float(fix.direction.x),-float(fix.direction.z));
            const float reach=27.f*float(std::min(1.,fix.angle/90.));
            const auto mark=centre+(glm::length(toward)>.00001f?glm::normalize(toward):P(0,1))*reach;
            g.arc(mark,4,0,glm::two_pi<float>(),color,4);
        }
        g.panel=false;g.visibility=1;
    }

    if(gunner){
        // The monitor fills the viewport. Its frame stays fixed as the optic turns.
        const Ink bezel(.018f,.042f,.064f,.96f);
        for(float s:{-1.f,1.f}){
            const float x=s*halfWidth;
            g.quad({x,-500},{x,500},{x-s*11,500},{x-s*11,-500},bezel);
            g.quad({-halfWidth,s*500},{-halfWidth,s*470},{halfWidth,s*470},{halfWidth,s*500},bezel);
            g.stroke({-halfWidth+10,s*470},{halfWidth-10,s*470},line,1.5f);
            for(float t:{-1.f,1.f}){
                g.stroke({x-s*11,t*470},{x-s*42,t*470},amber,3);
                g.stroke({x-s*11,t*470},{x-s*11,t*439},amber,3);
            }
        }
        const char* station=shipVariant==Multiplayer::VigilHull?"VIGIL    /    STATION 05    /    DORSAL CAM":
            CombatDeck::Battery(shipVariant,cabin.passenger)?"DECK 02    /    STARBOARD    /    DORSAL CAM":
            "DECK 02    /    PORT    /    DORSAL CAM";
        g.text({0,-485},station,18,ice,.5f);
        g.text({0,485},"MOUSE  AIM     T  PIN     V  CABIN     E  STAND",17,cyan,.5f);
        // Show the optic's bearing relative to the pilot and the
        // masked sectors even when the stern is outside the field of view.
        const P centre(halfWidth-105,373);
        g.quad(centre+P(-76,-82),centre+P(-76,82),centre+P(76,82),centre+P(76,-82),bezel);
        for(int i=0;i<CombatDeck::sectors;++i){
            const auto axis=P(1,-1)*CombatDeck::Direction(i);
            const auto next=P(1,-1)*CombatDeck::Direction(i+1);
            const bool clear=CombatDeck::LevelClear(i,shipVariant,cabin.passenger);
            g.stroke(centre+axis*54.f,centre+next*54.f,clear?line:amber,clear?2.f:6.f);
            if(i%6==0)g.stroke(centre+axis*57.f,centre+axis*62.f,ice);
        }
        g.text(centre-P(0,71),"BOW",14,ice,.5f);
        const P aim(-std::sin(turretAngles.x),-std::cos(turretAngles.x));
        const Ink sector=masked?hot:cyan;
        const P edge(-aim.y,aim.x);
        g.stroke(centre,centre+aim*52.f,sector,3);
        g.stroke(centre-P(8,-9),centre-P(0,12),ice,2);
        g.stroke(centre+P(8,9),centre-P(0,12),ice,2);
        for(float s:{-1.f,1.f})
            g.stroke(centre+aim*52.f,centre+aim*41.f+edge*s*7.f,sector,3);
    }
    // Bore and flight-path vector are independent under lateral thrust.
    const P bore=armed && ui.visible?P(ui.aim.x,-ui.aim.y)*500.f:g.project(helm[2]*1000.f);
    if(masked){
        g.arc(bore,18,0,glm::two_pi<float>(),hot,3);
        g.stroke(bore-P(13,-13),bore+P(13,-13),hot,3);
    }else if(helm[2].z>.15f && (!chase || armed || slalom.Running())){
        const Ink sight=now<ui.confirmedUntil?green:ui.targetHealth>=0?amber:ice;
        for(float s:{-1.f,1.f}){
            g.stroke(bore+P(s*12,0),bore+P(s*26,0),sight,2.1f);
            g.stroke(bore+P(s*12,0),bore+P(s*7,5),sight,2.1f);
            if(armed && now<ui.confirmedUntil)for(float t:{-1.f,1.f})
                g.stroke(bore+P(s,t)*9.f,bore+P(s,t)*16.f,green,3);
        }
        g.stroke(bore-P(1.7f,0),bore+P(1.7f,0),sight,3.4f);
        if(armed){
            const float ready=glm::clamp(1.f-float((ui.nextFire-now)/Multiplayer::PulseInterval),0.f,1.f);
            g.arc(bore,21.f,.25f,2.64f*ready,ready<1?amber:cyan,2.5f);
        }else if(!deep && !slalom.Running()){
            const auto vertical=view*V(shipFrame*up);
            const P n=glm::length(P(vertical))>.01f?glm::normalize(P(vertical)):P(0,-1);
            const P tangent(-n.y,n.x);
            const float pitch=glm::degrees(std::asin(glm::clamp(vertical.z,-1.f,1.f)));
            for(int i=-1;i<=1;++i){
                const int degree=int(std::round(pitch*.1f))*10+i*10;
                if(std::abs(degree)>90)continue;
                const auto center=n*(focal*std::tan(glm::radians(degree-pitch)));
                for(float s:{-1.f,1.f}){
                    const auto edge=center+tangent*(s*154);
                    g.stroke(center+tangent*(s*97),edge,line);
                    g.stroke(edge,edge+n*(degree<0?-6.f:6.f),cyan);
                }
                g.text(center+tangent*181.f,number(degree),15,cyan,.5f);
            }
        }
        const auto motion=slalom.Running()?pilot.velocity-slalom.drift:pilot.velocity;
        if(glm::length(motion)>1){
            const auto velocity=view*V(shipFrame*motion);
            if(velocity.z>0){
                const auto drift=g.project(velocity*1000.f);
                if(glm::distance(drift,bore)>27 && std::abs(drift.x)<halfWidth-22 && std::abs(drift.y)<465){
                    g.arc(drift,9,0,glm::two_pi<float>(),green);
                    g.stroke(drift-P(0,9),drift-P(0,17),green);
                    for(float s:{-1.f,1.f})g.stroke(drift+P(s*9,0),drift+P(s*19,0),green);
                }
            }
        }
    }
    if(shipVariant==Multiplayer::ShrikeHull && slalom.Running()){
        const auto& eye=inStarSystem?starSystem.camera:cameraPos;
        const auto origin=(ShipCenter(pilot.body,simulationTime)-eye)*Astronomy::metresPerAu+shipFrame*slalom.origin;
        const auto axes=shipFrame*slalom.axes;
        const auto left=view*V(axes[0]),vertical=view*V(axes[1]);
        for(int i=std::min(int(slalom.gate)+1,int(slalom.course.size())-1);i>=int(slalom.gate);--i)
            g.ring(view*V(origin+axes*slalom.course[i]),left,vertical,i==int(slalom.gate));
    }
    if(target){
        const auto contact=view*V(track.sight);
        const P mark=g.project(contact);
        const P limits(halfWidth-58,423);
        const Ink color=track.pinned?amber:cyan;
        if(contact.z>1 && std::abs(mark.x)<limits.x && std::abs(mark.y)<limits.y){
            const float size=glm::clamp(10.f*focal/contact.z,22.f,72.f);
            for(float s:{-1.f,1.f})for(float t:{-1.f,1.f}){
                const P a=mark+P(s,t)*size;
                g.stroke(a,a-P(s*11,0),color,2.6f);
                g.stroke(a,a-P(0,t*11),color,2.6f);
            }
            const P healthStart=mark+P(-size,size+8);
            g.stroke(healthStart,healthStart+P(2*size,0),line,3);
            g.stroke(healthStart,healthStart+P(2*size*track.hull,0),color,3);
            const auto future=view*V(track.lead);
            if(track.seconds>0 && future.z>1){
                const P lead=g.project(future);
                const float gap=glm::distance(lead,mark);
                if(gap>size+16){
                    const auto d=(lead-mark)/gap;
                    g.stroke(mark+d*size,lead-d*13.f,line);
                }
                g.arc(lead,11,0,glm::two_pi<float>(),track.onTarget?green:amber,2.4f);
            }
        }else{
            const P d=glm::length(P(contact))>.001f?glm::normalize(P(contact)):P(0,-1);
            const P tangent(-d.y,d.x);
            const auto p=d/std::max(std::abs(d.x)/limits.x,std::abs(d.y)/limits.y);
            for(float s:{-1.f,1.f})g.stroke(p,p-18.f*d+s*11.f*tangent,color,4);
        }
    }
    if(!mesh.empty()){
        glBindTexture(GL_TEXTURE_2D,glass.atlas);
        glBufferData(GL_ARRAY_BUFFER,GLsizeiptr(mesh.size()*sizeof(PanelVertex)),mesh.data(),GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES,0,GLsizei(mesh.size()));
    }
    glUseProgram(overlayProgram);
    glBindVertexArray(overlayVao);
    return true;
}
