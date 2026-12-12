#include "AstronautMesh.h"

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
            for(int j=0;j<sides;++j){
                mesh.vertices.push_back({point(i,j),n,color,float(joint),float(material)});
            }
            for(int j=1;j<sides-1;++j){
                unsigned b=start+j,c=b+1;
                if(i)std::swap(b,c);
                mesh.indices.insert(mesh.indices.end(),{start,b,c});
            }
        }
    }

    void oval(V center,V radii,V color,int sides=24,int rows=14,int material=Fabric){
        loft(rows,sides,color,material,[&](int i,int,float a){
            float b=(pi-.08f)*(float(i)/(rows-1)-.5f);
            return center+radii*V(std::cos(b)*std::cos(a),std::sin(b),std::cos(b)*std::sin(a));
        });
    }

    // Dimensions are full extents. Roll the edges of each casing so even
    // small details on the life support unit catch grazing light.
    void box(V center,V size,float bevel,V color,int material=Matte){
        V h=size*.5f;
        float r=std::min(bevel,.86f*std::min({h.x,h.y,h.z}));
        loft(4,12,color,material,[&](int i,int j,float){
            int corner=j/3;
            float a=(corner+.5f*(j%3))*pi*.5f;
            V sign(corner==0 || corner==3?1.f:-1.f,i<2?-1.f:1.f,corner<2?1.f:-1.f);
            bool edge=i==1 || i==2;
            return center+sign*(h-V(r,edge?r:0,r))+(edge?r:.31f*r)*V(std::cos(a),0,std::sin(a));
        });
    }

    void cylinder(V p,V q,float r,V color,int sides=16,int material=Metal){
        V axis=glm::normalize(q-p);
        V x=glm::normalize(glm::cross(axis,std::abs(axis.z)<.9f?Z:X)),z=glm::cross(x,axis);
        float edge=std::min(r*.10f,glm::length(q-p)*.22f);
        loft(4,sides,color,material,[&](int i,int,float a){
            bool outer=i==1 || i==2;
            V center=i==0?p:i==1?p+axis*edge:i==2?q-axis*edge:q;
            return center+(outer?r:r-edge)*(x*std::cos(a)+z*std::sin(a));
        });
    }

    // Ribbed hoses follow a cubic Bezier, parallel-transporting the radial frame.
    void hose(V p,V u,V v,V q,float r,V color){
        V x=Y,z(0),center(0);
        loft(81,10,color,Matte,[&](int i,int j,float a){
            if(!j){
                float t=i/80.f,s=1-t;
                center=p*s*s*s+3.f*s*t*(s*u+t*v)+q*t*t*t;
                V tangent=glm::normalize((u-p)*s*s+2.f*s*t*(v-u)+(q-v)*t*t);
                z=glm::normalize(glm::cross(x,tangent));
                x=glm::cross(tangent,z);
            }
            return center+(i%4==0?r*.83f:r)*(x*std::cos(a)+z*std::sin(a));
        });
    }

    // Overlapping pressure layers hide the articulation gaps. Broad changes
    // follow the limb profile while smaller folds bunch near the joints.
    void cloth(V p,V q,float bottom,float top,float fullness,float depth,
               float phase,V color,int rows=40,int sides=28){
        loft(rows,sides,color,Fabric,[&](int i,int,float a){
            float t=float(i)/(rows-1),b=std::sin(pi*t);
            float folds=std::sin(38*t+phase+1.4f*std::sin(a*2+phase+t*6))
                       +.43f*std::sin(67*t+std::sin(a*3+phase)*1.9f);
            float radius=glm::mix(bottom,top,t)+fullness*b;
            radius*=1.f+folds*(.052f-.032f*b)+.018f*std::sin(a*7+t*5);
            return glm::mix(p,q,t)+radius*V(std::cos(a),0,depth*std::sin(a));
        });
    }

    void helmet();
    void backpack();
    void torso();
    void arm(float s);
    void leg(float s);
};

void Suit::helmet(){
    joint=Head;
    const V center(0,1.755f,0);
    oval(center,{.176f,.181f,.183f},white,64,36,Metal);

    // Superelliptic angular aperture, nested into the pressure bubble.
    // The final layer rolls into the black gasket at the edge of the visor.
    auto aperture=[&](float inner,float outer,float lift,V color,int material,int rows){
        loft(rows,64,color,material,[&](int i,int,float a){
            float r=glm::mix(inner,outer,float(i)/(rows-1));
            const float x=std::cos(a),y=std::sin(a);
            r/=std::pow(x*x*x*x+y*y*y*y,.193f);
            float lon=1.09f*r*x,lat=.73f*r*y-.056f;
            return center+V(.178f+lift,.18f+lift,.192f+lift)*
                V(std::sin(lon)*std::cos(lat),std::sin(lat),std::cos(lon)*std::cos(lat));
        },inner<.01f);
    };
    aperture(.005f,1.f,.005f,{.18f,.073f,.015f},Visor,26);
    aperture(.984f,1.012f,.006f,gold,Metal,3);
    aperture(1.f,1.101f,.004f,seal,Matte,5);
    aperture(1.09f,1.14f,.003f,rim,Metal,4);
    // Arc strips follow the rear dome, visible from a chase camera.
    for(float y:{.024f,.063f}){
        float r=std::sqrt(1-y*y/(.181f*.181f));
        float width=y<.05f?.017f:.005f;
        for(int k=0;k<14;++k){
            auto stripe=[&](float i){
                float a=(i-7)*.086f;
                return center+V(.176f*r*std::sin(a),y,-.183f*r*std::cos(a));
            };
            cylinder(stripe(float(k)),stripe(float(k+1)),width,red,8,Matte);
        }
    }
    box({0,1.718f,-.182f},{.088f,.034f,.016f},.007f,graphite);
    box({0,1.718f,-.192f},{.065f,.008f,.005f},.002f,cyan,Lamp);
    for(float s:{-1.f,1.f}){
        V pivot(s*.158f,1.742f,.014f);
        cylinder(pivot,pivot+X*(s*.034f),.067f,graphite,32);
        cylinder(pivot+X*(s*.033f),pivot+X*(s*.040f),.055f,ivory,32);
        cylinder(pivot+X*(s*.039f),pivot+X*(s*.044f),.032f,rim,24);
        cylinder(pivot+X*(s*.043f),pivot+X*(s*.046f),.022f,seal,16);
        box({s*.151f,1.831f,.042f},{.052f,.054f,.126f},.014f,ivory,Metal);
        box({s*.151f,1.831f,.105f},{.046f,.047f,.021f},.009f,graphite);
        cylinder({s*.151f,1.831f,.115f},{s*.151f,1.831f,.120f},.016f,white,20,Lamp);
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
    }
    cylinder({-.093f,1.633f,-.288f},{.093f,1.633f,-.288f},.014f,graphite,16);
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
    oval({0,1.01f,0},{.248f,.186f,.17f},ivory,36,19);
    cloth({0,.982f,0},{0,1.449f,0},.219f,.251f,-.028f,.79f,.93f,ivory,46,44);
    oval({0,1.392f,0},{.268f,.211f,.185f},white,40,21);
    // Neck seal with locking rings.
    cylinder({0,1.535f,0},{0,1.572f,0},.158f,graphite,48);
    cylinder({0,1.558f,0},{0,1.587f,0},.162f,rim,48);
    cylinder({0,1.576f,0},{0,1.59f,0},.159f,red,48);
    cylinder({0,1.588f,0},{0,1.626f,0},.135f,seal,48);
    cylinder({0,1.603f,0},{0,1.613f,0},.143f,rim,48);
    box({0,1.013f,0},{.475f,.076f,.33f},.032f,graphite,Fabric);
    box({0,1.013f,.171f},{.117f,.078f,.034f},.009f,rim,Metal);
    box({0,1.013f,.19f},{.087f,.048f,.011f},.005f,seal);
    box({0,1.013f,.197f},{.055f,.025f,.007f},.003f,red);
    box({0,1.36f,.159f},{.30f,.195f,.095f},.023f,graphite);
    box({0,1.36f,.183f},{.282f,.185f,.068f},.019f,white);
    box({0,1.385f,.218f},{.215f,.075f,.016f},.006f,seal);
    box({0,1.385f,.227f},{.192f,.048f,.006f},.002f,blue,Metal);
    for(int i=0;i<11;++i){
        float h=.016f+.008f*std::sin(1.45f*i);
        box({(i-5)*.015f,1.37f+h*.5f,.232f},{.008f,h,.005f},.002f,cyan,Lamp);
    }
    for(int k=-2;k<=2;++k)
        cylinder({k*.04f,1.307f,.213f},{k*.04f,1.307f,.234f},.012f,k==2?red:grey,16);
    for(float s:{-1.f,1.f}){
        // Clavicle straps and hose couplers.
        box({s*.173f,1.394f,.132f},{.049f,.223f,.07f},.014f,grey,Fabric);
        box({s*.173f,1.448f,.168f},{.054f,.068f,.019f},.005f,rim,Metal);
        box({s*.173f,1.448f,.180f},{.037f,.036f,.008f},.004f,seal);
        V port(.143f*s,1.112f,.108f);
        cylinder(port,port+.062f*Z,.049f,graphite,24);
        cylinder(port+.055f*Z,port+.068f*Z,.039f,s>0?red:blue,24);
        cylinder(port+.062f*Z,port+.079f*Z,.026f,rim,16);
        box({s*.11f,1.012f,.161f},{.067f,.092f,.043f},.01f,ivory);
        box({s*.11f,1.012f,.186f},{.018f,.080f,.013f},.004f,grey);
    }
}

void Suit::arm(float s){
    joint=s>0?ArmX:ArmNegX;
    V shoulder(.29f*s,1.48f,0),elbow(.34f*s,1.16f,0),wrist(.355f*s,.932f,.016f);
    oval(shoulder,{.115f,.113f,.12f},white,32,18);
    cloth(elbow-.016f*Y,shoulder,.073f,.101f,.006f,1.06f,s,white);
    V axis=glm::normalize(shoulder-elbow);
    V band=glm::mix(elbow,shoulder,.70f);
    cylinder(band-.027f*axis,band+.027f*axis,.11f,red,32,Fabric);
    cylinder(band-.049f*axis,band-.041f*axis,.106f,red,32,Fabric);
    V badge=shoulder+X*(s*.10f);
    cylinder(badge,badge+.018f*s*X,.056f,grey,32,Fabric);
    cylinder(badge+.017f*s*X,badge+.020f*s*X,.049f,blue,32,Fabric);
    cylinder(badge+.020f*s*X,badge+.022f*s*X,.027f,ivory,24,Fabric);
    cylinder(badge+V(.022f*s,.026f,-.029f),badge+V(.022f*s,-.023f,.029f),.006f,red,10,Fabric);
    oval(elbow,{.078f,.084f,.084f},graphite,24,14);
    for(int i=0;i<3;++i){
        V p=elbow+axis*(.017f+i*.019f);
        cylinder(p,p+.011f*axis,.084f,grey,24,Fabric);
    }
    joint=s>0?ForearmX:ForearmNegX;
    V forearm=glm::normalize(elbow-wrist);
    cloth(wrist,elbow,.058f,.08f,.011f,1.04f,s*3.f,ivory,36,28);
    oval(elbow+V(0,-.008f,-.055f),{.069f,.074f,.040f},grey,24,13);
    for(int i=0;i<2;++i){
        V p=elbow-forearm*(.054f+i*.017f);
        cylinder(p,p+.009f*forearm,.087f,white,24,Fabric);
    }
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

    V palm=wrist-.082f*Y;
    oval(palm,{.051f,.080f,.062f},white,24,15);
    oval(palm+V(-.027f*s,-.017f,0),{.029f,.065f,.056f},graphite,22,13);
    box(palm+V(.042f*s,-.007f,0),{.023f,.063f,.074f},.008f,grey);
    for(int k=0;k<4;++k){
        float len=k==0?.069f:k==2?.089f:.079f;
        V knuckle=palm+V(.015f*s,-.048f,(k-1.5f)*.027f);
        V mid=knuckle+V(-.010f*s,-.53f*len,.006f);
        V tip=mid+V(-.025f*s,-.43f*len,.003f);
        cylinder(knuckle,mid,.016f,white,14,Fabric);
        oval(mid,{.016f,.017f,.016f},grey,14,8);
        cylinder(mid,tip,.014f,ivory,14,Fabric);
        oval(tip,{.014f,.017f,.014f},graphite,14,8);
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
    cloth(knee,hip,.097f,.112f,.011f,1.12f,2*s,white,50,36);
    cylinder(hip-.094f*Y,hip-.065f*Y,.131f,red,36,Fabric);
    cylinder(hip-.118f*Y,hip-.109f*Y,.13f,red,36,Fabric);
    V cargo=hip+V(.111f*s,-.206f,.014f);
    box(cargo,{.075f,.176f,.163f},.024f,ivory,Fabric);
    box(cargo+V(.033f*s,.049f,0),{.031f,.069f,.167f},.011f,white,Fabric);
    for(float d:{-1.f,1.f}){
        box(cargo+V(.043f*s,-.028f,d*.045f),{.016f,.104f,.023f},.004f,grey);
        box(cargo+V(.053f*s,.014f,d*.045f),{.018f,.035f,.028f},.006f,graphite);
    }
    oval(knee,{.099f,.108f,.116f},graphite,30,16);
    for(int i=0;i<4;++i){
        V p=knee+Y*(i*.016f+.02f);
        cylinder(p,p+.009f*Y,.111f,grey,28,Fabric);
    }
    joint=s>0?ShinX:ShinNegX;
    cloth(ankle,knee,.092f,.095f,.012f,1.11f,4.3f*s,ivory,44,32);
    oval(knee+V(0,-.017f,.083f),{.095f,.118f,.068f},seal,28,16);
    oval(knee+V(0,-.013f,.106f),{.087f,.097f,.054f},grey,28,16,Matte);
    box(knee+V(0,-.01f,.145f),{.113f,.101f,.031f},.013f,white);
    for(int k=0;k<3;++k)
        box(knee+V(0,.016f-.025f*k,.161f),{.074f,.008f,.007f},.003f,grey);
    for(int i=0;i<3;++i){
        V p=knee-Y*(.076f+i*.018f);
        cylinder(p,p+.009f*Y,.113f,white,28,Fabric);
    }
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
    box(base+.097f*Y,{.188f,.08f,.326f},.031f,ivory);
    oval(ankle+V(0,-.006f,.036f),{.095f,.084f,.142f},ivory,28,16,Matte);
    box(ankle+V(0,-.022f,-.085f),{.164f,.095f,.074f},.027f,graphite);
    box(ankle+V(0,-.023f,-.121f),{.106f,.027f,.009f},.004f,grey);
    box(base+V(0,.084f,.135f),{.191f,.081f,.083f},.031f,graphite);
    for(int k=0;k<8;++k){
        V tread=base+V(0,.011f,-.145f+.041f*k);
        box(tread,{k==0 || k==7?.162f:.192f,.022f,.024f},.006f,graphite);
    }
    for(float d:{-1.f,1.f}){
        V clasp=ankle+V(d*.091f,-.005f,.051f);
        box(clasp,{.021f,.046f,.073f},.008f,grey,Metal);
        cylinder(clasp,clasp+X*(.015f*d),.013f,rim,12);
    }
}
}

Mesh Build(){
    Suit suit;
    suit.mesh.vertices.reserve(90000);
    suit.mesh.indices.reserve(390000);
    suit.helmet();
    suit.backpack();
    suit.torso();
    for(float sign:{-1.f,1.f}){
        suit.arm(sign);
        suit.leg(sign);
    }
    return std::move(suit.mesh);
}
}
