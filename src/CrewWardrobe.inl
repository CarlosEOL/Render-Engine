// The thermal layer and EVA shell are themselves the sewing patterns. Cut
// and colour their surfaces before the shared body fitting pass so that no
// duplicate layer can show through a sleeve or a trouser leg.
namespace {
struct UniformColors {
    V cloth,shade,trim;
};

constexpr int flaredDress=8,wrapDress=9;
int Bodice(const Appearance::Look& look){
    const auto bottom=look[Appearance::Bottom];
    return bottom==flaredDress?1:bottom==wrapDress?2:look[Appearance::Top];
}

bool ShortSleeves(const Appearance::Look& look){
    const int top=Bodice(look);
    return top>=Appearance::Brassiere || ((top==1 || top==2) && look[Appearance::Bottom]!=wrapDress);
}

bool OpenCollar(const Appearance::Look& look){
    const int top=Bodice(look);
    return top==1 || top==2 || top>=Appearance::Brassiere;
}

UniformColors Uniform(const Appearance::Look& look,bool pressure){
    static constexpr V dyes[]={
        {.14f,.32f,.39f},{.028f,.043f,.075f},{.79f,.755f,.64f},
        {.59f,.05f,.027f},{.028f,.233f,.417f},{.034f,.24f,.159f},
        {.268f,.106f,.408f},{.518f,.305f,.134f},{.669f,.18f,.267f},{.028f,.029f,.041f}
    };
    static constexpr V cloth[]={
        {.061f,.153f,.201f},{.066f,.318f,.356f},{.44f,.059f,.084f},{.79f,.79f,.731f},
        {.247f,.101f,.052f},{.038f,.066f,.122f},{.40f,.052f,.035f},{.262f,.14f,.288f},
        {.227f,.039f,.099f},{.025f,.314f,.371f},{.061f,.088f,.205f}
    };
    static constexpr V coatings[]={{.818f,.843f,.856f},{.462f,.661f,.846f},{.88f,.185f,.024f},{.065f,.084f,.131f}};
    static_assert(std::size(dyes)==Appearance::options[Appearance::FabricColor].Max()+1);
    static_assert(std::size(cloth)==Appearance::options[Appearance::Top].Max()+1);
    static_assert(std::size(coatings)==Appearance::options[Appearance::Suit].Max()+1);
    const auto chosen=look[Appearance::FabricColor];
    const auto suit=look[Appearance::Suit];
    const auto bottom=look[Appearance::Bottom];
    const auto casual=bottom==flaredDress?V(.024f,.231f,.203f):
                      bottom==wrapDress?V(.463f,.039f,.109f):cloth[look[Appearance::Top]];
    const auto base=chosen?dyes[chosen]:(pressure?coatings[suit]:casual);
    const auto trim=pressure?(suit==2?V(.982f,.889f,.545f):suit==1?blue:V(.079f,.672f,.862f)):
        (bottom>=flaredDress || Bodice(look)>=4?V(.878f,.535f,.157f):ivory);
    if(chosen==Appearance::BlackIvory)return {base,{.009f,.010f,.018f},{.87f,.835f,.716f}};
    return {base,glm::mix(seal,base,.34f),trim};
}

#include "CrewLegwear.inl"

void TailorSuit(Mesh& mesh,Style,const Appearance::Look& look){
    if(!look.Valid())return;
    const bool classic=!look[Appearance::Suit] && !look[Appearance::FabricColor];
    const auto color=Uniform(look,true);
    for(auto& v:mesh.vertices){
        // Preserve glazing, eyes, skin, lamps and the carbon hinge seals.
        if(v.material!=float(Fabric) && v.material!=float(Metal) && v.material!=float(Matte))continue;
        const auto c=v.color;
        if((c.r>.52f && c.g<.14f) || (c.r<.05f && c.g>.22f && c.b>.28f)){
            // The old decimated leg tape intersects the padding. Match
            // the surrounding fabric, including the original white suit.
            const int joint=int(v.joint);
            if((joint==ThighX || joint==ThighNegX) && v.position.y>.72f){
                v.color=classic?white:color.cloth*(white.g/.84f);
                const V centre(joint==ThighX?.145f:-.145f,v.position.y,0);
                v.position=glm::mix(v.position,centre,.25f);
            }else if(!classic)v.color=color.trim;
        }
        else if(classic)continue;
        else if(std::min({c.r,c.g,c.b})>.51f)v.color=color.cloth*(c.g/.84f);
        else if(v.material==float(Fabric) && c.g>.21f && c.r>.18f)v.color=color.shade;
    }
}

void TailorUnderlayer(Mesh& mesh,Style style,const Appearance::Look& look){
    const int top=Bodice(look),bottom=look[Appearance::Bottom];
    const bool dyed=look[Appearance::FabricColor]!=0;
    if(!look.Valid() || (!top && !bottom && !dyed))return;
    const auto colors=Uniform(look,false);
    const V skin=CrewSkin(style==Style::Woman,look);
    const V pants=bottom==1?V(.044f,.086f,.151f):bottom==2?V(.13f,.158f,.108f):
        bottom==3?colors.shade:V(.029f,.032f,.052f);
    const bool twoTone=look[Appearance::FabricColor]==Appearance::BlackIvory;
    const auto trouser=twoTone && bottom==2?colors.trim:dyed?glm::mix(colors.shade,colors.cloth,.28f):
                       top==4 && bottom==2?V(.052f,.047f,.046f):pants;
    for(auto& v:mesh.vertices){
        auto& p=v.position;
        const float x=std::abs(p.x),y=p.y;
        const int j=int(v.joint);
        if(j==Head)continue;
        if(j==Body && y>=1.034f){
            if(top>=Appearance::Brassiere)continue;
            if(!top && !dyed)continue;
            if(v.material!=float(Fabric)){
                // Keep the waist buckle. Sink the old zip inside shirts.
                if(v.material==float(Metal) && y>1.5f && top)p.z*=.64f;
                continue;
            }
            const float ease=top==4?.009f:top==7?.007f:.003f;
            const float waist=1.f-glm::smoothstep(1.10f,1.21f,y);
            const float fold=std::sin(42.f*y+34.f*p.x)*std::sin(26.f*y-17.f*p.x);
            p+=v.normal*(ease*(.67f+.45f*waist*fold));
            v.color=colors.cloth;
            if(top==1 || top==2){
                // A short flatlock seam follows the armhole; the softer
                // underarm and waist folds keep the chest panel uninterrupted.
                const float opening=(style==Style::Woman?.143f:.16f)-.018f*glm::smoothstep(1.37f,1.52f,y);
                const float line=1.f-glm::smoothstep(.001f,.006f,std::abs(x-opening));
                const float seam=line*glm::smoothstep(1.278f,1.395f,y);
                const float side=glm::smoothstep(.094f,.16f,x)*(1.f-glm::smoothstep(1.31f,1.4f,y));
                p+=v.normal*(.0008f*seam+.0015f*side*fold);
                v.color*=1.f-.117f*seam+side*(.064f*fold-.049f);
            }
            if((bottom<flaredDress && y<1.091f) || (x>.137f && y<1.406f && top==4))v.color=colors.shade;
            if(top==3 && y>1.538f)v.color=blue;
            if(top==7)v.color*=.93f+.07f*std::cos(324.f*p.x);
            if(top==4 && p.z>0 && x<.117f)v.color=V(.022f,.018f,.025f);
            if(top>=4 && y>1.536f){
                p.x*=.91f;p.z*=.91f;
            }
        }else if(j>=ArmX && j<=ForearmNegX){
            if(!top && !dyed)continue;
            const bool shortSleeve=ShortSleeves(look);
            if(top==4 && y<.943f && (twoTone || y>=.795f)){
                // Fit the gloves to the existing palm and curling fingers.
                // The canvas jacket leaves the fingertips free.
                v.color=y>=.910f?colors.shade:V(.024f,.019f,.026f);
                v.material=Matte;
                continue;
            }
            if(top>=Appearance::Brassiere || y<.917f || (shortSleeve && y<=1.355f)){
                v.color=skin;v.material=27;continue;
            }
            v.color=colors.cloth;
            const float fill=bottom==flaredDress?.014f:top==4?.011f:top==3?.009f:top==7?.0075f:.003f;
            const float cuff=shortSleeve?1.355f:.962f;
            const float ripple=std::sin(70*y+45*p.z+9*x);
            if(y<cuff+.006f)v.color=colors.shade;
            if(shortSleeve){
                const float turn=1.f-glm::smoothstep(cuff+.006f,cuff+.028f,y);
                v.color=glm::mix(v.color,colors.shade,.53f*turn);
                v.color*=1.f+.046f*ripple;
            }
            if((top==3 || top==5) && y>=.941f && y<.958f)v.color=top==3?blue:colors.trim;
            if(bottom==wrapDress && y>=.941f && y<.958f)v.color=colors.trim;
            if(top==4){
                if(y<.960f || (y>=1.358f && y<=1.381f))v.color=colors.trim;
                else if(y<1.156f){
                    // Turn the lining out at the cuff and gather it on
                    // the forearm, clear of the elbow flexion seam.
                    const float gather=std::sin(94.f*y+13.f*p.z+6.f*x)*
                        glm::smoothstep(.965f,1.02f,y)*(1.f-glm::smoothstep(1.105f,1.151f,y));
                    v.color=(twoTone?colors.cloth:glm::mix(colors.cloth,ivory,.56f))*(1.f+.145f*gather);
                    p+=v.normal*(.0036f*gather);
                }
                else if(y<1.205f || y>1.421f)v.color=colors.shade;
                else if(twoTone)v.color=colors.trim;
            }
            p+=v.normal*(fill*(1.f+.21f*ripple)*glm::smoothstep(cuff-.018f,cuff+.055f,y));
        }else if(j==Body || (j>=ThighX && j<=ShinNegX)){
            if(bottom>=Appearance::Briefs || (top==Appearance::Leotard && !bottom))continue;
            if(!bottom && !dyed)continue;
            const bool skirt=bottom>=4;
            v.color=skirt?V(.032f,.023f,.04f):trouser;
            if(bottom==2 && twoTone){
                const float knee=glm::smoothstep(.39f,.44f,y)*(1.f-glm::smoothstep(.56f,.60f,y));
                const float seam=glm::smoothstep(.133f,.168f,x)*glm::smoothstep(.55f,.73f,y);
                v.color=glm::mix(trouser,colors.cloth,std::max(knee*glm::smoothstep(-.01f,.03f,p.z),seam));
            }
            if(bottom==2 || bottom==3){
                const float fold=.8f+.2f*std::sin(y*81.f+p.z*39.f);
                p+=v.normal*((bottom==2?.009f:.005f)*fold*(1.f-glm::smoothstep(.76f,1.f,y)));
            }
        }else if(j==BootX || j==BootNegX){
            if(!bottom && !dyed)continue;
            // Preserve the raised instep tapes and the cuff after dyeing.
            if(v.material==float(Matte))v.color=seal;
            else if(y<.049f)v.color=glm::mix(colors.trim,colors.shade,.25f);
            else if(y>.15f)v.color=glm::mix(colors.cloth,colors.shade,.40f);
            else if(y>.069f && y<.112f && p.z>.062f)
                v.color=v.color==grey?glm::mix(colors.trim,colors.shade,.40f):seal;
            else v.color=colors.shade;
        }
    }
}

// Thin pattern pieces (lapels, tapes, straps) follow their backing surface.
// Sharing the grid edges keeps the piping continuous around tight bends.
template<class Sample>
void ClothPanel(Suit& g,int wide,int high,V color,int finish,Sample point){
    const unsigned first=unsigned(g.mesh.vertices.size());
    for(int i=0;i<=high;++i)for(int j=0;j<=wide;++j){
        float u=float(j)/wide,t=float(i)/high;
        const auto dx=point(std::min(1.f,u+.005f),t)-point(std::max(0.f,u-.005f),t);
        const auto dy=point(u,std::min(1.f,t+.005f))-point(u,std::max(0.f,t-.005f));
        const V n=glm::cross(dx,dy);
        g.vertex(point(u,t),glm::dot(n,n)>1.e-16f?glm::normalize(n):Z,color,finish);
        if(i && j){
            const unsigned d=first+i*(wide+1)+j;
            g.mesh.indices.insert(g.mesh.indices.end(),{d-wide-2,d-wide-1,d,d-wide-2,d,d-1});
        }
    }
}

#include "CrewBodice.inl"

// A front pattern projected onto the quarter-zip from hip to collar. The
// difference between these profiles is already present before body fitting.
V ShirtPoint(float x,float y,bool woman,float lift){
    struct Row{float y,w,z,rz;};
    static constexpr Row rows[]={
        {1.047f,.171f,0,.117f},{1.125f,.158f,.007f,.111f},{1.18f,.155f,.01f,.11f},
        {1.224f,.16f,.006f,.111f},{1.27f,.172f,-.001f,.117f},{1.306f,.181f,-.008f,.122f},
        {1.338f,.186f,-.012f,.126f},{1.368f,.188f,-.014f,.126f},{1.394f,.188f,-.015f,.123f},
        {1.412f,.187f,-.016f,.119f},{1.456f,.186f,-.015f,.109f},{1.503f,.181f,-.014f,.095f},
        {1.531f,.132f,-.012f,.085f},{1.55f,.086f,-.011f,.083f},{1.60f,.07f,-.01f,.07f}
    };
    size_t i=1;
    while(i+1<std::size(rows) && rows[i].y<y)++i;
    const auto& a=rows[i-1];const auto& b=rows[i];
    const float t=glm::clamp((y-a.y)/(b.y-a.y),0.f,1.f);
    const float w=glm::mix(a.w,b.w,t)*(woman?.896f+.076f*glm::smoothstep(1.51f,1.556f,y):1.f);
    const float side=x/w,front=std::sqrt(std::max(0.f,1.f-side*side));
    const float chest=glm::smoothstep(1.23f,1.353f,y)*(1.f-glm::smoothstep(1.353f,1.49f,y));
    const float rise=chest*(woman?.034f:.015f)*(1.f-.17f*std::cos(6*side));
    return V(x,y,glm::mix(a.z,b.z,t)+front*(glm::mix(a.rz,b.rz,t)*(woman?.94f:1.f)+rise)+lift);
}

void Shirt(Suit& g,bool woman,const Appearance::Look& look,UniformColors c){
    g.joint=Body;
    const auto top=Bodice(look);
    const auto bottom=look[Appearance::Bottom];
    const int n=g.distantLOD?10:26;
    const float ease=top==4?.011f:.006f;
    auto front=[&](float x,float y,float lift=0.f){return ShirtPoint(x,y,woman,ease+lift);};
    // These patches are a separate mesh from the knit. Return the cut
    // edges into the fabric so the curved panels have thickness in profile.
    auto sewn=[&](int width,int height,V color,int finish,auto sample){
        const unsigned first=unsigned(g.mesh.vertices.size());
        ClothPanel(g,width,height,color,finish,sample);
        const int stride=width+1;
        auto edge=[&](int start,int step,int count){
            const unsigned base=unsigned(g.mesh.vertices.size());
            auto point=[&](int i){return g.mesh.vertices[first+start+i*step].position;};
            for(int i=0;i<=count;++i){
                const V p=point(i);
                const V tangent=point(std::min(count,i+1))-point(std::max(0,i-1));
                const V normal=glm::normalize(glm::cross(tangent,Z));
                g.vertex(p,normal,color,finish);
                g.vertex(p-.014f*Z,normal,color,finish);
                if(i){
                    const unsigned b=base+2*i;
                    g.mesh.indices.insert(g.mesh.indices.end(),{b-2,b-1,b,b,b-1,b+1});
                }
            }
        };
        edge(0,1,width);
        edge(width,stride,height);
        edge(height*stride+width,-1,width);
        edge(height*stride,-stride,height);
    };
    if(top==1 || top==2 || top==3){
        // Crew, V and folded sailor necklines. The sailor collar carries
        // two contrast ribbons, an enamel slide and forked neckerchief.
        const bool sailor=top==3;
        const float low=1.368f,wide=.117f;
        auto neckline=[&](float x){
            const float t=std::abs(x)/wide;
            return glm::mix(low,1.526f,t);
        };
        if(sailor)for(float side:{-1.f,1.f}){
            auto neck=[&](float u,float t,float lift){
                const float half=sailor?.019f:.0065f;
                const float x=side*wide*(side>0?t:1.f-t);
                return front(x,neckline(x)+(2*u-1)*half,.002f+lift);
            };
            sewn(n,3,blue,Fabric,[&](float u,float t){return neck(t,u,0);});
            if(sailor && !g.distantLOD)for(float a:{.29f,.7f})
                sewn(n,1,white,Fabric,[&](float u,float t){return neck(a+.068f*t,u,.001f);});
        }
        if(sailor){
            sewn(3,n,red,Fabric,[&](float u,float t){
                float x=(2*u-1)*(.022f-.012f*t);
                return front(x,1.258f+.113f*t+.013f*(1.f-t)*(1.f-std::abs(2*u-1)),.003f);
            });
            g.box(front(0,low,.002f),{.045f,.021f,.022f},.006f,gold,Metal);
        }else if(bottom==wrapDress){
            // Diagonal overlapping lapel from the V to a tied waist.
            auto sash=[&](float u,float t){
                const float x=(1-t)*.112f-(1-u)*.016f;
                return front(x,1.088f+.345f*t,.003f);
            };
            sewn(3,n,c.shade,Fabric,sash);
            sewn(1,n,c.trim,Metal,[&](float u,float t){
                return sash(.78f+.14f*u,t)+.001f*Z;
            });
        }else if(bottom==flaredDress){
            for(int i=-2;i<=2;++i){
                V p=front(.018f*i,1.458f+.002f*i*i,.001f);
                g.oval(p,{.003f,.006f,.003f},c.trim,8,6,Metal);
            }
        }else{
            const auto p=front(-.09f,1.40f);
            g.cylinder(p-.007f*Z,p+.002f*Z,.019f,c.shade,16,Fabric);
            g.cylinder(p+.001f*Z,p+.003f*Z,.012f,c.trim,5,Metal);
        }
    }else if(top==7){
        // Turned ribbed mock neck and matching welt below the waist.
        for(int band:{0,1}){
            const float y=band?1.537f:1.075f;
            g.loft(6,g.distantLOD?16:96,c.shade,Fabric,[&](int i,int,float a){
                const float rib=.002f*std::sin(32*a);
                const float f=i==0?.96f:i==5?(band?.61f:.96f):i==4 && band?.94f:1.f;
                const float width=band?.098f:.186f;
                const float d=band?.095f:.132f;
                const float rise=band?(.059f-.022f*std::max(0.f,std::sin(a))):.060f;
                return V(std::cos(a)*(f*width+rib),y+rise*(i/5.f),(band?-.01f:.006f)+std::sin(a)*(f*d+rib));
            },false);
        }
    }else if(top==4){
        const bool twoTone=look[Appearance::FabricColor]==Appearance::BlackIvory;
        const V lining=twoTone?c.trim:glm::mix(c.cloth,ivory,.39f);
        const V facing=twoTone?V(.076f,.074f,.091f):c.cloth;
        for(float side:{-1.f,1.f}){
            // Both sides of the open jacket follow the same quarter-zip
            // pattern. Reverse the warp on the left to keep normals outward.
            auto across=[&](float u){return side>0?u:1.f-u;};
            auto edge=[](float y){
                return .029f+.016f*glm::smoothstep(1.12f,1.30f,y)+.030f*glm::smoothstep(1.34f,1.52f,y);
            };
            auto opening=[&](float t){return 1.101f+.432f*t;};
            sewn(8,n,facing,Fabric,[&](float u,float t){
                const float y=opening(t),w=across(u);
                const float outer=.129f+.018f*glm::smoothstep(1.18f,1.32f,y)-.039f*glm::smoothstep(1.48f,1.533f,y);
                return front(side*glm::mix(edge(y),outer,w),y,.005f+.003f*std::sin(w*pi));
            });
            sewn(2,n,c.shade,Fabric,[&](float u,float t){
                const float y=opening(t);
                return front(side*(edge(y)+.012f*across(u)),y,.009f);
            });
            sewn(1,n,c.trim,Metal,[&](float u,float t){
                const float y=opening(t);
                return front(side*(edge(y)+.002f+.003f*across(u)),y,.0105f);
            });
            // Folded lapels with a turn-back and a single pinned corner.
            sewn(5,n/2,lining,Fabric,[&](float u,float t){
                const float y=1.348f+.184f*t;
                const float width=.005f+.038f*std::sin(t*2.45f);
                return front(side*(edge(y)+.005f+width*across(u)),y,.015f+.005f*std::sin(pi*u));
            });
            auto stud=front(side*.089f,1.451f,.020f);
            g.cylinder(stud-.006f*Z,stud+.002f*Z,.0055f,rim,10);
            // Bellows pocket and angled flap below the arm swing.
            auto pocket=[&](float u,float t,float lift){
                const float w=across(u);
                return front(side*(.057f+.069f*w),1.157f+.094f*t+.023f*w,lift);
            };
            sewn(6,5,c.shade,Fabric,[&](float u,float t){
                return pocket(u,t,.016f-.004f*std::cos(2*pi*u));
            });
            sewn(6,2,facing,Fabric,[&](float u,float t){
                return pocket(u,.77f+.28f*t,.023f);
            });
            if(!g.distantLOD){
                const auto snap=pocket(.5f,.869f,.024f);
                g.cylinder(snap-.004f*Z,snap+.002f*Z,.005f,c.trim,10);
                sewn(5,1,c.trim,Fabric,[&](float u,float t){
                    return front(side*(.070f+.055f*across(u)),1.315f+.009f*t,.011f);
                });
            }
        }
        g.box(front(.042f,1.224f,.014f),{.012f,.032f,.010f},.006f,rim,Metal);
        g.loft(5,n,c.shade,Fabric,[&](int i,int,float a){
            constexpr float r[]={1.f,.97f,.88f,.79f,.62f};
            const float z=std::sin(a);
            return V(.108f*r[i]*std::cos(a),1.533f+(.058f-.035f*std::max(0.f,z))*i/4.f,-.011f+.094f*r[i]*z);
        },false);
    }else{
        const bool officer=top==5;
        // The asymmetric tunic has an old-gold cord closure.
        auto placket=[&](float y){
            return officer?.052f:.079f*(1.f-glm::smoothstep(1.417f,1.55f,y));
        };
        sewn(3,n,c.shade,Fabric,[&](float u,float t){
            const float y=1.093f+.449f*t;
            return front(placket(y)+(2*u-1)*.006f,y);
        });
        sewn(1,n,c.trim,Metal,[&](float u,float t){
            const float y=1.095f+.447f*t;
            return front(placket(y)+(2*u-1)*.0026f,y,.0015f);
        });
        for(int i=0;i<6;++i){
            const float y=1.143f+i*.067f;
            for(float side:{-1.f,1.f}){
                if(!officer && side<0)continue;
                const V p=front(side*placket(y),y);
                g.cylinder(p-.011f*Z,p+.005f*Z,.008f,c.trim,12,Metal);
            }
            if(!officer){
                sewn(8,1,c.trim,Fabric,[&](float u,float t){
                    return front(placket(y)*(2*u-1),y+(t-.5f)*.005f,.002f);
                });
            }
        }
        // Roll the stand collar back inwards and dip below the jaw.
        g.loft(7,n,c.shade,Fabric,[&](int i,int,float a){
            constexpr float radius[]={1.f,.975f,.93f,.885f,.863f,.82f,.53f};
            constexpr float rise[]={0.f,.16f,.53f,.87f,.97f,1.f,.94f};
            const float f=radius[i],z=std::sin(a);
            const float height=.056f-.025f*std::max(0.f,z);
            return V(.107f*f*std::cos(a),1.539f+rise[i]*height,-.011f+.096f*f*z);
        },false);
        if(officer && !g.distantLOD){
            for(int i=0;i<3;++i)
                g.box(front(-.091f+.019f*i,1.435f,-.004f),{.017f,.014f,.017f},0,i==0?red:i==1?gold:blue,Matte);
        }
    }
}

void LowerCut(Suit& g,bool woman,int bottom,UniformColors c){
    g.joint=Body;
    const bool skirt=bottom>=4;
    const int n=g.distantLOD?16:48;
    const float width=woman?.18f:.184f;
    const bool dress=bottom>=flaredDress;
    const V belt=bottom==3 || dress?c.shade:graphite;
    g.loft(4,n,belt,dress?Fabric:Matte,[&](int i,int,float a){
        const float f=(i==0 || i==3)?.97f:1.f;
        return V(width*std::cos(a)*f,1.039f+.017f*i,.132f*f*std::sin(a));
    },false);
    if(dress){
        const float x=bottom==wrapDress?.107f:-.084f;
        const V p(x,1.066f,bottom==wrapDress?.108f:.118f);
        for(float s:{-1.f,1.f}){
            g.oval(p+s*.028f*X+Y*(s*.006f),{.029f,.023f,.013f},belt,12,8);
            // A flattened ribbon with rolled edges, visible from either
            // side as it hangs free of the moving skirt.
            g.loft(n/2+1,8,c.shade,Fabric,[&](int row,int,float a){
                const float t=float(row)/(n/2);
                const float dx=x+.013f*std::cos(a)+s*(1.f-t)*.046f;
                const float y=1.066f-(1.f-t)*(.126f+s*.019f);
                const float z=std::sqrt(std::max(.01f,1.f-dx*dx/.046f))*(.172f-.036f*t)-.005f*t;
                return V(dx,y,z+.0035f*std::sin(a));
            });
        }
        g.cylinder(p-.006f*Z,p+.017f*Z,.015f,c.trim,10);
    }else{
        g.box({0,1.065f,.132f},{.072f,.043f,.011f},.007f,skirt?gold:rim,Metal);
        g.box({0,1.065f,.138f},{.048f,.026f,.005f},0,seal,Matte);
    }
    if(!dress && !g.distantLOD){
        g.box({-.014f,1.065f,.142f},{.035f,.006f,.005f},0,skirt?gold:rim,Metal);
        for(float side:{-1.f,1.f}){
            const V p(.104f*side,1.065f,.107f);
            g.box(p,{.021f,.06f,.017f},.007f,c.shade,Fabric);
        }
    }
    if(!skirt){
        for(int i=0;i<2;++i){
            const float s=i?-1.f:1.f;
            g.joint=ThighX+2*i;
            if(bottom==2){
                const V p((woman?.189f:.184f)*s,.68f,.014f);
                g.box(p,{.043f,.144f,.139f},.013f,c.shade,Fabric);
                g.box(p+s*.019f*X+.046f*Y,{.026f,.052f,.146f},.009f,graphite,Fabric);
                if(!g.distantLOD)for(float side:{-1.f,1.f}){
                    const V snap=p+s*.031f*X+.036f*Y+side*.04f*Z;
                    g.cylinder(snap,snap+.004f*s*X,.007f,rim,10);
                }
            }
            g.joint=ShinX+2*i;
            // A rolled jean cuff, cinched cargo gaiter, or trouser break.
            const float h=bottom==1?.021f:bottom==2?.027f:.011f;
            const float f=bottom==1?.049f:.057f;
            g.loft(4,n/2,bottom==1?V(.078f,.143f,.206f):c.shade,Fabric,[&](int row,int,float a){
                float edge=(row==0 || row==3)?.94f:1.f;
                return V(s*.144f+f*edge*std::cos(a),.154f+h*row,1.23f*f*edge*std::sin(a));
            },false);
            if(bottom==3){
                const V centre(.144f*s,.17f,0);
                g.cylinder(centre,centre+.004f*Y,.059f,c.trim,n/2,Metal);
            }
        }
        return;
    }
    // A single closed ring at each height keeps the cloth continuous
    // between the knees even at full stride. The yoke stays on the pelvis.
    const bool pleat=bottom==5,wrap=bottom==6 || bottom==wrapDress,tier=bottom==7;
    const int sides=g.distantLOD?24:96;
    const V hem=wrap?gold:glm::mix(c.cloth,c.trim,.51f);
    auto panel=[&](float start,float end,float extra){
        const int rows=g.distantLOD?5:10;
        const auto first=g.mesh.vertices.size();
        g.loft(rows,sides,c.cloth,Fabric,[&](int row,int,float a){
            const float t=float(row)/(rows-1);
            const float y=glm::mix(start,end,t);
            const float flare=glm::clamp((.935f-y)/(dress?.431f:.35f),0.f,1.f);
            const float x=std::cos(a),z=std::sin(a);
            const float fold=pleat?std::sin(20*a)*.012f:std::sin(9*a)*.006f;
            const float fullness=bottom==flaredDress?.095f*flare*flare*flare:0.f;
            const float f=extra*(1.f-t)+fold*(.38f+.62f*flare)+fullness;
            const float yoke=glm::smoothstep(.861f,.94f,y);
            const float rx=.208f+.052f*flare+f-.013f*yoke;
            const float rz=.163f+.058f*flare+f-.024f*yoke;
            const float drape=wrap?.065f*x*flare:tier?.008f*std::cos(8*a)*(1.f-t):0.f;
            return V(rx*x,y+drape,-.012f+z*rz);
        },false);
        for(int k=0;k<rows;++k)for(int j=0;j<sides;++j){
            auto& v=g.mesh.vertices[first+k*sides+j];
            // Fractional fabric tag identifies the free skirt in CrewDrape.
            v.material=float(Fabric)+.25f;
            if(!k)v.color=hem;
            else if(pleat)v.color*=.82f+.18f*std::sin(20.f*2*pi*j/sides);
            else if(wrap && v.position.x>0)v.color=glm::mix(c.shade,c.cloth,.58f);
        }
    };
    if(tier){
        panel(.559f,.766f,.027f);
        panel(.672f,.869f,.024f);
        panel(.796f,.952f,.017f);
    }else panel(dress?.501f:pleat?.667f:wrap?.609f:.571f,.95f,0.f);
    g.joint=Body;
    g.loft(7,n,c.cloth,Fabric,[&](int i,int,float a){
        const float t=i/6.f;
        const float f=glm::smoothstep(0.f,1.f,t);
        const float x=std::cos(a),z=std::sin(a);
        return V(glm::mix(.214f,width-.004f,f)*x,.878f+.177f*t,
                 -.012f*(1.f-t)+glm::mix(.165f,.125f,f)*z);
    },false);
}

// Open headgear shares the hair volume. The padded arc crosses the crown
// from temple to temple, leaving an opening for a braid or a high bun.
void FlightBand(Suit& g,int hat,UniformColors c){
    const V leather(.018f,.014f,.021f),enamel(.036f,.038f,.061f);
    const int n=g.distantLOD?16:40;
    if(hat!=Appearance::PilotGoggles){
        g.loft(n+1,8,leather,Matte,[&](int row,int,float a){
            const float t=1.63f*(2.f*row/n-1.f),pad=.004f*std::cos(a);
            return V((.097f+pad)*std::sin(t),1.768f+(.114f+pad)*std::cos(t),
                     -.012f-.009f*std::sin(a));
        });
        for(float s:{-1.f,1.f}){
            // A rounded triangular profile with a shallow recessed inset.
            const unsigned first=unsigned(g.mesh.vertices.size());
            const int rows=g.distantLOD?8:19;
            g.loft(rows,n,enamel,Matte,[&](int row,int,float a){
                const float t=float(row)/(rows-1),u=std::cos(a),v=std::sin(a);
                const float r=.047f+.953f*(1-t)*(.83f+.32f*glm::smoothstep(0.f,.16f,t));
                const float bowl=glm::smoothstep(.52f,.98f,v)*std::sin(pi*t);
                return V(s*(.063f+.034f*t)+.038f*r*u,1.836f+.091f*t,
                         -.004f-.011f*t+r*(.027f*v-.014f*bowl-.009f*s*u));
            });
            for(int i=0;i<rows;++i)for(int j=0;j<n;++j){
                auto& v=g.mesh.vertices[first+i*n+j];
                const float t=float(i)/(rows-1);
                const float well=glm::smoothstep(.63f,.87f,std::sin(2*pi*j/n))*
                    glm::smoothstep(.13f,.28f,t)*(1.f-glm::smoothstep(.78f,.93f,t));
                v.color=glm::mix(enamel,V(.48f,.155f,.171f),well);
                if(i==1)v.color=c.trim;
            }
            const V stud(.097f*s,1.776f,-.012f);
            g.cylinder(stud-.008f*s*X,stud+.004f*s*X,.011f,leather,12,Matte);
            g.cylinder(stud+.003f*s*X,stud+.006f*s*X,.006f,c.trim,12);
        }
    }
    if(hat==Appearance::CatBand)return;
    g.loft(4,n,leather,Fabric,[&](int i,int,float a){
        const float pad=i==0 || i==3?.97f:1.f;
        return V(.100f*pad*std::cos(a),1.792f+.008f*i+.014f*std::sin(a),
                 .114f*pad*std::sin(a));
    },false);
    g.box({0,1.811f,.118f},{.046f,.014f,.016f},.006f,leather);
    g.box({0,1.814f,.126f},{.018f,.008f,.004f},0,rim,Metal);
    for(float s:{-1.f,1.f}){
        const V centre(.043f*s,1.817f,.099f);
        const V forward=glm::normalize(V(.45f*s,.31f,1));
        const V right=glm::normalize(glm::cross(Y,forward)),up=glm::cross(forward,right);
        // Recess the curved, smoked glass inside a rolled alloy bezel.
        auto lens=[&](float a,float r,float z){
            return centre+right*(.040f*r*std::cos(a))-up*(.031f*r*std::sin(a))+forward*z;
        };
        g.loft(6,n,leather,Matte,[&](int i,int,float a){
            constexpr float r[]={.85f,.99f,1.f,.94f,.83f,.79f};
            constexpr float z[]={-.020f,-.011f,.008f,.014f,.015f,.010f};
            return lens(a,r[i],z[i]);
        },false);
        g.loft(4,n,rim,Metal,[&](int i,int,float a){
            constexpr float r[]={.946f,.92f,.86f,.837f};
            constexpr float z[]={.0136f,.016f,.016f,.0145f};
            return lens(a,r[i],z[i]);
        },false);
        g.loft(7,n,{.043f,.095f,.132f},Visor,[&](int i,int,float a){
            const float r=.824f-.129f*i;
            return lens(a,r,.020f-.011f*r*r);
        });
        const V hinge=centre+.039f*s*right;
        g.cylinder(hinge-.005f*forward,hinge+.011f*forward,.008f,c.trim,12);
        g.cylinder(hinge-.007f*forward,{.095f*s,1.808f,.033f},.009f,leather,10,Matte);
    }
}

void Headwear(Suit& g,int hat,UniformColors c){
    g.joint=Head;
    if(hat>=Appearance::PilotGoggles)return FlightBand(g,hat,c);
    const int n=g.distantLOD?16:48;
    const bool beret=hat==2,officer=hat==3,knit=hat==4;
    const V crown=officer?c.shade:c.cloth;
    auto band=[&](float y,float h,float rx,float rz,V tint,int finish){
        g.loft(4,n,tint,finish,[&](int i,int,float a){
            const float r=(i==0 || i==3)?.96f:1.f;
            const float t=i==0?0.f:i==1?.12f:i==2?.88f:1.f;
            return V(rx*r*std::cos(a),y+t*h,.006f+rz*r*std::sin(a));
        },false);
    };
    if(beret){
        // A dropped side and a swept-back crease leave the cap badge high.
        g.loft(9,n,crown,Fabric,[&](int i,int,float a){
            constexpr float r[]={.94f,1.11f,1.16f,1.18f,1.12f,.95f,.71f,.39f,.1f};
            const float x=std::cos(a),z=std::sin(a);
            return V(.096f*r[i]*x+.019f*std::sin(pi*i/8.f),1.788f+.011f*i-x*r[i]*.022f,
                     .106f*r[i]*z-.005f);
        });
        band(1.783f,.024f,.091f,.11f,seal,Matte);
    }else if(officer){
        g.loft(6,n,c.cloth,Fabric,[&](int i,int,float a){
            constexpr float r[]={1.f,1.08f,1.34f,1.33f,1.23f,.36f};
            constexpr float y[]={1.812f,1.831f,1.862f,1.87f,1.877f,1.879f};
            return V(.095f*r[i]*std::cos(a),y[i]+.016f*r[i]*std::sin(a),.112f*r[i]*std::sin(a));
        });
        band(1.78f,.062f,.095f,.115f,seal,Matte);
        band(1.797f,.007f,.097f,.117f,gold,Metal);
    }else{
        g.loft(11,n,crown,Fabric,[&](int i,int,float a){
            float t=.153f*i,r=std::cos(t);
            const float seam=knit?.0015f*std::sin(20*a):.0016f*std::cos(6*a);
            return V((.096f+seam)*r*std::cos(a),1.795f+.094f*std::sin(t),
                     .007f+(.114f+seam)*r*std::sin(a));
        });
        if(knit)band(1.771f,.045f,.102f,.12f,c.shade,Fabric);
        else{
            band(1.784f,.019f,.101f,.12f,c.shade,Fabric);
            g.oval({0,1.889f,.007f},{.009f,.006f,.009f},c.shade,12,8);
        }
    }
    if(officer || hat==1){
        // Curved brim rolled down at each temple, sewn into the sweatband.
        g.loft(4,n,officer?graphite:c.shade,Matte,[&](int i,int,float a){
            const float r=i==0 || i==3?.94f:1.f;
            const float x=r*std::cos(a),z=r*std::sin(a);
            return V(.091f*x,1.791f+.003f*i-.019f*x*x-.009f*z,.107f+.074f*z);
        });
        if(officer)for(float s:{-1.f,1.f}){
            V pin(s*.095f,1.801f,.017f);
            g.cylinder(pin-.003f*s*X,pin+.002f*s*X,.008f,gold,12);
        }
    }
    if(!knit){
        const V p=beret?V(-.04f,1.827f,.109f):V(0,1.825f,officer?.121f:.117f);
        const float r=officer?.018f:.013f;
        g.cylinder(p-.01f*Z,p+.002f*Z,r,officer?gold:graphite,16);
        g.cylinder(p+.001f*Z,p+.003f*Z,.72f*r,officer?blue:gold,6);
        if(officer)g.cylinder(p+.002f*Z,p+.005f*Z,.44f*r,gold,5);
    }else g.box({-.033f,1.793f,.122f},{.029f,.016f,.008f},.004f,c.trim,Fabric);
}

void Jewelry(Suit& g,bool woman,const Appearance::Look& look){
    const auto kind=look[Appearance::Accessory];
    g.joint=Head;
    if(kind==3){
        const float eyeY=1.735f+.009f*look.Unit(Appearance::EyeHeight);
        for(float s:{-1.f,1.f}){
            // Inset smoked lenses in a fine brass frame. Matching brow bar
            // and nose bridge clear the tip even on longer nose profiles.
            V p(.038f*s,eyeY,.12f);
            for(int lens=0;lens<2;++lens){
                const float f=lens?.92f:1.f;
                g.loft(3,g.distantLOD?12:28,lens?V(.016f,.045f,.058f):gold,Metal,[&](int i,int,float a){
                    const float x=std::cos(a),y=-std::sin(a);
                    return p+V(.032f*x*f,.023f*y*f+.003f*x*s,.002f*(i+lens)-.012f*x*s);
                });
            }
            g.cylinder(p+.03f*s*X-.011f*Z,{s*.084f,1.75f,.012f},.002f,gold,6);
        }
        for(float h:{.006f,.016f})
            g.cylinder({-.014f,eyeY+h,.133f},{.014f,eyeY+h,.133f},.002f,gold,6);
    }else if(kind==4){
        for(float s:{-1.f,1.f}){
            const V ear(.085f*s,1.729f,.004f);
            g.oval(ear,{.023f,.046f,.04f},graphite,18,10);
            g.cylinder(ear+.012f*s*X,ear+.026f*s*X,.032f,grey,16);
            g.cylinder(ear+.024f*s*X,ear+.028f*s*X,.025f,seal,16);
            g.box(ear+.028f*s*X,{.003f,.004f,.027f},0,cyan,Lamp);
        }
        g.cylinder({-.092f,1.714f,.022f},{-.068f,1.668f,.102f},.003f,graphite,8);
        g.cylinder({-.068f,1.668f,.102f},{-.029f,1.68f,.124f},.003f,graphite,8);
        g.oval({-.029f,1.68f,.124f},{.012f,.007f,.008f},seal,12,8,Matte);
    }else{
        g.joint=Body;
        if(kind==2){
            // Drape the ribbon across the actual collar width. A high
            // knit needs more clearance than a sailor or open neckline.
            const int top=Bodice(look);
            const bool open=OpenCollar(look);
            if(open)g.joint=Head;
            const float rx=open?(woman?.061f:.067f):top==7?.102f:top>=4?.100f:woman?.079f:.082f;
            const float rz=open?(woman?.069f:.073f):top==7?.100f:top>=4?.092f:woman?.076f:.080f;
            auto band=[&](float t,float a,float bias){
                const float front=std::max(0.f,std::sin(a));
                const float y=open?1.581f-.003f*front*front:1.578f-.009f*front*front;
                const float taper=(open?.45f:top==7?0.f:.25f)*t;
                return V((rx-taper+bias)*std::cos(a),y+t,-.011f+(rz-taper+bias)*std::sin(a));
            };
            const int n=g.distantLOD?16:48;
            g.loft(5,n,seal,Matte,[&](int i,int,float a){
                return band(.004f*(i-2),a,i==0 || i==4?-.001f:0.f);
            },false);
            for(float side:{-1.f,1.f})g.loft(2,n,gold,Metal,[&](int i,int,float a){
                return band(.006f*side+i*.0008f,a,.0004f);
            },false);
            const V p=band(0,pi*.5f,open?.004f:0.f);
            g.cylinder(p-.003f*Z,p+.003f*Z,.010f,gold,12);
            g.oval(p+.003f*Z,{.0074f,.0074f,.003f},V(.006f,.142f,.148f),14,8,Metal);
            return;
        }
        const float bottom=kind==1?1.447f:1.397f;
        const bool open=OpenCollar(look);
        const float radius=kind==1?.0056f:.0028f;
        const int steps=g.distantLOD?24:96;
        auto arc=[&](float a){
            // The chain rests on the outside of a standing collar. With
            // an open neckline the same chain sits closer to the skin.
            const float z=std::sin(a),r=open?.092f:.103f;
            const float x=r*std::cos(a);
            const float peak=open?1.549f:1.551f;
            const float y=glm::mix(peak,bottom,std::max(0.f,z-.14f)/.86f);
            V center(x,y,-.009f+r*z);
            if(z>0)center=glm::mix(center,ShirtPoint(x,y,woman,.024f),glm::smoothstep(0.f,.15f,z));
            return center;
        };
        // Alternating links cut into a swept chain, with one small bezel.
        g.loft(steps+1,6,gold,Metal,[&](int i,int,float a){
            const float phi=2*pi*i/steps;
            const auto t=glm::normalize(arc(phi+.01f)-arc(phi-.01f));
            const auto side=glm::normalize(glm::cross(Y,t));
            const float r=i%2?.78f*radius:radius;
            return arc(phi)+r*(side*std::cos(a)+glm::cross(side,t)*std::sin(a));
        },false);
        if(kind==5){
            const auto p=arc(pi*.5f)-.017f*Y+.006f*Z;
            g.cylinder(p-.008f*Z,p+.002f*Z,.019f,gold,8);
            g.cylinder(p+.001f*Z,p+.006f*Z,.014f,V(.015f,.252f,.209f),8);
        }
    }
}

// New powered layers leave the original shoulder rails, headlamp mounts,
// chest display, air returns and glove sockets available for station gear.
void PressureGear(Suit& g,bool woman,int suit,int armor,UniformColors c){
    const int n=g.distantLOD?10:26;
    const V shell=armor==1?grey:armor==2?V(.18f,.256f,.30f):V(.117f,.132f,.157f);
    for(int i=0;i<2;++i){
        const float s=i?-1.f:1.f;
        if(suit==1){
            // Insulated accordion gaiters, each bridged by a raised tape.
            g.joint=ArmX+2*i;
            const V arm(.322f*s,1.276f,0);
            const V axis=glm::normalize(V(-s*.05f,.32f,0));
            const float r=woman?.095f:.11f;
            if(!g.distantLOD)g.bellows(arm,axis,6,.014f,r,c.cloth);
            g.cylinder(arm-.009f*axis,arm+.008f*axis,r*1.02f,c.trim,n,Matte);
            g.joint=ShinX+2*i;
            const V ankle(.145f*s,.204f,0);
            if(!g.distantLOD)g.bellows(ankle,Y,5,.019f,.116f,c.cloth);
            g.cylinder(ankle+.003f*Y,ankle+.02f*Y,.118f,c.trim,n,Matte);
        }else if(suit==2){
            // Recovery yoke, retroreflective stripes and paired pack beacons.
            g.joint=Body;
            const V bar(.164f*s,1.603f,-.244f);
            g.box(bar,{.083f,.056f,.099f},.016f,graphite);
            g.cylinder(bar+.016f*Y,bar+.065f*Y,.033f,V(1.4f,.301f,.041f),n,Lamp);
            g.cylinder(bar+.063f*Y,bar+.069f*Y,.034f,rim,n,Metal);
            const V chest(.17f*s,1.5f,.132f);
            g.box(chest,{.066f,.051f,.084f},.015f,c.trim,Fabric);
            g.box(chest+.042f*Z,{.044f,.016f,.005f},0,seal,Matte);
            g.joint=ArmX+2*i;
            const V arm(.316f*s,1.32f,0);
            const V axis=glm::normalize(V(-s*.05f,.32f,0));
            for(float h:{0.f,.046f})
                g.cylinder(arm+h*axis,arm+(h+.024f)*axis,woman?.101f:.117f,c.trim,n,Metal);
        }else if(suit==3){
            // Twin telemetry pods, with transverse louvers and light strips.
            g.joint=Body;
            const V pack(.208f*s,1.314f,-.285f);
            g.box(pack,{.107f,.497f,.193f},.038f,graphite,Metal);
            g.box(pack-.093f*Z,{.081f,.437f,.036f},.015f,c.shade,Metal);
            g.box(pack-.114f*Z,{.014f,.263f,.007f},0,cyan,Lamp);
            if(!g.distantLOD)for(int k=0;k<7;++k)
                g.box(pack+s*.051f*X+Y*(.14f-.04f*k),{.015f,.009f,.129f},0,rim,Metal);
            g.joint=ForearmX+2*i;
            const V gauge(.354f*s,1.043f,woman?.08f:.086f);
            g.box(gauge,{.109f,.118f,.043f},.014f,rim,Metal);
            g.box(gauge+.023f*Z,{.091f,.095f,.009f},.006f,seal);
            for(int j=0;j<3;++j)
                g.box(gauge+.029f*Z+(.022f*j-.022f)*Y,{.061f-.014f*j,.008f,.004f},0,cyan,Lamp);
        }
        if(!armor)continue;
        // Half-shell greaves follow the calf instead of a box spanning
        // the flex joint. Higher sets add hard thigh and flank coverage.
        g.joint=ShinX+2*i;
        const float w=woman?.96f:1.f;
        g.loft(6,n,shell,Metal,[&](int k,int,float a){
            constexpr float y[]={.232f,.241f,.277f,.322f,.374f,.392f};
            constexpr float r[]={.094f,.11f,.115f,.122f,.12f,.097f};
            const float h=armor==1?.77f:1.f;
            const float edge=std::max(0.f,std::sin(a));
            return V(s*.145f+w*r[k]*std::cos(a),.32f+(y[k]-.32f)*h,
                     r[k]*std::sin(a)+edge*(armor==3?.049f:.026f));
        },false);
        const V shank(s*.145f,.313f,armor==3?.165f:.143f);
        g.box(shank,{.076f,.098f,.017f},.008f,graphite,Matte);
        for(int j=0;j<armor;++j)
            g.box(shank+.01f*Z+Y*(.024f-.022f*j),{.051f,.008f,.006f},0,c.trim,Metal);
        if(armor==1)continue;
        g.joint=ThighX+2*i;
        const V thigh(s*.143f,.745f,.121f);
        g.box(thigh,{.164f,.202f,.049f},.023f,shell,Metal);
        g.box(thigh+.022f*Z,{.127f,.162f,.019f},.008f,c.shade,Matte);
        if(!g.distantLOD)for(float x:{-.059f,.059f})for(float y:{-.074f,.074f}){
            const V rivet=thigh+V(x,y,.029f);
            g.cylinder(rivet,rivet+.005f*Z,.005f,rim,8);
        }
        if(armor==2)continue;
        g.joint=Body;
        for(int j=0;j<3;++j){
            const V flank(s*(.211f+.005f*j),1.135f+.059f*j,.043f);
            g.box(flank,{.075f,.066f,.19f},.019f,shell,Metal);
            g.box(flank+.091f*Z,{.043f,.017f,.017f},.007f,c.trim,Metal);
        }
        g.joint=ForearmX+2*i;
        const V forearm(s*(woman?.406f:.421f),1.043f,.009f);
        g.box(forearm,{.053f,.148f,.105f},.014f,shell,Metal);
        g.box(forearm+s*.027f*X,{.009f,.112f,.014f},0,c.trim,Metal);
    }
}
}

// Two overlapping pairs fold up behind the shoulders. The anchor stays
// on the torso as the head turns, and the folded span fits the suit aisle.
static void FairyWings(Suit& g){
    g.joint=Body;
    const V root(.042f,1.468f,-.092f),vein(.026f,.205f,.29f),pearl(.71f,.94f,.90f);
    const int rows=g.distantLOD?9:22,sides=g.distantLOD?8:20;
    for(float side:{-1.f,1.f})for(bool high:{false,true}){
        const V base=root*V(side,1,1);
        const V along(high?.212f:.268f,high?.364f:.155f,0);
        const V across=glm::normalize(V(-along.y,along.x,0));
        auto point=[&](float t,float u,float depth){
            const float wave=std::sin(pi*t);
            const float width=(high?.065f:.055f)*(.028f+std::sqrt(std::max(0.f,wave))*(.54f+.91f*t));
            V p=along*t+across*((high?.033f:-.027f)*wave+width*u);
            p.z=(high?-.086f:-.057f)*t+wave*(.012f*u+.0035f*depth)+.00065f*depth;
            p.x*=side;
            return base+p;
        };
        const auto first=g.mesh.vertices.size();
        g.loft(rows,sides,vein,Metal,[&](int i,int,float a){
            return point(float(i)/(rows-1),std::cos(a),-side*std::sin(a));
        });
        for(int i=0;i<rows;++i)for(int j=0;j<sides;++j){
            const float t=float(i)/(rows-1),u=std::cos(j*2*pi/sides);
            const float rim=glm::smoothstep(.73f,.985f,std::abs(u));
            const V tint=glm::mix(high?V(.102f,.77f,.67f):V(.117f,.36f,.73f),V(.54f,.22f,.75f),t);
            auto& v=g.mesh.vertices[first+i*sides+j];
            v.color=glm::mix(tint,vein,rim);
            if(t>.62f && t<.85f && std::abs(u)<.34f)v.color=pearl;
        }
        if(g.distantLOD)continue;
        for(float branch:{-1.f,0.f,1.f}){
            V prev=base;
            for(int j=1;j<=10;++j){
                const float t=j*.097f;
                const V next=point(t,branch*.92f*t,1.f);
                g.cylinder(prev,next,.00144f,branch==0?pearl:vein,6,Metal);
                prev=next;
            }
        }
    }
}

Mesh Wardrobe(bool detailed,Style style,const Appearance::Look& look){
    if((style!=Style::Man && style!=Style::Woman) || !look.Valid())return {};
    Suit g(style);
    g.distantLOD=!detailed;
    const auto c=Uniform(look,!look[Appearance::Mode]);
    if(look[Appearance::Mode]){
        const bool woman=style==Style::Woman;
        if(Bodice(look)>=Appearance::Brassiere)FittedBodice{woman,Bodice(look)}.Details(g,c);
        else if(Bodice(look))Shirt(g,woman,look,c);
        if(look[Appearance::Bottom] && look[Appearance::Bottom]<Appearance::Briefs)
            LowerCut(g,woman,look[Appearance::Bottom],c);
        if(look[Appearance::Hat])Headwear(g,look[Appearance::Hat],c);
        if(look[Appearance::Accessory])Jewelry(g,style==Style::Woman,look);
        if(look[Appearance::Species]==Appearance::Fairy)FairyWings(g);
    }else PressureGear(g,style==Style::Woman,look[Appearance::Suit],look[Appearance::Armor],c);
    return std::move(g.mesh);
}
