// Starboard joinery. All heights are measured from the salon floor. Keep
// the aft end of the counter low beneath the panoramic window.
void bespokeGalley(){
    auto p=[](float x,float h,float z){return at(galleyX+x,h,galleyZ+z);};
    const V up(0,1,0),right(0,0,1);
    const V cutStone=night?V(.067f,.093f,.139f):V(.92f,.858f,.741f);
    const V enamel=night?V(.112f,.028f,.066f):V(.046f,.216f,.209f);
    const V china=night?V(.779f,.743f,.722f):V(.975f,.943f,.826f);
    const V walnut=night?V(.111f,.044f,.057f):V(.377f,.182f,.086f);
    const V nickel(.508f,.606f,.663f);
    const V under=night?V(1.05f,.501f,.256f):V(1.12f,.825f,.534f);
    // Recessed plinth, bookmatched end panels and a shadow gap directly
    // under the stone edge. The sink cabinet has a dropped internal top.
    box(p(.067f,.083f,0),{.619f,.14f,2.374f},ink,.02f,metal);
    box(p(.04f,.44f,0),{.733f,.642f,2.484f},walnut,.026f,wood);
    box(p(.04f,.807f,.392f),{.733f,.16f,1.707f},walnut,.015f,wood);
    box(p(-.331f,.852f,0),{.063f,.067f,2.483f},trim,.01f,brass);
    box(p(-.247f,.101f,0),{.017f,.013f,2.304f},under,0,lamp);
    box(p(.373f,1.338f,0),{.091f,.827f,2.41f},cutStone,.017f,stone);
    box(p(.177f,1.713f,0),{.485f,.062f,2.40f},walnut,.019f,wood);
    box(p(.175f,2.386f,0),{.489f,.099f,2.398f},walnut,.021f,wood);
    box(p(.367f,2.025f,0),{.073f,.636f,2.376f},enamel,.012f,leather);
    box(p(-.035f,1.681f,0),{.031f,.016f,2.311f},under,0,lamp);
    for(float side:{-1.f,1.f}){
        box(p(.017f,.501f,side*1.228f),{.792f,.762f,.057f},cutStone,.016f,stone);
        box(p(.147f,2.033f,side*.944f),{.491f,.633f,.482f},walnut,.027f,wood);
        box(p(-.11f,2.031f,side*.944f),{.035f,.568f,.437f},night?enamel:linen,.014f,silk);
    }
    if(!b.detail){
        box(p(0,.916f,0),{.84f,.084f,2.52f},cutStone,.019f,stone);
        box(p(-.335f,.485f,0),{.07f,.667f,2.372f},enamel,0,leather);
        box(p(.077f,1.143f,.783f),{.35f,.38f,.491f},enamel,0,metal);
        return;
    }
    // Jambs and fronts use the same reveal spacing. The raised inlay only
    // projects a few millimetres, keeping every pull inside the countertop.
    for(int k=-2;k<=2;++k){
        const float z=.474f*k;
        if(!k){
            for(int j=0;j<3;++j){
                float h=.267f+j*.222f;
                box(p(-.346f,h,z),{.071f,.213f,.463f},enamel,.015f,leather);
                box(p(-.385f,h+.052f,z),{.015f,.013f,.376f},trim,.004f,brass);
                box(p(-.395f,h+.033f,z),{.028f,.03f,.145f},trim,.008f,brass);
            }
            continue;
        }
        box(p(-.345f,.485f,z),{.069f,.664f,.463f},night?walnut:linen,.018f,wood);
        box(p(-.382f,.483f,z),{.011f,.596f,.394f},enamel,.004f,leather);
        for(float s:{-1.f,1.f}){
            box(p(-.389f,.483f,z+s*.189f),{.006f,.582f,.008f},trim,0,brass);
            box(p(-.389f,.483f+s*.29f,z),{.006f,.007f,.38f},trim,0,brass);
            box(p(-.394f,.699f,z+s*.102f),{.022f,.022f,.017f},trim,0,brass);
        }
        box(p(-.41f,.699f,z),{.022f,.019f,.247f},trim,.006f,brass);
        if(night)for(int i=-1;i<=1;++i)
            box(p(-.391f,.436f,z+i*.044f),{.007f,i?.253f:.354f,.007f},trim,0,brass);
    }
    for(float side:{-1.f,1.f}){
        const float z=.944f*side;
        // Stepped rays in the lacquer, with Solenne's star as the escutcheon.
        for(int i=-3;i<=3;++i){
            const float a=i*.043f;
            b.beam(p(-.129f,1.877f,z+a*.24f),p(-.129f,2.277f-.037f*std::abs(i),z+a),
                   .003f,.004f,trim,brass);
        }
        crest(p(-.137f,1.892f,z),right*.076f,up*.083f,brass);
        box(p(-.133f,1.809f,z),{.016f,.015f,.289f},trim,.005f,brass);
    }

    // Undermount basin. Cut the worktop around a real recess with a metal
    // lip, tapered inner bowl and drain. The faucet is a bent brass tube.
    constexpr float sink=-.743f;
    auto slab=[&](float x,float z,float width,float depth){
        box(p(x,.916f,z),{width,.084f,depth},cutStone,.015f,stone);
    };
    slab(0,.376f,.84f,1.768f);
    slab(0,-1.119f,.84f,.282f);
    slab(-.348f,sink,.144f,.470f);
    slab(.284f,sink,.272f,.470f);
    box(p(-.416f,.895f,0),{.009f,.012f,2.477f},trim,0,brass);
    const V basin=p(-.064f,.956f,sink);
    box(basin-.18f*up,{.355f,.026f,.401f},panel,.01f,metal);
    for(float s:{-1.f,1.f}){
        box(basin+V(s*.211f,0,0),{.044f,.017f,.498f},trim,.006f,brass);
        box(basin+V(0,0,s*.226f),{.39f,.017f,.046f},trim,.006f,brass);
        box(basin+V(s*.185f,-.088f,0),{.029f,.18f,.43f},nickel,.01f,metal);
        box(basin+V(0,-.088f,s*.201f),{.366f,.18f,.029f},nickel,.01f,metal);
    }
    b.tube(basin-.17f*up,basin-.161f*up,.042f,trim,brass,12);
    b.tube(basin-.161f*up,basin-.159f*up,.029f,ink,metal,12);
    auto tap=[&](float angle){
        return p(.122f+.115f*std::cos(angle),1.186f+.115f*std::sin(angle),sink);
    };
    b.tube(p(.237f,.957f,sink),tap(0),.018f,trim,brass,10);
    for(int i=0;i<9;++i)
        b.tube(tap(i*.349066f),tap((i+1)*.349066f),.018f,trim,brass,10);
    b.tube(tap(3.141593f),p(.007f,1.13f,sink),.023f,trim,brass,10);
    for(float s:{-1.f,1.f}){
        V knob=p(.237f,.956f,sink+s*.113f);
        b.tube(knob,knob+.056f*up,.028f,trim,brass,10);
        box(knob+V(-.024f,.055f,0),{.089f,.014f,.017f},trim,.005f,brass);
    }

    // Open backlit bar. The stepped bottles are captured behind a rail.
    box(p(.311f,2.039f,0),{.033f,.553f,1.427f},night?panel:walnut,.012f,wood);
    for(int k=-8;k<=8;++k)
        box(p(.29f,2.036f,.079f*k),{.016f,.529f,.012f},k%4?trim:light,0,k%4?brass:lamp);
    box(p(.106f,1.753f,0),{.302f,.024f,1.389f},cutStone,.007f,stone);
    box(p(.139f,2.333f,0),{.176f,.014f,1.377f},under,0,lamp);
    for(float side:{-1.f,1.f}){
        const float z=side*.675f;
        box(p(.084f,2.044f,z),{.389f,.590f,.024f},trim,.007f,brass);
    }
    b.tube(p(-.06f,1.847f,-.69f),p(-.06f,1.847f,.69f),.011f,trim,brass,10);
    for(int i=-2;i<=2;++i){
        const V base=p(.116f,1.765f,i*.228f);
        const V tint=i%2?enamel:(i?china:trim);
        const float h=!i?.256f:i%2?.158f:.199f;
        auto turn=[&](float bottom,float top,float ra,float rb,V tint,int mat){
            b.cone(base+bottom*up,base+top*up,ra,rb,tint,mat,night?8:12);
        };
        turn(0,.024f,.066f,.077f,trim,brass);
        turn(.024f,h,.077f,.079f,tint,i?inside:brass);
        turn(h,h+.055f,.079f,.029f,tint,i?inside:brass);
        turn(h+.055f,h+.114f,.029f,.027f,trim,brass);
        turn(h+.114f,h+.141f,.041f,.045f,enamel,inside);
        box(base+V(-.076f,h*.63f,0),{.011f,.062f,.052f},i?trim:enamel,.005f,i?brass:inside);
    }
    if(night){
        // Copper lever machine with temperature dial and drip grate.
        box(p(.15f,1.189f,.779f),{.211f,.436f,.478f},enamel,.041f,metal);
        box(p(-.012f,.988f,.779f),{.496f,.061f,.497f},trim,.024f,brass);
        box(p(-.024f,1.336f,.779f),{.376f,.143f,.519f},trim,.035f,brass);
        box(p(-.211f,1.341f,.779f),{.024f,.092f,.414f},ink,.011f,metal);
        for(int i=-5;i<=5;++i)
            box(p(-.119f,1.021f,.779f+.038f*i),{.212f,.006f,.016f},panel,0,metal);
        for(float side:{-1.f,1.f}){
            V head=p(-.115f,1.265f,.779f+.114f*side);
            b.tube(head,head-.046f*up,.047f,nickel,metal,12);
            b.tube(head-.046f*up,head-.071f*up,.015f,trim,brass,10);
            b.tube(head-.026f*up,head+V(-.184f,-.046f,0),.015f,ink,metal,10);
            box(head+V(-.109f,.073f,0),{.009f,.017f,.056f},under,0,lamp);
        }
        b.tube(p(-.218f,1.34f,.779f),p(-.233f,1.34f,.779f),.043f,china,inside,16);
        b.beam(p(-.234f,1.34f,.779f),p(-.234f,1.37f,.794f),.002f,.002f,ink,metal);
    }else{
        // Glazed teapot on its warming plate, bent spout and overhead bail.
        const V pot=p(-.023f,.958f,.771f);
        b.tube(pot,pot+.031f*up,.212f,ink,metal,24);
        b.cone(pot+.031f*up,pot+.142f*up,.111f,.148f,enamel,inside,20);
        b.cone(pot+.142f*up,pot+.211f*up,.148f,.099f,enamel,inside,20);
        b.cone(pot+.211f*up,pot+.229f*up,.103f,.046f,trim,brass,20);
        b.tube(pot+.229f*up,pot+.259f*up,.022f,walnut,wood,12);
        V bend=pot+V(0,.157f,-.198f);
        b.cone(pot+V(0,.107f,-.105f),bend,.043f,.027f,enamel,inside,12);
        b.cone(bend,pot+V(0,.227f,-.241f),.027f,.019f,trim,brass,12);
        for(float s:{-1.f,1.f}){
            b.tube(pot+V(.134f*s,.134f,0),pot+V(.134f*s,.33f,0),.011f,trim,brass,10);
            b.tube(pot+V(.134f*s,.33f,0),pot+V(.09f*s,.365f,0),.011f,trim,brass,10);
        }
        b.tube(pot+V(-.096f,.365f,0),pot+V(.096f,.365f,0),.017f,walnut,wood,12);
    }
}

void refreshments(){
    const V up(0,1,0),pearl(.963f,.916f,.786f),bottle(.019f,.119f,.084f);
    const int n=b.detail?20:8;
    const float height=b.detail?(night?.464f:.518f):.52f;
    const V drinks=at(champagne.x,height,champagne.z);
    const V platter=at(snacks.x,height,snacks.z);
    // Both settings fit the smaller round tables in the Nocturne.
    b.cone(drinks,drinks+.013f*up,.173f,.18f,trim,brass,n);
    b.tube(drinks+.013f*up,drinks+.018f*up,.168f,hide,weave,n);
    const V base=drinks+V(-.061f,.018f,0);
    b.cone(base,base+.193f*up,.048f,.051f,bottle,Fleet::Paint,n);
    b.cone(base+.193f*up,base+.25f*up,.051f,.019f,bottle,Fleet::Paint,n);
    b.cone(base+.25f*up,base+.331f*up,.019f,.016f,trim,brass,n);
    if(b.detail){
        b.tube(base+.318f*up,base+.335f*up,.021f,trim,brass,14);
        b.tube(base+.065f*up,base+.151f*up,.0515f,pearl,inside,16);
        for(float h:{.066f,.15f})b.tube(base+h*up,base+(h+.004f)*up,.052f,trim,brass,16);
        crest(base+V(.052f,.109f,0),V(0,0,-.017f),.031f*up,brass);
        for(float side:{-1.f,1.f})Serve(b,drinks+V(.072f,.087f,side*.067f),Flute);
    }
    b.cone(platter,platter+.025f*up,.118f,.168f,pearl,inside,n);
    b.tube(platter+.025f*up,platter+.029f*up,.168f,trim,brass,n);
    b.tube(platter+.029f*up,platter+.031f*up,.152f,pearl,inside,n);
    if(b.detail)for(int i=-1;i<=1;++i){
        Serve(b,platter+V(.07f,.049f,i*.073f),Macaron);
        Serve(b,platter+V(0,.053f,i*.073f),Strawberry);
        Serve(b,platter+V(-.07f,.04f,i*.073f),Chocolate);
    }

    // Three cans in fitted recesses below the illuminated bottle rail.
    const V rack=at(soda.x,.958f,soda.z);
    box(rack+.012f*up,{.189f,.024f,.345f},timber,.01f,wood);
    for(int i=0;i<3;++i){
        const V foot=rack+V(0,.024f,(i-1)*.103f);
        b.tube(foot,foot+.009f*up,.044f,trim,brass,12);
        Serve(b,foot+.077f*up,Orange+i);
    }
    // A three-tier cascade, with the lip of each skirt overhanging the
    // one above. The narrow waist and scalloped rim catch the bar lighting.
    const V origin=at(fountain.x,.958f,fountain.z);
    const V cocoa(.205f,.058f,.023f);
    b.cone(origin,origin+.096f*up,.155f,.139f,hide,leather,n);
    b.cone(origin+.096f*up,origin+.132f*up,.139f,.184f,trim,brass,n);
    b.tube(origin+.132f*up,origin+.137f*up,.175f,cocoa,Fleet::Paint,n);
    if(b.detail){
        b.tube(origin+.01f*up,origin+.02f*up,.155f,trim,brass,n);
        box(origin+V(-.149f,.054f,0),{.007f,.024f,.082f},trim,.003f,brass);
        box(origin+V(-.153f,.054f,0),{.003f,.008f,.062f},light,0,lamp);
    }
    for(int j=0;j<3;++j){
        const V lower=origin+(.136f+j*.109f)*up;
        const float radius=.122f-j*.032f;
        // Interpolate normals around the circumference. The sheet curls
        // inward as it falls, then spreads back out over the next dish.
        b.sweep<4>(b.detail?32:10,4,false,[&](auto& row,V u){
            const V radial(u.x,0,-u.y);
            const float fold=std::sin(8.f*std::atan2(u.y,u.x)+j*1.13f);
            auto edge=[&](int k,float scale,float h,float slope,float value){
                row[k]={lower+scale*radius*radial+h*up,glm::normalize(radial+slope*up),
                        cocoa*(value+.065f*fold),0,float(Fleet::Paint)};
            };
            edge(0,1.04f,0,.94f,.77f);
            edge(1,.87f+.025f*fold,.018f,-.035f,.93f);
            edge(2,.98f+.019f*fold,.083f+.006f*fold,-.18f,1.f);
            edge(3,1.f,.105f,.57f,1.22f);
            edge(4,.46f,.114f,4.f,1.1f);
        });
    }
    b.cone(origin+.463f*up,origin+.49f*up,.042f,.02f,cocoa,Fleet::Paint,n);
}
