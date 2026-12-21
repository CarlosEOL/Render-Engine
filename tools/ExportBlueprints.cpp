// Run tools\ExportBlueprints.cmd [catalogue-id] at the repository root.
// Rebuilds the in-game inspection plates from detailed, closed-flight meshes.
#define NOMINMAX
#include "SpawnCatalog.h"
#include "FighterMesh.h"
#include "LuxuryMesh.h"
#include "MiningMesh.h"
#include "CargoMesh.h"
#include "MissionMesh.h"
#include "LightFleetMesh.h"
#include "Sirocco.h"
#include "DockingPort.h"
#include "FlightSticks.h"
#include <windows.h>
#include <gdiplus.h>
#include <format>
#include <fstream>
#include <iostream>
#include <sstream>

namespace {
using V=glm::vec3;
using P=glm::vec2;
using Mesh=FleetArt::Mesh;
using S=SpawnCatalog;
using Jet=ExplorerNozzles::Jet;
using namespace Gdiplus;
constexpr int W=2304,H=1296;
constexpr V X(1,0,0),Y(0,1,0),Z(0,0,1);
constexpr char directory[]="assets/fleet/catalogue/";

struct Ship {
    std::string id,name,maker,role;
    int number=0;
    bool carrier=false;
    V helm=PilotSeat::eye;
    Mesh mesh;
    std::vector<Jet> jets;
    V low{1e6f},high{-1e6f};

    void build(int model){
        int doors=0,ramp=0,gate=0,rotor=0;
        ShipLandingGear::Parts gear;
        const auto variant=S::Variant(model);
        carrier=S::IsCarrier(model);
        if(carrier)CargoMesh::Append(mesh,doors,ramp,gate,true,variant,nullptr,nullptr,&gear);
        else if(model==S::Fighter)FighterMesh::Append(mesh,doors,ramp,true,&gear);
        else if(model==S::Ship)ExplorerMesh::Append(mesh,doors,ramp,true,false,true,false,
                                  FleetArt::Service::Expedition,ExplorerMesh::Airframe::Standard,&gear);
        else if(Multiplayer::LightFleet(variant))LightFleetMesh::Append(mesh,doors,ramp,true,variant,&gear);
        else if(Multiplayer::LuxuryTier(variant))LuxuryMesh::Append(mesh,doors,ramp,true,model==S::Nocturne,&gear);
        else if(model==S::Prospector || model==S::Borealis)MiningMesh::Append(mesh,doors,ramp,true,model==S::Borealis,&gear);
        else if(model==S::Ranger || model==S::Endurance)MissionMesh::Append(mesh,doors,ramp,true,model==S::Endurance,&rotor,&gear);
        else throw std::runtime_error("Unknown ship "+id);
        // The boarding extension and loading gate are hinge-local in the
        // vertex buffer. Use the same stowed pose as the flight renderer.
        if(carrier){
            mesh.erase(mesh.begin()+ramp,mesh.begin()+gate);
            Multiplayer::ShipState ship{};
            ship.variant=variant;
            const CargoDeck::GatePose pose(ship);
            for(size_t i=ramp;i<mesh.size();++i){
                auto& p=mesh[i].position;
                if(i>=mesh.size()-CargoDeck::toeVertices)p+=glm::vec3(pose.toe);
                p=glm::vec3(pose.hinge+pose.axes*glm::dvec3(p));
            }
        }else{
            mesh.resize(ramp);
            if(ShipDocking::Bottom(false,variant) || rotor){
                DockingPort::Cut(mesh,rotor,doors,ramp);
                DockingPort::Frame(mesh,true);
            }
        }
        for(int i=0;i<ShipLandingGear::Count;++i){
            const auto pose=ShipLandingGear::Transform(i,1,true,variant,model==S::Fighter,carrier);
            for(auto v:gear[i]){
                v.position=V(pose*glm::vec4(v.position,1));
                mesh.push_back(v);
            }
        }
        const auto controls=[&](V offset){
            const auto first=mesh.size();
            Fleet::Builder b{mesh,true};
            FlightSticks::Base(b);
            for(float side:{-1.f,1.f})FlightSticks::Handle(b,side);
            ExplorerSeats::Append(mesh,true,false,-1,ExplorerSeats::Helm::Plinth);
            ExplorerSeats::Append(mesh,true,false,-1,ExplorerSeats::Helm::Swivel);
            for(size_t i=first;i<mesh.size();++i)mesh[i].position+=offset;
        };
        controls(V(0));
        if(Multiplayer::GrandYacht(variant)){
            controls(GrandDeck::helmOffset);
            helm+=GrandDeck::helmOffset;
        }
        using namespace ExplorerNozzles;
        if(carrier){
            for(auto j:carrierJets)if(j.direction.z<0 || j.direction.y<0)jets.push_back(j);
            if(variant==Multiplayer::SolsticeHull)for(auto j:solsticeJets)jets.push_back(j);
            if(variant==Multiplayer::HalcyonHull)for(auto j:halcyonJets)jets.push_back(j);
        }else{
            for(auto j:mainJets)jets.push_back(OnPod(j,PodOffset(variant)));
            for(auto j:liftJets)jets.push_back(OnPod(j,PodOffset(variant)));
            if(variant==Multiplayer::VigilHull)for(auto j:vigilDrives)jets.push_back(j);
            if(variant==Multiplayer::KiteHull)for(auto j:kiteLift)jets.push_back(j);
            if(variant==Multiplayer::IbexHull)for(auto j:ibexLift)jets.push_back(j);
        }
        if(mesh.empty() || mesh.size()%3)throw std::runtime_error("Incomplete mesh "+id);
        for(const auto& v:mesh){
            if(!std::isfinite(glm::length(v.position)))throw std::runtime_error("Invalid point "+id);
            low=glm::min(low,v.position);
            high=glm::max(high,v.position);
        }
    }
};

struct Projection {
    glm::mat3 axes;
    P origin;
    float scale;
    Projection(const Ship& ship,V right,V up,P centre,P size){
        axes=glm::transpose(glm::mat3(right,up,glm::cross(right,up)));
        P lo(1e6f),hi(-1e6f);
        for(const auto& v:ship.mesh){
            P p(axes*v.position);
            lo=glm::min(lo,p);hi=glm::max(hi,p);
        }
        const P fit=size/(hi-lo);
        scale=std::min(fit.x,fit.y);
        origin=centre+P(-1,1)*scale*.5f*(lo+hi);
    }
    V operator()(V p)const{
        V q=axes*p*scale;
        return {q.x+origin.x,origin.y-q.y,q.z};
    }
};

// Front shell, rear shell and a real horizontal cut through the walkable
// volume. Keep sharp creases, material boundaries and the far silhouette.
struct Layer {
    float depth=-1e6f;
    V normal{};
    int material=0;
};
struct Pixel {
    Layer front,back;
    float section=0,ink=0;
};
float cross(P a,P b){return a.x*b.y-a.y*b.x;}
float edge(const Layer& a,const Layer& b){
    if(b.depth<-1e5f)return 1;
    return std::max({a.material!=b.material?.56f:0.f,
            std::min(.87f,.85f*(1.f-glm::dot(a.normal,b.normal))),
            glm::smoothstep(1.3f,4.5f,std::abs(a.depth-b.depth)*std::abs(a.normal.z))*.8f});
}
void drawHull(std::vector<ARGB>& canvas,const Ship& ship,const Projection& project){
    std::vector<Pixel> pixels(W*H);
    const float sectionHeight=ship.carrier?CargoDeck::floor+1.5f:ExplorerCabin::deck+1.05f;
    for(size_t j=0;j<ship.mesh.size();j+=3){
        const auto* v=&ship.mesh[j];
        const V a=project(v[0].position),b=project(v[1].position),c=project(v[2].position);
        const P u(b-a),w(c-a);
        const float det=cross(u,w);
        if(std::abs(det)<.001f)continue;
        const auto n=glm::normalize(glm::cross(b-a,c-a))*glm::sign(det);
        const int material=int(v[0].material);
        const V lo=glm::min(a,glm::min(b,c)),hi=glm::max(a,glm::max(b,c));
        for(int y=int(lo.y);y<=int(hi.y);++y)for(int x=int(lo.x);x<=int(hi.x);++x){
            const P d=P(x+.5f,y+.5f)-P(a);
            const float s=cross(d,w)/det,t=cross(u,d)/det;
            if(s<0 || t<0 || s+t>1)continue;
            auto& pixel=pixels[y*W+x];
            const float z=a.z+s*(b.z-a.z)+t*(c.z-a.z);
            if(z>pixel.front.depth)pixel.front={z,n,material};
            if(-z>pixel.back.depth)pixel.back={-z,n,material};
            const float h=v[0].position.y*(1-s-t)+v[1].position.y*s+v[2].position.y*t;
            if(std::abs(h-sectionHeight)*project.scale<1.35f)pixel.section=1;
            if(material==ExplorerMesh::Cabin || (material>=15 && material<=20)){
                const float dist=std::min({s,t,1-s-t})*std::sqrt(std::abs(det));
                pixel.section=std::max(pixel.section,.5f*(1.f-glm::smoothstep(.2f,.85f,dist)));
            }
        }
    }
    for(int i=W;i<W*(H-1);++i){
        auto& p=pixels[i];
        if(p.front.depth<-1e5f)continue;
        float line=0;
        for(int k:{-W,-1,1,W}){
            const auto& other=pixels[i+k];
            line=std::max({line,edge(p.front,other.front),.39f*edge(p.back,other.back)});
        }
        p.ink=std::max(line,p.section*.72f);
    }
    // Separable local light spread keeps fine edges legible after scaling
    // all the way down to the first-person reader.
    std::vector<float> blur(W*H);
    for(int i=W;i<W*(H-1);++i)
        if(pixels[i].ink>0)for(int k=-8;k<=8;++k)blur[i+k]+=pixels[i].ink*(9-std::abs(k))/81.f;
    for(int i=8*W;i<W*(H-8);++i){
        float glow=0;
        for(int k=-8;k<=8;++k)glow+=blur[i+k*W]*(9-std::abs(k))/81.f;
        auto& p=pixels[i];
        const bool hull=p.front.depth>-1e5f;
        if(!hull && glow==0)continue;
        auto& rgb=canvas[i];
        V col((rgb>>16)&255,(rgb>>8)&255,rgb&255);
        if(hull){
            const auto n=p.front.normal;
            const bool glass=p.front.material==ExplorerMesh::Windscreen;
            col+=(glass?V(4,67,98):V(3,31,74))*(.83f+.52f*std::abs(n.y));
            col+=V(19,59,76)*std::pow(1.f-std::abs(n.z),2.f);
            if(p.front.material==AstronautMesh::Lamp)col+=V(88,127,117);
        }
        col+=V(139,191,188)*p.ink+V(16,86,150)*glow;
        col=glm::clamp(col,V(0),V(255));
        rgb=0xff000000u|(unsigned(col.r)<<16)|(unsigned(col.g)<<8)|unsigned(col.b);
    }
}

const Color white(230,250,255),cyan(101,220,255),soft(137,184,220),rule(43,99,142),fire(255,146,88);
struct Draft {
    Graphics& g;
    const FontFamily& face;
    void line(P a,P b,Color col,float width=2){
        Pen pen(col,width);
        pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        g.DrawLine(&pen,a.x,a.y,b.x,b.y);
    }
    void text(std::string value,P p,float size,Color col,bool centred=false,bool bold=false){
        for(auto& c:value)c=char(std::toupper((unsigned char)c));
        std::wstring s(value.begin(),value.end());
        Font font(&face,size,bold?FontStyleBold:FontStyleRegular,UnitPixel);
        SolidBrush ink(col);
        StringFormat fmt;
        fmt.SetAlignment(centred?StringAlignmentCenter:StringAlignmentNear);
        fmt.SetLineAlignment(StringAlignmentCenter);
        g.DrawString(s.c_str(),-1,&font,PointF(p.x,p.y),&fmt,&ink);
    }
    void ring(P p,float radius,Color col,float width=2){
        Pen pen(col,width);
        g.DrawEllipse(&pen,p.x-radius,p.y-radius,radius*2,radius*2);
    }
    void callout(std::string caption,P label,P point,Color col){
        const float side=point.x>label.x?1.f:-1.f;
        const P start=label+P(0,20),elbow=start+P(side*125,0);
        for(auto c:{Color(220,2,16,41),col}){
            float width=c.GetA()==255?2.3f:6.f;
            line(start-P(side*125,0),elbow,c,width);
            line(elbow,point,c,width);
            ring(point,10,c,width);
        }
        text(caption,label,27,col,true,true);
    }
    void engines(const Ship& ship,const Projection& view,bool main){
        for(auto j:ship.jets){
            const P p(view(j.outlet));
            const P direction=P(view(j.outlet+j.direction))-p;
            const float r=std::clamp(j.radius*view.scale,main?6.f:3.f,main?28.f:15.f);
            const P trail=glm::length(direction)>.001f?glm::normalize(direction)*r*1.45f:P(0);
            for(int k=12;k>0;--k){
                const float spread=r*k*.145f;
                line(p,p+trail,Color(13,255,63,29),spread*2);
            }
            line(p,p+trail,Color(238,255,84,43),r*.64f);
            line(p,p+trail*.77f,Color(255,232,140),r*.25f);
            ring(p,r,fire,main?2.7f:1.6f);
        }
    }
    void dimension(float left,float right,float y,std::string caption){
        line({left,y},{right,y},rule);
        for(float x:{left,right}){
            line({x,y-13},{x,y+13},cyan,1.5f);
            line({x-6,y+6},{x+6,y-6},cyan,2);
        }
        text(caption,{(left+right)/2,y+25},24,cyan,true);
    }
};
std::string metres(float m){return std::format("{:.2f} m",m);}

void plate(const Ship& ship,const CLSID& jpeg,const FontFamily& face){
    std::vector<ARGB> pixels(W*H);
    for(int y=0;y<H;++y)for(int x=0;x<W;++x){
        const float dx=(x-837)/920.f,dy=(y-609)/642.f;
        const float light=1.f/(1.f+dx*dx+dy*dy);
        int grid=0;
        if(y>=150 && y<=1082 && x>44 && x<2260)
            grid=x%160==0 || y%160==0?10:x%40==0 || y%40==0?5:0;
        pixels[y*W+x]=Color(5+int(4*light),13+int(light*16)+grid,30+int(light*38)+2*grid).GetValue();
    }
    const V eye=glm::normalize(V(-.93f,.81f,-.69f)),right=glm::normalize(glm::cross(Y,eye));
    const Projection iso(ship,right,glm::cross(eye,right),{741,620},{1254,681});
    const Projection plan(ship,Z,X,{1857,438},{684,398});
    const Projection side(ship,Z,Y,{1857,922},{684,219});
    for(auto& view:{iso,plan,side})drawHull(pixels,ship,view);
    Bitmap image(W,H,W*4,PixelFormat32bppARGB,reinterpret_cast<BYTE*>(pixels.data()));
    {
        Graphics g(&image);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        Draft d{g,face};
        d.engines(ship,iso,true);d.engines(ship,plan,false);d.engines(ship,side,false);
        d.line({46,150},{2258,150},rule);
        d.line({46,1082},{2258,1082},rule);
        d.line({1455,150},{1455,1082},rule);
        d.line({1455,734},{2258,734},rule);
        for(float x:{46.f,1455.f,2258.f})for(float y:{150.f,1082.f}){
            d.line({x-9,y},{x+9,y},cyan,2);
            d.line({x,y-9},{x,y+9},cyan,2);
        }
        d.text(ship.name,{57,83},75,white,false,true);
        d.text(ship.maker,{1020,66},32,white,false,true);
        d.text(ship.role,{1023,111},26,cyan);
        d.text("INTERSTELLAR  /  FLEET",{1818,62},30,soft);
        d.text(std::format("BLUEPRINT   {:02} / {}",ship.number,S::variants.size()+2),{1818,105},30,white);
        d.text("01   CUTAWAY",{62,191},29,cyan);
        d.text("02   PLAN",{1488,191},29,cyan);
        d.text("03   PROFILE",{1488,776},29,cyan);
        d.text("BOW  >",{2081,191},25,soft);
        d.text("BOW  >",{2081,776},25,soft);
        const auto length=(ship.high.z-ship.low.z);
        d.dimension(1857-length*plan.scale*.5f,1857+length*plan.scale*.5f,667,metres(length));
        // Choose the aft-most outboard port facing this camera.
        P jet(1e5f,0);
        for(const auto& j:ship.jets)if(j.direction.z<0 && iso(j.outlet).x<jet.x)jet=P(iso(j.outlet));
        d.callout("MAIN DRIVE",{345,233},jet,fire);
        d.callout("FLIGHT DECK",{1160,233},P(iso(ship.helm)),white);
        if(ship.id=="sirocco")
            d.callout("HEAT SENSOR",{2100,261},P(plan(Sirocco::Sensor(1))),cyan);
        const V bay(0,CargoDeck::floor,(CargoDeck::front+CargoDeck::rear)*.5f);
        const V hatch(0,ExplorerCabin::deck,ExplorerCabin::sill);
        d.callout(ship.carrier?"HANGAR":"AFT HATCH",{995,1014},P(iso(ship.carrier?bay:hatch)),cyan);
        d.text("HULL ENVELOPE",{62,1145},28,cyan);
        d.text("Gear retracted",{62,1200},24,soft);
        const V span=ship.high-ship.low;
        auto metric=[&](float x,std::string title,float value){
            d.line({x-40,1123},{x-40,1239},rule);
            d.text(title,{x,1142},26,soft);
            d.text(metres(value),{x,1202},49,white,false,true);
        };
        metric(411,"Length",span.z);metric(786,"Beam",span.x);metric(1147,"Height",span.y);
        d.line({1455,1123},{1455,1239},rule);
        for(int i=0;i<2;++i){
            const float y=1145+i*62.f;
            d.ring({1533,y},10,i?fire:cyan,4);
            d.text(i?"Propulsion outlets":"Hull and internal structure",{1573,y},30,i?fire:cyan);
        }
    }
    const std::string filename=directory+ship.id+"-blueprint.jpg";
    ULONG quality=97;
    EncoderParameters options{};
    options.Count=1;
    options.Parameter[0]={EncoderQuality,1,EncoderParameterValueTypeLong,&quality};
    if(image.Save(std::wstring(filename.begin(),filename.end()).c_str(),&jpeg,&options)!=Ok)
        throw std::runtime_error("Failed to write "+filename);
    std::cout<<ship.id<<"  "<<ship.mesh.size()/3<<" triangles, "<<metres(ship.high.z-ship.low.z)<<std::endl;
}
}

int main(int argc,char** argv){
    Gdiplus::GdiplusStartupInput options;
    ULONG_PTR token;
    if(Gdiplus::GdiplusStartup(&token,&options,nullptr)!=Gdiplus::Ok)return 1;
    try{
        PrivateFontCollection fonts;
        if(fonts.AddFontFile(L"assets/ui/saira/Saira-Regular.ttf")!=Ok ||
           fonts.AddFontFile(L"assets/ui/saira/Saira-Bold.ttf")!=Ok)throw std::runtime_error("Missing Saira fonts");
        FontFamily face(L"Saira",&fonts);
        if(!face.IsAvailable())throw std::runtime_error("Unavailable Saira font");
        if(!FleetArt::Load("assets/fleet/finish.bin"))throw std::runtime_error("Missing fleet finishes");
        const CLSID jpeg={0x557cf401,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
        std::vector<int> models(S::variants.begin(),S::variants.end());
        models.push_back(S::Fighter);
        models.push_back(S::Carrier);
        std::ifstream pages(std::string(directory)+"pages.tsv");
        std::string row;
        std::getline(pages,row);
        int number=0,saved=0;
        while(std::getline(pages,row)){
            if(row.empty())continue;
            std::istringstream line(row);
            Ship ship;
            for(auto* field:{&ship.id,&ship.name,&ship.maker,&ship.role})std::getline(line,*field,'\t');
            ship.number=++number;
            const auto found=std::find_if(models.begin(),models.end(),[&](int i){return ship.name==S::ShipName(i);});
            if(found==models.end() || ship.id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-")!=std::string::npos)
                throw std::runtime_error("Unknown catalogue row "+ship.id);
            if(argc==1 || argv[1]==ship.id){
                ship.build(*found);
                plate(ship,jpeg,face);
                ++saved;
            }
            models.erase(found);
        }
        if(!saved || !models.empty())throw std::runtime_error("Missing catalogue entry");
        std::cout<<saved<<" blueprints exported\n";
    }catch(const std::exception& e){
        std::cerr<<e.what()<<'\n';
        Gdiplus::GdiplusShutdown(token);
        return 1;
    }
    Gdiplus::GdiplusShutdown(token);
}
