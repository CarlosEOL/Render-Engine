    // A smooth superellipsoid with a narrow contrasting welt. The two
    // equatorial loops are pushed out slightly for the rolled seam.
    void upholstery(V p,V radii,V color,V seam,int finish,float tilt=0.f,float power=.40f){
        constexpr int count=16;
        constexpr float heights[]={-1,-.94f,-.74f,-.33f,-.034f,.034f,.33f,.74f,.94f,1};
        const V x(std::cos(tilt),-std::sin(tilt),0),y(std::sin(tilt),std::cos(tilt),0);
        const glm::mat3 frame(x,y,V(0,0,1));
        auto signedPow=[](float a,float e){
            return std::abs(a)<1e-6f?0.f:std::copysign(std::pow(std::abs(a),e),a);
        };
        struct Sample {V pos,normal;};
        Sample row[2][count];
        const float exponent=2.f/power;
        for(int j=0;j<10;++j){
            auto* upper=row[j%2];
            auto* lower=row[1-j%2];
            float h=heights[j];
            float r=std::pow(1.f-std::pow(std::abs(h),exponent),1.f/exponent);
            for(int i=0;i<count;++i){
                V circle=Fleet::Builder::circle(i,count);
                V t(signedPow(circle.x,power)*r,h,-signedPow(circle.y,power)*r);
                V g(signedPow(t.x,exponent-1),signedPow(t.y,exponent-1),signedPow(t.z,exponent-1));
                V normal=frame*glm::normalize(g/radii);
                upper[i]={p+frame*(t*radii)+normal*(j==4||j==5?.002f:0.f),normal};
            }
            if(j==0)continue;
            auto emit=[&](Sample a){b.vertex(a.pos,a.normal,j==5?seam:color,j==5?silk:finish);};
            for(int i=0;i<count;++i){
                int k=(i+1)%count;
                if(j>1){emit(lower[i]);emit(lower[k]);emit(upper[k]);}
                if(j<9){emit(lower[i]);emit(upper[k]);emit(upper[i]);}
            }
        }
    }
    void bespokeSofa(float side){
        auto pt=[&](float dx,float h,float z){return at(side*(sofaX+dx),h,sofaZ+z);};
        const V navy(.028,.048,.087),ivory(.951,.878,.733),turquoise(.037,.222,.216);
        const V plum(.299,.059,.119),base=night?navy:hide;
        if(!b.detail){
            box(pt(0,.275f,0),{.96f,.512f,2.24f},base,0,leather);
            box(pt(.322f,.729f,0),{.326f,.657f,2.19f},night?plum:ivory,0,weave);
            return;
        }
        box(pt(.043f,.107f,0),{.731f,.188f,2.017f},timber,.041f,wood);
        box(pt(.043f,.158f,0),{.739f,.019f,2.027f},glow,.007f,lamp);
        box(pt(.004f,.216f,0),{.889f,.084f,2.21f},trim,.031f,brass);
        upholstery(pt(.008f,.292f,0),{.471f,.121f,1.134f},base,trim,leather);
        upholstery(pt(.378f,.652f,0),{.108f,.409f,1.127f},base,trim,leather);
        int n=night?2:3;
        for(int i=0;i<n;++i){
            float pitch=1.85f/n,z=(i+.5f)*pitch-.925f;
            upholstery(pt(-.088f,.454f,z),{.402f,.104f,pitch*.497f},
                night?plum:ivory,night?trim:turquoise,weave);
        }
        // Scalloped velvet channels for Nocturne, broad tailored backs for Aurelia.
        n=night?9:3;
        for(int i=0;i<n;++i){
            float pitch=1.96f/n,z=(i+.5f)*pitch-.98f,arch=1.f-z*z;
            float height=night?.256f+.094f*arch:.296f+.023f*arch;
            upholstery(pt(.218f,.509f+height,z),{.129f,height,.50f*pitch},
                night?plum*(.85f+.15f*arch):ivory,night?trim:hide,night?silk:weave,side*.135f,night?.59f:.42f);
        }
        for(float sign:{-1.f,1.f}){
            float end=sign*1.028f;
            upholstery(pt(-.021f,.534f,end),{.45f,.238f,.114f},base,trim,leather,0,.51f);
            box(pt(-.076f,.77f,end),{.529f,.032f,.116f},trim,.013f,brass);
            box(pt(-.076f,.788f,end),{.49f,.016f,.093f},timber,.007f,wood);
            for(int k=-1;k<=1;++k)
                box(pt(-.243f+.049f*k,.798f,end),{.029f,.005f,.048f},k?trim:light,0,k?brass:lamp);
            V cushion=night?(sign>0?navy:trim):(sign>0?turquoise:timber);
            upholstery(pt(-.064f,.755f,sign*.704f),{.112f,.222f,.206f},
                cushion,sign>0?trim:ivory,silk,.322f*side,.61f);
            b.tube(pt(-.181f,.786f,sign*.704f),pt(-.192f,.786f,sign*.704f),.027f,trim,brass,12);
        }
    }
    void bespokeTable(float side){
        auto pt=[&](float h,float z,float dx=0.f){return at(side*(tableX+dx),h,tableZ+z);};
        auto turned=[&](float z,float h,float end,float r,float top,V c,int mat){
            b.cone(pt(h,z),pt(end,z),r,top,c,mat,b.detail?20:8);
        };
        float rear=night?.561f:.518f,front=night?.464f:.518f;
        if(!b.detail){
            box(pt(.236f,0),{.26f,.45f,.459f},timber,0,wood);
            box(pt(.478f,0),{.535f,.084f,night?.91f:1.f},marble,0,stone);
            return;
        }
        if(night){
            for(float q:{-1.f,1.f}){
                float z=q*.221f,h=q>0?front:rear;
                turned(z,.014f,.042f,.203f,.183f,trim,brass);
                turned(z,.042f,.18f,.172f,.069f,ink,stone);
                turned(z,.18f,.246f,.071f,.071f,trim,brass);
                turned(z,.246f,h-.06f,.066f,.17f,timber,wood);
                turned(z,h-.06f,h-.028f,.214f,.238f,trim,brass);
                turned(z,h-.028f,h,.234f,.232f,marble,stone);
                for(int k=0;k<10;++k){
                    V c=Fleet::Builder::circle(k,10),dir(c.x,0,c.y);
                    b.beam(pt(.246f,z)+.066f*dir,pt(h-.06f,z)+.17f*dir,.005f,.004f,trim,brass);
                }
            }
        }else{
            // Split, splayed sculptural supports below a bullnose stone top.
            box(pt(.046f,0),{.32f,.065f,.646f},trim,.026f,brass);
            for(float q:{-1.f,1.f}){
                b.beam(pt(.074f,.063f*q),pt(.459f,.291f*q),.128f,.062f,timber,wood,.032f);
                b.beam(pt(.074f,.063f*q,-.128f),pt(.459f,.291f*q,-.128f),.005f,.022f,trim,brass);
            }
            upholstery(pt(.464f,0),{.277f,.03f,.523f},trim,trim,brass);
            upholstery(pt(.492f,0),{.274f,.026f,.519f},marble,marble,stone,0,.59f);
        }
        if(side>0){
            // Glazed porcelain vase with hand-folded lily petals.
            V glaze=night?hide:V(.035,.245,.225);
            turned(-.22f,rear,rear+.092f,.068f,.113f,glaze,stone);
            turned(-.22f,rear+.092f,rear+.199f,.113f,.049f,glaze,stone);
            turned(-.22f,rear+.199f,rear+.218f,.049f,.055f,trim,brass);
            for(int i=0;i<5;++i){
                V a=Fleet::Builder::circle(i,5);
                V root=pt(rear+.208f,-.22f);
                V tip=pt(rear+.43f+.054f*(i%3),-.22f+.11f*a.y,.109f*a.x);
                b.tube(root,tip,.005f,V(.054,.189,.093),weave,6);
                V stem=glm::normalize(tip-root);
                V axis=glm::normalize(V(a.x,1.45f,a.y));
                glm::mat3 frame=Fleet::Builder::axes(axis);
                for(int j=0;j<6;++j){
                    V radial=frame*Fleet::Builder::circle(j,6);
                    V width=.028f*glm::cross(axis,radial);
                    V end=tip+.079f*radial+.059f*axis;
                    V mid=tip+.04f*radial+.021f*axis;
                    V tint=night?V(.933,.376,.413):V(1.f,.921,.75);
                    b.quad(tip,mid-width,end,mid+width,tint,silk);
                    b.quad(tip,mid+width,end,mid-width,tint,silk);
                }
                b.cone(tip,tip+.042f*axis,.023f,.01f,trim,brass,8);
                V leaf=glm::normalize(V(a.x,.48f,a.y));
                V center=root+.13f*stem,lateral=.042f*glm::cross(leaf,stem);
                V left=center+.075f*leaf+lateral,right=center+.075f*leaf-lateral;
                b.quad(center,left,center+.167f*leaf,right,V(.056,.274,.145),weave);
                b.quad(center,right,center+.167f*leaf,left,V(.056,.274,.145),weave);
            }
        }else{
            // Reading light with a spun-metal reflector and opal diffuser.
            turned(-.22f,rear,rear+.026f,.126f,.109f,trim,brass);
            turned(-.22f,rear+.026f,rear+.284f,.024f,.017f,trim,brass);
            turned(-.22f,rear+.283f,rear+.342f,.134f,.104f,light,lamp);
            turned(-.22f,rear+.338f,rear+.419f,.162f,.062f,trim,brass);
            turned(-.22f,rear+.419f,rear+.434f,.046f,.037f,timber,wood);
        }
        if(side>0){
            turned(.222f,front,front+.012f,.114f,.116f,trim,brass);
            turned(.222f,front+.012f,front+.117f,.047f,.071f,linen,stone);
            turned(.222f,front+.117f,front+.121f,.069f,.069f,trim,brass);
            turned(.222f,front+.121f,front+.123f,.064f,.064f,timber,inside);
            b.ring(pt(front+.073f,.291f),V(1,0,0),.032f,.007f,linen,stone);
        }else{
            for(int k=0;k<2;++k){
                float h=front+.049f*k,x=.024f*k,w=.224f-k*.031f;
                box(pt(h+.025f,.221f,x),{w,.042f,.277f},linen,.007f,weave);
                for(float v:{.003f,.046f})box(pt(h+v,.221f,x),{w+.009f,.006f,.284f},k?hide:timber,0,leather);
                box(pt(h+.025f,.221f,x-w*.5f),{.011f,.049f,.284f},k?hide:timber,.004f,leather);
            }
            for(float z:{.18f,.21f,.285f})box(pt(front+.10f,z,.024f),{.119f,.004f,.009f},trim,0,brass);
        }
    }
