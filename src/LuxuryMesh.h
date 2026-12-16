#pragma once
#include "ExplorerMesh.h"
#include "LuxuryLayout.h"
#include "VehicleBuilder.h"
#include "SolenneService.h"

// The two Solenne plans share a single continuous pressure floor and
// retain Explorer's existing boarding datum and cockpit eye position.
namespace LuxuryMesh {
using V=glm::vec3;
struct Yacht {
    Fleet::Builder b;
    bool night;
    const V shell=night?V(.052,.075,.108):V(.888,.847,.752);
    const V trim=night?V(.82,.35,.172):V(.86,.591,.232);
    const V linen=night?V(.462,.512,.598):V(.889,.819,.702);
    const V hide=night?V(.224,.055,.081):V(.059,.197,.212);
    const V wallTone=night?V(.108,.136,.18):V(.676,.629,.541);
    const V timber=night?V(.142,.071,.061):V(.351,.184,.089);
    const V marble=night?V(.171,.229,.268):V(.794,.777,.721);
    const V light=night?V(.683,.549,1.15):V(1.08,.674,.299);
    const V glow=V(1.09,.585,.254),ink=V(.025,.034,.046),panel=V(.087,.11,.147);
    static constexpr int skin=ExplorerMesh::Enamel,inside=ExplorerMesh::Cabin;
    static constexpr int metal=AstronautMesh::Metal,lamp=AstronautMesh::Lamp;
    // Furniture uses floor-relative coordinates. Dimensions are full widths.
    static V at(float x,float h,float z){return {x,ExplorerCabin::deck+h,z};}
    void box(V c,V size,V tint,float edge=0,int finish=inside){
        b.box(c,size*.5f,tint,finish,edge);
    }
    void cylinder(V a,V c,float radius,V tint,int finish=inside){
        b.tube(a,c,radius,tint,finish,b.detail?20:8);
    }
    static constexpr int wood=15,stone=16,leather=17,weave=18,brass=19,silk=20;
#include "SolenneLounge.inl"
#include "SolenneSuite.inl"
#include "SolenneGalley.inl"
#include "SolenneArt.inl"
#include "SolenneTrim.inl"
    // Solenne's rising star floats above a split horizon. Local axes let
    // the same inlaid marque be used on the privacy panel and outer roof.
    void crest(V c,V right,V vertical,int mat){
        for(float s:{-1.f,1.f}){
            b.quad(c+vertical,c+right*(s*.147f)+vertical*.14f,c+right*(s*.94f),c+vertical*.055f,trim,mat);
            b.tri(c-vertical*.73f,c+right*(s*.19f)-vertical*.027f,c-vertical*.066f,trim,mat);
            b.quad(c+right*(s*.25f)-vertical*.124f,c+right*s-vertical*.124f,
                   c+right*(s*.83f)-vertical*.188f,c+right*(s*.25f)-vertical*.188f,trim,mat);
        }
    }
    void salon(){
        // The aisles, tables and doorway share the same floor datum.
        box(at(0,-.126f,-.9f),{7.675f,.252f,7.8f},ink,.033f);
        box(at(0,.006f,-.838f),{7.51f,.012f,7.641f},timber,0,wood);
        box(at(0,.016f,-1.604f),{1.614f,.008f,6.006f},hide,0,weave);
        for(float s:{-1.f,1.f}){
            box(at(s*.765f,.022f,-1.594f),{.021f,.006f,5.966f},trim,0,brass);
            box(at(s*.716f,.022f,-1.594f),{.009f,.006f,5.966f},trim,0,brass);
            // Hull sides lie between the two relocated engine gondolas.
            box(at(s*3.786f,1.33f,-.87f),{.095f,2.76f,7.739f},wallTone);
            box(at(s*3.727f,1.218f,-.786f),{.03f,.043f,7.666f},trim);
            box(at(s*3.677f,2.468f,-.813f),{.17f,.39f,7.577f},timber,.038f,wood);
            box(at(s*3.584f,2.308f,-.813f),{.023f,.034f,7.496f},light,0,lamp);
            // Panoramic fore and aft windows use one-sided glass, so the
            // coloured reflection is visible without tinting the view out.
            for(float d:{-1.f,1.f}){
                float z=d<0?-4.732f:2.914f;
                box(at(s*2.714f,.563f,z),{2.211f,1.275f,.143f},wallTone);
                box(at(s*2.714f,2.517f,z),{2.211f,.372f,.145f},wallTone);
                for(float q:{-1.f,1.f})box(at(s*2.714f+q*1.036f,1.75f,z),{.141f,1.205f,.14f},shell);
                auto glass=[&](float x,float h){return at(s*2.714f+d*x,h,z);};
                b.quad(glass(-1,1.16f),glass(1,1.16f),glass(1,2.36f),glass(-1,2.36f),
                       night?V(.015,.047,.074):V(.064,.157,.196),ExplorerMesh::Windscreen);
                if(!b.detail)continue;
                for(float y:{1.2f,2.33f}){
                    box(at(s*2.714f,y,z-d*.073f),{2.06f,.051f,.044f},trim,.01f);
                    box(at(s*2.714f,y,z+d*.073f),{2.051f,.055f,.05f},trim,.011f,metal);
                }
                box(at(s*2.71f,1.766f,z),{.033f,1.156f,.068f},panel,.01f);
            }
            box(at(s*1.495f,1.88f,2.904f),{.26f,1.818f,.168f},shell);
            // The upper jamb covers the pocket without descending into
            // the leading and follower panels at full retraction.
            box(at(s*1.506f,2.441f,-4.742f),{.288f,.526f,.14f},wallTone);
            // A central sunroof runs down the lounge. Raised glazing and
            // separate thin reveals avoid any opaque ceiling behind it.
            box(at(s*2.551f,2.729f,-.918f),{2.56f,.16f,7.747f},wallTone);
            box(at(s*1.303f,2.602f,-.865f),{.155f,.105f,7.422f},timber,.025f);
            box(at(s*1.318f,2.545f,-.865f),{.048f,.015f,7.29f},light,0,lamp);
            if(b.detail){
                // Inset alternating slats and a reading light on each
                // skylight crossmember, above the helmet envelope.
                for(int k=0;k<26;++k){
                    const float z=-4.374f+.279f*k;
                    box(at(s*1.216f,2.58f,z),{.015f,.067f,night?.105f:.062f},trim,.005f,brass);
                    box(at(s*1.299f,2.539f,z),{.151f,.011f,.018f},trim,0,brass);
                    if(k%3==1)box(at(s*1.236f,2.531f,z),{.045f,.004f,.01f},glow,0,lamp);
                }
                for(int j=0;j<7;++j){
                    float z=-4.09f+j*1.088f;
                    box(at(s*2.52f,2.622f,z),{1.782f,.062f,.991f},marble,.023f,stone);
                    cylinder(at(s*2.53f,2.574f,z),at(s*2.53f,2.604f,z),.122f,trim);
                    cylinder(at(s*2.53f,2.565f,z),at(s*2.53f,2.578f,z),.089f,light,lamp);
                }
                galleryWall(s);
                pendants(s);
                marquetry(s);
                for(int j=0;j<7;++j)
                    box(at(s*(.937f+j*.273f),.013f,-.864f),{.005f,.003f,7.419f},ink);
            }
            bespokeSofa(s);
            bespokeTable(s);
        }
        box(at(0,2.73f,-3.535f),{2.55f,.166f,2.537f},wallTone);
        box(at(0,2.73f,2.165f),{2.55f,.166f,1.552f},wallTone);
        auto pane=[&](float x,float z){return at(x,2.736f,z);};
        b.quad(pane(-1.28f,-2.28f),pane(-1.28f,1.406f),pane(1.28f,1.406f),
               pane(1.28f,-2.28f),V(.036,.119,.171),ExplorerMesh::Windscreen);
        for(float z:{-2.268f,-1.044f,.18f,1.404f}){
            box(at(0,2.705f,z),{2.61f,.159f,.074f},trim,.016f);
            if(b.detail)box(at(0,2.613f,z),{2.569f,.037f,.034f},light,.007f,lamp);
        }
        if(b.detail){
            for(float z:{-3.48f,2.08f}){
                b.ring(at(0,2.601f,z),{0,1,0},.405f,.034f,trim,inside);
                b.ring(at(0,2.57f,z),{0,1,0},.409f,.018f,glow,lamp);
                cylinder(at(0,2.601f,z),at(0,2.661f,z),.388f,marble);
            }
            crest(at(0,.026f,-2.623f),V(.49f,0,0),V(0,0,.57f),brass);
            crest(at(-2.717f,.369f,-2.026f),V(.285f,0,0),V(0,.238f,0),brass);
        }
        bespokeBerth();
        bespokeGalley();
        refreshments();
    }
    // Swept stern inserts sit between the jamb and nacelle. The raised
    // centre carries the roof marque and the outer light tapers into the
    // hull. Reuse the window trim's depth envelope on either side.
    void sternInlay(float side,float z){
        struct Rib {float x,y,h;};
        const Rib ribs[]={
            {1.747f,-.66f,.061f},{2.01f,-.59f,.186f},
            {2.25f,-.525f,.235f},{2.79f,-.525f,.235f},
            {3.13f,night?-.425f:-.491f,.152f},{3.51f,night?-.208f:-.388f,.03f}
        };
        auto atRib=[&](int index,float t,float rise){
            const auto& r=ribs[index];
            return V(side*r.x,r.y+t*r.h,z-.071f-rise);
        };
        const int last=int(std::size(ribs))-1;
        for(int j=0;j<last;++j){
            auto band=[&](float a,float h,float c,float k,V tint,int finish){
                V p=atRib(j,a,h),q=atRib(j,c,k),r=atRib(j+1,c,k),s=atRib(j+1,a,h);
                if(side>0)b.quad(p,q,r,s,tint,finish);else b.quad(s,r,q,p,tint,finish);
            };
            band(-1,0,-.84f,.008f,trim,metal);
            band(-.84f,.008f,.6f,.008f,night?ink:V(.041,.103,.113),skin);
            band(.6f,.008f,.70f,.008f,j==2?trim:light,j==2?metal:lamp);
            band(.70f,.008f,.88f,.008f,panel,skin);
            band(.88f,.008f,1,0,trim,metal);
        }
        for(int j:{0,last}){
            const V a=atRib(j,-1,0),c=atRib(j,1,0),d=atRib(j,-.84f,.008f),e=atRib(j,.88f,.008f);
            if((side>0)==(j>0))b.quad(a,d,e,c,trim,metal);else b.quad(c,e,d,a,trim,metal);
        }
        crest({side*2.52f,-.55f,z-.081f},{.236f,0,0},{0,.14f,0},metal);
    }
    void exterior(){
        // Flowing pearl mouldings on Aurelia, stepped swept shoulders on
        // Nocturne. Both use the same narrow clearance under the side jets.
        for(float s:{-1.f,1.f}){
            auto p=[&](float x,float y,float z){return V(x*s,y,z);};
            auto point=[&](float u,float t,float v){
                float x=5.03f+u*(night?4.14f:3.58f);
                float lead=night?1.488f-u*5.26f:1.627f-u*u*4.839f;
                float trail=night?-4.228f-u*1.771f:-4.88f-.87f*std::sin(3.14159f*u)+.37f*u;
                float y=-.355f+std::pow(u,night?4.f:3.f)*(night?1.145f:1.60f);
                return p(x,y+v*(.32f-.239f*u),glm::mix(lead,trail,t));
            };
            int n=b.detail?(night?9:20):5;
            for(int i=0;i<n;++i){
                float a=float(i)/n,c=float(i+1)/n;
                auto sweep=[&](float t,float h,float v,float k,V col,int material=skin){
                    b.quad(point(a,t,h),point(c,t,h),point(c,v,k),point(a,v,k),col,material);
                };
                sweep(0,0,.09f,.59f,trim,metal);
                sweep(.09f,.59f,.153f,.75f,ink);
                sweep(.153f,.75f,.669f,.82f,i==n-2?trim:shell);
                sweep(.669f,.82f,.717f,.72f,trim);
                sweep(.717f,.72f,.927f,.17f,night?ink:marble);
                sweep(.927f,.17f,1,-.04f,ink);
                sweep(1,-.04f,.5f,-1,panel,ExplorerMesh::Thermal);
                sweep(.5f,-1,0,0,shell);
            }
            b.beam(point(1,0,0),point(1,1,0),.042f,.067f,trim,metal,.018f);
            b.beam(point(1,.16f,1),point(1,.79f,.91f),.028f,.018f,light,lamp);
            // Raked tip vane on Nocturne. Aurelia's raised tip carries a
            // lower polished cap instead of a vertical return.
            if(night){
                auto tip=[&](float t,float h,float dx){
                    return point(1,t,0)+p(dx-.684f*h,h*1.737f,-.684f*h);
                };
                for(float dx:{-.06f,.06f}){
                    b.quad(tip(0,0,dx),tip(.42f,.83f,dx),tip(.96f,.83f,dx),tip(1,0,dx),panel,skin);
                    b.quad(tip(.42f,.83f,dx),tip(.57f,1,dx),tip(.95f,1,dx),tip(.96f,.83f,dx),trim,metal);
                }
                b.beam(tip(0,0,0),tip(.42f,.83f,0),.065f,.049f,trim,metal,.018f);
                b.beam(tip(.42f,.83f,0),tip(.57f,1,0),.065f,.041f,light,lamp);
                b.beam(tip(.57f,1,0),tip(.95f,1,0),.061f,.032f,light,lamp);
                b.beam(tip(.95f,1,0),tip(1,0,0),.064f,.04f,shell,skin,.02f);
            }
            // Wraparound roof and window contours join the canopy pillars.
            for(float d:{-1.f,1.f}){
                float z=d<0?-4.822f:3.01f;
                b.box(p(2.71f,-.54f,z),{1.10f,.606f,.071f},shell,skin,.055f);
                if(d<0 && b.detail)sternInlay(s,z);
                b.box(p(2.71f,.079f,z+d*.072f),{1.044f,.036f,.012f},trim,metal,.01f);
                b.box(p(2.72f,1.493f,z),{1.136f,.192f,.08f},shell,skin,.064f);
                b.box(p(2.71f,1.346f,z+d*.081f),{1.016f,.019f,.012f},light,lamp);
            }
            // A continuous arcing chine runs under each window, converging
            // into the forward champagne-coloured rail under the glazing.
            struct Chine {float x,z,y,w,h;};
            const Chine bows[]={
                {3.79f,2.94f,-.58f,2.22f,.62f},
                {night?3.65f:3.53f,night?4.48f:3.67f,-.473f,2.38f,.514f},
                {night?2.87f:2.62f,night?5.11f:4.67f,-.291f,1.82f,.343f},
                {night?1.02f:1.45f,5.694f,-.185f,night?.46f:.91f,.206f},
                {night?.39f:.32f,6.31f,-.105f,.23f,.078f}
            };
            for(int j=0;j<4;++j){
                auto mark=[&](int k,float t,float h){
                    auto a=bows[k];
                    return p(a.x-t*a.w,a.y+a.h*h,a.z);
                };
                auto band=[&](float t,float h,float u,float k,V tint,int mat=skin){
                    b.quad(mark(j,t,h),mark(j+1,t,h),mark(j+1,u,k),mark(j,u,k),tint,mat);
                };
                band(1,.45f,.85f,.93f,panel);
                band(.85f,.93f,.19f,1,shell);
                band(.19f,1,.12f,.964f,trim,metal);
                band(.12f,.964f,0,.52f,shell);
                band(0,.52f,0,.317f,j==1?light:trim,j==1?lamp:metal);
                band(0,.317f,.134f,-.61f,panel);
                band(.134f,-.61f,.437f,-1,ink,ExplorerMesh::Thermal);
                band(.437f,-1,1,-.65f,panel);
                band(1,-.65f,1,.45f,ink,ExplorerMesh::Thermal);
                if(j==3){
                    b.quad(mark(4,1,.45f),mark(4,.19f,1),mark(4,0,.52f),mark(4,.134f,-.61f),trim,metal);
                    b.tri(mark(4,1,.45f),mark(4,.134f,-.61f),mark(4,1,-.65f),ink,metal);
                }
            }
            // Loft a low swept fairing above each side, clear of the nozzles.
            auto ridge=[&](float v,float z,float lift){
                float factor=glm::clamp((3.1f-z)*.45f,0.f,1.f)*glm::clamp((z+4.9f)*.9f,0.f,1.f);
                float x=glm::mix(1.22f,3.93f,v);
                return p(x,1.79f-.024f*v+lift*factor*(night?.74f:.35f),z);
            };
            float cuts[]={-4.816f,-3.74f,-2.35f,-.831f,.21f,1.49f,2.985f};
            for(int j=0;j<6;++j){
                auto strip=[&](float a,float h,float c,float k,V tint,int mat=skin){
                    b.quad(ridge(a,cuts[j],h),ridge(a,cuts[j+1],h),
                           ridge(c,cuts[j+1],k),ridge(c,cuts[j],k),tint,mat);
                };
                strip(0,0,.24f,.61f,shell);
                strip(.24f,.61f,.287f,.70f,trim,metal);
                strip(.287f,.70f,.57f,.89f,night?panel:shell);
                strip(.57f,.89f,.81f,.62f,night?ink:panel);
                strip(.81f,.62f,.88f,.475f,trim,metal);
                strip(.88f,.475f,1,0,shell);
                for(float v:{0.f,1.f}){
                    const V a=ridge(v,cuts[j],0),c=ridge(v,cuts[j+1],0);
                    const V fall(0,v>.5f?.68f:.094f,0);
                    b.quad(a,c,c-fall,a-fall,shell,skin);
                }
            }
            for(float z:{cuts[0],cuts[6]}){
                b.box(p(2.575f,1.754f,z),{1.354f,.062f,.054f},shell,skin,.04f);
            }
            // Slanted cooling vanes. The raised lip and shaded return are
            // visible in chase view, the underside stays inside the fairing.
            if(b.detail)for(int j=0;j<10;++j){
                const float z=-3.61f+j*.25f;
                V a=ridge(.585f,z,.873f),c=ridge(.787f,z+(night?.127f:.06f),.645f);
                if(s>0)std::swap(a,c);
                const V back(0,-.012f,-.042f),lip(0,.042f,-.018f),top(0,.042f,.023f),front(0,-.012f,.05f);
                b.quad(a+back,c+back,c+lip,a+lip,night?panel:ink,skin);
                b.quad(a+lip,c+lip,c+top,a+top,trim,metal);
                b.quad(a+top,c+top,c+front,a+front,shell,skin);
                b.quad(a+back,a+lip,a+top,a+front,trim,metal);
                b.quad(c+front,c+top,c+lip,c+back,trim,metal);
            }
        }
        b.box({0,1.78f,-3.531f},{1.26f,.055f,1.236f},shell,skin,.04f);
        b.box({0,1.78f,2.16f},{1.26f,.055f,.748f},shell,skin,.044f);
        crest({0,1.842f,2.13f},V(.841f,0,0),V(0,0,.574f),metal);
        // Raised arc defines the aft silhouette in chase view.
        for(float s:{-1.f,1.f}){
            V a(s*3.62f,1.59f,-3.699f),c(s*1.47f,night?2.90f:2.41f,-4.262f);
            b.beam(a,c,.19f,.083f,shell,skin,.055f);
            b.beam(c,V(0,c.y,c.z),.19f,.083f,shell,skin,.038f);
            b.beam(a-V(0,0,.19f),c-V(0,0,.19f),.02f,.031f,trim,metal,.011f);
            b.beam(c-V(0,0,.19f),V(0,c.y,c.z-.19f),.026f,.017f,light,lamp);
        }
    }
};

inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp,bool detailed,bool nocturne,
                   ShipLandingGear::Parts* movingGear=nullptr){
    Yacht yacht{{batch,detailed},nocturne};
    yacht.salon();
    yacht.exterior();
    if(detailed)TeaTray(yacht.b,nocturne);
    const auto first=batch.size();
    ExplorerMesh::Append(batch,doors,ramp,detailed,false,false,true,
                         nocturne?FleetArt::Service::Nocturne:FleetArt::Service::Solenne,
                         ExplorerMesh::Airframe::Standard,movingGear);
    for(auto i=first;i<size_t(doors);++i){
        auto& v=batch[i];
        if(v.material==float(ExplorerMesh::Enamel))
            v.color=v.color.r>v.color.g*2.f?yacht.trim:yacht.shell;
    }
}
}
