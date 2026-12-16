#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace MarineAnimalGeometry {

// Stable material IDs shared with the swimming and skin shaders.
enum Part { BodySkin, Carapace, ForeFlipper, HindFlipper, TurtleSkin, FinSkin, Tail, Eye, Feature, Pectoral };
struct Vertex {
    glm::vec3 position, normal, color{0};
    float part=0;
};

namespace Detail {

struct Breach {
    double height,rise;
    float airborne;
};
// Match both position and velocity at launch and re-entry. The short
// underwater pull-up tapers back into the pod's normal dive at both ends.
inline Breach DolphinDive(double cycle,double period){
    constexpr double leap=1.58,arc=12.2,waterline=-.79,depth=3.7,transition=1.24;
    if(cycle<leap){
        const double t=cycle/leap;
        const double h=waterline+arc*t*(1-t);
        return {h,arc*(1-2*t)/leap,float(glm::smoothstep(-.45,.96,h))};
    }
    const double duration=period-leap,since=cycle-leap;
    const double rate=glm::pi<double>()/duration;
    const double time=std::min(since,period-cycle);
    const double u=std::min(1.,time/transition),a=1-u;
    const double correction=arc/leap-depth*rate;
    const double blend=transition*correction*u*a*a*a;
    const double speed=correction*a*a*(1-4*u)*(since<duration*.5?1.:-1.);
    return {waterline-depth*std::sin(since*rate)-blend,-depth*rate*std::cos(since*rate)-speed,0};
}

// Centreline of the same tail foil used by MarineAnimalShaders. The
// swimmer contact chain follows the flukes during a dolphin breach.
inline glm::dvec2 CaudalOffset(double x,double phase,double power){
    const double spine=std::max(x,-.36),u=std::max(0.,.19-spine);
    const double wave=phase+5.8*spine;
    const double shift=power*u*u*std::sin(wave);
    const double length=spine-x;
    if(length<=0)return {x,shift};
    const double slope=power*u*(5.8*u*std::cos(wave)-2.*std::sin(wave));
    const double angle=std::atan(slope)+.076*std::sin(wave-.86)*glm::smoothstep(0.,.24,length);
    const double join=glm::smoothstep(0.,.076,length);
    return {spine-length*glm::mix(1.,std::cos(angle),join),shift-length*glm::mix(slope,std::sin(angle),join)};
}

// Sections run from the caudal peduncle to the tip of the snout.
struct Section {
    float x;
    glm::vec3 shape; // vertical centre, vertical radius, lateral radius
};

inline constexpr std::array dolphinBody{
    Section{-.480f,{-.011f,0,0}}, Section{-.433f,{-.005f,.014f,.015f}},
    Section{-.360f,{.005f,.024f,.022f}}, Section{-.262f,{.007f,.047f,.036f}},
    Section{-.135f,{.004f,.072f,.054f}}, Section{.000f,{.000f,.091f,.078f}},
    Section{.134f,{.003f,.110f,.086f}}, Section{.241f,{.008f,.103f,.080f}},
    Section{.319f,{.014f,.092f,.067f}}, Section{.359f,{.016f,.070f,.058f}},
    Section{.388f,{-.011f,.038f,.043f}}, Section{.439f,{-.018f,.024f,.034f}},
    Section{.482f,{-.016f,.017f,.026f}}, Section{.503f,{-.014f,.012f,.019f}},Section{.515f,{-.013f,0,0}}
};
inline constexpr std::array sharkBody{
    Section{-.478f,{.002f,0,0}}, Section{-.432f,{.002f,.013f,.017f}},
    Section{-.355f,{.003f,.024f,.025f}}, Section{-.251f,{.003f,.044f,.038f}},
    Section{-.118f,{-.004f,.080f,.063f}}, Section{.014f,{-.008f,.113f,.081f}},
    Section{.163f,{-.008f,.118f,.085f}}, Section{.274f,{-.002f,.096f,.078f}},
    Section{.353f,{.005f,.067f,.065f}}, Section{.432f,{.009f,.042f,.040f}},
    Section{.479f,{.012f,.023f,.030f}},Section{.502f,{.012f,.012f,.018f}},Section{.512f,{.012f,0,0}}
};

inline glm::vec3 Slope(const Section& left, const Section& right) {
    return (right.shape - left.shape) / (right.x-left.x);
}

// Limiting each tangent to adjacent slopes keeps the narrow tips from bulging.
inline glm::vec3 Tangent(const Section& left, const Section& middle, const Section& right) {
    const auto before = Slope(left,middle), after = Slope(middle,right);
    glm::vec3 tangent(0);
    for (int axis=0; axis<3; ++axis)
        if (before[axis]*after[axis]>0)
            tangent[axis]=2*before[axis]*after[axis]/(before[axis]+after[axis]);
    return tangent;
}

template<std::size_t Count>
glm::vec3 CrossSection(const std::array<Section,Count>& sections, float x) {
    const auto last = sections.size()-1;
    const auto high=std::upper_bound(sections.begin(),sections.end(),x,
        [](float coordinate,const Section& section){ return coordinate<section.x; });
    const auto after=std::clamp<std::size_t>(high-sections.begin(),1,last);
    const auto before=after-1;
    const auto& first=sections[before];
    const auto& second=sections[after];
    const float length=second.x-first.x;
    const float s=glm::clamp((x-first.x)/length,0.f,1.f);
    const float s2=s*s, s3=s2*s;
    const auto firstSlope=before?Tangent(sections[before-1],first,second):Slope(first,second);
    const auto secondSlope=after<last?Tangent(first,second,sections[after+1]):Slope(first,second);
    return first.shape*(2*s3-3*s2+1) + firstSlope*((s3-2*s2+s)*length)
        + second.shape*(-2*s3+3*s2) + secondSlope*((s3-s2)*length);
}

inline glm::vec3 Shape(bool dolphin, float x) {
    return dolphin?CrossSection(dolphinBody,x):CrossSection(sharkBody,x);
}

inline glm::vec3 Coating(bool dolphin, float x, float dorsal) {
    const glm::vec3 dark=dolphin?glm::vec3(.055f,.103f,.146f):glm::vec3(.103f,.138f,.154f);
    const glm::vec3 flank=dolphin?glm::vec3(.260f,.354f,.411f):glm::vec3(.207f,.280f,.302f);
    const glm::vec3 belly=dolphin?glm::vec3(.628f,.723f,.750f):glm::vec3(.676f,.719f,.655f);
    const float line=dolphin?-.36f-.22f*std::exp(-30.f*(x-.12f)*(x-.12f)):-.18f;
    const float countershade=glm::smoothstep(line-.18f,line+.12f,dorsal);
    const float back=glm::smoothstep(-.08f,.88f,dorsal);
    return glm::mix(belly,glm::mix(flank,dark,back),countershade);
}

inline void Face(std::vector<Vertex>& mesh, const Vertex& a,const Vertex& b,const Vertex& c) {
    const auto cross=glm::cross(b.position-a.position,c.position-a.position);
    if (glm::dot(cross,cross)<1.e-20f) return;
    if (glm::dot(cross,a.normal+b.normal+c.normal)>0)
        mesh.insert(mesh.end(),{a,b,c});
    else
        mesh.insert(mesh.end(),{a,c,b});
}

// Revolve the varying elliptical sections, carrying the spine slope into the normals.
template<std::size_t Count>
void Loft(std::vector<Vertex>& mesh,const std::array<Section,Count>& sections,
          int steps,int sides,Part part,glm::vec3 color) {
    const auto ring=[&](int i){
        const float x=glm::mix(sections.front().x,sections.back().x,float(i)/steps);
        const auto shape=CrossSection(sections,x);
        const auto slope=(CrossSection(sections,x+.002f)-CrossSection(sections,x-.002f))
            / (i==0||i==steps?.002f:.004f);
        return [=](int j){
            const float angle=glm::two_pi<float>()*(j%sides)/sides,c=std::cos(angle),s=std::sin(angle);
            const auto around=glm::vec3(0,-std::max(.001f,shape.y)*s,std::max(.001f,shape.z)*c);
            const auto along=glm::vec3(1,slope.x+slope.y*c,slope.z*s);
            return Vertex{{x,shape.x+shape.y*c,shape.z*s},glm::normalize(glm::cross(around,along)),color,float(part)};
        };
    };
    for(int i=0;i<steps;++i){
        const auto left=ring(i),right=ring(i+1);
        for(int j=0;j<sides;++j){
            const auto a=left(j),b=right(j),c=right(j+1),d=left(j+1);
            Face(mesh,a,b,d);
            Face(mesh,d,b,c);
        }
    }
}

inline void Body(std::vector<Vertex>& mesh, bool dolphin,bool close) {
    const int steps=close?88:36, sides=close?36:14;
    const float minimum=dolphin?dolphinBody.front().x:sharkBody.front().x;
    const float maximum=dolphin?dolphinBody.back().x:sharkBody.back().x;
    const auto vertex=[&](int station,int side){
        const float x=glm::mix(minimum,maximum,static_cast<float>(station)/steps);
        const auto section=Shape(dolphin,x);
        const float axis=glm::two_pi<float>()*static_cast<float>(side%sides)/sides;
        const float c=std::cos(axis),s=std::sin(axis);
        const auto slope=(Shape(dolphin,x+.001f)-Shape(dolphin,x-.001f))
            / (station==0||station==steps?.001f:.002f);
        const glm::vec3 along(1,slope.x+slope.y*c,slope.z*s);
        const glm::vec3 around(0,-std::max(section.y,.0003f)*s,std::max(section.z,.0003f)*c);
        const auto n=glm::normalize(glm::cross(around,along));
        return Vertex{{x,section.x+section.y*c,section.z*s},n,Coating(dolphin,x,c)};
    };
    for (int x=0;x<steps;++x) for (int i=0;i<sides;++i) {
        const auto a=vertex(x,i), b=vertex(x+1,i), c=vertex(x+1,i+1),d=vertex(x,i+1);
        Face(mesh,a,d,b);
        Face(mesh,d,c,b);
    }
}

// A foil section tapers towards both edges, keeping the fins readable at grazing angles.
struct FinSection { float y,z, leading,trailing, halfThickness,halfRise=0; };
enum class Back { None, Shark, Dolphin };

template<std::size_t Count>
void Fin(std::vector<Vertex>& mesh, const std::array<FinSection,Count>& sections,
         const glm::vec3& thicknessAxis, const glm::vec3& upper, const glm::vec3& lower,
         bool close,Part part=FinSkin,Back back=Back::None) {
    // Preserve the thin banner tip during tail beats even on the far mesh.
    const bool banner=sections[Count-2].halfRise!=0;
    const int sides=(close || banner)?16:back==Back::None?8:6;
    const int subdivisions=(close || banner)?3:(part==ForeFlipper || part==Tail)?2:1;
    const int rows=int(Count-1)*subdivisions;
    // Interpolate the foil's spine and chords before revolving each section.
    // A collapsed tip inherits the previous ring's tangent for its normal.
    const auto profile=[&](int index) {
        const int segment=std::min(index/subdivisions,int(Count)-2);
        const float t=float(index-segment*subdivisions)/subdivisions;
        const auto& a=sections[std::max(segment-1,0)];
        const auto& b=sections[segment];
        const auto& c=sections[segment+1];
        const auto& d=sections[std::min(segment+2,int(Count)-1)];
        const auto blend=[&](float FinSection::*v){
            float m=(c.*v-a.*v)*.5f,n=(d.*v-b.*v)*.5f;
            return glm::mix(b.*v,c.*v,t*t*(3-2*t))+t*(1-t)*((1-t)*m-t*n);
        };
        return FinSection{blend(&FinSection::y),blend(&FinSection::z),blend(&FinSection::leading),
            blend(&FinSection::trailing),std::max(0.f,blend(&FinSection::halfThickness)),blend(&FinSection::halfRise)};
    };
    std::array<FinSection,3*Count> profiles;
    for(int i=0;i<=rows;++i)profiles[i]=profile(i);
    const auto point=[&](std::size_t index,float angle){
        const auto& foil=profiles[index];
        const float along=std::cos(angle);
        const float thickness=std::sin(angle)*(1+.32f*along)*foil.halfThickness;
        auto p=glm::vec3(glm::mix(foil.trailing,foil.leading,.5f+.5f*along),foil.y+along*foil.halfRise,foil.z)+thicknessAxis*thickness;
        if(back!=Back::None && index<size_t(subdivisions)){
            // Fit the entire root to the back. Bury the open ring beneath the
            // coarse facets and fade the adjustment before the second section.
            const auto s=Shape(back==Back::Dolphin,p.x);
            const float z=p.z/s.z;
            const float surface=s.x+s.y*std::sqrt(std::max(0.f,1.f-z*z));
            const float blend=1.f-glm::smoothstep(0.f,1.f,float(index)/subdivisions);
            p.y+=std::min(0.f,surface-.008f-sections.front().y)*blend;
        }
        return p;
    };
    const auto vertex=[&](int row,int side){
        const float angle=glm::two_pi<float>()*static_cast<float>(side%sides)/sides;
        const auto origin=point(row,angle);
        const auto adjacent=point(std::min(row+1,rows),angle)-point(row>0?row-1:0,angle);
        auto around=point(row,angle+.03f)-point(row,angle-.03f);
        if (glm::dot(around,around)<1.e-12f)
            around=point(row?row-1:1,angle+.03f)-point(row?row-1:1,angle-.03f);
        const auto& r=profiles[row==rows?row-1:row];
        const auto chord=glm::normalize(glm::vec3(r.leading-r.trailing,2*r.halfRise,0));
        const auto expected=chord*std::cos(angle)+thicknessAxis*std::sin(angle);
        auto cross=glm::cross(around,adjacent);
        auto n=glm::dot(cross,cross)>1e-20f?glm::normalize(cross):expected;
        if (glm::dot(n,expected)<0) n=-n;
        return Vertex{origin,n,glm::mix(lower,upper,glm::smoothstep(-.48f,.52f,std::sin(angle))),float(part)};
    };
    for (int row=0;row<rows;++row) for(int i=0;i<sides;++i) {
        const auto a=vertex(row,i),b=vertex(row+1,i),c=vertex(row+1,i+1),d=vertex(row,i+1);
        Face(mesh,a,b,d);
        Face(mesh,d,b,c);
    }
}

inline void Fins(std::vector<Vertex>& mesh, bool dolphin,bool close) {
    const glm::vec3 upper=dolphin?glm::vec3(.082f,.147f,.184f):glm::vec3(.106f,.150f,.170f);
    const glm::vec3 lower=dolphin?glm::vec3(.233f,.344f,.394f):glm::vec3(.368f,.459f,.463f);
    const auto dorsal=dolphin?std::array{
        FinSection{.078f,0,.067f,-.182f,.019f},FinSection{.107f,0,.031f,-.135f,.014f},
        FinSection{.159f,0,.008f,-.107f,.008f},FinSection{.194f,0,-.047f,-.085f,.003f},
        FinSection{.202f,0,-.091f,-.091f,0}}:std::array{
        FinSection{.084f,0,.066f,-.173f,.020f},FinSection{.129f,0,.021f,-.145f,.013f},
        FinSection{.188f,0,-.016f,-.094f,.008f},FinSection{.227f,0,-.057f,-.082f,.003f},
        FinSection{.236f,0,-.080f,-.080f,0}};
    Fin(mesh,dorsal,{0,0,1},upper,upper,close,FinSkin,dolphin?Back::Dolphin:Back::Shark);
    for(float side:{-1.f,1.f}){
        const auto pectoral=dolphin?std::array{
            FinSection{-.034f,side*.051f,.213f,.087f,.016f},FinSection{-.066f,side*.095f,.154f,.045f,.012f},
            FinSection{-.103f,side*.160f,.097f,.013f,.007f},FinSection{-.119f,side*.188f,.047f,.008f,.004f},
            FinSection{-.126f,side*.201f,.006f,.006f,0}}:std::array{
            FinSection{-.031f,side*.063f,.166f,.013f,.017f},FinSection{-.056f,side*.130f,.123f,-.032f,.012f},
            FinSection{-.083f,side*.212f,.064f,-.069f,.007f},FinSection{-.098f,side*.257f,.005f,-.079f,.003f},
            FinSection{-.105f,side*.279f,-.059f,-.059f,0}};
        Fin(mesh,pectoral,{0,1,0},upper,lower,close,Pectoral);
        if(dolphin){
            const std::array fluke{
                FinSection{-.008f,0,-.405f,-.493f,.015f},FinSection{-.009f,side*.044f,-.431f,-.515f,.012f},
                FinSection{-.008f,side*.101f,-.461f,-.526f,.008f},FinSection{-.003f,side*.155f,-.505f,-.542f,.004f},
                FinSection{.006f,side*.196f,-.552f,-.552f,0}};
            Fin(mesh,fluke,{0,1,0},upper,lower,close,Tail);
        }else{
            const std::array pelvic{
                FinSection{-.026f,side*.022f,-.228f,-.314f,.012f},FinSection{-.054f,side*.061f,-.260f,-.331f,.007f},
                FinSection{-.070f,side*.093f,-.325f,-.325f,0}};
            Fin(mesh,pelvic,{0,1,0},upper,lower,close);
        }
    }
    if(!dolphin){
        const std::array upperTail{
            FinSection{0,0,-.403f,-.483f,.018f},FinSection{.039f,0,-.426f,-.505f,.013f},
            FinSection{.094f,0,-.446f,-.528f,.008f},FinSection{.145f,0,-.481f,-.550f,.004f},
            FinSection{.182f,0,-.559f,-.559f,0}};
        const std::array lowerTail{
            FinSection{0,0,-.403f,-.483f,.018f},FinSection{-.037f,0,-.437f,-.510f,.012f},
            FinSection{-.085f,0,-.472f,-.540f,.007f},FinSection{-.117f,0,-.533f,-.567f,.003f},
            FinSection{-.135f,0,-.574f,-.574f,0}};
        Fin(mesh,upperTail,{0,0,1},upper,upper,close,Tail);
        Fin(mesh,lowerTail,{0,0,1},upper,upper,close,Tail);
        const std::array dorsalRear{
            FinSection{.026f,0,-.259f,-.334f,.009f},FinSection{.063f,0,-.306f,-.340f,.005f},
            FinSection{.078f,0,-.341f,-.341f,0}};
        Fin(mesh,dorsalRear,{0,0,1},upper,upper,close,FinSkin,Back::Shark);
    }
}

inline void Oval(std::vector<Vertex>& mesh, glm::vec3 centre,glm::vec3 size,glm::vec3 color,
                 Part part=Feature,int rings=8) {
    const int sides=rings*2;
    const auto vertex=[&](int row,int side){
        const float theta=glm::pi<float>()*row/rings, phi=glm::two_pi<float>()*(side%sides)/sides;
        const glm::vec3 v(std::cos(theta),std::sin(theta)*std::cos(phi),std::sin(theta)*std::sin(phi));
        return Vertex{centre+v*size,glm::normalize(v/size),color,float(part)};
    };
    for (int row=0;row<rings;++row) for (int i=0;i<sides;++i) {
        const auto a=vertex(row,i),b=vertex(row+1,i),c=vertex(row+1,i+1),d=vertex(row,i+1);
        Face(mesh,a,b,d);
        Face(mesh,d,b,c);
    }
}

inline glm::vec3 Cheek(bool dolphin,float x,float y,float side) {
    const auto section=Shape(dolphin,x);
    const float h=(y-section.x)/std::max(section.y,.001f);
    const float lateral=section.z*std::sqrt(std::max(0.f,1-h*h));
    return {x,y,side*(lateral+.0011f)};
}

template<class Line>
void Mark(std::vector<Vertex>& mesh,bool dolphin,float side,glm::vec3 color,const Line& line) {
    const auto vertex=[&](float t,float spread){
        const auto point=line(t,spread*std::sin(t*glm::pi<float>()));
        const auto here=Cheek(dolphin,point.x,point.y,side);
        const auto dx=Cheek(dolphin,point.x+.001f,point.y,side)-Cheek(dolphin,point.x-.001f,point.y,side);
        const auto dy=Cheek(dolphin,point.x,point.y+.001f,side)-Cheek(dolphin,point.x,point.y-.001f,side);
        const auto n=glm::normalize(glm::cross(dx,dy))*side;
        return Vertex{here,n,color,Feature};
    };
    constexpr int steps=12;
    for (int i=0;i<steps;++i) {
        const float begin=static_cast<float>(i)/steps,end=static_cast<float>(i+1)/steps;
        const auto a=vertex(begin,-1),b=vertex(end,-1),c=vertex(end,1),d=vertex(begin,1);
        Face(mesh,a,b,d);
        Face(mesh,d,b,c);
    }
}

inline void Features(std::vector<Vertex>& mesh,bool dolphin) {
    for (float side:{-1.f,1.f}) {
        const auto eye=Cheek(dolphin,dolphin?.334f:.365f,dolphin?.018f:.032f,side);
        Oval(mesh,eye,{.013f,.009f,.005f},dolphin?glm::vec3(.091f,.128f,.143f):glm::vec3(.120f,.150f,.157f));
        Oval(mesh,eye+glm::vec3(.002f,0,side*.0032f),{.0079f,.0065f,.004f},{.008f,.013f,.016f},Eye);
        Oval(mesh,eye+glm::vec3(.0042f,.0034f,side*.006f),{.0026f,.0019f,.0014f},{.44f,.57f,.62f});
        if(dolphin){
            Mark(mesh,true,side,{.089f,.146f,.178f},[](float t,float spread){
                return glm::vec2(glm::mix(.313f,.509f,t),-.027f+.012f*t-.008f*std::sin(t*glm::pi<float>())+spread*.0027f);
            });
        }else{
            Mark(mesh,false,side,{.101f,.148f,.152f},[](float t,float spread){
                return glm::vec2(glm::mix(.275f,.451f,t),glm::mix(-.038f,-.019f,t)-.016f*std::sin(t*glm::pi<float>())+spread*.0038f);
            });
            for(int gill=0;gill<5;++gill){
                Mark(mesh,false,side,{.075f,.110f,.120f},[gill](float t,float spread){
                    return glm::vec2(.192f-.017f*gill-.024f*t+.008f*std::sin(t*glm::pi<float>())+spread*.0026f,
                        glm::mix(.043f,-.063f,t));
                });
            }
        }
    }
    if(dolphin) {
        const auto section=Shape(true,.258f);
        Oval(mesh,{.258f,section.x+section.y*.993f,0},{.016f,.0031f,.012f},{.061f,.117f,.144f});
    }
}

}

inline std::vector<Vertex> Build(bool dolphin,bool close=true) {
    std::vector<Vertex> mesh;
    mesh.reserve(12500);
    Detail::Body(mesh,dolphin,close);
    Detail::Fins(mesh,dolphin,close);
    if(close)Detail::Features(mesh,dolphin);
    return mesh;
}

inline std::vector<Vertex> SeaTurtle(bool close=true) {
    using namespace Detail;
    std::vector<Vertex> mesh;
    mesh.reserve(close?31500:3200);
    const glm::vec3 olive(.22f,.30f,.096f),cream(.78f,.65f,.36f),dark(.014f,.019f,.013f);
    // A broad shoulder and tapered stern, with a domed carapace above a flat plastron.
    const int rings=close?36:14,sides=close?72:22;
    const auto shell=[&](int ring,int side){
        const float a=glm::pi<float>()*ring/rings,b=glm::two_pi<float>()*(side%sides)/sides;
        const float x=std::sin(a)*std::cos(b),y=std::cos(a),z=std::sin(a)*std::sin(b);
        const float width=.31f*(1+.19f*x),height=y>0?.177f:.070f;
        const float lip=std::exp(-64.f*y*y);
        const float edge=1.f+lip*(.024f+.0055f*std::cos(24.f*b));
        const auto n=glm::normalize(glm::vec3((x-.059f*z*z/width)/.395f,y/height+lip*y*9.f,z/width));
        return Vertex{{-.065f+.395f*x*edge,.006f+height*y,width*z*edge},n,
            glm::mix(cream,olive,glm::smoothstep(.03f,.25f,y)),Carapace};
    };
    for(int i=0;i<rings;++i)for(int j=0;j<sides;++j){
        const auto a=shell(i,j),b=shell(i+1,j),c=shell(i+1,j+1),d=shell(i,j+1);
        if(i)Face(mesh,a,b,d);
        if(i+1<rings)Face(mesh,d,b,c);
    }
    // A single sweep from the collar to the brow avoids a seam across the throat.
    Loft(mesh,std::array{
        Section{.210f,{0,.034f,.052f}},Section{.284f,{-.013f,.055f,.073f}},
        Section{.350f,{-.009f,.053f,.062f}},Section{.402f,{.007f,.073f,.081f}},
        Section{.445f,{.015f,.080f,.087f}},Section{.478f,{.016f,.074f,.078f}},
        Section{.508f,{.018f,.047f,.060f}},Section{.531f,{.018f,.024f,.039f}},
        Section{.542f,{.014f,0,0}}},close?26:6,close?26:10,TurtleSkin,olive);
    // Flatten the lower jaw and curl the keratin upper bill over its tip.
    Loft(mesh,std::array{
        Section{.436f,{-.029f,.022f,.048f}},Section{.482f,{-.033f,.032f,.066f}},
        Section{.520f,{-.031f,.021f,.055f}},Section{.539f,{-.027f,.013f,.038f}},
        Section{.549f,{-.022f,0,0}}},close?10:3,close?16:8,Feature,cream);
    if(close)Oval(mesh,{.513f,-.013f,0},{.038f,.005f,.059f},dark,Feature,6);
    Loft(mesh,std::array{
        Section{.465f,{.004f,.017f,.057f}},Section{.503f,{.010f,.024f,.066f}},
        Section{.532f,{.009f,.024f,.049f}},Section{.549f,{-.002f,.018f,.028f}},
        Section{.558f,{-.017f,0,0}}},close?11:4,close?16:8,Feature,{.47f,.39f,.19f});
    Oval(mesh,{-.416f,-.023f,0},{.073f,.024f,.022f},olive,TurtleSkin,close?9:4);
    for(float side:{-1.f,1.f}){
        if(close){
            Oval(mesh,{.475f,.035f,side*.073f},{.025f,.023f,.010f},olive,TurtleSkin,10);
            Oval(mesh,{.476f,.035f,side*.075f},{.019f,.017f,.010f},{.104f,.073f,.043f});
            Oval(mesh,{.478f,.036f,side*.079f},{.015f,.014f,.009f},dark,Eye,10);
            Oval(mesh,{.537f,.026f,side*.019f},{.005f,.004f,.004f},dark,Feature,5);
        }
        Fin(mesh,std::array{
            FinSection{-.010f,side*.123f,.274f,.135f,.028f},
            FinSection{-.013f,side*.19f,.31f,.146f,.042f},
            FinSection{-.013f,side*.245f,.329f,.164f,.037f},
            FinSection{-.030f,side*.345f,.340f,.161f,.028f},
            FinSection{-.052f,side*.468f,.302f,.113f,.020f},
            FinSection{-.075f,side*.578f,.205f,.092f,.012f},
            FinSection{-.081f,side*.637f,.120f,.074f,.006f},
            FinSection{-.086f,side*.654f,.069f,.069f,0}},
            {0,1,0},olive,cream,close,ForeFlipper);
        Fin(mesh,std::array{
            FinSection{-.020f,side*.100f,-.224f,-.388f,.030f},
            FinSection{-.037f,side*.172f,-.282f,-.477f,.026f},
            FinSection{-.045f,side*.225f,-.351f,-.486f,.014f},
            FinSection{-.050f,side*.253f,-.432f,-.432f,0}},
            {0,1,0},olive,cream,close,HindFlipper);
    }
    return mesh;
}

enum class FishType { Silver, BlueTang, Clownfish, Pennant };

inline std::vector<Vertex> FishMesh(FishType species,bool close) {
    using namespace Detail;
    const bool silver=species==FishType::Silver, clown=species==FishType::Clownfish;
    const bool pennant=species==FishType::Pennant;
    const float h=silver?.137f:clown?.157f:pennant?.263f:.213f;
    const float w=silver?.077f:clown?.091f:pennant?.073f:.080f;
    const float snout=pennant?-.064f:clown?.003f:-.013f;
    const std::array sections{
        Section{-.386f,{0,0,0}},
        Section{-.354f,{0,h*.195f,w*.23f}},Section{-.294f,{0,h*.24f,w*.33f}},
        Section{-.186f,{.004f,h*(silver?.53f:.68f),w*.56f}},
        Section{-.039f,{.006f,h*.935f,w*.87f}},Section{.077f,{.005f,h,w}},
        Section{.19f,{.002f,h*(pennant?.92f:.865f),w*.94f}},
        Section{.271f,{snout*.25f,h*.646f,w*.79f}},Section{.341f,{snout*.66f,h*.33f,w*.52f}},
        Section{.377f,{snout,h*.171f,w*.32f}},Section{.392f,{snout,h*.103f,w*.193f}},
        Section{.402f,{snout,0,0}}};
    std::vector<Vertex> mesh;
    mesh.reserve(close?18000:1800);
    const auto pigment=silver?glm::vec3(.26f,.5f,.53f):clown?glm::vec3(.96f,.129f,.018f):
        pennant?glm::vec3(.87f,.831f,.76f):glm::vec3(.018f,.162f,.936f);
    Loft(mesh,sections,close?46:14,close?24:10,BodySkin,pigment);
    // Split tail lobes let the outer rays trail the narrow wrist. Clownfish
    // have a round paddle, while the silver schooling fish have a deep fork.
    const glm::vec3 white(1),axis(0,0,1);
    const float fork=clown?-.532f:silver?-.431f:-.493f;
    const float reach=clown?-.458f:silver?-.592f:-.543f;
    const float span=clown?.116f:silver?.177f:.15f;
    for(float sign:{-1.f,1.f}){
        Fin(mesh,std::array{
            FinSection{0,0,-.290f,fork,.020f},
            FinSection{sign*span*.23f,0,-.313f,fork-.005f,.017f},
            FinSection{sign*span*.56f,0,-.364f,glm::mix(fork,reach,.48f)-.016f,.009f},
            FinSection{sign*span*.86f,0,reach+.046f,reach-.024f,.005f},
            FinSection{sign*span,0,reach,reach,0}},axis,white,white,close,Tail);
        const bool dorsal=sign>0;
        // Keep the anal fin aft of the pelvic pair. A short triangular
        // dorsal distinguishes the schooling fish from the broad reef fins.
        const float lead=silver?(dorsal?.082f:-.034f):(dorsal?.207f:.021f);
        const float aft=silver?(dorsal?-.148f:-.223f):-.243f;
        const float peak=silver?(dorsal?1.51f:1.03f):(clown && dorsal?1.24f:1.16f);
        const float tip=silver?(dorsal?-.060f:-.161f):(dorsal?.033f:-.116f);
        Fin(mesh,std::array{
            FinSection{sign*h*.31f,0,lead,aft,.012f},
            FinSection{sign*h*.65f,0,lead-.008f,aft+.004f,.010f},
            FinSection{sign*h*peak*.85f,0,lead-.043f,aft+.041f,.007f},
            FinSection{sign*h*peak*.96f,0,glm::mix(lead,tip,.62f),glm::mix(aft,tip,.55f),.004f},
            FinSection{sign*h*peak,0,tip,tip,0}},axis,white,white,close);
        Fin(mesh,std::array{
            FinSection{-.014f,sign*w*.81f,.145f,.084f,.014f},
            FinSection{-.031f,sign*w*1.19f,.117f,.044f,.013f},
            FinSection{-.056f,sign*w*1.62f,.069f,-.029f,.009f},
            FinSection{-.070f,sign*w*1.86f,.005f,-.060f,.005f},
            FinSection{-.063f,sign*w*1.98f,-.069f,-.069f,0}},{0,1,0},white,white,close,Pectoral);
        if(close){
            const float root=silver?.034f:.128f;
            Fin(mesh,std::array{
                FinSection{-h*.71f,sign*w*.29f,root,root-.078f,.009f},
                FinSection{-h*1.04f,sign*w*.53f,root-.033f,root-.115f,.006f},
                FinSection{-h*1.24f,sign*w*.72f,root-.140f,root-.140f,0}},axis,white,white,close);
        }
        // Project the cornea onto the cheek. A recessed rim keeps the
        // eye in contact as the head narrows, including the distant mesh.
        const float eyeX=.266f,eyeY=h*.316f+snout*.25f,r=clown?.030f:silver?.023f:.027f;
        const auto cheek=[&](float x,float y){
            const auto shape=CrossSection(sections,x);
            const float t=(y-shape.x)/shape.y;
            return shape.z*std::sqrt(std::max(0.f,1.f-t*t));
        };
        const int sides=close?26:8,rings=close?5:2;
        std::array<Vertex,26> prior{},row{};
        for(int i=0;i<=rings;++i){
            const float t=float(i)/rings;
            const float spread=std::sin(1.57f*t);
            for(int j=0;j<sides;++j){
                const float a=glm::two_pi<float>()*j/sides;
                const float dx=spread*std::cos(a),dy=spread*std::sin(a);
                const float x=eyeX+dx*r,y=eyeY+dy*r*.97f;
                const float z=cheek(x,y)+r*(.467f*std::cos(t*1.57f)-(close?.051f:.11f));
                row[j]={{x,y,sign*z},glm::normalize(glm::vec3(dx,dy,sign*std::cos(t*1.57f))),
                    {.039f,.022f,.013f},Eye};
            }
            if(i)for(int j=0;j<sides;++j){
                const int k=(j+1)%sides;
                Face(mesh,prior[j],row[j],row[k]);
                if(i>1)Face(mesh,prior[j],row[k],prior[k]);
            }
            prior=row;
        }
        if(close){
            const float y=snout*.72f+.017f;
            Oval(mesh,{.354f,y,sign*cheek(.354f,y)},{.005f,.0033f,.0028f},{.036f,.024f,.012f},Feature,5);
        }
    }
    if(pennant){
        // Rotate the chord up as the banner curves back. Otherwise it
        // becomes parallel to the centreline and folds through itself.
        Fin(mesh,std::array{
            FinSection{.213f,0,.139f,-.083f,.010f},FinSection{.305f,0,.079f,-.109f,.009f},
            FinSection{.373f,0,-.035f,-.145f,.006f,.015f},FinSection{.429f,0,-.183f,-.229f,.005f,.018f},
            FinSection{.456f,0,-.343f,-.354f,.003f,.010f},FinSection{.446f,0,-.49f,-.49f,0}},
            axis,white,white,close);
    }
    if(close){
        for(float side:{-1.f,1.f}){
            Loft(mesh,std::array{
                Section{.368f,{snout+side*.009f,.011f,.018f}},
                Section{.389f,{snout+side*.006f,.0068f,.018f}},
                Section{.400f,{snout+side*.0047f,.0041f,.013f}},
                Section{side>0?.408f:.406f,{snout+side*.003f,0,0}}},6,10,BodySkin,pigment);
        }
        Oval(mesh,{.394f,snout,0},{.011f,.0015f,.014f},{.018f,.011f,.009f},Feature,5);
    }
    return mesh;
}

}
