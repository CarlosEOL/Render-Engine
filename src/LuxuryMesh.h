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
            // The aft lights flank the hatch. Forward, the whole width
            // of the salon opens onto the raked windscreen.
            {
                constexpr float d=-1.f,z=-4.732f;
                box(at(s*2.714f,.563f,z),{2.211f,1.275f,.143f},wallTone);
                box(at(s*2.714f,2.517f,z),{2.211f,.372f,.145f},wallTone);
                for(float q:{-1.f,1.f})box(at(s*2.714f+q*1.036f,1.75f,z),{.141f,1.205f,.14f},shell);
                auto glass=[&](float x,float h){return at(s*2.714f+d*x,h,z);};
                b.quad(glass(-1,1.16f),glass(1,1.16f),glass(1,2.36f),glass(-1,2.36f),
                       night?V(.015,.047,.074):V(.064,.157,.196),ExplorerMesh::Windscreen);
                if(b.detail){
                for(float y:{1.2f,2.33f}){
                    box(at(s*2.714f,y,z-d*.073f),{2.06f,.051f,.044f},trim,.01f);
                    box(at(s*2.714f,y,z+d*.073f),{2.051f,.055f,.05f},trim,.011f,metal);
                }
                box(at(s*2.71f,1.766f,z),{.033f,1.156f,.068f},panel,.01f);
                }
            }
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
            {
                constexpr float d=-1.f,z=-4.822f;
                b.box(p(2.71f,-.54f,z),{1.10f,.606f,.071f},shell,skin,.055f);
                if(d<0 && b.detail)sternInlay(s,z);
                b.box(p(2.71f,.079f,z+d*.072f),{1.044f,.036f,.012f},trim,metal,.01f);
                b.box(p(2.72f,1.493f,z),{1.136f,.192f,.08f},shell,skin,.064f);
                b.box(p(2.71f,1.346f,z+d*.081f),{1.016f,.019f,.012f},light,lamp);
            }
            roof(s);
        }
        forebody();
    }

    // Span the old salon and helm with one swept canopy. Each waterline
    // narrows towards the stem. The lower sill reaches forward of the
    // crown so the glass rakes back into the skylight instead of ending
    // at a transverse wall. Coordinates are in hull space.
    static float camber(float t,float u,float v){
        return glm::mix(1.f-.125f*u*u,v,glm::smoothstep(.71f,1.f,t));
    }
    struct Section {float z,beam,sill,crown,keel;};
    // The last two Bezier controls share Z. Every meridian therefore
    // meets the stem in the same tangent plane, without a flat end cap.
    static Section nightSection(float t){
        const float q=1.f-t;
        auto curve=[&](float a,float b,float c,float d){
            return q*q*(q*a+3.f*t*b)+t*t*(3.f*q*c+t*d);
        };
        return {curve(2.90f,4.55f,6.54f,6.54f),curve(4.22f,3.99f,1.23f,0),
                curve(.02f,-.15f,-.10f,-.10f),curve(2.09f,1.92f,.20f,-.10f),
                curve(-1.30f,-1.22f,-.40f,-.10f)};
    }
    void nightBow(const Section* sections,int count,int ribs){
        // Sample one half from roof centre to keel. Share the same
        // derivatives across paint, glass, the rub rail and running lights.
        struct Sample {V p,n;};
        constexpr float angles[]={0,.058f,.095f,.179f,.29f,.45f,.61f,.77f,
                                  .93f,1.09f,1.25f,1.41f,1.57079633f};
        const int last=ribs+int(std::size(angles))-1;
        std::vector<Sample> grid((count+1)*(last+1));
        auto at=[&](int i,int k)->Sample&{return grid[i*(last+1)+k];};
        for(int i=0;i<=count;++i){
            const auto& r=sections[i];
            const float roll=glm::smoothstep(2.90f,5.81f,r.z);
            for(int k=0;k<=ribs;++k){
                const float t=float(k)/ribs,u=std::sin(t*1.57079633f);
                const float v=std::max(0.f,std::cos(t*1.57079633f));
                const float line=glm::mix(camber(t,u,v),v,roll);
                at(i,k).p={r.beam*u,glm::mix(r.sill,r.crown,line),r.z};
            }
            for(int k=ribs+1;k<=last;++k){
                const float a=angles[k-ribs],drop=std::sin(a);
                const float x=k==last?0.f:glm::mix(r.beam-.41f*drop,r.beam*std::cos(a),roll);
                at(i,k).p={x,glm::mix(r.sill,r.keel,drop),r.z};
            }
        }
        for(int i=0;i<=count;++i)for(int k=0;k<=last;++k){
            auto& p=at(i,k);
            if(i==count){p.n={0,0,1};continue;}
            const V along=at(i+1,k).p-at(std::max(i-1,0),k).p;
            const V round=k==0?V(1,0,0):k==last?V(-1,0,0):at(i,k+1).p-at(i,k-1).p;
            p.n=glm::normalize(glm::cross(along,round));
        }
        for(float side:{-1.f,1.f}){
            const V mirror(side,1,1);
            for(int i=0;i<count;++i)for(int k=0;k<last;++k){
                const bool post=k==ribs/2 && i<count*11/16;
                const bool window=i>=count/16 && i<count*11/16 && k<ribs*6/7 && !post;
                const int j=k-ribs;
                const V tint=window?V(.045,.085,.15):post?ink:j==-1 || j==2?trim:
                             j==0?panel:j==1?light:j>=8?ink:shell;
                const int mat=window?ExplorerMesh::Windscreen:post?metal:j==1?lamp:
                              j>=8?ExplorerMesh::Thermal:skin;
                auto emit=[&](const Sample& v){b.vertex(v.p*mirror,v.n*mirror,tint,mat);};
                const int left=side>0?k:k+1,right=side>0?k+1:k;
                emit(at(i,left));emit(at(i+1,left));emit(at(i,right));
                if(i+1<count){
                    emit(at(i,right));emit(at(i+1,left));emit(at(i+1,right));
                }
            }
        }
    }
    void forebody(){
        const Section sections[]={
            {2.90f,4.22f,.02f,2.09f,-1.36f},
            {3.24f,4.15f,-.01f,2.00f,-1.32f},
            {3.74f,3.94f,-.05f,1.84f,-1.22f},
            {4.37f,3.50f,-.10f,1.55f,-1.04f},
            {4.98f,2.76f,-.13f,1.18f,-.84f},
            {5.52f,2.16f,-.14f,.79f,-.64f},
            {5.98f,1.51f,-.13f,.44f,-.48f},
            {6.31f,.93f,-.12f,.21f,-.35f},
            {6.48f,.48f,-.11f,.047f,-.25f},
            {6.54f,.18f,-.10f,-.045f,-.16f}
        };
        const int ribs=b.detail?28:14;
        const int count=b.detail?32:16;
        Section profile[33];
        if(night){
            for(int i=0;i<=count;++i)profile[i]=nightSection(float(i)/count);
            nightBow(profile,count,ribs);
        }
        for(float side:{-1.f,1.f}){
            auto point=[&](int i,float t){
                const auto& a=sections[i];
                // Blend a broad, almost level roof into an elliptical nose.
                const float angle=t*1.57079633f;
                float u=std::sin(angle),v=std::max(0.f,std::cos(angle));
                const float roll=glm::smoothstep(2.92f,5.86f,a.z);
                const float line=glm::mix(camber(t,u,v),v,roll);
                return V(side*a.beam*u,glm::mix(a.sill,a.crown,line),a.z);
            };
            auto band=[&](V a,V c,V d,V e,V tint,int mat){
                // +Z along the nose, +X to port. Windscreen faces are
                // visible from outside only, so mirror their winding.
                if(side>0)b.quad(a,c,d,e,tint,mat);
                else b.quad(e,d,c,a,tint,mat);
            };
            if(!night)for(int i=0;i<9;++i){
                for(int k=0;k<ribs;++k){
                    const float u=float(k)/ribs,v=float(k+1)/ribs;
                    const bool post=k==ribs/2 && i<6;
                    const bool window=i>0 && i<6 && k<ribs-ribs/7 && !post;
                    const V tint=window?V(.022,.113,.157):
                        post?ink:k==ribs-1?trim:i==6?panel:shell;
                    band(point(i,u),point(i+1,u),point(i+1,v),point(i,v),tint,
                         window?ExplorerMesh::Windscreen:post?metal:skin);
                }
                // Wrap the running light and rub rail around a rounded
                // lower chine, clear of the deployed front landing struts.
                auto keel=[&](int index,float ang){
                    const auto& r=sections[index];
                    const float shape=glm::mix(.13f,1.f,glm::smoothstep(2.9f,5.78f,r.z));
                    const float x=ang>=1.57079f?0.f:std::pow(std::cos(ang),shape);
                    const float drop=std::sin(ang);
                    return V(side*r.beam*x,glm::mix(r.sill,r.keel,drop),r.z);
                };
                constexpr float angles[]={0,.058f,.095f,.179f,.29f,.45f,.71f,1.f,1.31f,1.57079633f};
                for(int k=0;k<9;++k){
                    const float a=angles[k],c=angles[k+1];
                    band(keel(i,a),keel(i+1,a),keel(i+1,c),keel(i,c),
                        k==1?light:k==0?panel:k==2?trim:k<6?shell:ink,k==1?lamp:k<6?skin:ExplorerMesh::Thermal);
                }
            }
            // An inner sill closes the space beneath the visible glass.
            // Pass the dashboard and keep a clear line to the horizon.
            for(int i=0;i<(night?count*3/4:7);++i){
                auto sill=[&](int j,float x,float y){
                    const auto& r=night?profile[j]:sections[j];
                    return V(side*r.beam*x,r.sill+y,r.z);
                };
                b.quad(sill(i,0,0),sill(i+1,0,0),sill(i+1,.985f,0),sill(i,.985f,0),ink,inside);
                b.quad(sill(i,.84f,.008f),sill(i+1,.84f,.008f),sill(i+1,.853f,.008f),sill(i,.853f,.008f),trim,brass);
            }
            b.box({side*2.67f,-.56f,2.956f},{1.29f,.58f,.043f},timber,wood,.026f);
            b.box({side*2.67f,.025f,2.942f},{1.30f,.014f,.058f},trim,brass,.01f);
            if(night)continue;
            const V cap(0,-.10f,6.54f);
            for(int k=0;k<ribs;++k){
                const float a=float(k)/ribs,c=float(k+1)/ribs;
                b.tri(cap,point(9,a),point(9,c),ink,metal);
                auto bottom=[&](float t){return V(side*.18f*std::sin(1.57079633f*t),-.10f-.06f*std::cos(1.57079633f*t),6.54f);};
                b.tri(cap,bottom(c),bottom(a),ink,metal);
            }
        }
    }
    void roof(float side){
        // Start at the skylight reveal. Sweep right over the old vertical
        // shoulder into a long, convex fillet beside the engine inlet.
        const float stations[]={-4.93f,-4.46f,-3.52f,-2.29f,-.78f,.82f,1.47f,2.24f,2.90f};
        const int slices=b.detail?28:14;
        auto surface=[&](int i,int k){
            const float z=stations[i],t=float(k)/slices;
            const float u=std::sin(t*1.57079633f),v=std::max(0.f,std::cos(t*1.57079633f));
            const float sweep=std::max(0.f,std::sin((z+4.93f)*3.14159265f/7.83f));
            const float crown=2.09f+.26f*sweep;
            const float shoulder=.35f*sweep*std::sin(t*1.57079633f);
            const float x=4.22f*u+shoulder*glm::smoothstep(.32f,.79f,t);
            return V(side*x,glm::mix(.02f,crown,camber(t,u,v)),z);
        };
        for(int i=0;i<8;++i){
            const int reveal=slices*3/14;
            const bool skylight=i>=3 && i<6;
            for(int k=skylight?reveal:0;k<slices;++k){
                const bool rail=k==reveal || k==slices*5/7;
                const V color=rail?trim:k==slices-2?light:k>slices*5/7?panel:shell;
                const V a=surface(i,k),c=surface(i+1,k),d=surface(i+1,k+1),e=surface(i,k+1);
                if(side>0)b.quad(a,c,d,e,color,rail?metal:k==slices-2?lamp:skin);
                else b.quad(e,d,c,a,color,rail?metal:k==slices-2?lamp:skin);
                if(i==0 || (k<reveal && (i==2 || i==6))){
                    const V p=i==2?c:a,q=i==2?d:e;
                    b.quad(p,q,{q.x,std::min(q.y-.025f,1.62f),q.z},{p.x,std::min(p.y-.025f,1.62f),p.z},shell,skin);
                }
            }
            if(skylight){
                const auto a=surface(i,reveal),c=surface(i+1,reveal);
                b.quad(a,c,{c.x,1.65f,c.z},{a.x,1.65f,a.z},ink,metal);
            }
            const auto outer=surface(i,slices),end=surface(i+1,slices);
            b.quad(outer,end,{side*3.81f,-1.30f,end.z},{side*3.81f,-1.30f,outer.z},shell,skin);
            // Raised turbine spine curves down at both ends. Put the
            // ventilation slots on the trailing side of the skylight.
            if(b.detail && i>0 && i<4)for(int slot=0;slot<4;++slot){
                const auto crown=[&](int k,float phase){
                    return glm::mix(surface(i,k),surface(i+1,k),phase)+V(0,.011f,0);
                };
                const float t=.10f+.22f*slot;
                b.quad(crown(14,t),crown(14,t+.085f),crown(18,t+.13f),crown(18,t+.045f),ink,metal);
            }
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
