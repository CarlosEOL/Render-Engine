#pragma once

#include "AstronautMesh.h"
#include <algorithm>
#include <cmath>

namespace CrewGroom {

inline constexpr int Nodes=6;
enum class Bundle { Loose, Bob, Pony, Braid };
struct Guide {
    std::array<glm::vec3,Nodes> rest;
    glm::vec3 color;
    float width;
    Bundle bundle=Bundle::Loose;
};

// CrewFace bind space, +Z forward. Keep the roots under the opaque hair
// cap. The short side locks clear the headset and only the uncovered
// hairstyle has loose hair around the nape and the bun.
inline std::vector<Guide> Build(bool woman,bool helmet,unsigned cut=0){
    using V=glm::vec3;
    std::vector<Guide> guides;
    guides.reserve(helmet?56:88);
    const V tint=woman?V(.116f,.044f,.021f):V(.051f,.025f,.015f);
    // Contour landmarks from CrewFace in millimetres. Angle runs from the
    // forehead to the right temple, then round the back of the skull.
    auto contour=[&](float angle,float y,float lift){
        struct Row {float y,radius,front,back;};
        constexpr Row profile[]={
            {1655,46,101,-42},{1688,65.6f,101.8f,-75},{1718,72.4f,100.9f,-86},
            {1749,75,98,-92},{1776,76,104,-91},{1790,75,101,-89},
            {1805,72,95,-87},{1829,62,75,-77},{1845,45,54,-57},{1856,14,23,-22}
        };
        int k=1;
        while(k+1<int(std::size(profile)) && y>profile[k].y)++k;
        const Row a=profile[k-1],b=profile[k];
        float t=glm::clamp((y-a.y)/(b.y-a.y),0.f,1.f);
        float r=glm::mix(a.radius,b.radius,t)*(woman?.95f:1.f);
        float f=glm::mix(a.front,b.front,t),z=glm::mix(a.back,b.back,t);
        float x=std::sin(angle),d=std::cos(angle);
        float front=d;
        if(d>0){
            float h=(y-1739.f)/45.f;
            front*=1.f+.42f*std::exp(-h*h)*(std::sqrt(1.f+x*x)-1.f);
        }
        V n=glm::normalize(V(x,(y-1750.f)*.007f,d));
        return .001f*(V(x*r,y,.5f*(f+z+(f-z)*front))+lift*n);
    };
    auto add=[&](int count,float width,auto sample,Bundle bundle=Bundle::Loose){
        for(int i=0;i<count;++i){
            float a=float(i)/std::max(1,count-1),seed=float(guides.size())*2.39996f;
            float variation=std::sin(seed);
            Guide lock{};
            lock.color=tint*(1.f+.18f*variation+.09f*std::cos(2.7f*seed));
            lock.width=.001f*width*(1.f+.13f*variation);
            lock.bundle=bundle;
            for(int j=0;j<Nodes;++j)
                lock.rest[j]=sample(a,float(j)/(Nodes-1),variation);
            guides.push_back(lock);
        }
    };
    constexpr float pi=3.14159265f;

    if(cut==1 && woman){
        // Blunt-cut bob. Keep the cheek pieces clear of the eyebrows,
        // taper the fringe more sharply and tuck the back into the helmet.
        add(20,12.f,[&](float a,float t,float v){
            float angle=(a-.5f)*(1.25f+.58f*t)+.16f*(1-t)+.03f*v;
            return contour(angle,1835.f-58.f*t+3*v+6.f*angle*angle,
                           1.f+10.f*t+10.f*std::sin(pi*t));
        });
        for(float side:{1.f,-1.f}){
            add(helmet?9:34,20.f,[&](float a,float t,float v){
                const float sweep=.78f+a*(helmet?.65f:2.36f);
                const float endY=(helmet?1721.f:1660.f)+v*4.f+std::sin(4*a)*6.f;
                const float y=glm::mix(1834.f+5*v,endY,t);
                const float lift=1.f+(helmet?9.f:16.f)*t+(helmet?8.f:20.f)*std::sin(pi*t);
                auto p=contour(side*(sweep-.16f*(1-t)+.011f*v),std::max(y,1711.f),lift);
                p.y+=(std::min(y,1711.f)-1711.f)*.001f;
                return p;
            },Bundle::Bob);
        }
        return guides;
    }

    if(cut==2 && !woman){
        // Alternating curved locks form a tight, textured fringe with two
        // more rings of curls stepping up over the crown.
        auto curls=[&](int n,float spread,float base,float length,float lift){
            add(n,12.f,[&](float a,float t,float v){
                float angle=(2*a-1)*spread;
                float twist=1.72f*pi*t+v*1.1f;
                float y=base+v*6.f-(length+2.f*v)*t;
                float side=.064f*std::sin(twist)+.028f*v;
                return contour(angle+side,y,1.f+(lift+3.f*std::cos(twist))*std::sin(t*2.65f));
            });
        };
        curls(22,1.28f,1821.f,39.f,16.f);
        curls(helmet?18:32,helmet?1.3f:pi,1839.f,43.f,helmet?16.f:19.f);
        if(!helmet)curls(24,pi,1852.f,28.f,19.f);
        add(9,16.f,[&](float a,float t,float v){
            float k=t-.5f;
            return .001f*V((a-.5f)*80.f+6.f*std::sin(2*pi*t+v),
                           1839.f+(helmet?29.f:35.f)*std::sin(pi*t)+v*4.f,89.f*k);
        });
        return guides;
    }

    if(cut==1){
        // Deep side part. Comb the broad section diagonally across the
        // forehead and roll it up over the opposite temple.
        add(26,12.f,[&](float a,float t,float v){
            const float angle=glm::mix(-.68f-.22f*a,.66f+.82f*a,t);
            const float y=1804.f+34.f*a-20.f*std::sin(pi*t)+5.f*v-27.f*t*a;
            return contour(angle,y,-4.f+17.f*std::sin(pi*t)+9*t+v);
        });
        add(10,9.f,[&](float a,float t,float v){
            return contour(-.76f-.42f*a-.56f*t,1818.f+14*a-61.f*t+4*v,2.f+11.f*t);
        });
        if(helmet)return guides;
        add(16,13.f,[&](float a,float t,float v){
            const float z=52.f-109.f*a;
            float k=t-.41f;
            return .001f*V(-46.f+121.f*t,1878.f-183.f*k*k-.008f*z*z+v*3.f,z-7*t);
        });
        for(float side:{1.f,-1.f})add(12,12.f,[&](float a,float t,float v){
            return contour(side*(1.3f+1.45f*a+.4f*t),1823.f-96.f*t+6*v,2.f+8.f*std::sin(pi*t));
        });
        return guides;
    }

    if(cut==3 && woman){
        // Follow the centre part down each temple into a woven plait.
        // Under a helmet the two plaits sit above the headset.
        for(float side:{1.f,-1.f}){
            add(17,11.f,[&](float a,float t,float v){
                const float angle=side*(.025f+.08f*a+t*(1.52f+.31f*a)+.014f*v);
                const float y=1798.f+48*a-(43.f+30*a)*t-16.f*std::sin(t*pi)+v*3;
                return contour(angle,y,2.f+9.f*std::sin(pi*t)+5.f*t);
            });
            if(!helmet){
                add(14,14.f,[&](float a,float t,float v){
                    float angle=side*(3.12f-1.19f*t-.46f*a);
                    return contour(angle,1720.f+113.f*a+(27.f-86.f*a)*t+3.f*v,-2.f+14.f*t);
                });
            }
            add(1,helmet?16.f:29.f,[&](float,float t,float){
                if(helmet)return contour(side*(.29f+.95f*t),1812.f-55.f*t,4.f+18.f*std::sin(pi*t));
                return .001f*V(side*(59.f+26.f*t+17.f*std::sin(t*pi)),1781.f-168.f*t,
                               -47.f+64.f*t*t);
            },Bundle::Braid);
        }
        return guides;
    }

    if(cut==2 || cut==3){
        // Brushed away from the face. The exposed ponytail gathers into
        // a high tie, while the short cut fans back across the crown.
        add(30,10.f,[&](float a,float t,float v){
            float s=2*a-1.f;
            if(woman){
                // Start beneath the sloping hairline and draw the locks
                // together as they sweep over the crown to the tie.
                const float angle=glm::mix(.04f-.16f*s,helmet?1.48f:2.52f,t);
                const float spread=s*(1.f-.46f*t*t);
                const float x=53.f*spread+16.f*std::sin(pi*t);
                const float arc=std::sin(angle),height=1.f-.41f*spread*spread;
                const float y=1791.f+(82.f*arc-3.f)*height+v*1.7f;
                const float z=(107.f-35.f*spread*spread)*std::cos(angle)-v*1.5f;
                return .001f*V(x,y,z-12.f*(1.f-glm::smoothstep(0.f,.2f,t)));
            }
            float y0=1798.f-7*std::abs(s)+v*3.f;
            float angle=t*(helmet?1.33f:2.22f);
            float x=s*(52.f+16.f*std::sin(pi*t));
            float y=y0+85.f*std::sin(angle)-29.f*s*s*std::sin(angle);
            float z=(96.f-28.f*s*s)*std::cos(angle)-v*2.f;
            return .001f*V(x,y,z);
        });
        for(float side:{1.f,-1.f})add(helmet?8:16,11.f,[&](float a,float t,float v){
            float y=1750.f+79.f*a+4.f*v+(woman?44.f*(1.f-a):12.f)*t;
            float angle=side*(1.21f-.34f*a+(helmet?.48f:1.5f)*t);
            return contour(angle,y,-5.f+11.f*std::sin(pi*t)+9.f*t);
        });
        if(helmet)return guides;
        if(woman){
            add(14,14.f,[&](float a,float t,float v){
                float angle=pi+(a-.5f)*(2.52f-2.12f*t);
                return contour(angle,1694.f+122.f*t+6.f*v,2.f+17.f*t);
            });
            add(1,55.f,[&](float,float t,float){
                return .001f*V(12.f*t*t,1826.f+32.f*std::sin(t*pi)-155.f*t*t,
                               -60.f-123.f*std::sin(1.76f*t));
            },Bundle::Pony);
        }else add(19,14.f,[&](float a,float t,float v){
            float angle=pi+(a-.5f)*(3.1f-1.19f*t);
            return contour(angle,1841.f-132.f*t+6*v,1.f+12.f*std::sin(pi*t)+5*t);
        });
        return guides;
    }

    // Offset part and counter-sweep. Stagger the ends and lift the middle
    // of each curve so that the locks arch over the existing hairline.
    for(float side:{1.f,-1.f}){
        const bool wide=side>0;
        add(wide?16:9,wide?10.f:8.f,[&](float a,float t,float v){
            float arc=std::sin(3.141593f*t);
            float root=wide?-.59f+1.01f*a:-.61f-.51f*a;
            float end=wide?.10f+1.11f*a:-.54f-.77f*a;
            if(!woman && wide)end-=.24f*(1.f-a);
            float angle=glm::mix(root,end,t)+(.085f*side+.021f*v)*arc;
            float y0=1832.f-17.f*a+5.f*v;
            float y1=(woman?1777.f:1795.f)+(wide?10.f:-9.f)*a+7.f*v+4.f*std::sin(12.f*a);
            float lift=(woman?11.f:7.f)*arc+(woman?9.f:6.f)*t+1.f+v*arc;
            return contour(angle,glm::mix(y0,y1,t),lift);
        });
        // A couple of long face-framing wisps escape the tied hair.
        add(5,6.6f,[&](float a,float t,float v){
            float angle=(woman?.96f:1.04f)+.33f*a+.09f*t+(woman?.057f:.023f)*std::sin(5.8f*t+.45f*v);
            float y1=(woman?(helmet?1726.f:1664.f):1756.f)+23.f*a+8.f*v;
            float y=glm::mix(1808.f+7.f*v,y1,t);
            float lift=1.f+(woman?14.f:8.f)*t+6.f*std::sin(3.141593f*t);
            return contour(side*angle,y,lift);
        });
        if(helmet)continue;
        // Combed crown running rearward above the ear.
        add(6,11.f,[&](float a,float t,float v){
            float angle=side*(.62f+1.54f*a+(.99f-.47f*a)*t);
            float y=glm::mix(1847.f+3.f*v,1799.f-32.f*a+5.f*v,t);
            return contour(angle,y,2.f+6.f*t+7.f*std::sin(3.141593f*t));
        });
    }
    if(!helmet){
        // Round the silhouette above the apex with a sweep across the part.
        add(10,14.f,[&](float a,float t,float v){
            float s=2.f*a-1.f;
            float h=t-.436f;
            float x=(-50.f+114.f*t+5.f*v*t)*(1.f-.13f*s*s);
            float y=1868.f-145.f*h*h-12.f*s*s+1.6f*v;
            float z=39.f*s+4.f*std::sin(4.f*t+.26f*v);
            return .001f*V(x,y,z);
        });
        add(11,10.f,[&](float a,float t,float v){
            float s=2.f*a-1.f;
            if(!woman){
                float y=glm::mix(1778.f+6.f*v,1676.f+47.f*s*s+5.f*v,t);
                return contour(3.141593f+s*(1.34f-.13f*t),y,1.f+9.f*t);
            }
            // Follow the rear outline of the bun before falling towards
            // the neck. Leave room above the collar for head rotation.
            float arc=std::sin(3.141593f*t);
            float z=-125.f-(41.f-13.f*s*s)*std::sin(4.08f*t)+4.f*v;
            return .001f*V(s*(34.f+7.f*arc-14.f*t)+5.f*v*t+8.f*arc,
                            glm::mix(1810.f-15.f*s*s,1696.f+21.f*v,t),z);
        });
    }
    return guides;
}

// A single simulated centreline drives a gathered tail or the three
// interlaced sections of a braid. The woven strands follow a figure-eight
// in the normal plane, so they stay together when the head turns.
inline void Gather(const Guide& guide,const glm::vec3* p,std::vector<AstronautMesh::Vertex>& out){
    using V=glm::vec3;
    using Vertex=AstronautMesh::Vertex;
    const bool braid=guide.bundle==Bundle::Braid;
    const int sides=braid?8:32,steps=braid?44:20;
    constexpr float tau=6.28318531f;
    std::array<Vertex,32> prev[3]{};
    V across(1,0,0);
    for(int i=0;i<=steps;++i){
        const float t=float(i)/steps,at=t*(Nodes-1);
        const int j=std::min(int(at),Nodes-2);
        const V a=p[j],b=p[j+1];
        const V first=j?.5f*(b-p[j-1]):b-a;
        const V last=j+2<Nodes?.5f*(p[j+2]-a):b-a;
        float u=at-j;
        const V c=3.f*(b-a)-2.f*first-last,d=2.f*(a-b)+first+last;
        const V tip=a+u*(first+u*(c+u*d));
        const V tangent=glm::normalize(first+u*(2.f*c+3.f*u*d));
        const V up=glm::normalize(glm::cross(tangent,across));
        across=glm::cross(up,tangent);
        for(int strand=0;strand<(braid?3:1);++strand){
            const float angle=tau*(strand/3.f+2.15f*t);
            const float taper=1.f-(braid?.67f:.88f)*t*t*t;
            const V braidOffset=.3f*std::sin(angle)*across+.15f*std::sin(2.f*angle)*up;
            const V origin=braid?tip+guide.width*taper*braidOffset:tip;
            const bool band=braid?(i>=39 && i<=40):(i>=3 && i<=4);
            const float volume=braid?.201f:.47f+.112f*std::sin(tau*(t-.35f));
            const float radius=volume*guide.width*taper*(band?.88f:1.f);
            std::array<Vertex,32> ring;
            for(int k=0;k<sides;++k){
                const float theta=tau*k/sides;
                const V n=std::cos(theta)*across+std::sin(theta)*up;
                const float line=std::sin(theta*(braid?3.f:12.f)+t*4.f);
                const float brightness=1.f+.19f*line-.14f*strand;
                const V col=band?V(.24f,.12f,.042f):guide.color*brightness;
                ring[k]={origin+n*radius*(1+.068f*line),n,col,AstronautMesh::Head,8.f};
            }
            for(int k=0;k<sides && i;++k){
                int q=(k+1)%sides;
                auto& pat=prev[strand];
                out.insert(out.end(),{pat[k],pat[q],ring[k],ring[k],pat[q],ring[q]});
            }
            std::copy_n(ring.begin(),sides,prev[strand].begin());
        }
    }
}

// Expand each simulated centreline into a shaded core and two fine,
// independently tapered fibres. Transport a frame down the curve, keeping
// the ribbons fixed in head space when the camera circles the changing pod.
inline void Tessellate(const std::vector<Guide>& guides,const std::vector<glm::vec3>& simulated,
                       std::vector<AstronautMesh::Vertex>& triangles){
    using V=glm::vec3;
    using Vertex=AstronautMesh::Vertex;
    constexpr int steps=2*(Nodes-1);
    triangles.clear();
    if(simulated.size()!=guides.size()*Nodes)return;
    triangles.reserve(guides.size()*steps*3*6);
    auto unit=[](V v,V fallback){
        float squared=glm::dot(v,v);
        return squared>1.e-12f?v/std::sqrt(squared):fallback;
    };
    for(size_t i=0;i<guides.size();++i){
        const auto& guide=guides[i];
        const V* p=simulated.data()+i*Nodes;
        if(guide.bundle==Bundle::Pony || guide.bundle==Bundle::Braid){
            Gather(guide,p,triangles);
            continue;
        }
        std::array<V,steps+1> curve;
        for(int j=0;j<Nodes;++j){
            curve[2*j]=p[j];
            if(j)curve[2*j-1]=(9.f*(p[j-1]+p[j])-p[j>1?j-2:0]-p[j+1<Nodes?j+1:j])*.0625f;
        }
        V tangent=glm::normalize(guide.rest[1]-guide.rest[0]),side(0);
        Vertex previous[3][2];
        for(int j=0;j<=steps;++j){
            float t=float(j)/steps;
            tangent=unit(curve[j<steps?j+1:j]-curve[j?j-1:0],tangent);
            V radial=(curve[j]-V(0,1.75f,0))*V(1.67f,.87f,1.f);
            if(!j){
                V across=glm::cross(tangent,std::abs(tangent.x)<.9f?V(1,0,0):V(0,0,1));
                side=unit(glm::cross(tangent,radial),glm::normalize(across));
            }else{
                side=unit(side-tangent*glm::dot(side,tangent)+1.65f*glm::cross(tangent,radial),side);
            }
            V normal=unit(glm::cross(side,tangent),glm::normalize(radial));
            float width=guide.width*(1.f-(guide.bundle==Bundle::Bob?.24f:.96f)*t*t);
            for(int lane=0;lane<3;++lane){
                float s=lane==0?0.f:lane==1?-1.f:1.f;
                float half=width*(lane?.079f:.5f);
                float offset=s*guide.width*(.26f+.18f*t-.19f*t*t);
                V center=curve[j]+side*offset+(lane?.071f*width:0.f)*normal;
                V tint=guide.color*(.76f+.5f*t)*(lane==1?1.36f:lane==2?.74f:1.f);
                Vertex left{center-side*half,unit(normal-.46f*side,normal),tint,AstronautMesh::Head,8.f};
                Vertex right{center+side*half,unit(normal+.46f*side,normal),tint,AstronautMesh::Head,8.f};
                auto& pair=previous[lane];
                if(j)triangles.insert(triangles.end(),{pair[0],pair[1],left,left,pair[1],right});
                pair[0]=left;
                pair[1]=right;
            }
        }
    }
}

}
