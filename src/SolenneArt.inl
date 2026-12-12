    // Each relief is drawn in its own wall plane. Depth is measured toward
    // the viewer from the back of the frame, so inlays cast real shadows.
    void galleryWall(float side){
        using P=glm::vec2;
        const V foil(.94f,.632f,.243f),champagne(.97f,.794f,.501f);
        const V azure(.047f,.104f,.167f),jade(.027f,.206f,.218f);
        auto point=[&](P p,float d){return at(side*(3.73f-d),1.765f+p.y,.385f+side*p.x);};
        auto plaque=[&](P p,float d,float w,float h,float thickness,V color,int mat,float bevel=0){
            box(point(p,d),{thickness,h,w},color,bevel,mat);
        };
        auto stroke=[&](P a,P c,float d,float w,V color,int mat){
            const P half=.5f*w*glm::normalize(P(a.y-c.y,c.x-a.x));
            b.quad(point(a-half,d),point(c-half,d),point(c+half,d),point(a+half,d),color,mat);
        };
        auto orbit=[&](P centre,P radii,float skew,float d,float w,V color,int mat,int segments){
            auto edge=[&](int j,float border){
                auto u=Fleet::Builder::circle(j,segments);
                return point(centre+P((radii.x+border)*u.x,(radii.y+border)*u.y+skew*u.x),d);
            };
            for(int j=0;j<segments;++j)
                b.quad(edge(j,w),edge(j+1,w),edge(j+1,-w),edge(j,-w),color,mat);
        };
        auto star=[&](P centre,float r,float d){
            for(int j=0;j<8;++j){
                auto tip=[&](int i){
                    auto v=Fleet::Builder::circle(i,8);
                    return point(centre+r*P(v.x*.72f,v.y)*(i%2?.245f:1.f),d);
                };
                b.tri(point(centre,d+.011f),tip(j),tip(j+1),j%2?champagne:glow,j%2?brass:lamp);
            }
        };
        // Shadow box, silk ground and a narrow luminous reveal inside a
        // proud metal lip. The outer edge lines up with the sofa cornice.
        plaque({},.018f,4.446f,1.008f,.036f,timber,wood,.015f);
        plaque({},.041f,4.342f,.922f,.018f,night?V(.017,.029,.084):V(.863,.792,.623),silk);
        for(float s:{-1.f,1.f}){
            plaque({0,s*.478f},.077f,4.412f,.041f,.102f,foil,brass,.009f);
            plaque({s*2.188f,0},.077f,.036f,.915f,.102f,foil,brass,.008f);
            plaque({0,s*.447f},.063f,4.34f,.011f,.019f,light,lamp);
            plaque({s*2.156f,0},.063f,.011f,.891f,.019f,light,lamp);
        }
        if(!night){
            // The low sun sits behind a sequence of folded stone profiles.
            const P sun(.588f,.135f);
            b.tube(point(sun,.049f),point(sun,.071f),.212f,foil,brass,48);
            orbit(sun,P(.212f),0,.074f,.005f,glow,lamp,48);
            orbit(sun,P(.246f),0,.057f,.004f,foil,brass,48);
            for(int j=0;j<32;++j){
                auto v=Fleet::Builder::circle(j,32);
                const P u(v.x,v.y);
                stroke(sun+.258f*u,sun+(j%4?.272f:.289f)*u,.056f,.008f,foil,brass);
            }
            // A different depth and a slightly different fold at each
            // summit give the hills their contrasting sunlit faces.
            auto ridge=[&](std::initializer_list<P> profile,float base,float depth,V tint){
                P a=*profile.begin();
                for(auto it=profile.begin()+1;it!=profile.end();++it){
                    const P c=*it;
                    const float lift=c.y>a.y?.78f:1.13f;
                    V p=point(a,depth),q=point(c,depth);
                    V u=point({a.x,base},depth+.018f),v=point({c.x,base},depth+.018f);
                    b.tri(q,p,u,tint*lift,stone);
                    b.tri(q,u,v,tint*(lift+.13f),stone);
                    b.quad(p,q,point(c,.051f),point(a,.051f),foil,brass);
                    stroke(a,c,depth+.003f,.011f,champagne,brass);
                    a=c;
                }
            };
            ridge({{-2.143f,.132f},{-1.87f,.223f},{-1.71f,.145f},{-1.28f,.347f},
                   {-.96f,.163f},{-.816f,.209f},{-.48f,.058f},{-.174f,.154f},
                   {.241f,-.023f},{.56f,-.089f},{.824f,.033f},{1.03f,.012f},
                   {1.393f,.24f},{1.51f,.189f},{1.78f,.315f},{2.143f,.066f}},
                  -.163f,.078f,V(.223,.338,.357));
            ridge({{-2.143f,.29f},{-1.754f,.117f},{-1.505f,.184f},{-1.26f,.05f},
                   {-.881f,.04f},{-.665f,.135f},{-.313f,-.05f},{.05f,-.115f},
                   {.536f,-.16f},{1.051f,.166f},{1.21f,.088f},{1.44f,.12f},
                   {1.75f,-.043f},{2.143f,.214f}},-.224f,.101f,jade);
            plaque({0,-.32f},.119f,4.286f,.22f,.009f,V(.13,.298,.313),silk);
            ridge({{-2.143f,-.009f},{-1.86f,-.105f},{-1.61f,-.061f},{-1.27f,-.131f},
                   {-.902f,-.03f},{-.661f,-.09f},{-.397f,-.196f},{-.15f,-.254f},
                   {.247f,-.356f},{.963f,-.337f},{1.324f,-.191f},{1.541f,-.114f},
                   {1.881f,.032f},{2.143f,.086f}},-.43f,.131f,azure);
            for(int j=0;j<7;++j){
                const float span=.253f-.022f*j,h=-.215f-.028f*j;
                stroke({sun.x-span,h},{sun.x+span*.77f,h},.155f,.009f,foil,brass);
            }
            star({-.423f,.303f},.067f,.076f);
            star({-.268f,.226f},.036f,.076f);
            return;
        }

        // Nocturne pairs two pleated, stepped fans with an orrery of
        // overlapping brass tracks. Faceted points mark the satellites.
        const V indigo(.057,.048,.146),amethyst(.188,.096,.245);
        for(float s:{-1.f,1.f}){
            for(int j=-7;j<=7;++j){
                const float length=2.105f-.0139f*float(j*j);
                const P a(s*.188f,.009f*j),c(s*length,.056f*j);
                const P w(0,.026f),tip(.041f*s,0);
                const V p=point(a,.064f),crest=point(c+tip,.099f);
                b.tri(p,point(c-w,.062f),crest,j%2?indigo:azure,silk);
                b.tri(p,crest,point(c+w,.062f),j%2?azure:amethyst,silk);
                stroke(c-w,c+tip,.102f,.008f,foil,brass);
                stroke(c+tip,c+w,.102f,.008f,foil,brass);
                if(j%3==0)stroke(a,c,.103f,.008f,trim,brass);
            }
            orbit({},P(1.47f,.276f),.204f*s,.109f+.003f*s,.006f,foil,brass,64);
            star({1.433f*s,.144f*s},.078f,.123f);
            star({1.821f*s,-.088f*s},.038f,.122f);
            star({.922f*s,.34f*s},.052f,.12f);
        }
        b.tube(point({},.052f),point({},.122f),.369f,ink,stone,48);
        orbit({},P(.385f),0,.125f,.007f,champagne,brass,56);
        orbit({},P(.352f),0,.127f,.004f,light,lamp,56);
        // Both arcs meet at the horns. The central ridge is raised to
        // catch the overhead lighting from either end of the aisle.
        auto moon=[&](int j,float fraction){
            const float theta=3.14159265f*(float(j)/32.f-.5f);
            const float x=.082f-(.348f-.186f*fraction)*std::cos(theta);
            return point({x,.294f*std::sin(theta)},.132f+.026f*std::sin(3.14159265f*fraction));
        };
        for(int j=0;j<32;++j){
            b.quad(moon(j,0),moon(j+1,0),moon(j+1,.5f),moon(j,.5f),foil,brass);
            b.quad(moon(j,.5f),moon(j+1,.5f),moon(j+1,1),moon(j,1),champagne,brass);
        }
        star({.112f,.031f},.135f,.143f);
        star({.194f,-.109f},.042f,.142f);
    }
