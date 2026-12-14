// Included inside LuxuryMesh::Yacht. Local +X points from the headboard
// towards the aisle. Heights are measured from the pressure floor.
void bespokeBerth(bool grand=false){
    constexpr float pi=3.14159265f;
    const V blanket=grand?(night?V(.745f,.665f,.628f):V(.932f,.89f,.81f)):
                          (night?V(.326f,.286f,.371f):V(.934f,.876f,.755f));
    const V pearl=night?V(.724f,.626f,.611f):V(.987f,.942f,.84f);
    const V velvet=grand?(night?V(.34f,.012f,.032f):V(.015f,.132f,.144f)):
                         (night?V(.234f,.048f,.106f):V(.032f,.159f,.168f));
    const V braid=night?V(.741f,.322f,.175f):V(.787f,.56f,.244f);
    const V contrast=night?V(.038f,.042f,.09f):V(.204f,.394f,.39f);
    auto pt=[&](float x,float h,float z){return at(berthX+x,h,berthZ+z);};
    constexpr float width=2*berthHalfWidth,length=2*berthHalfLength;
    const auto pillowZ=[](int slot){return BerthLane(slot)-berthZ;};
    // Keep the aft edge of the rigid frame clear of the airlock jamb.
    // The quilt hangs slightly farther over that side of the mattress.
    constexpr float frameWidth=width-.116f,frameZ=.05f,headWidth=width-.14f;
    // The plinth is recessed beneath a floating timber surround. Leave a
    // shadow gap between the two metals so the warm footlight stays visible.
    box(pt(0,.143f,0),{length-.272f,.259f,width-.29f},timber,.048f,wood);
    box(pt(0,.279f,0),{length-.188f,.023f,width-.215f},glow*.68f,.006f,lamp);
    box(pt(0,.323f,frameZ),{length,.074f,frameWidth},night?ink:timber,.032f,wood);
    box(pt(0,.364f,frameZ),{length-.004f,.016f,frameWidth-.006f},trim,.007f,brass);
    box(pt(0,.459f,frameZ),{length-.03f,.185f,frameWidth-.03f},linen,.072f,weave);

    // A low, open partition leaves the aft panorama and pillows visible.
    auto screen=[&](float x,float h){return at(-2.763f+x,h,-2.08f);};
    box(screen(0,.341f),{1.904f,.652f,.102f},timber,.032f,wood);
    box(screen(0,.67f),{1.904f,.017f,.116f},trim,.006f,brass);
    box(screen(0,.697f),{1.904f,.043f,.12f},marble,.014f,stone);
    if(!b.detail){
        box(pt(.26f,.615f,frameZ),{1.662f,.16f,frameWidth},blanket,0,weave);
        box(pt(.646f,.706f,frameZ),{.556f,.024f,frameWidth},velvet,0,silk);
        box(pt(-1.091f,1.073f,0),{.135f,1.54f,headWidth},velvet,0,leather);
        for(int slot=0;slot<berthSpots;++slot){
            if(grand)box(pt(-.923f,.974f,pillowZ(slot)),{.185f,.607f,.762f},velvet,0,weave);
            box(pt(-.78f,.714f,pillowZ(slot)),{.407f,.34f,.697f},pearl,0,weave);
        }
        for(int i=0;i<5;++i)box(screen(-.81f+i*.18f,1.652f),{.036f,1.884f,.047f},trim,0,brass);
        return;
    }

    // Channels follow either a shallow crown or a stepped Art Deco fan.
    // Each pillow has its own bank of flutes and a reading light above it.
    box(pt(-1.126f,.895f,0),{.079f,1.18f,headWidth},timber,.022f,wood);
    constexpr int channels=5*berthSpots;
    constexpr float pitch=headWidth/channels;
    auto crown=[&](int j){
        const float z=j*pitch;
        return night?1.785f+.031f*(channels/2-std::abs(j)):1.925f-.12f*z*z;
    };
    for(int j=-channels/2;j<=channels/2;++j){
        const float z=j*pitch;
        const float top=crown(j);
        const V fabric=night?(std::abs(j)<4?velvet:contrast):velvet;
        box(pt(-1.126f,(top+1.4f)*.5f,z),{.077f,top-1.4f,pitch},timber,0,wood);
        box(pt(-1.068f,top-.005f,z),{.09f,.022f,pitch},trim,.005f,brass);
        box(pt(-1.085f,top+.013f,z),{.025f,.013f,pitch},glow*.56f,0,lamp);
        auto flute=[&](int k,int row){
            const float u=k/6.f;
            const float h=row==0?.41f:row==1?top-.075f:top-.017f;
            const float bulge=.012f+(row==2?.033f:.054f)*std::sin(pi*u);
            return pt(-1.088f+bulge,h,z+pitch*(u-.5f));
        };
        for(int k=0;k<6;++k)for(int row=0;row<2;++row){
            const float sheen=.84f+.22f*std::sin(pi*(k+.5f)/6.f);
            b.quad(flute(k,row),flute(k,row+1),flute(k+1,row+1),flute(k+1,row),
                   fabric*sheen,leather);
        }
        if(j<channels/2){
            const float h=std::min(top,crown(j+1));
            box(pt(-1.077f,(h+.423f)*.5f,z+.5f*pitch),{.012f,h-.462f,.005f},trim,0,brass);
        }
    }

    for(int slot=0;slot<berthSpots;++slot){
        const float z=pillowZ(slot);
        auto fixture=[&](float y){return pt(-.918f,y,z);};
        box(pt(-1.024f,1.665f,z),{.043f,.286f,.102f},trim,.016f,brass);
        b.tube(pt(-1.022f,1.665f,z),fixture(1.665f),.023f,trim,brass,12);
        b.cone(fixture(1.54f),fixture(1.79f),.057f,night?.057f:.04f,
               night?V(.976f,.501f,.271f):V(1.088f,.778f,.464f),lamp,16);
        for(float end:{-1.f,1.f}){
            const float h=1.665f+.125f*end;
            b.tube(fixture(h-.012f),fixture(h+.012f),end<0 || night?.064f:.046f,trim,brass,16);
        }
        for(int i=0;i<8;++i){
            const float a=i*pi*.25f;
            const V d(std::cos(a),0,std::sin(a));
            b.tube(fixture(1.54f)+.057f*d,fixture(1.79f)+(night?.057f:.04f)*d,.003f,trim,brass,5);
        }
    }

    // Match the raised quilting on the runner and on the folded cuff
    // to the same curved surface. Both long edges fall over the mattress.
    constexpr float foot=berthHalfLength-.006f;
    auto cloth=[&](float x,float t,float lift){
        float a=std::abs(t);
        const float turn=glm::smoothstep(.87f,1.f,a);
        const float toe=glm::smoothstep(foot-.097f,foot,x);
        const float quilt=grand?.009f*std::sin(14.f*x+12.f*t)*std::sin(14.f*x-12.f*t):
            .006f*std::cos(19.f*x+19.f*t)*std::cos(19.f*x-19.f*t);
        const float folds=.0038f*std::sin(29.f*t+4.f*x)+.003f*std::sin(23.f*x+3.f*t)
            +(grand?.011f*std::sin(16*t+1.6f*x)*std::sin(6*x+3*t):0.f);
        const float h=.689f+.008f*(1.f-t*t)+quilt+folds;
        const float tuck=grand?0.f:.11f*glm::smoothstep(.74f,.92f,x)*glm::smoothstep(.84f,1.f,-t);
        return pt(x+.003f*turn*std::cos(x*12.f)+toe*lift*.24f,
                  h-.163f*turn-.122f*toe+lift*(1.f-.77f*turn),
                  t*(berthHalfWidth+.06f*turn*lift)+tuck);
    };
    constexpr int along=32,across=44;
    // Share grid points across adjacent quads, the rolled hem and foot binding.
    V grid[along+1][across+1];
    for(int j=0;j<=across;++j){
        const float t=j*(2.f/across)-1.f;
        const float start=-.554f+.014f*t*t,end=foot-.016f*std::pow(t,8.f);
        for(int i=0;i<=along;++i)grid[i][j]=cloth(glm::mix(start,end,float(i)/along),t,0);
    }
    const auto sheet=[&](int i,int j){return grid[i][j];};
    for(int i=0;i<along;++i)for(int j=0;j<across;++j){
        b.quad(sheet(i,j),sheet(i,j+1),sheet(i+1,j+1),sheet(i+1,j),blanket,weave);
    }
    // Roll the hem back beneath the visible overhang. This closes the view
    // under the duvet from a seated or crouching perspective.
    for(int i=0;i<along;++i)for(float side:{-1.f,1.f}){
        const int j=side<0?0:across;
        const V inset(0,-.027f,-side*.067f);
        const V a=sheet(i,j),c=sheet(i+1,j);
        if(side>0)b.quad(a,a+inset,c+inset,c,blanket,weave);
        else b.quad(a,c,c+inset,a+inset,blanket,weave);
    }
    for(int j=0;j<across;++j){
        const V inset(-.076f,-.032f,0);
        const V a=sheet(along,j),c=sheet(along,j+1);
        b.quad(a,c,c+inset,a+inset,blanket,weave);
    }
    auto band=[&](const auto& section,int rows,int material){
        for(int i=0;i<rows-1;++i)for(int j=0;j<across;++j){
            auto p=[&](int k,int m){
                const float t=m*(2.f/across)-1.f;
                return cloth(section[k].x, t, section[k].y);
            };
            const int color=int(section[i].z);
            b.quad(p(i,j),p(i,j+1),p(i+1,j+1),p(i+1,j),color==0?pearl:color==1?velvet:
                   color==2?braid:contrast,color==2?silk:material);
        }
    };
    // Lay the turned cuff flat under the life-support packs.
    const V cuff[]={{-.573f,-.15f,0},{-.59f,.009f,0},{-.554f,.018f,0},{-.493f,.019f,0},
                    {-.349f,.014f,0},{-.315f,.013f,2},{-.305f,.014f,0},{-.288f,.011f,0},{-.286f,-.007f,0}};
    band(cuff,9,weave);
    const V runner[]={{.365f,-.008f,1},{.37f,.021f,1},{.393f,.023f,2},{.4f,.023f,1},
        {.413f,.022f,2},{.431f,.024f,1},{.488f,.026f,1},{.55f,.026f,1},{.616f,.025f,1},
        {.681f,.025f,1},{.74f,.024f,1},{.8f,.026f,1},{.861f,.023f,2},{.879f,.024f,1},
        {.892f,.023f,2},{.899f,.023f,1},{.922f,.021f,1},{.926f,-.008f,1}};
    if(!grand)band(runner,18,silk);
    else {
        // A weighted velvet throw follows the quilt, then rolls over the
        // end of the mattress. The two narrow bands follow the same folds.
        constexpr float profile[][3]={
            {.39f,-.013f,1},{.382f,.02f,1},{.405f,.033f,2},{.42f,.033f,1},
            {.461f,.032f,2},{.47f,.032f,1},{.55f,.034f,1},{.64f,.036f,1},
            {.73f,.035f,1},{.82f,.033f,1},{.91f,.039f,1},{.99f,.041f,1},
            {1.035f,.056f,1},{1.073f,.098f,1},{1.10f,.069f,1},
            {1.119f,.023f,1},{1.127f,-.056f,1},{1.129f,-.124f,2},
            {1.129f,-.135f,1},{1.129f,-.158f,2},{1.128f,-.166f,1},
            {1.125f,-.185f,1},{1.114f,-.178f,1}};
        constexpr int rows=sizeof(profile)/sizeof(*profile);
        V drape[rows][across+1];
        for(int i=0;i<rows;++i){
            const auto& p=profile[i];
            for(int j=0;j<=across;++j){
                const float t=j*(2.f/across)-1.f;
                V q=cloth(std::min(p[0],foot),t,p[1]);
                q.z+=.009f*t;
                if(p[0]>foot){
                    const float r=1.f-glm::smoothstep(-.18f,.04f,p[1]);
                    q.x=berthX+p[0]+.011f*r*std::sin(26*t+.5f);
                    const float drop=glm::smoothstep(.87f,1.f,std::abs(t));
                    q.y=ExplorerCabin::deck+.572f+p[1]-.163f*drop*(1.35f-.72f*r)+.012f*std::sin(16*t+.4f);
                }
                drape[i][j]=q;
            }
        }
        V normals[2][across+1];
        for(int i=0;i<rows;++i){
            for(int j=0;j<=across;++j){
                const V dx=drape[std::min(i+1,rows-1)][j]-drape[std::max(i-1,0)][j];
                const V dz=drape[i][std::min(j+1,across)]-drape[i][std::max(j-1,0)];
                normals[i%2][j]=glm::normalize(glm::cross(dz,dx));
            }
            if(!i)continue;
            for(int j=1;j<=across;++j){
                const bool piping=profile[i-1][2]==2 || j==3 || j==across-2;
                auto emit=[&](int r,int c){
                    b.vertex(drape[r][c],normals[r%2][c],piping?braid:velvet,piping?silk:weave);
                };
                emit(i-1,j-1);emit(i-1,j);emit(i,j);
                emit(i-1,j-1);emit(i,j);emit(i,j-1);
            }
        }
    }

    // Puffed rectangular pillows with gathered corners and a sewn welt.
    auto pillow=[&](V origin,V half,float lean,V color,int fabric){
        const V u(std::cos(lean),-std::sin(lean),0),v(std::sin(lean),std::cos(lean),0);
        constexpr float height[]={-.98f,-.69f,-.17f,-.054f,.054f,.17f,.78f,1.f};
        constexpr float size[]={.47f,.812f,.964f,1.f,1.f,.964f,.785f,.38f};
        V rings[8][24];
        for(int k=0;k<24;++k){
            const float a=(k%24)*pi/12.f,x=std::cos(a),z=std::sin(a);
            const float radius=1.f/std::pow(x*x*x*x+z*z*z*z,.25f);
            const float gather=.035f*std::sin(7*a);
            for(int row=0;row<8;++row){
                const float r=size[row]*radius,dimple=gather*std::abs(height[row]);
                rings[row][k]=origin+half.x*r*x*u+half.y*(height[row]+dimple)*v+V(0,0,half.z*r*z);
            }
        }
        const auto point=[&](int row,int k){return rings[row][k%24];};
        V normals[8][24];
        for(int i=0;i<8;++i)for(int k=0;k<24;++k){
            const V lo=i?point(i-1,k):origin-v*half.y;
            const V hi=i<7?point(i+1,k):origin+v*(1.087f*half.y);
            normals[i][k]=glm::normalize(glm::cross(hi-lo,point(i,k+1)-point(i,k+23)));
        }
        const auto emit=[&](int i,int k,bool welt=false){
            b.vertex(point(i,k),normals[i][k%24],welt?braid:color,welt?silk:fabric);
        };
        for(int k=0;k<24;++k){
            for(int i=0;i<7;++i){
                const bool w=i==3;
                emit(i,k,w);emit(i+1,k,w);emit(i+1,k+1,w);
                emit(i,k,w);emit(i+1,k+1,w);emit(i,k+1,w);
            }
            b.vertex(origin+v*(1.087f*half.y),v,color,fabric);emit(7,k+1);emit(7,k);
            b.vertex(origin-v*half.y,-v,color,fabric);emit(0,k);emit(0,k+1);
        }
    };
    // The low incline leaves space for the pack while supporting the helmet.
    for(int slot=0;slot<berthSpots;++slot){
        if(grand){
            pillow(pt(-.93f,.974f,pillowZ(slot)),{.328f,.098f,.387f},1.43f,slot==1?contrast:velvet,weave);
            pillow(pt(-.715f,.765f,pillowZ(slot)),{.239f,.141f,.36f},.57f,pearl,weave);
        }else pillow(pt(-.79f,.713f,pillowZ(slot)),{.221f,.164f,.35f},.11f,pearl,weave);
    }
    if(grand)for(float s:{-1.f,1.f})
        pillow(pt(-.49f,.851f,s*berthPitch*.5f),{.161f,.096f,.161f},1.17f,velvet,weave);

    // Openwork partition, densest beside the hull. A low stepped fan
    // leaves a view into the suite from the central corridor.
    box(screen(-.313f,2.576f),{1.254f,.045f,.099f},trim,.014f,brass);
    for(int i=0;i<7;++i){
        const float offset=i*.156f-.817f;
        auto rib=[&](int j){
            const float t=j/8.f;
            const float drift=night?(.5f-std::abs(t-.5f))*.317f:
                             .103f*std::sin(t*6.2831853f+i*.182f);
            return screen(offset+drift,.715f+t*1.843f);
        };
        for(int j=0;j<8;++j){
            const bool accent=i%3==0;
            b.beam(rib(j),rib(j+1),accent?.019f:.011f,.019f,
                   accent?trim:timber,accent?brass:wood);
        }
    }
    for(float s:{-1.f,1.f}){
        box(screen(.046f,.341f)+V(0,0,s*.052f),{1.566f,.421f,.003f},velvet,0,leather);
        for(float d:{-1.f,1.f})
            box(screen(.046f,.341f+.213f*d)+V(0,0,s*.053f),{1.576f,.007f,.004f},trim,0,brass);
    }
}
