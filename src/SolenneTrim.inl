    // Pendants stay over the table footprints. Even their lowest glass
    // diffusers clear a standing helmet and leave the skylight uninterrupted.
    void pendants(float side){
        const V warm=night?V(1.1f,.555f,.285f):V(1.1f,.803f,.478f);
        const V center=at(side*tableX,2.28f,tableZ);
        const V y(0,1,0);
        for(int i=-1;i<=1;++i){
            const V stem=center+V(side*(i==0?.081f:-.07f),.113f*i,.266f*i);
            const V cap=V(stem.x,ExplorerCabin::deck+2.596f,stem.z);
            b.tube(cap,stem,.005f,trim,brass,6);
            b.tube(cap,cap-.025f*y,.051f,trim,brass,12);
            b.tube(stem-.042f*y,stem+.052f*y,.044f,trim,brass,12);
            if(night){
                b.cone(stem-.12f*y,stem-.025f*y,.039f,.089f,marble,stone,8);
                b.cone(stem-.134f*y,stem-.051f*y,.032f,.072f,warm,lamp,8);
                b.cone(stem-.024f*y,stem+.052f*y,.096f,.028f,trim,brass,8);
                b.tube(stem-.155f*y,stem-.117f*y,.036f,trim,brass,8);
            }else{
                b.cone(stem-.045f*y,stem+.025f*y,.115f,.04f,trim,brass,16);
                b.cone(stem-.082f*y,stem-.044f*y,.082f,.116f,linen,stone,16);
                b.cone(stem-.104f*y,stem-.082f*y,.046f,.082f,warm,lamp,16);
                b.cone(stem-.108f*y,stem-.105f*y,.012f,.046f,trim,brass,16);
            }
        }
    }
    void marquetry(float side){
        // Slim contrasting parquet borders with a pair of woven meanders
        // in the runner. Use planar inlays so the trim has no collision lip.
        auto segment=[&](V a,V c,float width,V tint,int finish){
            auto d=glm::normalize(glm::cross(c-a,V(0,1,0)))*width;
            b.quad(a-d,c-d,c+d,a+d,tint,finish);
        };
        for(int i=0;i<24;++i){
            float z=-4.524f+i*.242f;
            auto corner=at(side*.602f,.022f,z+.116f);
            auto edge=at(side*.679f,.022f,z);
            segment(edge,corner,.006f,trim*.86f,weave);
            segment(corner,edge+V(0,0,.232f),.006f,trim*.86f,weave);
            if((i%3)==1)segment(corner,at(side*.54f,.022f,z+.116f),.006f,trim,weave);
            float start=-4.47f+i*.294f;
            for(int j=0;j<3;++j){
                V p=at(side*(.814f+.275f*j),.015f,start);
                segment(p,p+V(side*.27f,0,.15f),.0032f,timber*.49f,wood);
            }
        }
        for(float z:{-4.64f,2.83f}){
            box(at(side*2.608f,1.194f,z),{2.09f,.022f,.115f},timber,.009f,wood);
            box(at(side*2.608f,1.206f,z),{2.06f,.006f,.047f},trim,0,brass);
        }
        // Fluted lining of the entrance portal leaves the sliding door
        // tracks and both keypads untouched.
        for(int k=0;k<5;++k){
            float x=side*(1.284f+.063f*k);
            box(at(x,1.363f,-4.601f),{.053f,2.51f,.082f},k==1?trim:timber,.018f,k==1?brass:wood);
        }
        box(at(side*1.62f,1.33f,-4.592f),{.022f,2.51f,.037f},glow,0,lamp);
    }
