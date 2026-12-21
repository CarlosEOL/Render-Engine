// Included alongside the facial loft. Distances are bind-space metres.
// Pressure cowls cover ears and crests. Eyes, teeth and markings remain
// visible through the raised visor without changing any saved controls.
V SpeciesIris(unsigned species,V natural){
    switch(species){
    case Appearance::Vampire:return {.92f,.014f,.024f};
    case Appearance::Fairy:return {.19f,.87f,.77f};
    case Appearance::Elf:return {.35f,.60f,.069f};
    case Appearance::Genie:return {1.08f,.71f,.07f};
    case Appearance::Succubus:return {1.f,.30f,.058f};
    case Appearance::Orc:return {.85f,.58f,.037f};
    case Appearance::Merfolk:return {.048f,.68f,.98f};
    case Appearance::Sylvan:return {.83f,.39f,.024f};
    default:return natural;
    }
}

// Sweep a taper along a quadratic curve. The nonzero tip radius keeps
// the cap normals finite on short fangs as well as full-length antlers.
void Crest(Suit& g,V start,V bend,V end,float radius,V base,V tip,int material,bool ridged=false){
    const int rows=g.distantLOD?6:ridged?28:12,sides=g.distantLOD?6:12;
    const auto first=g.mesh.vertices.size();
    g.loft(rows,sides,base,material,[&](int i,int,float a){
        const float t=float(i)/(rows-1);
        const V p=glm::mix(start,bend,t),q=glm::mix(bend,end,t);
        const V axis=glm::normalize(q-p),x=glm::normalize(glm::cross(axis,Z)),y=glm::cross(x,axis);
        const float r=radius*(1.f-.962f*t)*(ridged && i%3==1?.91f:1.f);
        return glm::mix(p,q,t)+r*(std::cos(a)*x+std::sin(a)*y);
    });
    for(int i=0;i<rows;++i){
        V color=glm::mix(base,tip,glm::smoothstep(.15f,1.f,float(i)/(rows-1)));
        if(ridged && i%3==1)color*=.64f;
        for(int j=0;j<sides;++j)g.mesh.vertices[first+i*sides+j].color=color;
    }
}

// Species use one complete pinna each. The same rolled cross-section
// describes both faces of the cartilage, from the embedded root through
// the lobe and concha to the free edge. All measurements below are in mm.
bool SweptEar(unsigned kind){
    return kind==Appearance::Elf || kind==Appearance::Fairy || kind==Appearance::Orc ||
           kind==Appearance::Merfolk || kind==Appearance::Sylvan || kind==Appearance::Succubus;
}

void Auricle(Suit& g,unsigned kind,float s,float scale,V skin,bool detail,const auto& temple){
    const bool fin=kind==Appearance::Merfolk,orc=kind==Appearance::Orc;
    const bool fairy=kind==Appearance::Fairy,elf=kind==Appearance::Elf;
    // Cubic controls measured vertically from the canal. Independent
    // upper and lower margins let the tip curl without twisting the lobe.
    struct Shape {float length,rake;glm::vec4 top,bottom;};
    const Shape shape=elf?Shape{92,52,{12,64,47,64},{-17,-64,38,62}}:
        fairy?Shape{66,34,{12,67,36,74},{-16,-58,18,72}}:
        orc?Shape{71,43,{14,58,37,28},{-18,-62,12,22}}:
        fin?Shape{81,43,{13,44,54,61},{-16,-45,-21,-31}}:
        kind==Appearance::Sylvan?Shape{62,35,{12,57,48,57},{-17,-57,18,54}}:
                                 Shape{63,32,{12,52,43,43},{-17,-57,11,40}};
    const int rows=detail?33:9,sides=detail?(fin?88:52):(fin?24:12);
    const unsigned first=unsigned(g.mesh.vertices.size());
    // Read the actual jaw width, complexion and normal at the insertion,
    // including the user's face sliders. The seam is below the hairline.
    std::array<Vertex,9> roots;
    for(int i=0;i<9;++i)roots[i]=temple(1.692f+.010f*i);
    auto sample=[&](float y){
        const float row=glm::clamp((y-1.692f)*100.f,0.f,8.f);
        const int i=std::min(7,int(row));
        return Vertex{glm::mix(roots[i].position,roots[i+1].position,row-i),
                      glm::normalize(glm::mix(roots[i].normal,roots[i+1].normal,row-i)),
                      glm::mix(roots[i].color,roots[i+1].color,row-i),float(Head),skinFinish};
    };
    auto bump=[](float x){return std::exp(-x*x);};
    auto section=[&](float t,float h,float q){
        const float u=1-t;
        const glm::vec4 weights(u*u*u,3*t*u*u,3*t*t*u,t*t*t);
        const float upper=glm::dot(weights,shape.top),lower=glm::dot(weights,shape.bottom);
        const float y=1.726f+.001f*scale*glm::mix(lower,upper,.5f+.5f*h);
        // Five soft rays fan out from the canal. Scalloping only the
        // outer half leaves a rounded seat against the temple.
        const float ray=fin?.5f+.5f*std::cos(4*pi*h):0;
        const float spread=glm::smoothstep(.32f,1.f,t);
        const float scallop=fin?spread*(10*(1-ray)+13*h*h-5*h):0;
        const float earX=shape.length*t-scallop;
        const float x=std::abs(sample(y).position.x)+.001f*scale*(earX-17.f);
        const float sweep=fin?earX/shape.length:t;
        const float line=11.f-shape.rake*sweep-5.f*h*u+3.f*std::sin(pi*t);
        // Roll the helix over an open concha. A forked antihelix runs
        // into the upper rim. The lower return is fuller near the root.
        const float lobe=bump((h+.72f)/.27f)*bump((t-.26f)/.19f);
        const float rim=bump((std::abs(h)-.81f)/.17f);
        const float fork=bump((h-.16f-t*.64f)/.135f)+.68f*bump((h+.25f-t*.65f)/.16f);
        const float fold=fin?glm::mix(fork,1.3f*ray,spread):fork;
        const float shell=orc?1.23f:fairy?.84f:1.f;
        const float front=4.8f+10.5f*rim+4.6f*fold+6.2f*lobe;
        const float back=7.8f+1.8f*lobe;
        const float thick=.25f+shell*std::sqrt(u)*(q>0?front:back);
        return V(s*x,y,.001f*(line+q*thick));
    };
    g.loft(rows,sides,skin,skinFinish,[&](int i,int,float a){
        return section(float(i)/(rows-1),std::cos(a),-s*std::sin(a));
    },false);
    // Close across the narrow edge, not from a central fan, which would
    // bridge the notches of the merfolk silhouette.
    const unsigned end=first+(rows-1)*sides;
    for(int k=0;k<sides/2;++k){
        const unsigned a=end+k,b=a+1,c=end+sides-1-k,d=end+(sides-k)%sides;
        if(b!=c)g.mesh.indices.insert(g.mesh.indices.end(),{a,c,b});
        if(a!=d)g.mesh.indices.insert(g.mesh.indices.end(),{a,d,c});
    }
    for(auto i=first;i<g.mesh.vertices.size();++i){
        auto& v=g.mesh.vertices[i];
        const auto root=sample(v.position.y);
        const float blend=glm::smoothstep(-.001f,.008f,s*(v.position.x-root.position.x));
        v.normal=glm::normalize(glm::mix(root.normal,v.normal,blend));
        v.color=glm::mix(root.color,skin,blend);
    }
    if(elf){
        // The fastening follows the lower rolled edge on both head sizes.
        const V stud=section(.356f,-.81f,.58643f);
        g.oval(stud,{.0034f,.0034f,.0021f},gold,10,6,Metal);
        const V drop=stud-Y*.013f;
        g.cylinder(stud,drop,.0008f,gold,6);
        g.oval(drop,{.0031f,.0053f,.0031f},{.025f,.48f,.24f},8,6,Metal);
    }
}

void SpeciesDetails(Suit& g,const Appearance::Look& look,bool helmet,float scale,
                    float mouthWidth,float eyeY,const auto& surface,const auto& lipLine){
    const auto kind=look[Appearance::Species];
    const bool ears=!helmet && look[Appearance::Accessory]!=4;
    const bool crown=!helmet && !look[Appearance::Hat];
    const V enamel(.90f,.86f,.72f),ocean(.02f,.62f,.78f),leaf(.16f,.44f,.072f);
    auto fitted=[&](float x,float y,float depth){
        return V(x,y,surface(x,y).z+depth);
    };
    auto jewel=[&](float x,float y,float radius,V c){
        const V p=fitted(x,y,radius*.27f);
        g.oval(p,{radius,radius*1.34f,radius*.55f},gold,10,7,Metal);
        g.oval(p+Z*(.37f*radius),{radius*.72f,radius,radius*.46f},c,8,6,Metal);
    };
    if(kind==Appearance::Genie || kind==Appearance::Succubus){
        const float y=look[Appearance::Hat]?1.770f:1.776f;
        jewel(0,y,kind==Appearance::Genie?.0074f:.0045f,kind==Appearance::Genie?ocean:red);
    }
    for(float s:{-1.f,1.f}){
        const V out=X*s;
        if(ears){
            if(kind==Appearance::Genie || kind==Appearance::Vampire){
                const V anchor(.078f*scale*s,1.708f,.009f);
                const float radius=kind==Appearance::Genie?.018f:.0075f;
                const int sides=g.distantLOD?8:20;
                g.oval(anchor,{.0045f,.005f,.0045f},gold,8,6,Metal);
                auto point=[&](int j){
                    const float a=j*(2*pi/sides);
                    return anchor+radius*((out*.77f+Z*.64f)*std::sin(a)+Y*(std::cos(a)-1.f));
                };
                for(int j=0;j<sides;++j)
                    g.cylinder(point(j),point(j+1),radius*.086f,gold,6);
                if(kind==Appearance::Vampire)
                    g.oval(point(sides/2)-Y*.006f,{.0037f,.007f,.0037f},{.52f,.008f,.014f},8,6,Metal);
            }
        }
        if(kind==Appearance::Vampire || kind==Appearance::Orc){
            const bool tusk=kind==Appearance::Orc;
            const float u=s*(tusk?.72f:.51f),x=u*mouthWidth,y=lipLine(u);
            const V p=fitted(x,y+(tusk?-.006f:.0005f),.0016f);
            Crest(g,p,p+Z*(tusk?.014f:.005f)+Y*(tusk?.006f:-.004f),
                  p+V(s*(tusk?.0036f:-.001f),tusk?.022f:-.0115f,tusk?.014f:.0056f),
                  tusk?.0052f:.0027f,enamel*.72f,enamel,Matte);
        }
        if(crown && kind==Appearance::Succubus){
            const V root(s*.051f,1.804f,.046f),horn(.092f,.018f,.047f);
            Crest(g,root,{s*.13f,1.831f,.062f},{s*.067f,1.907f,-.008f},
                  .0195f,horn,V(.38f,.047f,.071f),Matte,true);
            const V collar(s*.0775f,1.818f,.049f),axis(s*.0033f,.0025f,-.0004f);
            g.cylinder(collar-axis,collar+axis,.0162f,gold,16);
        }
        if(crown && kind==Appearance::Sylvan){
            const V bark(.21f,.068f,.029f),tip(.79f,.54f,.21f);
            Crest(g,{s*.043f,1.808f,.029f},{s*.128f,1.861f,.012f},{s*.106f,1.925f,-.014f},
                  .0125f,bark,tip,Matte,true);
            Crest(g,{s*.085f,1.843f,.017f},{s*.073f,1.863f,.019f},{s*.073f,1.898f,.011f},
                  .007f,bark,tip,Matte);
            Crest(g,{s*.106f,1.87f,.006f},{s*.136f,1.872f,.002f},{s*.146f,1.906f,-.01f},
                  .0054f,bark,tip,Matte);
            for(int k=0;k<3;++k){
                const V sprig(s*(.063f+.009f*k),1.824f+.005f*k,.048f-.008f*k);
                Crest(g,sprig,sprig+out*.017f+Y*(.012f*k),sprig+out*.037f+Y*(.02f*k-.011f),
                      .0074f,leaf*.56f,leaf*1.65f,Matte);
            }
        }
        if(!g.distantLOD && kind==Appearance::Genie && crown){
            for(int k=1;k<=9;++k){
                const auto p=fitted(s*.006f*k,1.778f+.0017f*k,.0012f);
                g.oval(p,{.0031f,.0021f,.002f},gold,8,5,Metal);
            }
        }
        // These luminous dots follow the loft even as the player moves
        // the eyes or changes the cheekbones, complexion and face preset.
        if(!g.distantLOD && (kind==Appearance::Fairy || kind==Appearance::Sylvan || kind==Appearance::Merfolk)){
            for(int k=0;k<9;++k){
                const float x=.024f+.0043f*k;
                const float y=eyeY-.022f+.00087f*k+.0024f*std::sin(k*2.307f);
                const float r=k%3?.00083f:.00164f;
                const V c=kind==Appearance::Fairy?V(.54f,.87f,1.f):kind==Appearance::Sylvan?gold:ocean;
                g.oval(fitted(x*s,y,.00037f),{r,r,.00064f},c,6,4,kind==Appearance::Fairy?Lamp:Metal);
            }
        }
    }
}
