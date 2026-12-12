// Included inside LuxuryMesh::Yacht. Local +X points from the headboard
// towards the aisle. Heights are measured from the pressure floor.
void bespokeBerth(){
    constexpr float pi=3.14159265f;
    const V blanket=night?V(.326f,.286f,.371f):V(.934f,.876f,.755f);
    const V pearl=night?V(.724f,.626f,.611f):V(.987f,.942f,.84f);
    const V velvet=night?V(.234f,.048f,.106f):V(.032f,.159f,.168f);
    const V braid=night?V(.741f,.322f,.175f):V(.787f,.56f,.244f);
    const V contrast=night?V(.038f,.042f,.09f):V(.204f,.394f,.39f);
    auto pt=[&](float x,float h,float z){return at(berthX+x,h,berthZ+z);};
    // The plinth is recessed beneath a floating timber surround. Leave a
    // shadow gap between the two metals so the warm footlight stays visible.
    box(pt(0,.143f,0),{1.814f,.259f,1.398f},timber,.048f,wood);
    box(pt(0,.279f,0),{1.899f,.023f,1.503f},glow*.68f,.006f,lamp);
    box(pt(0,.323f,0),{2.083f,.074f,1.667f},night?ink:timber,.032f,wood);
    box(pt(0,.364f,0),{2.079f,.016f,1.661f},trim,.007f,brass);
    box(pt(0,.459f,0),{2.058f,.185f,1.637f},linen,.072f,weave);

    // A low, open partition leaves the aft panorama and pillows visible.
    auto screen=[&](float x,float h){return at(-2.763f+x,h,-2.08f);};
    box(screen(0,.341f),{1.904f,.652f,.102f},timber,.032f,wood);
    box(screen(0,.67f),{1.904f,.017f,.116f},trim,.006f,brass);
    box(screen(0,.697f),{1.904f,.043f,.12f},marble,.014f,stone);
    if(!b.detail){
        box(pt(.204f,.614f,0),{1.661f,.157f,1.674f},blanket,0,weave);
        box(pt(.658f,.701f,0),{.537f,.023f,1.68f},velvet,0,silk);
        box(pt(-.98f,.92f,0),{.137f,1.246f,1.66f},velvet,0,leather);
        for(float s:{-1.f,1.f}){
            box(pt(-.679f,.736f,s*.38f),{.447f,.321f,.714f},pearl,0,weave);
            box(pt(-.436f,.799f,s*.331f),{.217f,.278f,.445f},contrast,0,silk);
        }
        for(int i=0;i<5;++i)box(screen(-.81f+i*.18f,1.652f),{.036f,1.884f,.047f},trim,0,brass);
        return;
    }

    // Channels follow either a shallow crown or a stepped Art Deco fan.
    // The continuous backing carries the two individual reading lights.
    box(pt(-1.013f,.895f,0),{.079f,1.18f,1.684f},timber,.022f,wood);
    constexpr int channels=13;
    constexpr float pitch=1.658f/channels;
    for(int j=-6;j<=6;++j){
        const float z=j*pitch;
        const float top=night?1.535f+.053f*(6-std::abs(j)):1.692f-.212f*z*z;
        const V fabric=night?(std::abs(j)<4?velvet:contrast):velvet;
        box(pt(-1.013f,(top+1.4f)*.5f,z),{.077f,top-1.4f,pitch},timber,0,wood);
        box(pt(-.955f,top-.005f,z),{.09f,.022f,pitch},trim,.005f,brass);
        box(pt(-.972f,top+.013f,z),{.025f,.013f,pitch},glow*.56f,0,lamp);
        auto flute=[&](int k,int row){
            const float u=k/6.f;
            const float h=row==0?.41f:row==1?top-.075f:top-.017f;
            const float bulge=.012f+(row==2?.033f:.069f)*std::sin(pi*u);
            return pt(-.975f+bulge,h,z+pitch*(u-.5f));
        };
        for(int k=0;k<6;++k)for(int row=0;row<2;++row){
            const float sheen=.84f+.22f*std::sin(pi*(k+.5f)/6.f);
            b.quad(flute(k,row),flute(k,row+1),flute(k+1,row+1),flute(k+1,row),
                   fabric*sheen,leather);
        }
        if(j<6){
            const float h=night?std::min(top,1.535f+.053f*(6-std::abs(j+1))):top;
            box(pt(-.964f,(h+.423f)*.5f,z+.5f*pitch),{.012f,h-.462f,.005f},trim,0,brass);
        }
    }

    for(float side:{-1.f,1.f}){
        const float z=side*.706f;
        auto fixture=[&](float y){return pt(-.796f,y,z);};
        box(pt(-.902f,1.321f,z),{.043f,.335f,.102f},trim,.016f,brass);
        b.tube(pt(-.91f,1.321f,z),fixture(1.321f),.023f,trim,brass,12);
        b.cone(fixture(1.18f),fixture(1.46f),.057f,night?.057f:.04f,
               night?V(.976f,.501f,.271f):V(1.088f,.778f,.464f),lamp,16);
        for(float end:{-1.f,1.f}){
            const float h=1.32f+.14f*end;
            b.tube(fixture(h-.012f),fixture(h+.012f),end<0 || night?.064f:.046f,trim,brass,16);
        }
        for(int i=0;i<8;++i){
            const float a=i*pi*.25f;
            const V d(std::cos(a),0,std::sin(a));
            b.tube(fixture(1.18f)+.057f*d,fixture(1.46f)+(night?.057f:.04f)*d,.003f,trim,brass,5);
        }
    }

    // Match the raised quilting on the runner and on the folded cuff
    // to the same curved surface. Both long edges fall over the mattress.
    auto cloth=[&](float x,float t,float lift){
        float a=std::abs(t);
        const float turn=glm::smoothstep(.81f,1.f,a);
        const float toe=glm::smoothstep(.941f,1.034f,x);
        const float quilt=.008f*std::cos(19.f*x+13.f*t)*std::cos(19.f*x-13.f*t);
        const float folds=.0038f*std::sin(29.f*t+4.f*x)+.003f*std::sin(23.f*x+3.f*t);
        const float h=.675f+.026f*(1.f-t*t)+quilt+folds;
        return pt(x+.003f*turn*std::cos(x*12.f)+toe*lift*.24f,
                  h-.163f*turn-.122f*toe+lift*(1.f-.77f*turn),
                  t*(.84f+.06f*turn*lift));
    };
    constexpr int along=30,across=32;
    auto sheet=[&](int i,int j){
        const float t=j*(2.f/across)-1.f;
        const float x=glm::mix(-.446f+.022f*t*t,1.034f-.016f*std::pow(t,8.f),float(i)/along);
        return cloth(x,t,0);
    };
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
    const V cuff[]={{-.46f,-.083f,0},{-.47f,.024f,0},{-.438f,.056f,0},{-.383f,.058f,0},
                    {-.279f,.045f,0},{-.245f,.042f,2},{-.235f,.043f,0},{-.218f,.032f,0},{-.216f,-.007f,0}};
    band(cuff,9,weave);
    const V runner[]={{.365f,-.008f,1},{.37f,.021f,1},{.393f,.023f,2},{.4f,.023f,1},
        {.413f,.022f,2},{.431f,.024f,1},{.488f,.026f,1},{.55f,.026f,1},{.616f,.025f,1},
        {.681f,.025f,1},{.74f,.024f,1},{.8f,.026f,1},{.861f,.023f,2},{.879f,.024f,1},
        {.892f,.023f,2},{.899f,.023f,1},{.922f,.021f,1},{.926f,-.008f,1}};
    band(runner,18,silk);

    // Puffed rectangular pillows with gathered corners and a sewn welt.
    auto pillow=[&](V origin,V half,float lean,V color,int fabric){
        const V u(std::cos(lean),-std::sin(lean),0),v(std::sin(lean),std::cos(lean),0);
        constexpr float height[]={-.98f,-.69f,-.17f,-.054f,.054f,.17f,.78f,1.f};
        constexpr float size[]={.47f,.812f,.964f,1.f,1.f,.964f,.785f,.38f};
        auto point=[&](int row,int k){
            const float a=(k%24)*pi/12.f,x=std::cos(a),z=std::sin(a);
            const float r=size[row]/std::pow(x*x*x*x+z*z*z*z,.25f);
            const float dimple=.035f*std::sin(7*a)*std::abs(height[row]);
            return origin+half.x*r*x*u+half.y*(height[row]+dimple)*v+V(0,0,half.z*r*z);
        };
        for(int i=0;i<7;++i)for(int k=0;k<24;++k)
            b.quad(point(i,k),point(i+1,k),point(i+1,k+1),point(i,k+1),
                   i==3?braid:color,i==3?silk:fabric);
        for(int k=0;k<24;++k){
            b.tri(origin+v*(1.087f*half.y),point(7,k+1),point(7,k),color,fabric);
            b.tri(origin-v*half.y,point(0,k),point(0,k+1),color,fabric);
        }
    };
    for(float s:{-1.f,1.f}){
        pillow(pt(-.683f,.784f,s*.381f),{.244f,.131f,.368f},.59f,pearl,weave);
        pillow(pt(-.469f,.833f,s*.345f),{.179f,.101f,.248f},.936f,contrast,silk);
    }
    pillow(pt(-.232f,.821f,0),{.108f,.099f,.331f},.396f,velvet,silk);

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
