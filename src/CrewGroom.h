#pragma once

#include "AstronautMesh.h"
#include "CrewStyles.h"
#include <algorithm>
#include <cmath>

namespace CrewGroom {

inline constexpr int Nodes=6;
enum class Bundle { Loose, Bob, Hem, Pony, Braid, Lace, Knot, Undercoat, Curl, Puff, Fringe, Cascade, Lining };
inline glm::vec3 PuffCenter(float side){return glm::vec3(.077f*side,1.838f,-.051f);}
inline constexpr glm::vec3 PuffRadius(.049f,.052f,.046f);
struct Guide {
    std::array<glm::vec3,Nodes> rest;
    glm::vec3 color;
    float width;
    Bundle bundle=Bundle::Loose;
};

// Work in millimetres on an ellipsoid fitted to the cranium. The locks
// travel along its surface from a hairline, part or crown. All their roots
// start below the scalp. Only the loose tips have room to leave the head.
inline std::vector<Guide> Build(bool woman,bool helmet,unsigned cut=0){
    using V=glm::vec3;
    constexpr float pi=3.14159265f;
    std::vector<Guide> guides;
    guides.reserve(helmet?80:216);
    const V tint=woman?V(.116f,.044f,.021f):V(.051f,.025f,.015f);
    auto add=[&](int count,float width,auto sample,Bundle bundle=Bundle::Loose){
        for(int i=0;i<count;++i){
            const float seed=float(guides.size())*2.39996f;
            const float v=std::sin(seed),shade=std::cos(2.7f*seed);
            const float a=(i+.5f+.19f*shade)/count;
            Guide lock{};
            lock.color=tint*(1.f+.12f*v+.065f*shade)*V(1.f+.045f*shade,1.f,1.f-.08f*v);
            lock.width=.001f*width*(1.f+.09f*v);
            lock.bundle=bundle;
            for(int j=0;j<Nodes;++j)lock.rest[j]=sample(a,float(j)/(Nodes-1),v);
            guides.push_back(lock);
        }
    };
    auto ring=[](float a,float y){
        float h=(y-1756.f)/109.f,r=std::sqrt(std::max(0.f,1-h*h));
        return V(std::sin(a)*r,h,std::cos(a)*r);
    };
    auto hairline=[&](float a){
        return 1000.f*CrewStyles::Hairline(woman,std::sin(a),std::cos(a));
    };
    auto scalp=[&](V d,float lift){
        d=glm::normalize(d);
        const V base=V(0,1756,5)+d*V(woman?77.f:81.f,109.f,103.f);
        return .001f*(base+glm::normalize(d*V(1.3f,.94f,1.f))*lift);
    };
    auto arc=[](float t){return std::sin(pi*t);};
    auto part=[&](float side,float angle,float depth,float a,float t,float v){
        const float lat=(1.f-a)*1.04f-.55f*a+.022f*v;
        const V root(std::sin(angle)*std::sin(lat)-.064f*side,std::cos(lat),std::cos(angle)*std::sin(lat));
        const float sweep=side*(.92f+a*1.85f+.034f*v);
        const float y=hairline(sweep)+9.f+11.f*std::sin(a*pi)+4.f*v;
        V d=glm::mix(root,ring(sweep,y),t);
        d.y-=(depth+.033f*v)*arc(t)*std::pow(1.f-a,2.f);
        d.z+=arc(t)*(.11f+.045f*v);
        const float volume=helmet?7.f:7.f+9.f*std::sin(3.5f*a)+1.1f*std::sin(19.f*a);
        const float lift=volume+1.2f*v-1.2f*std::cos(20.f*a+3.f*t);
        return scalp(d,-7.f+8.f*t+arc(t)*lift);
    };
    auto wisps=[&](float side,float length){
        add(6,4.1f,[&](float a,float t,float v){
            float y=1815.f-(length-37.f*a+12.f*v)*t;
            float angle=side*(.88f+.38f*a+.119f*std::sin(6.4f*t+.54f*v)+.18f*t);
            auto p=scalp(ring(angle,std::max(y,1714.f)),-5.f+12.f*t+8.f*arc(t));
            p.y+=.001f*std::min(0.f,y-1714.f);
            return p;
        });
    };
    if(cut>=8 && cut<=10){
        const bool cascade=cut==8,tied=cut==9;
        const float split=cascade?.53f:tied?.31f:-.09f;
        // A deep side part feeds the long forward wave. Several guides
        // share each arc to form broad sections with fine separated tips.
        for(float side:{-1.f,1.f}){
            const bool broad=side<0;
            add(helmet?16:27,17.f,[&](float a,float t,float v){
                const float az=side*(1.02f+2.15f*a);
                if(tied){
                    const V start=ring(az,hairline(az)+4.f*v);
                    const V end=ring(side*3.04f,woman?1827.f:1742.f);
                    auto d=glm::mix(start,end,t);
                    d.y+=arc(t)*(.34f-.48f*a);
                    return scalp(d,-6.f+9.f*t+(10.f+2.f*v)*arc(t));
                }
                auto p=part(side,split,broad?.23f:.12f,a,t,v);
                if(!helmet)p.x+=side*(woman?.012f:.007f)*arc(t);
                return p;
            },Bundle::Undercoat);
            const int groups=broad && (cascade || tied)?4:3;
            for(int section=0;section<groups;++section){
                const float layer=float(section)/(groups-1);
                add(helmet?2:5,helmet?11.f:15.f,[&](float a,float t,float v){
                    const float start=split+side*(.025f+.078f*a);
                    const float end=side*(.79f+.48f*layer+.15f*a);
                    const float sweep=t*(1.48f-.48f*t);
                    const float az=glm::mix(start,end,sweep)+side*.072f*std::sin(5.4f*t+.21f*v);
                    const float dip=tied?21.f:cascade && broad?73.f:woman?49.f:36.f;
                    const float tip=1808.f-dip+32.f*layer+8.f*a+4.f*v;
                    const float y=glm::mix(1823.f+31.f*layer+7.f*a,helmet?1790.f:tip,t)+
                                  (17.f+1.8f*v)*arc(t);
                    const float lift=helmet?8.f:16.f+4.f*std::sin(pi*a)+3.f*layer;
                    auto p=scalp(ring(az,std::min(1864.f,y)),
                                 -6.f+(helmet?5.f:17.f)*t+lift*arc(t));
                    if(!helmet)p.x+=side*(cascade?.013f:.019f)*t*t*t;
                    return p;
                },Bundle::Fringe);
            }
            if(helmet)continue;
            if(tied){
                add(5,8.f,[&](float a,float t,float v){
                    const float az=side*(.90f+.37f*a+.11f*std::sin(7*t+.24f*v));
                    const float y=1829.f-(97.f-33.f*a+4.f*v)*t;
                    return scalp(ring(az,y),-5.f+18.f*t+10.f*arc(t));
                },Bundle::Fringe);
                continue;
            }
            if(cascade && woman){
                auto sweep=[&](float a,float t,float v,bool lining){
                    const float angle=.99f+2.20f*a;
                    const float wave=std::sin(3.f*pi*t+1.1f*a+.11f*v);
                    const float fall=glm::smoothstep(.24f,.79f,t);
                    const float turn=glm::smoothstep(.73f,1.f,t);
                    const float tip=1581.f+26.f*a+8.f*side+7.f*std::sin(a*13.f)+4.f*v;
                    const float y=glm::mix(1859.f-6.f*a,tip,glm::smoothstep(0.f,.88f,t))+
                                  turn*(27.f+5.f*v)+(lining?8.f*fall:0.f);
                    const float az=side*(angle-.32f*(1.f-t)+.14f*wave);
                    const float lift=-7.f+18.f*arc(t)+t*(lining?19.f:26.f)+
                                     fall*(10.f*wave+23.f*turn);
                    auto p=scalp(ring(az,std::max(y,1726.f)),lift);
                    p.y+=.001f*std::min(y-1726.f,0.f);
                    p.z+=fall*(.061f-.084f*glm::smoothstep(0.f,.47f,a)-.019f*turn);
                    return p;
                };
                add(17,32.f,[&](float a,float t,float v){return sweep(a,t,v,true);},Bundle::Lining);
                add(25,23.f,[&](float a,float t,float v){return sweep(a,t,v,false);},Bundle::Cascade);
            }else{
                // Lift individual tips away from the ear and turn them
                // back up, with successively shorter tiers at the nape.
                for(int tier=0;tier<2;++tier)add(19,17.f,[&](float a,float t,float v){
                    const float az=side*(1.03f+2.18f*a-.44f*(1.f-t)+.11f*std::sin(6.f*t+v));
                    const float end=hairline(az)+(woman?-19.f:2.f)+tier*32.f+8.f*v;
                    const float flick=glm::smoothstep(.71f,1.f,t);
                    const float y=glm::mix(1848.f+tier*8.f+4.f*v,end,t)+flick*(woman?24.f:11.f);
                    auto p=scalp(ring(az,y),-6.f+9.f*t+14.f*arc(t)+flick*(woman?24.f:10.f));
                    p.z-=flick*(woman?.019f:.008f)*std::sin(pi*a);
                    return p;
                });
            }
        }
        if(tied && !helmet){
            if(woman){
                // The swept binding leaves a raised loop at the crown
                // before the three woven sections fall behind the neck.
                add(19,15.f,[&](float a,float t,float v){
                    const float az=2*pi*a+1.24f*t;
                    const float r=31.f*arc(t)+6.f+2.f*v;
                    return .001f*V(r*std::cos(az),1823.f+r*std::sin(az)+13.f*t,-52.f-89.f*t);
                },Bundle::Curl);
            }
            add(1,woman?51.f:37.f,[&](float,float t,float){
                const float descent=t*t*(1.59f-.59f*t);
                return .001f*V(9.f*std::sin(7.f*t),woman?1821.f+22.f*arc(t)-341.f*descent:
                                                              1751.f-95.f*descent,
                               woman?-63.f-104.f*std::sin(2.17f*t):-78.f-48.f*std::sin(2.03f*t));
            },Bundle::Braid);
        }
        return guides;
    }
    if(cut==4){
        // Stagger the starts of the coils in latitude bands. The shorter
        // version grades down at the temples, the halo wraps to the nape.
        const int rows=helmet?3:woman?7:5;
        for(int row=0;row<rows;++row){
            const float f=(row+.5f)/rows;
            add(8+row*(woman?4:5),helmet?12.f:woman?22.f:18.f,[&](float a,float t,float v){
                const float az=2.f*pi*a+row*2.39996f;
                const float limit=std::acos(std::clamp((hairline(az)-1756.f)/109.f,-1.f,1.f));
                const float extent=helmet?1.f:woman?limit:std::min(limit,1.52f);
                const float angle=extent*f+.04f*v;
                const V radial(std::sin(angle)*std::sin(az),std::cos(angle),std::sin(angle)*std::cos(az));
                const V right(std::cos(az),0,-std::sin(az)),down=glm::cross(right,radial);
                const float phase=2.43f*pi*t+1.9f*v;
                const float loft=helmet?9.f:woman?34.f+5.f*std::sin(4.f*az+row):30.f-23.f*f*f;
                const float radius=(helmet?.065f:.135f)*(.4f+.6f*arc(t));
                const V roll=right*std::cos(phase)+down*std::sin(phase);
                const V d=radial+.23f*(t-.42f)*down+radius*roll;
                return scalp(d,-5.f+arc(t)*(loft+1.8f*v)+t*(helmet?4.f:loft*.40f));
            },Bundle::Curl);
        }
        return guides;
    }
    if(cut==5){
        // The crown uses two wrapped plaits per side. Cornrows fan from
        // the brow to separate anchors at the nape, over a combed base.
        for(float side:{-1.f,1.f}){
            add(helmet?13:24,16.f,[&](float a,float t,float v){
                return part(side,0,.08f,a,t,v);
            },Bundle::Undercoat);
            if(woman){
                for(int band=0;band<2;++band)add(1,helmet?10.f:20.f,[&](float,float t,float){
                    const float angle=side*(pi*t-.016f);
                    const float y=1814.f+band*20.f-(74.f-16.f*band)*t+9.f*std::cos(2.f*pi*t);
                    return scalp(ring(angle,y),-4.f+(helmet?7.f:14.f)*arc(t));
                },Bundle::Lace);
                if(!helmet)wisps(side,95.f);
            }else{
                for(int row=0;row<4;++row)add(1,helmet?9.f:13.f,[&](float,float t,float){
                    const float spread=(row+.5f)*.255f;
                    const V start=ring(side*spread,hairline(spread)+6.f);
                    const V end=ring(side*(pi-.82f*spread),1691.f+51.f*spread);
                    const V crest(side*1.32f*spread,1.68f-.78f*spread,.15f);
                    const V d=glm::mix(glm::mix(start,crest,t),glm::mix(crest,end,t),t);
                    return scalp(d,-4.f+(helmet?8.f:13.f)*arc(t));
                },Bundle::Lace);
            }
        }
        return guides;
    }
    if(cut==6){
        // A centre part opens in two curtains. Sweep the longer layers
        // outside the collar before curling them over the shoulders.
        for(float side:{1.f,-1.f}){
            add(helmet?17:28,16.f,[&](float a,float t,float v){
                auto p=part(side,.035f,.29f,a,t,v);
                p.x+=side*arc(t)*(helmet?.001f:.007f);
                return p;
            });
            if(helmet)continue;
            add(7,10.f,[&](float a,float t,float v){
                const float sweep=side*(.10f+.82f*a);
                const float az=sweep*(.42f+.58f*t)-side*.165f*arc(t)+.02f*v;
                const float brow=1778.f-18.f*a+7.f*v+4.f*side;
                return scalp(ring(az,glm::mix(1844.f+7.f*v,brow,t)),
                             -7.f+17.f*t+(13.f+2.f*v)*arc(t));
            },Bundle::Fringe);
            auto wave=[&](float a,float t,float v,bool lining){
                const float az=.94f+2.24f*a;
                const float s=std::sin(10.6f*t+2.4f*a+.24f*v);
                const float angle=side*(az-.42f*(1.f-t)+.105f*s);
                const float end=woman?1535.f+48.f*std::cos(3.6f*a)+12.f*v:
                                       1728.f+39.f*std::cos(a*pi)+7.f*v;
                const float y=glm::mix(1857.f-9.f*a,end+(lining?16.f:0.f),t*(.37f+.63f*t));
                const float fall=glm::smoothstep(0.f,118.f,1716.f-y);
                auto p=scalp(ring(angle,std::max(y,1716.f)),
                             -7.f+(lining?16.f:22.f)*t+16.f*arc(t)+s*6.f*t);
                p.y+=.001f*std::min(y-1716.f,0.f);
                p.x+=side*fall*(.017f+.006f*s)*std::sin(az);
                p.z+=fall*(.105f-.174f*glm::smoothstep(.02f,.48f,a)+.008f*s);
                return p;
            };
            if(woman)add(19,29.f,[&](float a,float t,float v){return wave(a,t,v,true);},Bundle::Hem);
            add(woman?35:24,19.f,[&](float a,float t,float v){return wave(a,t,v,false);},Bundle::Bob);
        }
        return guides;
    }
    if(cut==7){
        for(float side:{-1.f,1.f}){
            add(helmet?18:36,14.f,[&](float a,float t,float v){
                const float az=side*a*pi;
                const V start=ring(az,hairline(az)+3.f*v);
                const V end=woman?V(.81f*side,.88f,-.59f):V(.04f*side,1.f,1.1f-2.4f*a);
                return scalp(glm::mix(start,end,t),-5.f+6.f*t+arc(t)*(9.f+1.3f*v));
            },Bundle::Undercoat);
            if(helmet)continue;
            if(woman){
                wisps(side,87.f);
                for(int row=0;row<2;++row)add(24,18.f,[&](float a,float t,float v){
                    const float az=2.f*pi*a+1.9f*t+.13f*std::sin(8.f*t+v);
                    const float theta=(pi-.20f)*t;
                    const V outward(side*.72f,.60f,-.35f);
                    const V right=glm::normalize(glm::cross(outward,V(0,1,0)));
                    const V up=glm::cross(right,outward);
                    const V n=std::sin(theta)*(right*std::cos(az)+up*std::sin(az))-outward*std::cos(theta);
                    return PuffCenter(side)+PuffRadius*n*(.94f+.09f*row+.05f*std::sin(13.f*t+8.f*a+v));
                },Bundle::Puff);
            }else{
                add(35,16.f,[&](float a,float t,float v){
                    const float angle=1.13f-2.95f*a;
                    const float x=side*(.48f-.44f*t+.15f*arc(t)+.05f*v);
                    const V d(x,std::cos(angle-.42f*t),std::sin(angle-.42f*t));
                    const float volume=36.f-17.f*a+5.f*v;
                    return scalp(d,-6.f+volume*(.83f*t+.57f*arc(t)));
                });
            }
        }
        return guides;
    }
    const bool bob=woman && cut==1,pony=woman && cut==2;
    const bool plaits=woman && cut==3,curls=!woman && cut==2;
    const bool brushed=pony || (!woman && cut==3);
    if(!helmet && !bob){
        // Side panels follow the temples and wrap around the ear. The
        // lower edge feeds the tie, or tapers over the short back and sides.
        for(float side:{1.f,-1.f})add(23,15.f,[&](float a,float t,float v){
            const float start=side*(1.04f+2.13f*a),y=hairline(start)+7.f;
            V d;
            if(woman){
                const float end=plaits?side*2.36f:side*3.02f;
                d=glm::mix(ring(start,y),ring(end,plaits?1759.f+6.f*v:pony?1829.f:1786.f),t);
                d.y+=.145f*arc(t)*std::cos(2.6f*a);
            }else{
                const float angle=start-side*(.28f+.11f*a)*(1.f-t);
                d=ring(angle,glm::mix(1842.f+5.f*v,y+4.f*v,t));
            }
            return scalp(d,-6.f+2.f*t+arc(t)*(8.f+1.2f*v));
        },Bundle::Undercoat);
        if(!brushed && !plaits)add(21,19.f,[&](float a,float t,float v){
            const float angle=pi+(2*a-1.f)*1.39f-.35f*(1.f-t);
            const V d=ring(angle,glm::mix(1863.f+v,hairline(angle)+15.f+8.f*v,t*t));
            return scalp(d,-5.f+6.f*t+arc(t)*(12.f+v));
        },Bundle::Undercoat);
        if(plaits)for(float side:{1.f,-1.f})add(23,14.f,[&](float a,float t,float v){
            const V start=ring(side*(pi+.093f+.026f*v),1685.f+174.f*a);
            auto d=glm::mix(start,ring(side*2.19f,1742.f+17.f*a),t);
            d.y+=.064f*arc(t)*std::sin(5.f*a);
            return scalp(d,-5.f+10.f*t+(9.f+v)*arc(t));
        },Bundle::Undercoat);
    }
    if(bob && !helmet){
        // Graduate the cut from longer face-framing pieces to a lifted
        // nape. An inner layer keeps a full hem as the finer ends swing.
        for(float side:{1.f,-1.f}){
            auto drape=[&](float a,float t,float v,bool inner){
                const float az=.86f+2.36f*a;
                const float hem=1591.f+61.f*glm::smoothstep(.02f,.95f,a)+8.f*std::sin(12*a+side)+4.f*side;
                const float y=glm::mix(1859.f-10.f*a,hem+(inner?17.f+8.f*v:12.f*v),t*(.40f+.60f*t));
                const float wave=std::sin(7.5f*t+9*a+.35f*v);
                const float angle=side*(az-.31f*(1.f-t)+.129f*wave+.039f*t*v);
                V d=ring(angle,std::max(y,1711.f));
                const float swing=glm::smoothstep(.81f,1.f,t);
                const float lift=-9.f+23.f*t+(18.f+2.f*v)*arc(t)+4.f*wave*t;
                auto p=scalp(d,lift-(inner?6.f*t:0.f));
                p.y+=.001f*std::min(0.f,y-1711.f);
                p.x*=1.f-swing*(.14f-.075f*v);
                p.z+=swing*(.019f+.006f*v-.014f*std::sin(pi*a));
                return p;
            };
            add(22,28.f,[&](float a,float t,float v){return drape(a,t,v,true);},Bundle::Hem);
            add(35,16.f,[&](float a,float t,float v){return drape(a,t,v,false);},Bundle::Bob);
            add(27,16.f,[&](float a,float t,float v){
                auto p=part(side,-.34f,side>0?.23f:.14f,a,t,v);
                p.x+=side*.011f*arc(t);
                return p;
            });
            // Carry the part over the forehead into the layers at the cheek.
            add(10,9.f,[&](float a,float t,float v){
                const float az=side*(.75f+.43f*a+.055f*v);
                const float s=glm::smoothstep(0.f,.57f,t);
                const float y=glm::mix(1815.f+36.f*a,1606.f+14.f*v+27.f*a,t*t);
                const float angle=glm::mix(-.33f,az,s)+side*.13f*std::sin(7*t);
                auto p=scalp(ring(angle,std::max(1710.f,y)),-10.f+22.f*s+13.f*arc(t)+2.f*v);
                p.y+=.001f*std::min(0.f,y-1710.f);
                p.x*=1.f-.13f*glm::smoothstep(.84f,1.f,t);
                return p;
            },Bundle::Bob);
        }
        add(15,19.f,[&](float a,float t,float v){
            const float y=glm::mix(1864.f,1723.f+17.f*v,t*t);
            return scalp(ring(pi+(a-.5f)*2.14f+.12f*std::sin(6.f*t),y),-4.f+16.f*t+14.f*arc(t));
        },Bundle::Undercoat);
    }else if(bob){
        for(float side:{1.f,-1.f}){
            add(10,22.f,[&](float a,float t,float v){
                const float angle=side*(.86f+a*.62f);
                const float y=glm::mix(1850.f+4*v,1731.f,t*t*.54f+t*.46f);
                const float wave=.068f*std::sin(7.f*t+9*a+.41f*v);
                return scalp(ring(angle-side*.45f*(1-t)+wave,y),-5.f+9.f*t+10.f*arc(t));
            },Bundle::Bob);
            add(19,16.f,[&](float a,float t,float v){
                return part(side,-.34f,side>0?.24f:.15f,a,t,v);
            });
        }
    }else if(curls){
        // Place rolls in overlapping waves. Vary pitch, height and falling
        // direction across neighbouring locks to break up the row pattern.
        if(!helmet)add(19,21.f,[&](float a,float t,float v){
            const float angle=(a*2-1)*1.96f+.07f*v;
            const float y=glm::mix(1862.f+1.8f*v,1798.f+6.f*v,t*t);
            return scalp(ring(angle,y),-4.f+4.f*t+8.f*arc(t));
        },Bundle::Undercoat);
        for(int row=0;row<(helmet?2:4);++row){
            add(row?25:23,helmet?13.f:14.5f,[&](float a,float t,float v){
                const float az=(a*2.f-1.f)*(row?pi:1.56f)+row*.127f;
                const float wave=std::sin(4.f*az+1.21f*row);
                const float phase=.72f*v+.52f*wave;
                const float twist=(1.54f+.12f*wave)*pi*t+phase;
                const float radius=1.023f-.223f*row+(.39f+.077f*wave)*(t-.65f)
                    +.052f*v-.091f*std::cos(twist)+.046f*wave;
                const float roll=.078f*std::sin(twist)+.04f*v+(.15f+.115f*wave)*t;
                const float angle=az+roll/std::max(.35f,radius);
                V d(std::sin(radius)*std::sin(angle),std::cos(radius),std::sin(radius)*std::cos(angle));
                const float loft=helmet?9.f:13.5f+2.6f*std::sin(7.f*az+row)+1.3f*wave;
                return scalp(d,-5.f+3.f*t+arc(t)*(loft+std::cos(twist)+1.3f*v));
            },Bundle::Curl);
        }
    }else if(brushed){
        // Sweep a continuous fan of locks from the widow's peak all the
        // way around to the temples. Vary the lift in groups along the crest.
        add(helmet?42:65,12.f,[&](float a,float t,float v){
            const float s=2*a-1,angle=s*1.24f;
            const float y=hairline(angle)-(pony?4.f:2.f)+v*2.6f;
            const float depth=helmet?.66f:1.f,u=t*depth;
            const V start=ring(angle,y),end=ring(pi-.74f*s,pony?1827.f:1762.f);
            const V control(s*1.06f+(pony?.12f:.38f),1.3f-.60f*s*s,.47f);
            V d=glm::mix(glm::mix(start,control,u),glm::mix(control,end,u),u);
            d.x+=arc(u)*(.056f*std::sin(7*s+4*t)+.017f*v);
            const float height=(pony?11.f:18.f)*(1.f-.63f*s*s)+2.3f*std::sin(11*s)+1.7f*v;
            // Keep the crest close to the hairline at first. Lifting a
            // whole row at one height leaves a ledge across the brow.
            const float lay=glm::smoothstep(.01f,.34f+.065f*v,u);
            return scalp(d,-4.f+5.f*t+arc(t)*height*(.31f+.69f*lay));
        });
        if(!helmet && !woman)add(20,14.f,[&](float a,float t,float v){
            const float s=2.f*a-1.f,angle=pi+.75f*s;
            auto d=ring(angle-.13f*arc(t),glm::mix(1861.f+v,1716.f+15.f*v,t*t));
            return scalp(d,-7.f+5.f*t+arc(t)*(8.f+2.f*v));
        },Bundle::Undercoat);
        if(pony && !helmet){
            for(float side:{1.f,-1.f})wisps(side,93.f);
            add(1,57.f,[&](float,float t,float){
                return .001f*V(15.f*std::sin(6.5f*t),1818.f+42.f*arc(t)-102.f*t*t-231.f*t,
                               -48.f-137.f*std::sin(2.09f*t)-13.f*std::sin(5.5f*t));
            },Bundle::Pony);
        }
    }else if(!woman && cut==0){
        // Layer the crop forward and off to one side, leaving gaps
        // between the longer bangs and shorter pieces at the temples.
        for(int row=0;row<(helmet?1:2);++row)add(38,14.f,[&](float a,float t,float v){
            const float s=a*2.f-1.f;
            const float angle=s*1.26f+.055f*v;
            const float end=hairline(angle)-1.f-6.f*std::cos(8.f*s)+5.f*v;
            const V start=ring(angle-.38f,1846.f+v*5.f);
            const V root(start.x,start.y,start.z-.73f*row);
            const V tip=ring(angle,end+19.f*row);
            V d=glm::mix(root,tip,t);
            d.x-=.192f*arc(t);
            d.y-=.12f*arc(t);
            return scalp(d,-7.f+10.f*t+arc(t)*(12.f+2.f*v-5.f*s*s));
        });
    }else{
        for(float side:{1.f,-1.f}){
            const float angle=plaits?0.f:cut==1?-.66f:-.38f;
            const float dip=plaits?.105f:cut==1?.195f:.12f;
            add(helmet?19:(side>0?34:24),15.f,[&](float a,float t,float v){
                return part(side,angle,side>0?dip:.045f,a,t,v);
            });
            if(helmet)continue;
            if(!woman)add(9,10.f,[&](float a,float t,float v){
                const float angle=side*(.89f+a*.46f-.56f*(1.f-t));
                auto d=ring(angle,glm::mix(1820.f+8.f*v,1786.f-27.f*a,t));
                return scalp(d,-5.f+3.f*t+arc(t)*8.f);
            },Bundle::Undercoat);
            if(woman)wisps(side,plaits?90.f:136.f);
            if(plaits){
                add(1,16.f,[&](float,float t,float v){
                    auto p=part(side,.0f,.143f,.20f,t,v);
                    p.z+=.0025f*arc(t);
                    return p;
                },Bundle::Lace);
                add(1,33.f,[&](float,float t,float){
                    return .001f*V(side*(56.f+23.f*t+39.f*arc(t)),1766.f-293.f*t+8.f*side*t,
                                   -57.f+200.f*glm::smoothstep(.035f,.82f,t));
                },Bundle::Braid);
            }
        }
        if(woman && !helmet && !plaits){
            // Wrap the knot in a spiralling fan of loose, darker locks.
            add(31,19.f,[&](float a,float t,float v){
                const float az=2*pi*a+1.38f*t;
                const float angle=t*2.52f+.62f+.052f*v;
                const V d(std::cos(az)*std::sin(angle),std::sin(az)*std::sin(angle),std::cos(angle));
                return .001f*(V(0,1772,-107)+d*V(57.f,56.f,51.f));
            },Bundle::Knot);
        }
    }
    // A few narrow strands carry the sweep across the part and soften
    // the silhouette over the temples.
    if(!helmet && !brushed && !curls && (woman || cut!=0)){
        const float origin=plaits?0.f:woman?-.34f:-.66f;
        add(12,5.6f,[&](float a,float t,float v){
            auto p=part(1.f,origin,plaits?.103f:bob?.20f:woman?.14f:.23f,a*.34f,t,v);
            p.y-=.0018f*arc(t);
            p.z+=.0035f*arc(t);
            return p;
        });
    }
    return guides;
}

// Follow the animated centreline with one transported frame. The ribbon
// tie, woven crossings and ends therefore keep their registration in motion.
inline void Gather(const Guide& guide,const glm::vec3* p,std::vector<AstronautMesh::Vertex>& out,
                   bool reduced=false,float wetness=0){
    using V=glm::vec3;
    using Vertex=AstronautMesh::Vertex;
    const bool pony=guide.bundle==Bundle::Pony,lace=guide.bundle==Bundle::Lace;
    const int steps=reduced?(pony?12:lace?16:24):(pony?30:lace?36:48);
    constexpr float tau=6.28318531f;
    const int sides=reduced?5:8;
    using Ring=std::array<Vertex,8>;
    Ring prev[4];
    const int fibers=reduced?12:64;
    std::array<Vertex,64> tail;
    auto connect=[&](int strand,const Ring& ring,bool first){
        auto& last=prev[strand];
        if(!first)for(int k=0;k<sides;++k){
            const int q=(k+1)%sides;
            out.insert(out.end(),{last[k],last[q],ring[k],ring[k],last[q],ring[q]});
        }
        std::copy_n(ring.begin(),sides,last.begin());
    };
    V across(1,0,0);
    const int tie=pony?(reduced?2:5):steps-(reduced?4:8);
    const float width=guide.width;
    for(int i=0;i<=steps;++i){
        const float t=float(i)/steps,at=t*(Nodes-1);
        const int j=std::min(int(at),Nodes-2);
        const V a=p[j],b=p[j+1];
        const V first=j?.5f*(b-p[j-1]):b-a;
        const V last=j+2<Nodes?.5f*(p[j+2]-a):b-a;
        const float u=at-j;
        const V c=3.f*(b-a)-2.f*first-last,d=2.f*(a-b)+first+last;
        const V tip=a+u*(first+u*(c+u*d));
        const V derivative=first+u*(2.f*c+3.f*u*d);
        const V tangent=glm::normalize(derivative);
        const V up=glm::normalize(glm::cross(tangent,across));
        across=glm::cross(up,tangent);
        const float pinch=glm::smoothstep(1.f,3.7f,std::abs(i-tie-.5f));
        if(!lace && (i==tie || i==tie+1)){
            Ring ring;
            for(int k=0;k<sides;++k){
                const float theta=tau*k/sides;
                const V n=std::cos(theta)*across+std::sin(theta)*up;
                ring[k]={tip+n*width*(pony?.32f:.27f),n,V(.24f,.12f,.042f),AstronautMesh::Head,8.f};
            }
            connect(3,ring,i==tie);
        }
        if(pony){
            // One continuous contour, modulated by smaller locks. Length
            // varies around the hem but adjacent locks cannot pull apart.
            std::array<Vertex,64> ring;
            const float loose=glm::smoothstep(.18f,.75f,t);
            const float fan=(.52f+.48f*pinch)*(.80f+.20f*loose);
            const float fall=glm::smoothstep(.57f,1.f,t);
            for(int k=0;k<fibers;++k){
                const float phase=tau*k/fibers;
                const float angle=phase+t*1.09f+.21f*std::sin(phase*2.f+5.f*t);
                const V n=std::cos(angle)*across+std::sin(angle)*up;
                // Dark troughs and reflected ridges follow the same locks
                // from root to end, including through the bend at the tie.
                const float wave=std::cos(phase*7.f+t*2.f);
                const float grain=std::sin(phase*23.f+t*3.f);
                const float groove=std::sin(phase*7.f+t*2.f);
                const float volume=.50f+.045f*wave+.011f*grain+.049f*std::sin(phase*3.f-4.f*t);
                const float radius=width*volume*fan*(1.f-.63f*fall)*(1.f-.22f*loose*wetness);
                const float arc=width*fall*(.14f*wave+.045f*grain+.22f*std::sin(phase));
                const V color=guide.color*(.91f+.28f*grain+.32f*wave);
                const V normal=glm::normalize(n+.19f*groove*glm::cross(tangent,n)+.16f*fall*tangent);
                ring[k]={tip+radius*n+arc*tangent,normal,color,AstronautMesh::Head,8.f};
            }
            if(i)for(int k=0;k<fibers;++k){
                const int q=(k+1)%fibers;
                out.insert(out.end(),{tail[k],tail[q],ring[k],ring[k],tail[q],ring[q]});
            }
            std::copy_n(ring.begin(),fibers,tail.begin());
            continue;
        }
        // A cross section through the weave must overlap even on the
        // flats of the octagons. Keep the original outer silhouette.
        constexpr float sweep=.234f,depth=.129f,thickness=.28f;
        const float rate=tau*(lace?2.f:3.35f);
        const float travel=std::max(.001f,glm::length(derivative)*(Nodes-1));
        const float tassel=lace?0.f:glm::smoothstep(.85f,1.f,t);
        const float taper=lace?1.f-.95f*glm::smoothstep(.65f,1.f,t):
                          (1.f-.34f*t)*(.56f+.44f*pinch);
        const float radius=thickness*taper*(1.f-.96f*tassel);
        for(int strand=0;strand<3;++strand){
            // Figure-eight crossings become three separate, curved
            // wisps past the tie. Scalp plaits tuck into the temples.
            const float angle=tau*strand/3.f+rate*(lace?t:std::min(t,.855f));
            V origin=tip+width*taper*(sweep*std::sin(angle)*across+depth*std::sin(2.f*angle)*up);
            origin+=width*tassel*((.11f*strand-.04f)*tangent+.14f*(strand-1)*across);
            // Tilt the radial normals by the slope of this lock through
            // the cross section. Fade to the guide tangent at the ribbon.
            const float slope=width*taper*rate/travel*(lace?1.f:1.f-glm::smoothstep(.79f,.86f,t));
            const V drift=slope*(sweep*std::cos(angle)*across+2.f*depth*std::cos(2.f*angle)*up);
            const float shade=1.035f-.067f*strand;
            Ring ring;
            for(int k=0;k<sides;++k){
                const float theta=tau*k/sides;
                const V n=std::cos(theta)*across+std::sin(theta)*up;
                const float groove=std::sin(theta*3.f+t*3.f+strand);
                const V col=guide.color*(shade+.15f*groove);
                const V normal=glm::normalize(n-tangent*glm::dot(n,drift));
                ring[k]={origin+n*(width*radius*(1.f+.028f*groove)),normal,col,AstronautMesh::Head,8.f};
            }
            connect(strand,ring,i==0);
        }
    }
}

// The strips share a rounded cross section, with a soft highlight
// along the grain. This keeps the silhouette solid at grazing angles.
inline void Tessellate(const std::vector<Guide>& guides,const std::vector<glm::vec3>& simulated,
                       std::vector<AstronautMesh::Vertex>& triangles,bool reduced=false,float wetness=0){
    using V=glm::vec3;
    using Vertex=AstronautMesh::Vertex;
    const int subdivisions=reduced?1:3,steps=subdivisions*(Nodes-1);
    triangles.clear();
    if(simulated.size()!=guides.size()*Nodes)return;
    triangles.reserve(guides.size()*steps*(reduced?2:4)*6);
    auto unit=[](V v,V fallback){
        float squared=glm::dot(v,v);
        return squared>1.e-12f?v/std::sqrt(squared):fallback;
    };
    for(size_t i=0;i<guides.size();++i){
        const auto& guide=guides[i];
        const V* solved=simulated.data()+i*Nodes;
        // Blend a little of the adjacent curvature across the simulated
        // joints to avoid a hard crease where a long lock turns. Keep
        // the roots and the freely moving ends exactly on the guide.
        V p[Nodes];
        p[0]=solved[0];
        for(int j=1;j<Nodes-1;++j)
            p[j]=.82f*solved[j]+.09f*(solved[j-1]+solved[j+1]);
        p[Nodes-1]=solved[Nodes-1];
        if(guide.bundle==Bundle::Pony || guide.bundle==Bundle::Braid || guide.bundle==Bundle::Lace){
            Gather(guide,p,triangles,reduced,wetness);
            continue;
        }
        std::array<V,3*(Nodes-1)+1> curve;
        for(int j=0;j+1<Nodes;++j){
            const V a=p[j],b=p[j+1];
            const V start=j?.5f*(b-p[j-1]):b-a;
            const V stop=j+2<Nodes?.5f*(p[j+2]-a):b-a;
            const V c=3.f*(b-a)-2.f*start-stop,d=2.f*(a-b)+start+stop;
            for(int k=0;k<subdivisions;++k){
                const float u=float(k)/subdivisions;
                curve[subdivisions*j+k]=a+u*(start+u*(c+u*d));
            }
        }
        curve[steps]=p[Nodes-1];
        V tangent=unit(guide.rest[1]-guide.rest[0],V(0,-1,0)),side(0);
        std::array<Vertex,5> previous;
        const bool cascade=guide.bundle==Bundle::Cascade,lining=guide.bundle==Bundle::Lining;
        const bool hem=guide.bundle==Bundle::Hem || lining,bob=guide.bundle==Bundle::Bob || cascade;
        const bool curl=guide.bundle==Bundle::Curl || guide.bundle==Bundle::Puff;
        const bool base=guide.bundle==Bundle::Undercoat || hem;
        const bool fringe=guide.bundle==Bundle::Fringe;
        if(cascade || lining){
            // Keep the six physics anchors but sweep the final bend out
            // and up before turning the tapered ends back toward the neck.
            for(int j=1;j<=steps;++j){
                const float t=float(j)/steps;
                const float bend=glm::smoothstep(.66f,.90f,t);
                const float hook=glm::smoothstep(.88f,1.f,t);
                const V radial=unit(V(curve[j].x,0,curve[j].z),V(1,0,0));
                curve[j]+=radial*(.016f*bend-.022f*hook);
                curve[j].y-=.010f*bend*(1.f-hook);
            }
        }
        // Solve only the main locks. Fine flyaways borrow the motion of
        // both flanking guides, stopping at the part or a change in length.
        const bool followers=!reduced && (fringe || (bob && i%2==0)) && i+1<guides.size() &&
            guides[i+1].bundle==guide.bundle && glm::distance(guide.rest.back(),guides[i+1].rest.back())<.045f;
        std::array<Vertex,4> wisps;
        if(fringe)for(int j=1;j<=steps;++j){
            // Project the long fringe over the brow even during a sudden
            // stop. Blend in from the pinned roots under the scalp.
            auto& q=curve[j];
            const float u=glm::smoothstep(.15f,.57f,float(j)/steps);
            const float x=q.x/.083f,y=(q.y-1.756f)/.109f;
            const float forehead=.006f+.107f*std::sqrt(std::max(0.f,1.f-x*x-y*y));
            q.z+=u*std::max(0.f,forehead-q.z);
        }
        for(int j=0;j<=steps;++j){
            float t=float(j)/steps;
            tangent=unit(curve[j<steps?j+1:j]-curve[j?j-1:0],tangent);
            V radial=(curve[j]-V(0,1.75f,0))*V(1.67f,.87f,1.f);
            if(hem || bob)radial.y=std::max(radial.y,-.014f);
            if(guide.bundle==Bundle::Knot)radial=curve[j]-V(0,1.772f,-.107f);
            if(guide.bundle==Bundle::Puff)radial=curve[j]-PuffCenter(curve[j].x<0?-1.f:1.f);
            if(!j){
                V across=glm::cross(tangent,std::abs(tangent.x)<.9f?V(1,0,0):V(0,0,1));
                side=unit(glm::cross(tangent,radial),glm::normalize(across));
            }else{
                side=unit(side-tangent*glm::dot(side,tangent)+1.65f*glm::cross(tangent,radial),side);
            }
            V normal=unit(glm::cross(side,tangent),glm::normalize(radial));
            if(curl || guide.bundle==Bundle::Undercoat){
                // Blend the short, rooted sections into the underlying
                // scalp. A folded tip shouldn't catch light on its underside.
                const float inward=curl?.43f+.34f*std::abs(2*t-1.f):.62f;
                normal=unit(glm::mix(normal,glm::normalize(radial),inward),normal);
            }
            const float end=glm::smoothstep(cascade?.85f:hem?.78f:fringe?.69f:bob?.62f:base?.58f:curl?.54f:.43f,1.f,t);
            // Damp fibres collect into narrower locks. Keep the inner
            // lining opaque, even where the outer tips have bunched up.
            const float bunch=base?1.f:1.f-wetness*t*(bob?.39f:.22f);
            const float width=guide.width*(1.f-(lining?.33f:hem?.78f:.97f)*end)*(.08f+.92f*glm::smoothstep(0.f,.28f,t))*bunch;
            const V tint=guide.color*(.70f+.31f*std::sin(t*3.32f)+.18f*t)*(hem?.86f:1.f);
            std::array<Vertex,5> current;
            const int columns=base || reduced?3:5;
            for(int k=0;k<columns;++k){
                constexpr float offset[]={-.5f,-.26f,-.18f,.08f,.5f};
                constexpr float value[]={.87f,.99f,1.34f,.93f,.86f};
                const float s=columns==3?.5f*(k-1):offset[k];
                // A rolled curl has dark recessed edges and a rounded
                // highlight. Avoid turning into a broad flat panel in profile.
                const float roll=curl?.84f:.25f;
                const V p=curve[j]+width*(s*side-(roll*s*s)*normal);
                const float color=columns==3?(k==1?1.08f:.82f):value[k]*(curl?1.f-.84f*s*s:1.f);
                current[k]={p,unit(normal+1.32f*roll*s*side,normal),color*tint,AstronautMesh::Head,8.f};
            }
            if(j)for(int k=0;k<columns-1;++k)
                triangles.insert(triangles.end(),{previous[k],previous[k+1],current[k],
                                                 current[k],previous[k+1],current[k+1]});
            std::copy_n(current.begin(),columns,previous.begin());
            if(followers && j%subdivisions==0){
                const int node=j/subdivisions;
                const V drift=(solved[Nodes+node]-guides[i+1].rest[node])-(solved[node]-guide.rest[node]);
                for(int k=0;k<2;++k){
                    const float spread=(k?1.f:-1.f)*(1.f-.75f*wetness);
                    const V origin=curve[j]+spread*(side*(.30f*width+.0025f*t)+drift*.16f)+
                                   normal*(.0007f+.0012f*t*(1.f-wetness));
                    const V edge=.0005f*(1.f-.93f*t)*side;
                    const V color=tint*(k?.77f:1.22f);
                    const Vertex left{origin-edge,normal,color,AstronautMesh::Head,8.f};
                    const Vertex right{origin+edge,normal,color,AstronautMesh::Head,8.f};
                    auto& a=wisps[k*2];auto& b=wisps[k*2+1];
                    if(j)triangles.insert(triangles.end(),{a,b,left,left,b,right});
                    a=left;b=right;
                }
            }
        }
    }
}

}
