#include "AstronautMesh.h"
#include "CrewStyles.h"
#include "CrewGroom.h"
#include "FleetArt.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace AstronautMesh {
namespace {

using V = glm::vec3;
constexpr float pi=3.14159265359f;
const V white(.83f,.85f,.84f), ivory(.67f,.68f,.63f), grey(.33f,.38f,.40f),
    graphite(.042f,.055f,.065f), seal(.012f,.016f,.021f), rim(.47f,.52f,.55f),
    red(.76f,.062f,.019f), gold(.82f,.42f,.088f), blue(.018f,.10f,.19f),
    cyan(.14f,1.0f,1.52f), warm(1.55f,.94f,.38f);
const V X(1,0,0),Y(0,1,0),Z(0,0,1);

struct Suit {
    Mesh mesh;
    int joint=Body;
    bool distantLOD=false;
    Style style;
    explicit Suit(Style cut):style(cut){}
    bool child()const{return style==Style::Boy || style==Style::Girl;}

    unsigned vertex(V p,V n,V tint,int material){
        const auto index=static_cast<unsigned>(mesh.vertices.size());
        mesh.vertices.push_back({p,n,tint,float(joint),float(material)});
        return index;
    }

    // Build a series of closed cross-sections. All angular seams share
    // vertices, with distinct normals only on the flat end caps.
    template<class Section>
    void loft(int rows,int sides,V color,int material,Section section,bool close=true){
        unsigned first=static_cast<unsigned>(mesh.vertices.size());
        auto index=[=](int i,int j){return first+i*sides+(j+sides)%sides;};
        for(int i=0;i<rows;++i){
            for(int j=0;j<sides;++j){
                auto p=section(i,j,2*pi*j/sides);
                mesh.vertices.push_back({p,V(0),color,float(joint),float(material)});
            }
        }
        auto point=[&](int i,int j){return mesh.vertices[index(i,j)].position;};
        for(int i=0;i<rows;++i){
            for(int j=0;j<sides;++j){
                V along=point(std::min(rows-1,i+1),j)-point(std::max(0,i-1),j);
                V around=point(i,j+1)-point(i,j-1);
                mesh.vertices[index(i,j)].normal=glm::normalize(glm::cross(along,around));
                if(i+1==rows)continue;
                auto a=index(i,j),b=index(i+1,j),c=index(i,j+1),d=index(i+1,j+1);
                mesh.indices.insert(mesh.indices.end(),{a,b,c,c,b,d});
            }
        }
        if(!close)return;
        for(int i:{0,rows-1}){
            auto start=static_cast<unsigned>(mesh.vertices.size());
            auto n=glm::normalize(glm::cross(point(i,1)-point(i,0),point(i,sides/2)-point(i,0)));
            if(i)n=-n;
            V centre(0);
            for(int j=0;j<sides;++j){
                mesh.vertices.push_back({point(i,j),n,color,float(joint),float(material)});
                centre+=point(i,j);
            }
            // Pleats make the perimeter locally concave. Fan from the middle
            // to avoid folded triangles at the knee and ankle seams.
            mesh.vertices.push_back({centre/float(sides),n,color,float(joint),float(material)});
            for(int j=0;j<sides;++j){
                unsigned b=start+j,c=start+(j+1)%sides;
                if(i)std::swap(b,c);
                mesh.indices.insert(mesh.indices.end(),{start+sides,b,c});
            }
        }
    }

    // Smooth ellipsoids use analytic normals and one vertex per pole.
    // Limit angular subdivision by physical size, especially on gloves.
    void oval(V center,V radii,V color,int sides=24,int rows=14,int material=Fabric){
        const float radius=std::max({radii.x,radii.y,radii.z});
        const int limit=distantLOD?(joint==Head?14:8):
                        joint==Head?40:radius>.17f?24:radius>.085f?16:radius>.035f?12:8;
        sides=std::min(sides,limit);
        rows=std::min(rows,limit/2+1);
        const unsigned south=vertex(center-radii.y*Y,-Y,color,material);
        const unsigned north=vertex(center+radii.y*Y,Y,color,material);
        for(int i=1;i<rows-1;++i){
            const float lat=pi*(float(i)/(rows-1)-.5f);
            for(int j=0;j<sides;++j){
                const float a=2*pi*j/sides;
                const V n(std::cos(lat)*std::cos(a),std::sin(lat),std::cos(lat)*std::sin(a));
                const auto b=vertex(center+radii*n,glm::normalize(n/radii),color,material);
                const auto d=j+1==sides?b+1-sides:b+1;
                if(i==1)mesh.indices.insert(mesh.indices.end(),{south,b,d});
                else mesh.indices.insert(mesh.indices.end(),{b-sides,b,d-sides,d-sides,b,d});
                if(i==rows-2)mesh.indices.insert(mesh.indices.end(),{b,north,d});
            }
        }
    }

    // Each chamfer shares its boundary vertices with the six panels. The
    // panel normals remain flat while the bevel catches grazing light.
    void box(V center,V size,float bevel,V color,int material=Matte,glm::mat3 frame=glm::mat3(1)){
        const V h=size*.5f;
        const float cut=distantLOD || bevel<.006f?0.f:std::min(bevel,.86f*std::min({h.x,h.y,h.z}));
        unsigned corners[8][3];
        for(int id=0;id<8;++id){
            const V sign(id&1?1:-1,id&2?1:-1,id&4?1:-1);
            for(int k=0;k<3;++k){
                V normal(0);normal[k]=sign[k];
                corners[id][k]=vertex(center+frame*(sign*(h-cut)+cut*normal),frame*normal,color,material);
            }
        }
        auto quad=[&](unsigned a,unsigned b,unsigned c,unsigned d){
            mesh.indices.insert(mesh.indices.end(),{a,b,c,a,c,d});
        };
        for(int k=0;k<3;++k){
            const int i=(k+1)%3,j=(k+2)%3;
            for(int side:{0,1}){
                const int a=side<<k,b=a|(1<<i),d=a|(1<<j),c=b|d;
                quad(corners[a][k],corners[side?b:d][k],corners[c][k],corners[side?d:b][k]);
            }
            if(cut==0)continue;
            for(int u:{0,1})for(int v:{0,1}){
                int a=(u<<i)|(v<<j),b=a|(1<<k);
                if(u!=v)std::swap(a,b);
                quad(corners[a][i],corners[a][j],corners[b][j],corners[b][i]);
            }
        }
        if(cut>0)for(auto& c:corners){
            if(glm::dot(glm::cross(mesh.vertices[c[1]].normal,mesh.vertices[c[2]].normal),mesh.vertices[c[0]].normal)<0)
                std::swap(c[1],c[2]);
            mesh.indices.insert(mesh.indices.end(),{c[0],c[1],c[2]});
        }
    }

    void cylinder(V p,V q,float r,V color,int sides=16,int material=Metal){
        V axis=glm::normalize(q-p);
        V x=glm::normalize(glm::cross(axis,std::abs(axis.z)<.9f?Z:X)),z=glm::cross(x,axis);
        sides=std::min(sides,distantLOD?8:r<.011f?6:r<.022f?8:r<.04f?12:r<.12f?16:28);
        if(distantLOD || r<.06f || glm::length(q-p)<.016f){
            loft(2,sides,color,material,[&](int i,int,float a){
                return (i?q:p)+r*(x*std::cos(a)+z*std::sin(a));
            });
            return;
        }
        float edge=std::min(r*.10f,glm::length(q-p)*.22f);
        loft(4,sides,color,material,[&](int i,int,float a){
            bool outer=i==1 || i==2;
            V center=i==0?p:i==1?p+axis*edge:i==2?q-axis*edge:q;
            return center+(outer?r:r-edge)*(x*std::cos(a)+z*std::sin(a));
        });
    }

    // A continuous accordion sleeve meets the cloth at both ends. Darken the
    // recessed return folds without adding stacked, capped discs.
    void bellows(V start,V direction,int ribs,float spacing,float radius,V color){
        const V side=glm::normalize(glm::cross(direction,Z));
        const auto first=mesh.vertices.size();
        const int rows=3*ribs+1;
        loft(rows,16,color,Fabric,[&](int i,int,float a){
            const float r=radius*(i==0 || i==rows-1?.81f:i%3==0?.925f:1.f);
            return start+direction*(spacing*i/3.f)+r*(side*std::cos(a)+Z*std::sin(a));
        },false);
        for(int i=0;i<rows;i+=3)for(int j=0;j<16;++j)
            mesh.vertices[first+16*i+j].color*=.52f;
    }

    // Ribbed hoses follow a cubic Bezier, parallel-transporting the radial frame.
    void hose(V p,V u,V v,V q,float r,V color){
        V x=Y,z(0),center(0);
        loft(37,8,color,Matte,[&](int i,int j,float a){
            if(!j){
                float t=i/36.f,s=1-t;
                center=p*s*s*s+3.f*s*t*(s*u+t*v)+q*t*t*t;
                V tangent=glm::normalize((u-p)*s*s+2.f*s*t*(v-u)+(q-v)*t*t);
                z=glm::normalize(glm::cross(x,tangent));
                x=glm::cross(tangent,z);
            }
            return center+(i%3==0?r*.85f:r)*(x*std::cos(a)+z*std::sin(a));
        });
    }

    // Overlapping pressure layers hide the articulation gaps. Broad changes
    // follow the limb profile while smaller folds bunch near the joints.
    void cloth(V p,V q,float bottom,float top,float fullness,float depth,
               float phase,V color,int rows=40,int sides=28,int stripeRow=0){
        auto surface=[&](int i,float a,float offset){
            float t=float(i)/(rows-1),b=std::sin(pi*t);
            // Opposing diagonal folds gather at seals. The body of each
            // limb stays fuller and smoother over the muscle underneath.
            const float bend=std::sin(2*a+phase+3.6f*t);
            float folds=std::sin(25*t+phase+1.35f*bend)
                       +.42f*std::sin(41*t+std::sin(a*3+phase)*1.8f);
            float radius=glm::mix(bottom,top,t)+fullness*b;
            radius*=1.f+folds*(.047f-.035f*b)+.012f*std::sin(a*5+t*5);
            const float taper=b*(2*t-1);
            const bool calf=joint==ShinX || joint==ShinNegX;
            if(calf)radius+=.014f*taper;
            if(joint==ForearmX || joint==ForearmNegX)radius+=.009f*taper;
            // Compress the undersuit beneath the accordion seals. Clearance
            // includes both elliptical depth and the raised fold peaks.
            float fit=0.f,neck=0.f;
            if(joint==ArmX || joint==ArmNegX){
                fit=1.f-glm::smoothstep(.265f,.39f,t);neck=.066f;
            }else if(joint==ForearmX || joint==ForearmNegX){
                fit=glm::smoothstep(.53f,.69f,t);neck=.068f;
            }else if(joint==ThighX || joint==ThighNegX){
                fit=1.f-glm::smoothstep(.19f,.30f,t);neck=.086f;
            }else if(calf){
                fit=glm::smoothstep(.55f,.68f,t);neck=.086f;
            }
            radius=glm::mix(radius,neck,fit);
            const float profile=(calf?-.011f*b:joint==Body?0.f:.006f*b)*(1.f-fit);
            return glm::mix(p,q,t)+profile*Z+(radius+offset)*V(std::cos(a),0,depth*std::sin(a));
        };
        loft(rows,sides,color,Fabric,[&](int i,int,float a){
            return surface(i,a,0);
        });
        // Sample the same folds and triangles as the sleeve, then turn the
        // edges of each sewn stripe down into the fabric.
        if(stripeRow){
            auto stripe=[&](int start,int height){
                loft(height+3,sides,red,Fabric,[&](int i,int,float a){
                    int row=start+std::clamp(i-1,0,height);
                    return surface(row,a,i==0 || i==height+2?-.001f:.003f);
                },false);
            };
            stripe(stripeRow,1);
            stripe(stripeRow+2,rows/10);
        }
    }

    void distant();
    void helmet();
    void backpack();
    void torso();
    void arm(float s);
    void leg(float s);
    void fittings();
    void aurora();
    void finish();
};

// Match the bind pivots of the close mesh. At distance the pressure
// layers, insignia and controls collapse into broad colour regions.
void Suit::distant(){
    distantLOD=true;
    joint=Head;
    oval({0,1.755f,0},{.176f,.181f,.183f},white,16,10,Metal);
    oval({0,1.748f,.092f},{.17f,.142f,.108f},V(.24f,.102f,.019f),16,9,Visor);
    box({0,1.718f,-.182f},{.065f,.012f,.012f},.003f,cyan,Lamp);
    joint=Body;
    if(style!=Style::Aurora){
    const bool fitted=style==Style::Woman;
    oval({0,1.39f,0},fitted?V(.248f,.192f,.192f):V(.27f,.21f,.19f),white,12,7);
    oval({0,1.10f,0},fitted?V(.189f,.25f,.152f):V(.244f,.275f,.18f),ivory,12,8);
    if(fitted)oval({0,.976f,0},{.264f,.158f,.175f},ivory,10,5);
    cylinder({0,1.538f,0},{0,1.613f,0},.158f,graphite,12);
    box({0,1.36f,.159f},{.304f,.202f,.095f},.023f,graphite);
    box({0,1.391f,.21f},{.234f,.079f,.018f},.007f,blue);
    }
    box({0,1.313f,-.245f},{.409f,.601f,.296f},.043f,ivory);
    box({0,1.508f,-.396f},{.318f,.073f,.019f},.009f,graphite);
    cylinder({0,1.355f,-.39f},{0,1.355f,-.41f},.091f,blue,10);
    cylinder({-.166f,1.594f,-.318f},{-.201f,1.811f,-.352f},.01f,graphite,6);
    for(float s:{-1.f,1.f}){
        joint=Head;
        box({s*.151f,1.831f,.042f},{.052f,.054f,.126f},.014f,ivory);
        cylinder({s*.151f,1.831f,.104f},{s*.151f,1.831f,.127f},.014f,white,8,Headlamp);
        joint=Body;
        cylinder({s*.206f,1.06f,-.269f},{s*.206f,1.54f,-.269f},.049f,grey,8);
        joint=s>0?ArmX:ArmNegX;
        V shoulder(.29f*s,1.48f,0),elbow(.34f*s,1.16f,0),wrist(.355f*s,.932f,.016f);
        oval(shoulder,{.12f,.116f,.127f},white,10,7,Matte);
        cylinder(elbow,shoulder,.091f,white,10,Fabric);
        cylinder(glm::mix(shoulder,elbow,.28f),glm::mix(shoulder,elbow,.41f),.099f,red,10,Fabric);
        joint=s>0?ForearmX:ForearmNegX;
        const auto sleeve=mesh.indices.size();
        oval(elbow,{.081f,.084f,.088f},grey,8,6);
        cylinder(wrist,elbow,.077f,ivory,10,Fabric);
        cylinder(wrist-.029f*Y,wrist+.031f*Y,.079f,graphite,10);
        mesh.sleeveCount[s<0]=unsigned(mesh.indices.size()-sleeve);
        oval(wrist-.106f*Y,{.053f,.11f,.064f},white,8,6);
        joint=s>0?ThighX:ThighNegX;
        V hip(.145f*s,.91f,0),knee(.145f*s,.49f,0),ankle(.145f*s,.13f,0);
        oval(hip,{.115f,.12f,.13f},ivory,10,6);
        cylinder(knee,hip,.112f,white,10,Fabric);
        cylinder(hip-.119f*Y,hip-.064f*Y,.118f,red,10,Fabric);
        box(hip+V(.111f*s,-.206f,.014f),{.075f,.176f,.163f},.024f,ivory,Fabric);
        joint=s>0?ShinX:ShinNegX;
        cylinder(ankle,knee,.105f,ivory,10,Fabric);
        oval(knee+V(0,0,.02f),{.102f,.112f,.143f},grey,10,6,Matte);
        joint=s>0?BootX:BootNegX;
        // Match the toe contact plane of the close tread when pitched down.
        box({ankle.x,.038f,.0445f},{.201f,.076f,.335f},.02f,graphite);
        oval(ankle+V(0,-.018f,.05f),{.10f,.097f,.176f},ivory,10,6,Matte);
    }
}

void Suit::helmet(){
    joint=Head;
    const V center(0,1.755f,0);
    oval(center,{.176f,.181f,.183f},white,64,36,Metal);

    // The lens, retaining lip, pressure seal and outer shell share their
    // boundary rings. Vary their depth along the profile to roll the edges.
    auto aperture=[&](float inner,float outer,float begin,float end,float crown,
                      V color,int material,int rows){
        constexpr int sides=48;
        const auto first=static_cast<unsigned>(mesh.vertices.size());
        loft(rows,sides,color,material,[&](int i,int,float a){
            float t=float(i)/(rows-1),r=glm::mix(inner,outer,t);
            float lift=glm::mix(begin,end,t)+4.f*crown*t*(1-t);
            const float x=std::cos(a),y=std::sin(a);
            r/=std::pow(x*x*x*x+y*y*y*y,.193f);
            float lon=1.09f*r*x,lat=.73f*r*y-.056f;
            return center+V(.178f+lift,.18f+lift,.192f+lift)*
                V(std::sin(lon)*std::cos(lat),std::sin(lat),std::cos(lon)*std::cos(lat));
        },false);
        if(material==Visor){
            // Smooth the optical surface independently of the frame. The
            // central fan shares its rim instead of overlapping a rear cap.
            const V radii=V(.178f,.18f,.192f)+begin;
            const auto middle=vertex(center+radii*V(0,std::sin(-.056f),std::cos(-.056f)),Z,color,Visor);
            for(unsigned j=0;j<sides;++j)
                mesh.indices.insert(mesh.indices.end(),{middle,first+j,first+(j+1)%sides});
            for(unsigned j=first;j<=middle;++j){
                auto& v=mesh.vertices[j];
                v.normal=glm::normalize((v.position-center)/(radii*radii));
            }
        }
    };
    aperture(.005f,.923f,.005f,.005f,0,{.24f,.102f,.019f},Visor,16);
    aperture(.923f,.96f,.005f,.008f,.001f,gold,Metal,3);
    aperture(.96f,1.044f,.008f,.009f,.003f,seal,Matte,4);
    aperture(1.044f,1.086f,.009f,.013f,.002f,rim,Metal,3);
    aperture(1.086f,1.178f,.013f,-.011f,.006f,white,Matte,4);
    // Forward camera nestled into the brow between the work lights.
    box({0,1.895f,.116f},{.076f,.035f,.057f},.012f,white);
    box({0,1.895f,.145f},{.059f,.024f,.009f},.004f,graphite);
    cylinder({0,1.895f,.148f},{0,1.895f,.153f},.012f,rim,16);
    cylinder({0,1.895f,.152f},{0,1.895f,.155f},.009f,blue,16);
    box({-.02f,1.895f,.15f},{.006f,.006f,.003f},.001f,warm,Lamp);

    // Wrap the identification bands flush around the back of the dome.
    for(float y:{.024f,.063f}){
        float width=y<.05f?.015f:.005f;
        loft(4,40,red,Matte,[&](int i,int,float a){
            float h=y+(i<2?-width:width);
            float r=std::sqrt(1-h*h/(.181f*.181f))+(i==0 || i==3?-.01f:.012f);
            return center+V(.176f*r*std::cos(a),h,.183f*r*std::sin(a));
        },false);
    }
    box({0,1.718f,-.182f},{.088f,.034f,.016f},.007f,graphite);
    box({0,1.718f,-.192f},{.065f,.008f,.005f},.002f,cyan,Lamp);
    for(float s:{-1.f,1.f}){
        // Raised protective rails sweep out from the camera over the crown
        // and taper back into the ellipsoid above the rear ID bands.
        loft(14,8,ivory,Matte,[&](int i,int,float a){
            float t=i/13.f,angle=.66f-1.75f*t;
            float x=s*(.026f+.055f*t)+.014f*std::cos(a);
            float r=std::sqrt(1.f-x*x/(.176f*.176f));
            float lift=.009f*std::sin(a)-.011f*std::pow(2*t-1,8.f);
            return center+V(x,(.181f*r+lift)*std::cos(angle),(.183f*r+lift)*std::sin(angle));
        },false);
        V pivot(s*.158f,1.742f,.014f);
        cylinder(pivot,pivot+X*(s*.034f),.067f,graphite,32);
        cylinder(pivot+X*(s*.033f),pivot+X*(s*.040f),.055f,ivory,32);
        cylinder(pivot+X*(s*.039f),pivot+X*(s*.044f),.032f,rim,24);
        cylinder(pivot+X*(s*.043f),pivot+X*(s*.046f),.022f,seal,16);
        // Captive locking tabs bridge the hinge and the visor surround.
        box(pivot+V(.017f*s,-.016f,.061f),{.025f,.036f,.061f},.007f,graphite);
        box(pivot+V(.031f*s,-.016f,.063f),{.009f,.019f,.04f},.003f,red);
        box(pivot+V(.037f*s,-.016f,.074f),{.004f,.018f,.006f},.001f,ivory);
        box({s*.151f,1.831f,.042f},{.052f,.054f,.126f},.014f,ivory,Metal);
        box({s*.151f,1.831f,.105f},{.046f,.047f,.021f},.009f,graphite);
        V lens(s*.151f,1.831f,.115f);
        cylinder(lens,lens+.008f*Z,.020f,rim,20);
        cylinder(lens+.007f*Z,lens+.01f*Z,.016f,seal,20);
        cylinder(lens+.009f*Z,lens+.012f*Z,.014f,white,24,Headlamp);
        for(int i=0;i<3;++i)
            box({s*.177f,1.831f,.018f+i*.019f},{.004f,.031f,.009f},.002f,graphite);
        for(int k=0;k<4;++k){
            float a=.5f*pi*k+.785f;
            V bolt=pivot+V(.039f*s,.042f*std::sin(a),.042f*std::cos(a));
            cylinder(bolt,bolt+X*(.005f*s),.0045f,grey,8);
        }
    }
}

void Suit::backpack(){
    joint=Body;
    // Layered pressure tank, protective bumpers and a recessed service panel.
    box({0,1.298f,-.207f},{.374f,.603f,.167f},.042f,graphite);
    box({0,1.313f,-.272f},{.409f,.601f,.192f},.043f,ivory);
    box({0,1.357f,-.352f},{.357f,.417f,.064f},.019f,grey,Metal);
    box({0,1.356f,-.367f},{.345f,.402f,.055f},.019f,white);
    box({0,1.076f,-.352f},{.348f,.127f,.076f},.022f,ivory);
    box({0,1.083f,-.393f},{.312f,.075f,.019f},.007f,graphite);
    for(int k=0;k<6;++k)
        box({0,1.055f+k*.011f,-.403f},{.284f,.005f,.01f},.002f,grey,Metal);
    // Upper header and running lights.
    box({0,1.508f,-.396f},{.318f,.073f,.019f},.009f,graphite);
    box({0,1.506f,-.408f},{.145f,.042f,.009f},.004f,seal);
    for(int i=0;i<7;++i)
        box({(i-3)*.018f,1.506f,-.414f},{.011f,.022f,.004f},.001f,
            i<5?cyan:grey,i<5?Lamp:Metal);
    for(float s:{-1.f,1.f}){
        box({s*.121f,1.508f,-.409f},{.05f,.035f,.012f},.005f,red);
        box({s*.121f,1.508f,-.416f},{.038f,.012f,.004f},.002f,warm,Lamp);
        // Recessed grab handle, rails, side-mounted gas cylinders.
        box({s*.093f,1.611f,-.288f},{.027f,.067f,.033f},.009f,graphite);
        box({s*.184f,1.307f,-.343f},{.027f,.497f,.065f},.012f,white,Metal);
        V tank(s*.206f,1.297f,-.269f);
        // Paired cold-gas jet blocks sit inside the width of the guard rails.
        for(float h:{1.127f,1.456f}){
            V centre(s*.191f,h,-.36f);
            box(centre,{.084f,.084f,.075f},.012f,graphite,Metal);
            for(V n:{V(s,0,0),V(0,0,-1)}){
                cylinder(centre+n*.035f,centre+n*.049f,.031f,rim,20,Metal);
                cylinder(centre+n*.049f,centre+n*.051f,.023f,seal,20);
                cylinder(centre+n*.051f,centre+n*.052f,.012f,graphite,16);
            }
        }
        cylinder(tank-.202f*Y,tank+.202f*Y,.049f,grey,24);
        for(float d:{-1.f,1.f}){
            oval(tank+Y*(d*.198f),{.049f,.052f,.049f},grey,20,9,Metal);
            V strap=tank+Y*(d*.147f);
            cylinder(strap-.018f*Y,strap+.018f*Y,.053f,graphite,24);
            cylinder(strap-.009f*Y,strap+.009f*Y,.054f,ivory,24);
            V cap=tank+Y*(d*.243f);
            cylinder(cap,cap+Y*(d*.027f),.023f,rim,16);
            cylinder(cap+.017f*d*Y,cap+.028f*d*Y,.026f,red,16);
        }
        for(int k=0;k<6;++k){
            V bolt(s*.158f,1.175f+.054f*k,-.394f);
            cylinder(bolt,bolt-.005f*Z,.005f,grey,8);
        }
        box({s*.187f,1.406f,-.347f},{.028f,.037f,.066f},.005f,red);
        box({s*.187f,1.35f,-.347f},{.028f,.008f,.066f},.003f,red);
        // Vertical cooling slots flanking the circular regulator.
        box({s*.119f,1.354f,-.397f},{.043f,.168f,.018f},.007f,graphite);
        for(int k=0;k<13;++k)
            box({s*.119f,1.282f+.012f*k,-.406f},{.038f,.006f,.008f},.002f,grey,Metal);
        box({s*.116f,1.212f,-.396f},{.058f,.066f,.029f},.008f,ivory);
        box({s*.116f,1.212f,-.413f},{.035f,.018f,.009f},.004f,graphite);
        box({s*.116f,1.212f,-.419f},{.026f,.006f,.004f},.001f,red);
        // Air return path sweeps around the waist, inside the elbow arc.
        V socket(.192f*s,1.054f,-.265f);
        hose(socket,socket+V(.071f*s,-.208f,.025f),{s*.303f,.895f,.189f},
             {.161f*s,1.094f,.156f},.019f,grey);
        // Feed each loop through a keyed collar on the underside of the pack.
        const V axis=glm::normalize(V(.071f*s,-.208f,.025f));
        cylinder(socket,socket+axis*.047f,.033f,graphite,12);
        cylinder(socket+axis*.044f,socket+axis*.061f,.029f,rim,10);
        cylinder(socket+axis*.059f,socket+axis*.071f,.024f,s>0?red:blue,10);
    }
    cylinder({-.093f,1.633f,-.288f},{.093f,1.633f,-.288f},.014f,graphite,16);
    // Rake the radio aerial away from the tilting helmet.
    V mount(-.166f,1.594f,-.318f),mast(-.035f,.217f,-.034f);
    box(mount,{.057f,.072f,.063f},.013f,grey,Metal);
    cylinder(mount+.12f*mast,mount+.34f*mast,.019f,graphite,12,Matte);
    cylinder(mount+.28f*mast,mount+.35f*mast,.020f,rim,12);
    cylinder(mount+.33f*mast,mount+mast,.009f,graphite,12,Matte);
    cylinder(mount+.91f*mast,mount+mast*1.02f,.010f,red,12,Matte);
    V hub(0,1.355f,-.393f);
    cylinder(hub,hub-.011f*Z,.091f,grey,44);
    cylinder(hub-.010f*Z,hub-.014f*Z,.078f,seal,44);
    cylinder(hub-.013f*Z,hub-.016f*Z,.072f,blue,44);
    // A three-peaked mission badge inset into the pressure regulator.
    for(int k=-1;k<=1;++k){
        V peak=hub+V(k*.027f,k==0?.043f:.011f,-.017f);
        for(float s:{-1.f,1.f})
            cylinder(peak,peak+V(.026f*s,k==0?-.069f:-.037f,0),.004f,white,10);
    }
    cylinder(hub+V(.029f,.036f,-.016f),hub+V(.029f,.036f,-.021f),.01f,gold,20);
    for(int i=0;i<8;++i){
        float a=2*pi*i/8;
        V screw=hub+.084f*V(std::cos(a),std::sin(a),0);
        cylinder(screw,screw-.014f*Z,.004f,graphite,8);
    }
    box({0,1.212f,-.396f},{.146f,.073f,.016f},.007f,grey);
    for(int k=0;k<4;++k)
        box({0,1.191f+k*.014f,-.405f},{k==0?.068f:.125f,.006f,.004f},.001f,ivory);
}

void Suit::torso(){
    joint=Body;
    if(style==Style::Woman){
        // Tailored pressure bladder, flared hip yoke and a rigid chest
        // shell. Preserve the neck lock and both shoulder bearing centres.
        oval({0,.983f,0},{.261f,.156f,.174f},ivory,36,19);
        cloth({0,.982f,0},{0,1.362f,0},.228f,.222f,-.046f,.82f,.93f,ivory,22,24);
        constexpr V hull[]={ // half width, height, front depth
            {.156f,1.186f,.123f},{.192f,1.221f,.153f},{.211f,1.255f,.176f},
            {.234f,1.316f,.21f},{.241f,1.366f,.213f},{.245f,1.406f,.192f},
            {.251f,1.463f,.162f},{.252f,1.49f,.149f},{.23f,1.53f,.134f},
            {.164f,1.558f,.115f},{.127f,1.564f,.094f}
        };
        loft(int(std::size(hull)),24,white,Matte,[&](int i,int,float a){
            V p=hull[i];
            float z=std::sin(a);
            return V(p.x*std::cos(a),p.y,(z>0?p.z:std::min(.165f,p.z))*z);
        });
        // A curved load band travels from the front buckle to the back.
        loft(4,32,red,Fabric,[](int i,int,float a){
            const float inset=i==0 || i==3?.019f:0;
            const float z=std::sin(a);
            return V((.213f-inset)*std::cos(a),1.244f+.021f*(i>=2)-.023f*z,
                     ((z>0?.169f:.164f)-inset)*z);
        },false);
    }else{
        oval({0,1.01f,0},{.248f,.186f,.17f},ivory,36,19);
        cloth({0,.982f,0},{0,1.449f,0},.219f,.251f,-.031f,.79f,.93f,ivory,22,24);
        oval({0,1.392f,0},{.268f,.211f,.185f},white,40,21);
    }
    // Neck seal with locking rings.
    cylinder({0,1.535f,0},{0,1.572f,0},.158f,graphite,48);
    cylinder({0,1.558f,0},{0,1.587f,0},.162f,rim,48);
    cylinder({0,1.576f,0},{0,1.59f,0},.159f,red,48);
    cylinder({0,1.588f,0},{0,1.626f,0},.135f,seal,48);
    cylinder({0,1.603f,0},{0,1.613f,0},.143f,rim,48);
    loft(4,24,graphite,Fabric,[](int i,int,float a){
        bool edge=i==0 || i==3;
        float y=(i<2?-1.f:1.f)*(edge?.038f:.033f);
        float inset=edge?.034f:0.f;
        return V((.258f-inset)*std::cos(a),1.013f+y,(.194f-inset)*std::sin(a));
    },false);
    box({0,1.013f,.192f},{.117f,.078f,.034f},.009f,rim,Metal);
    box({0,1.013f,.21f},{.087f,.048f,.011f},.005f,seal);
    box({0,1.013f,.217f},{.055f,.025f,.007f},.003f,red);

    // A recessed telemetry display with a separate bank of status lights.
    const auto panelStart=mesh.vertices.size();
    box({0,1.36f,.159f},{.304f,.202f,.095f},.023f,graphite);
    box({0,1.36f,.183f},{.282f,.182f,.068f},.019f,white);
    box({0,1.391f,.217f},{.234f,.079f,.018f},.007f,seal);
    box({-.026f,1.391f,.227f},{.157f,.058f,.006f},.002f,blue,Metal);
    for(int i=0;i<9;++i){
        float h=.021f+.013f*std::sin(1.45f*i);
        box({-.026f+(i-4)*.015f,1.371f+h*.5f,.232f},{.008f,h,.005f},.002f,cyan,Lamp);
    }
    for(int i=0;i<3;++i)
        box({.084f,1.408f-i*.017f,.227f},{.038f,.009f,.005f},.002f,i==2?warm:cyan,Lamp);
    // Guarded rotary controls, with a visible index on each dial.
    box({0,1.309f,.218f},{.23f,.055f,.015f},.006f,graphite);
    for(int k=-2;k<=2;++k){
        V dial(k*.044f,1.309f,.225f);
        cylinder(dial,dial+.007f*Z,.018f,seal,16);
        cylinder(dial+.006f*Z,dial+.017f*Z,.014f,k==2?red:grey,12);
        box(dial+V(0,.006f,.017f),{.004f,.011f,.003f},.001f,white);
    }
    if(style==Style::Woman){
        const V centre(0,1.36f,.159f),scale(.80f,.78f,1);
        for(auto i=panelStart;i<mesh.vertices.size();++i){
            auto& v=mesh.vertices[i];
            v.position=centre+(v.position-centre)*scale+V(0,.043f,.017f);
            v.normal=glm::normalize(v.normal/scale);
        }
    }
    for(float s:{-1.f,1.f}){
        if(style==Style::Woman)
            box({s*.099f,1.363f,.245f},{.012f,.049f,.038f},.005f,rim,Metal);
        else box({s*.122f,1.309f,.228f},{.014f,.062f,.038f},.006f,rim,Metal);
        // Clavicle straps and hose couplers.
        box({s*.173f,1.394f,.132f},{.049f,.223f,.07f},.014f,grey,Fabric);
        box({s*.173f,1.448f,.168f},{.054f,.068f,.019f},.005f,rim,Metal);
        box({s*.173f,1.448f,.180f},{.037f,.036f,.008f},.004f,seal);
        box({s*.173f,1.448f,.185f},{.029f,.013f,.008f},.003f,red);
        box({s*.173f,1.33f,.168f},{.052f,.025f,.013f},.004f,graphite);
        // Woven shoulder yoke from chest buckle to pack. Ring centres
        // follow the chest arc so the webbing clears the neck seal.
        loft(11,8,grey,Fabric,[&](int i,int,float a){
            const float angle=.33f+i*.264f;
            const float width=.021f*std::cos(a);
            const float height=.007f*std::sin(a);
            return V(.177f*s+width,1.396f+(.172f+height)*std::sin(angle),
                     (.158f+height)*std::cos(angle)-.006f);
        },false);
        V port(.143f*s,1.112f,.108f);
        cylinder(port,port+.062f*Z,.049f,graphite,24);
        cylinder(port+.055f*Z,port+.068f*Z,.039f,s>0?red:blue,24);
        cylinder(port+.062f*Z,port+.079f*Z,.028f,rim,8);
        cylinder(port+.078f*Z,port+.083f*Z,.019f,seal,16);
        cylinder(port+.082f*Z,port+.085f*Z,.013f,grey,12);
        box({s*.11f,1.012f,.161f},{.067f,.092f,.043f},.01f,ivory);
        box({s*.11f,1.012f,.186f},{.018f,.080f,.013f},.004f,grey);
        // Belt-mounted specimen clips sit just clear of the return hoses.
        box({s*.205f,.977f,.139f},{.092f,.124f,.056f},.012f,graphite);
        box({s*.213f,.918f,.184f},{.128f,.023f,.102f},.008f,rim,Metal);
        box({s*.213f,.926f,.231f},{.112f,.035f,.016f},.005f,graphite);
        box({s*.213f,.929f,.241f},{.052f,.012f,.005f},.001f,red);
    }
}

void Suit::arm(float s){
    joint=s>0?ArmX:ArmNegX;
    V shoulder(.29f*s,1.48f,0),elbow(.34f*s,1.16f,0),wrist(.355f*s,.932f,.016f);
    cloth(elbow-.016f*Y,shoulder,.074f,.098f,.007f,1.06f,s,white,21,16,11);
    V axis=glm::normalize(shoulder-elbow);
    // A rolled shoulder shell seats on the sleeve bearing. Both follow the
    // upper arm so the seam stays put through a full swimming stroke.
    cylinder(shoulder-.081f*axis,shoulder-.048f*axis,.111f,graphite,32,Matte);
    cylinder(shoulder-.077f*axis,shoulder-.067f*axis,.114f,rim,32);
    constexpr std::array<glm::vec2,9> cap{{
        {-.065f,.105f},{-.059f,.118f},{-.044f,.121f},{.004f,.12f},
        {.049f,.111f},{.084f,.087f},{.106f,.054f},{.115f,.022f},{.116f,.006f}}};
    V across=glm::cross(axis,Z);
    loft(int(cap.size()),20,white,Matte,[&](int i,int,float a){
        return shoulder+cap[i].x*axis+cap[i].y*(across*std::cos(a)+1.06f*Z*std::sin(a));
    });
    V badge=shoulder+X*(s*.113f);
    cylinder(badge,badge+.018f*s*X,.056f,grey,32,Fabric);
    cylinder(badge+.017f*s*X,badge+.020f*s*X,.049f,blue,32,Fabric);
    cylinder(badge+.020f*s*X,badge+.022f*s*X,.027f,ivory,24,Fabric);
    cylinder(badge+V(.022f*s,.026f,-.029f),badge+V(.022f*s,-.023f,.029f),.006f,red,10,Fabric);
    oval(elbow,{.076f,.083f,.079f},grey,24,14);
    bellows(elbow+.012f*axis,axis,3,.019f,.086f,grey);
    joint=s>0?ForearmX:ForearmNegX;
    const auto sleeve=mesh.indices.size();
    V forearm=glm::normalize(elbow-wrist);
    cloth(wrist,elbow,.058f,.08f,.01f,1.04f,s*3.f,ivory,19,16);
    oval(elbow+V(0,-.008f,-.055f),{.069f,.074f,.040f},grey,24,13);
    bellows(elbow-forearm*.075f,forearm,2,.018f,.09f,white);
    cylinder(wrist-.029f*forearm,wrist+.031f*forearm,.069f,graphite,32);
    cylinder(wrist+.01f*forearm,wrist+.024f*forearm,.072f,rim,32);
    cylinder(wrist-.021f*forearm,wrist-.006f*forearm,.071f,red,32);
    // Telemetry display on one sleeve, soft tool pocket on the other.
    V panel=glm::mix(elbow,wrist,.54f)+X*(.076f*s);
    box(panel,{.038f,.12f,.111f},.013f,s>0?white:grey,s>0?Matte:Fabric);
    if(s>0){
        box(panel+.020f*X,{.01f,.087f,.085f},.004f,seal);
        box(panel+.025f*X,{.005f,.074f,.069f},.002f,blue,Metal);
        for(int i=0;i<3;++i)
            box(panel+V(.028f,.019f-i*.016f,0),{.003f,.006f,.046f},.001f,cyan,Lamp);
    }else{
        box(panel+V(-.02f,.031f,0),{.024f,.052f,.113f},.009f,ivory,Fabric);
        box(panel+V(-.034f,.017f,0),{.007f,.036f,.024f},.003f,graphite);
    }

    mesh.sleeveCount[s<0]=unsigned(mesh.indices.size()-sleeve);
    V palm=wrist-.082f*Y;
    oval(palm,{.051f,.080f,.062f},white,16,9);
    oval(palm+V(-.027f*s,-.017f,0),{.029f,.065f,.056f},graphite,22,13);
    // Overlapping metacarpal shields, individual finger gussets and a
    // pre-curved grip. The distal pads curl toward the inside of the hand.
    for(int i=0;i<3;++i){
        const V pad=palm+V((.044f-.003f*i)*s,.026f-.024f*i,0);
        box(pad,{.017f,.026f,.073f+.008f*i},.007f,i?ivory:grey);
    }
    if(child()){
        // Insulated two-part mitten with a soft palm and separate thumb.
        oval(palm+V(-.005f*s,-.065f,0),{.054f,.071f,.067f},white,14,10);
        oval(palm+V(-.028f*s,-.09f,0),{.038f,.043f,.061f},red,12,9);
        oval(palm+V(-.041f*s,-.036f,.051f),{.037f,.056f,.033f},ivory,12,8);
        return;
    }
    for(int k=0;k<4;++k){
        const float len=k==0?.069f:k==2?.094f:.085f;
        const V knuckle=palm+V(.012f*s,-.048f,(k-1.5f)*.028f);
        const float curl=1.22f-.148f*k;
        auto finger=[&](float t,float r,float a){
            const float angle=t*curl;
            const V across(std::cos(angle),-s*std::sin(angle),0);
            const V arc(s*(std::cos(angle)-1),-std::sin(angle),0);
            return knuckle+arc*(len/curl)+r*(across*std::cos(a)-.88f*Z*std::sin(a));
        };
        const auto first=mesh.vertices.size();
        constexpr float radii[]={.016f,.018f,.016f,.014f,.016f,.015f,.013f,.014f};
        loft(8,8,white,Fabric,[&](int i,int,float a){
            return finger(.12f*i,radii[i],a);
        },false);
        for(int i:{3,6})for(int j=0;j<8;++j)mesh.vertices[first+i*8+j].color=grey;
        loft(4,8,graphite,Matte,[&](int i,int,float a){
            return finger(.84f+.087f*i,i<2?.014f:i==2?.011f:.005f,a);
        });
    }
    V thumb=palm+V(-.043f*s,-.029f,.058f);
    cylinder(palm+.021f*Z,thumb,.025f,ivory,16,Fabric);
    oval(thumb,{.026f,.025f,.024f},white,16,10);
    V tip=thumb+V(-.02f*s,-.041f,-.012f);
    cylinder(thumb,tip,.02f,white,16,Fabric);
    oval(tip,{.021f,.021f,.021f},graphite,16,9);
}

void Suit::leg(float s){
    joint=s>0?ThighX:ThighNegX;
    V hip(.145f*s,.91f,0),knee(.145f*s,.49f,0),ankle(.145f*s,.13f,0);
    oval(hip,{.115f,.120f,.13f},ivory,30,18);
    cloth(knee,hip,.096f,.112f,.009f,1.12f,2*s,white,24,18,15);
    V cargo=hip+V(.111f*s,-.206f,.014f);
    box(cargo,{.075f,.176f,.163f},.024f,ivory,Fabric);
    box(cargo+V(.033f*s,.049f,0),{.031f,.069f,.167f},.011f,white,Fabric);
    box(cargo+V(.048f*s,.05f,0),{.008f,.034f,.086f},.003f,grey,Fabric);
    for(int i=0;i<5;++i){
        const float h=i%2?.011f:.019f;
        box(cargo+V(.053f*s,.05f,(i-2)*.013f),{.003f,h,.005f},.001f,ivory,Fabric);
    }
    for(float d:{-1.f,1.f}){
        box(cargo+V(.043f*s,-.028f,d*.045f),{.016f,.104f,.023f},.004f,grey);
        box(cargo+V(.053f*s,.014f,d*.045f),{.018f,.035f,.028f},.006f,graphite);
    }
    oval(knee,{.099f,.108f,.102f},grey,30,16);
    bellows(knee+.015f*Y,Y,4,.016f,.113f,grey);
    joint=s>0?ShinX:ShinNegX;
    cloth(ankle,knee,.087f,.095f,.012f,1.11f,4.3f*s,ivory,22,16);
    oval(knee+V(0,-.017f,.083f),{.095f,.118f,.068f},seal,28,16);
    oval(knee+V(0,-.013f,.106f),{.087f,.097f,.054f},grey,28,16,Matte);
    // Compound-curved cap wraps down over the patella. A wider upper edge
    // leaves room to flex beneath the thigh gaiter.
    loft(5,16,white,Matte,[&](int i,int,float a){
        constexpr float w[]={.078f,.082f,.075f,.063f,.048f};
        const float y=-std::sin(a),x=std::cos(a);
        return knee+V(x*(1.f+.12f*y)*w[i],-.012f+y*w[i]*1.07f,.109f+.015f*i);
    });
    for(int k=0;k<3;++k)
        box(knee+V(0,.014f-.023f*k,.169f),{.068f-.007f*k,.007f,.006f},.002f,grey);
    bellows(knee-.121f*Y,Y,3,.018f,.115f,ivory);
    V calf=ankle+V(0,.163f,-.102f);
    box(calf,{.129f,.144f,.041f},.017f,ivory);
    box(calf+V(0,.021f,-.018f),{.099f,.052f,.019f},.008f,grey);
    box(calf+V(0,.021f,-.029f),{.069f,.016f,.006f},.002f,white);
    cylinder(ankle+.032f*Y,ankle+.086f*Y,.109f,graphite,32,Fabric);
    cylinder(ankle+.06f*Y,ankle+.079f*Y,.112f,grey,32);
    cylinder(ankle+.024f*Y,ankle+.051f*Y,.112f,white,32,Fabric);

    // Toe caps, rubber heel guards and segmented tread remain visible when
    // the wearer kicks or lifts a foot in the running cycle.
    joint=s>0?BootX:BootNegX;
    V base(ankle.x,0,.05f);
    box(base+.033f*Y,{.201f,.047f,.346f},.02f,seal);
    box(base+.062f*Y,{.198f,.036f,.342f},.015f,grey);
    // A rounded, tapering toe box and a wraparound rubber bumper. Profile
    // entries give half-width, height and forward reach from the ankle.
    auto upper=[&](const std::array<V,5>& profile,float heel,V color){
        loft(5,20,color,Matte,[&](int i,int,float a){
            V p=profile[i];
            float x=std::cos(a),z=std::sin(a);
            float r=1.f/std::sqrt(std::sqrt(x*x*x*x+z*z*z*z));
            return V(ankle.x+r*p.x*x,p.y,r*(z>0?p.z:heel)*z);
        });
    };
    upper({V(.093f,.068f,.211f),V(.094f,.105f,.208f),V(.089f,.132f,.195f),
           V(.077f,.151f,.175f),V(.058f,.163f,.139f)},.106f,ivory);
    upper({V(.096f,.066f,.216f),V(.099f,.078f,.226f),V(.098f,.096f,.225f),
           V(.094f,.114f,.214f),V(.083f,.118f,.192f)},.017f,graphite);
    oval(ankle+V(0,-.006f,.036f),{.095f,.084f,.142f},ivory,28,16,Matte);
    box(ankle+V(0,-.022f,-.085f),{.164f,.095f,.074f},.027f,graphite);
    box(ankle+V(0,-.023f,-.121f),{.106f,.027f,.009f},.004f,grey);
    // Webbing arches from clasp to clasp over the instep.
    loft(11,6,grey,Fabric,[&](int i,int,float a){
        float t=pi*(i/10.f-.5f),r=.006f*std::cos(a);
        return V(ankle.x+(.095f+r)*std::sin(t),.125f+(.076f+r)*std::cos(t),
                 .105f-.021f*std::sin(a));
    });
    box(ankle+V(0,.072f,.105f),{.061f,.02f,.049f},.008f,graphite);
    box(ankle+V(0,.082f,.105f),{.033f,.006f,.025f},.002f,rim,Metal);
    for(float d:{-1.f,1.f}){
        const V across=glm::normalize(V(1,0,d*.255f));
        const glm::mat3 chevron(across,Y,glm::cross(across,Y));
        for(int k=0;k<8;++k){
            const V tread=base+V(d*.048f,.011f,-.145f+.041f*k);
            box(tread,{k==0 || k==7?.072f:.09f,.022f,.024f},.004f,graphite,Matte,chevron);
        }
        V clasp=ankle+V(d*.091f,-.005f,.087f);
        box(clasp,{.021f,.046f,.073f},.008f,grey,Metal);
        cylinder(clasp,clasp+X*(.015f*d),.013f,rim,12);
    }
}

void Suit::fittings(){
    // Distinct radio radomes and suit colours read at both detail levels.
    joint=Head;
    for(float s:{-1.f,1.f}){
        if(child()){
            const bool round=style==Style::Boy;
            V p(s*(round?.133f:.097f),round?1.888f:1.922f,-.019f);
            V radii=round?V(.054f,.057f,.049f):V(.036f,.084f,.037f);
            oval(p,radii,red,distantLOD?6:16,distantLOD?5:11,Matte);
            if(!distantLOD){
                oval(p+.56f*radii.z*Z,radii*V(.72f,.73f,.56f),ivory,12,9,Matte);
                oval(p+.85f*radii.z*Z,radii*V(.48f,.49f,.34f),gold,10,7,Metal);
            }
        }else{
            // Swept teal upper rails and a luminous hinge retainer.
            const V hinge(.196f*s,1.742f,.014f);
            cylinder(hinge-(distantLOD?.047f:0.f)*s*X,hinge+.011f*s*X,.045f,red,16,Matte);
            if(!distantLOD){
                cylinder(hinge+.01f*s*X,hinge+.013f*s*X,.026f,seal,16);
                cylinder(hinge+.012f*s*X,hinge+.014f*s*X,.016f,cyan,12,Lamp);
                loft(11,6,red,Matte,[&](int i,int,float a){
                    const float t=i*.1f,angle=1.11f-.84f*t;
                    const float arc=.18f+.009f*std::cos(a);
                    return V(s*arc*std::sin(angle),1.755f+arc*std::cos(angle),
                             -.033f-.028f*t+s*.014f*std::sin(a));
                });
            }
        }
    }
}

// The Blender shell shares the native limb, head and backpack attachment frames.
#include "AuroraMesh.inl"
void Suit::aurora(){
    using namespace Aurora;
    const auto append=[&](const auto& points,const auto& indices){
        const auto start=unsigned(mesh.vertices.size());
        mesh.vertices.reserve(start+std::size(points));
        for(const auto& p:points){
            const auto& c=palette[p.tint];
            joint=p.joint;
            vertex(.0001f*V(p.x,p.y,p.z),glm::normalize(V(p.nx,p.ny,p.nz)),{c.r,c.g,c.b},c.surface);
        }
        mesh.indices.reserve(mesh.indices.size()+std::size(indices));
        for(auto i:indices)mesh.indices.push_back(start+i);
    };
    if(distantLOD)append(farShellVertices,farShellIndices);
    else append(nearShellVertices,nearShellIndices);
}
void Suit::finish(){
    if(style==Style::Man)return;
    const bool anime=style==Style::Aurora;
    if(!anime)fittings();
    const bool youth=child();
    const V accent=anime?V(.94f,.038f,.253f):style==Style::Woman?V(.017f,.363f,.429f):
                   style==Style::Boy?V(.042f,.272f,.77f):V(.708f,.094f,.282f);
    for(auto& v:mesh.vertices){
        V centre(0),scale(1);
        const int j=int(v.joint);
        const float s=v.position.x<0?-1.f:1.f;
        if(anime && v.material==float(Visor)){
            v.color=V(.015f,.011f,.045f);
            v.material=Matte;
        }else if(anime && (v.color==ivory || v.color==white)){
            const bool dark=j==ArmX || j==ArmNegX || j==ThighX || j==ThighNegX || j==Body;
            v.color=dark?V(.035f,.021f,.078f):V(.93f,.82f,.98f);
        }else if(v.color==red)v.color=accent;
        else if(v.color==ivory)v.color=youth?V(.89f,.755f,.525f):V(.625f,.703f,.749f);
        else if(v.material==float(Visor))v.color=youth?V(.29f,.148f,.032f):V(.19f,.117f,.217f);
        if(j==Head){
            // Grow the infant dome up from the same neck seal.
            centre={0,1.59f,0};
            scale=youth?V(1.29f,1.27f,1.22f):V(.968f,1.f,.982f);
        }else if(j==ArmX || j==ArmNegX || j==ForearmX || j==ForearmNegX){
            // Scale around the sleeve's sloping centreline, keeping both
            // joint pivots fixed and the palm in its original grip frame.
            const bool upper=j==ArmX || j==ArmNegX;
            const V bottom=upper?V(.34f*s,1.16f,0):V(.355f*s,.85f,.016f);
            const V top=upper?V(.29f*s,1.48f,0):V(.34f*s,1.16f,0);
            const V slope=(top-bottom)/(top.y-bottom.y);
            centre=bottom+slope*(v.position.y-bottom.y);
            const float thickness=youth?1.08f:anime?.795f:upper?.852f:.894f;
            scale={thickness,1,thickness};
            v.normal.y-=(1.f/thickness-1.f)*(slope.x*v.normal.x+slope.z*v.normal.z);
        }else if(j==ThighX || j==ThighNegX || j==ShinX || j==ShinNegX){
            centre={.145f*s,0,0};
            const bool thigh=j==ThighX || j==ThighNegX;
            scale=youth?V(1.035f,1,1.06f):thigh?V(1.024f,1,1.019f):V(.914f,1,.961f);
        }else if(j==BootX || j==BootNegX){
            centre={.145f*s,0,0};
            scale=youth?V(1.08f,1.03f,1.045f):V(.951f,1,.96f);
        }
        v.position=centre+scale*(v.position-centre);
        v.normal=glm::normalize(v.normal/scale);
    }
    if(anime)aurora();
}
}

#include "CrewWardrobe.inl"
#include "CrewEquipment.inl"

Mesh BuildCompactGloves(bool detailed){
    // One rigid pair below the wrist seals. The inner edges leave a channel
    // through the palms for both compact skins, even as the sleeves turn.
    Suit g(Style::Man);
    g.distantLOD=!detailed;
    struct Section { V center; float width,height; };
    const auto palm=[&](const std::array<Section,6>& profile){
        g.loft(int(profile.size()),detailed?16:8,white,Fabric,[&](int i,int,float a){
            const auto& p=profile[i];
            return p.center+V(p.width*std::cos(a),-p.height*std::sin(a),0);
        });
    };
    const auto right=HandRig::Wrist(1),left=HandRig::Wrist(0);
    palm({{{right,.047f,.045f},{{-.057f,-.046f,-.101f},.054f,.050f},
           {{-.043f,-.036f,-.079f},.055f,.048f},{{-.053f,-.032f,-.052f},.033f,.045f},
           {{-.055f,-.032f,-.009f},.028f,.044f},{{-.048f,-.035f,.012f},.022f,.037f}}});
    palm({{{left,.044f,.043f},{{.076f,-.063f,-.069f},.044f,.044f},
           {{.063f,-.052f,-.045f},.035f,.043f},{{.057f,-.045f,-.018f},.029f,.044f},
           {{.053f,-.043f,.016f},.028f,.043f},{{.046f,-.042f,.037f},.023f,.036f}}});
    // Rounded fabric over each wrist bridges the changing cuff angle.
    for(auto wrist:{right,left})g.oval(wrist,V(.048f),ivory,12,8);
    g.oval({-.011f,-.034f,-.069f},{.040f,.038f,.015f},white,14,8);
    const auto digit=[&](V base,V bend,V tip,float r){
        g.cylinder(base,bend,r,white,10,Fabric);
        g.oval(bend,V(r*1.04f),white,10,7);
        g.cylinder(bend,tip,r*.94f,ivory,10,Fabric);
        g.oval(tip,V(r*.95f),graphite,10,7,Matte);
        if(detailed){
            const auto axis=glm::normalize(bend-base);
            g.cylinder(bend-axis*.007f,bend-axis*.004f,r*1.025f,grey,10,Fabric);
        }
    };
    digit({-.056f,-.014f,-.063f},{-.044f,.003f,-.039f},{-.038f,.005f,-.008f},.015f);
    digit({.062f,-.030f,-.038f},{.046f,-.005f,-.017f},{.040f,.002f,.021f},.015f);
    if(detailed){
        for(int i=0;i<4;++i){
            const float y=-.005f-.020f*i,z=.036f-.005f*i;
            digit({-.051f,y,.003f},{-.034f,y,z},{-.007f,y-.005f,z+.006f},.0108f);
            digit({.052f,y-.009f,.027f},{.028f,y-.011f,z+.024f},
                  {-.009f,y-.015f,z+.031f},.0115f);
        }
        for(int i=0;i<3;++i){
            const float y=-.011f-.022f*i;
            g.box({-.083f,y,-.021f},{.014f,.021f,.052f},.006f,ivory);
            g.box({.084f,y-.010f,-.005f},{.014f,.021f,.052f},.006f,ivory);
        }
    }else{
        g.oval({-.033f,-.037f,.025f},{.024f,.041f,.020f},white,8,5);
        g.oval({.023f,-.049f,.051f},{.044f,.041f,.018f},ivory,8,5);
    }
    return std::move(g.mesh);
}

Mesh Build(bool detailed,Style style){
#ifndef FLEET_ART_SOURCE
    // Keep the full sculpt as the Blender input. A missing bake falls back
    // to the low LOD, never to a 40k-triangle player in a multiplayer scene.
    if(detailed){
        const auto& mesh=FleetArt::Player(style);
        if(!mesh.indices.empty())return mesh;
        detailed=false;
    }
#endif
    Suit suit(style);
    suit.mesh.vertices.reserve(detailed?30000:1600);
    suit.mesh.indices.reserve(detailed?126000:5600);
    if(!detailed){
        suit.distant();
        suit.finish();
        return std::move(suit.mesh);
    }
    suit.helmet();
    suit.backpack();
    if(style!=Style::Aurora)suit.torso();
    for(float sign:{-1.f,1.f}){
        suit.arm(sign);
        suit.leg(sign);
    }
    suit.finish();
    return std::move(suit.mesh);
}
}
