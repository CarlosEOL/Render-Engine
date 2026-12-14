// East/up/south in the circuit's tangent plane. Drop the mesh by the
// spherical sagitta so the same radial height supports tyres along the lap.
void BuildCircuit(Builder& b,const Racing::Circuit& track){
    const auto path=Racing::Centerline(track);
    const int n=int(path.size());
    using P=glm::vec2;
    const V up(0,1,0);
    const Paint asphalt(.079f,.088f,.102f,0,.94f), shoulder(.158f,.173f,.186f,0,.94f);
    const Paint white(.89f,.89f,.83f,0),red(.78f,.024f,.017f,0),turf(.034f,.245f,.163f,0);
    const Paint wall(.48f,.51f,.53f,0),ink(.018f,.027f,.04f,0),glass(.048f,.119f,.164f,0,.24f,.43f);
    const Paint signal(.2f,.94f,.56f,1);
    auto point=[](P p,float h){return V(p.x,h-glm::dot(p,p)/12742016.8f,p.y);};
    std::vector<P> across(n);
    for(int i=0;i<n;++i){
        const auto t=glm::normalize(path[(i+1)%n]-path[(i+n-1)%n]);
        across[i]={-t.y,t.x};
    }
    for(int i=0;i<n;++i){
        const int j=(i+1)%n;
        auto strip=[&](float lo,float hi,float h,Paint paint){
            b.Quad(point(path[i]+across[i]*lo,h),point(path[j]+across[j]*lo,h),
                   point(path[j]+across[j]*hi,h),point(path[i]+across[i]*hi,h),paint,up);
        };
        strip(-6.8f,6.8f,.024f,asphalt);
        for(float s:{-1.f,1.f}){
            strip(s*6.55f,s*6.8f,.036f,white);
            strip(s*6.8f,s*8.05f,.032f,i%2?red:white);
            strip(s*8.05f,s*9.52f,.021f,turf);
            strip(s*9.52f,s*11.5f,.018f,shoulder);
            // Leave gates every 150 m and keep the inside of hairpins open.
            if(i%26>=23 || s*(across[j].x*across[i].y-across[j].y*across[i].x)>.018f)continue;
            const auto a=path[i]+across[i]*(s*12.2f),c=path[j]+across[j]*(s*12.2f);
            bool clear=true;
            for(int k=0;k<n;k+=2){
                const P delta=path[k]-(a+c)*.5f;
                if(glm::dot(delta,delta)<114.f){clear=false;break;}
            }
            if(!clear)continue;
            const V side(across[i].x,0,across[i].y);
            const auto A=point(a,-.1f),B=point(c,-.1f);
            const V out=side*(s*.36f);
            b.Quad(A,B,B+up,A+up,i%10<5?wall:ink,-s*side);
            b.Quad(A+out,B+out,B+up+out,A+up+out,wall,s*side);
            b.Quad(A+up,B+up,B+up+out,A+up+out,white,up);
        }
    }
    const P f=glm::normalize(path[1]),r(-f.y,f.x);
    const V axis(r.x,0,r.y);
    auto at=[&](float x,float y,float z){return point(x*r+z*f,y);};
    auto box=[&](float x,float y,float z,float w,float h,float d,Paint color){
        b.Box(at(x,y,z),{w,h,d},color,axis);
    };
    for(int k=0;k<2;++k)for(int i=0;i<32;++i){
        const float x=-6.4f+i*.4f,z=k*.4f;
        b.Quad(at(x,.047f,z),at(x+.4f,.047f,z),at(x+.4f,.047f,z+.4f),at(x,.047f,z+.4f),(i+k)%2?white:ink,up);
    }
    for(int i=0;i<10;++i){
        const float x=i%2?3.f:-3.f,z=-6.f-6.f*i;
        box(x,.039f,z,2.87f,.01f,.14f,white);
        for(float s:{-1.f,1.f})box(x+1.36f*s,.039f,z-.57f,.14f,.01f,1.2f,white);
    }
    for(float s:{-1.f,1.f})box(10.35f*s,0,1,.5f,6.5f,.66f,ink);
    box(0,5.56f,1,21.6f,1.53f,1.07f,ink);
    box(0,6.84f,1,21.8f,.22f,1.13f,red);
    for(int i=-2;i<=2;++i)box(i*.86f,5.91f,.42f,.45f,.51f,.16f,signal);
    // Keep the buildings clear of any returning section of the course.
    for(int i=-6;i<=6;++i){
        const float z=i*7.f;
        for(float s:{-1.f,1.f}){
            const P center=r*(23.f*s)+f*z;
            if(std::any_of(path.begin(),path.end(),[&](P p){return glm::length(p-center)<17.f;}))continue;
            if(s>0){
                box(23,0,z,11,8,6.97f,wall);
                box(17.44f,.09f,z,.16f,4,5.87f,ink);
                box(17.4f,5,z,.31f,2.55f,6.82f,glass);
                box(22,8,z,14.7f,.38f,7,white);
                box(17.25f,4.35f,z,.25f,.35f,7,red);
            }else{
                for(int row=0;row<11;++row)
                    box(-17.f-row,.0f,z,1.03f,1.f+.52f*row,7,row%4?glass:white);
                box(-27.7f,0,z,.38f,10,1.1f,ink);
                box(-22,10,z,14.1f,.39f,7.f,white);
            }
        }
    }
}
