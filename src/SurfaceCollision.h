#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>
#include <vector>

// Planet-fixed metres. Keep the avatar origin in double precision and subtract
// it before reducing any site coordinates to the dimensions of a spacesuit.
class SurfaceCollision {
    using V=glm::dvec3;
public:
    enum class Shape {Horizontal,Standing,Swimming,Camera,Ragdoll,Flying};
    static constexpr double cameraRadius=.19;
    SurfaceCollision(glm::dvec3 waist,glm::dvec3 motion,double radius=.39)
        : centre(waist),up(glm::normalize(waist)),step(motion),reach(glm::length(step)+radius),bodyRadius(radius) {}
    // Reserve room for both feet, the next stride and the suit's vertical sweep.
    SurfaceCollision(V waist,V motion,Shape shape,V forward={},double lookUp=0,V vertical={})
        : centre(waist),up(glm::normalize(vertical==V{}?waist:vertical)),step(motion),
          reach(shape==Shape::Camera?glm::length(step)+cameraRadius:std::max(2.4,glm::length(step)+1.1)),
          bodyRadius(shape==Shape::Camera?cameraRadius:shape==Shape::Ragdoll?.23:shape==Shape::Flying?.32:.39),
          lookUp(shape==Shape::Ragdoll?.42:lookUp),shape(shape){
        if(shape==Shape::Camera)return; // A sphere with no step-up or sliding.
        if(shape==Shape::Ragdoll){
            // Joint probes support the suit on horizontal faces. Keep its
            // pelvis clear of railings and walls after it falls to the deck.
            return;
        }
        if(shape==Shape::Flying){
            // Include the soles in free flight. There is no walking floor probe.
            bottom=-.56*up;
            top=.62*up;
        }else if(shape==Shape::Swimming){
            forward-=up*glm::dot(forward,up);
            if(glm::length(forward)>.001)forward=glm::normalize(forward);
            top=.52*forward+.22*up;
            bottom=-top;
        }else{
            // Boots have independent floor probes and step up low ledges.
            bottom=-.27*up;
            top=.62*up;
        }
    }
    bool IsSuit()const{return shape!=Shape::Horizontal;}
    static SurfaceCollision SphereSweep(V start,V delta,double radius){
        SurfaceCollision probe(start,delta,radius);
        probe.shape=Shape::Camera;
        return probe;
    }
    void Capsule(V a,V b,double radius){
        const V closest=Closest({},a,b);
        if(glm::length(closest)<=reach+radius)solids.push_back({a,b,radius});
    }
    void Sphere(V point,double radius){Capsule(point,point,radius);}
    void Triangle(V a,V b,V c){
        const V n=glm::cross(b-a,c-a);
        const double length=glm::length(n);
        if(length>1e-10)faces.push_back({a,b,c,n/length});
    }
    // Find a face directly beneath the probe along its own normal. An edge
    // or vertex alone cannot support the soles. Mesh winding is immaterial.
    double NearestSupport(double reach,V& normal)const{
        double best=0;
        for(const auto& f:faces){
            const double h=glm::dot(f.a,f.n);
            if(std::abs(h)>reach || !f.Contains(h*f.n))continue;
            best=reach=std::abs(h);
            normal=h<0?f.n:-f.n;
        }
        return best;
    }
    // Highest walkable surface within stepping distance of the boots. Passing
    // below an elevated roadway must never teleport the walker onto its deck.
    double Floor(V offset,double terrain,V* normal=nullptr)const{
        offset-=up*glm::dot(offset,up);
        for(const auto& f:faces){
            const double slope=glm::dot(f.n,up);
            if(std::abs(slope)<.67)continue;
            const double h=glm::dot(f.a-offset,f.n)/slope;
            if(h>terrain && h<=lookUp-.42 && f.Contains(offset+up*h)){
                terrain=h;
                if(normal)*normal=slope<0?-f.n:f.n;
            }
        }
        return terrain;
    }
    V Sweep(V motion,V* velocity=nullptr,double* impactSpeed=nullptr)const{
        V pos(0);
        for(int pass=0;pass<5 && glm::length(motion)>1e-8;++pass){
            double first=1;
            V normal(0);
            // Advance to the separating plane of two convex features. The
            // plane gives a safe lower bound even for a very thin railing.
            auto sweep=[&](double radius,const auto& distance){
                double t=0;
                for(int i=0;i<16 && t<first;++i){
                    const V start=pos+t*motion;
                    V gap=distance(start+bottom,start+top);
                    const double length=glm::length(gap);
                    if(length<1e-10)return;
                    const V n=gap/length;
                    const double speed=-glm::dot(motion,n);
                    if(speed<=1e-9)return;
                    if(length<=radius+1e-6){first=t;normal=n;return;}
                    t+=(length-radius)/speed;
                }
            };
            for(const auto& s:solids)
                sweep(bodyRadius+s.radius,[&](V a,V b){return Separation(a,b,s.a,s.b);});
            for(const auto& f:faces){
                // The gait handles shallow steps and planted soles. Keep
                // overhead faces, tall walls and all submerged solids.
                if(shape==Shape::Ragdoll){
                    const double slope=glm::dot(f.n,up);
                    if(std::abs(slope)>=.67 && glm::dot(f.a,f.n)/slope<=0)continue;
                }else if(shape==Shape::Standing){
                    const double slope=glm::dot(f.n,up);
                    if(std::abs(slope)>=.67 && glm::dot(f.a,f.n)/slope<=-.42)continue;
                    if(glm::dot(f.a,up)<=-.42 && glm::dot(f.b,up)<=-.42 && glm::dot(f.c,up)<=-.42)continue;
                }
                sweep(bodyRadius,[&](V a,V b){
                    V best=Separation(a,b,f.a,f.b);
                    auto nearer=[&](V v){if(glm::dot(v,v)<glm::dot(best,best))best=v;};
                    nearer(Separation(a,b,f.b,f.c));
                    nearer(Separation(a,b,f.c,f.a));
                    for(V p:{a,b}){
                        const V d=f.n*glm::dot(p-f.a,f.n);
                        if(f.Contains(p-d))nearer(d);
                    }
                    return best;
                });
            }
            pos+=first*motion;
            if(first>=1 || shape==Shape::Camera)break;
            if(velocity){
                const double closing=std::max(0.,-glm::dot(*velocity,normal));
                if(impactSpeed)*impactSpeed=std::max(*impactSpeed,closing);
                *velocity+=normal*closing;
            }
            if(shape==Shape::Flying){
                motion=(1-first)*(motion-normal*glm::dot(normal,motion));
                continue;
            }
            // Gravity and diving control height. Sliding around a rounded
            // branch must not turn walking into a climb or force a crouch.
            // If the plane would add vertical motion, slide along the line
            // where it meets the current horizontal plane instead.
            const double rise=glm::dot(motion,up);
            const V slide=motion-normal*glm::dot(normal,motion);
            const double accepted=glm::clamp(glm::dot(slide,up),std::min(0.,rise),std::max(0.,rise));
            V constrained=slide+up*(accepted-glm::dot(slide,up));
            const V tangent=normal-up*glm::dot(normal,up);
            const double squared=glm::dot(tangent,tangent);
            if(squared>1e-12)
                constrained-=tangent*(std::min(0.,glm::dot(constrained,normal))/squared);
            motion=(1-first)*constrained;
        }
        return pos;
    }

    // The ground at the player's feet says nothing about an intervening
    // ridge. Probe the visible part of the boom, then refine the first hit.
    template<class Ground>
    double CameraFraction(Ground ground)const{
        const double length=glm::length(step);
        if(length<1e-8)return 1.;
        const double end=std::min(1.,glm::length(Sweep(step))/length);
        const int samples=int(std::ceil(end*length/.35));
        const auto clear=[&](double t){
            const auto p=centre+step*t;
            const double radius=glm::length(p);
            return radius-ground(p/radius)>=bodyRadius;
        };
        double low=0;
        for(int i=1;i<=samples;++i){
            double high=end*i/samples;
            if(!clear(high)){
                for(int j=0;j<7;++j){
                    const double mid=(low+high)*.5;
                    if(clear(mid))low=mid;else high=mid;
                }
                return low;
            }
            low=high;
        }
        return end;
    }

    // A point with thickness represents a trunk. Walls use a finite edge.
    void Edge(glm::dvec3 a,glm::dvec3 b,double thickness=0){
        if(IsSuit()){Capsule(a,b,thickness);return;}
        a-=up*glm::dot(a,up);
        b-=up*glm::dot(b,up);
        const auto line=b-a;
        const auto nearest=a+line*glm::clamp(-glm::dot(a,line)/std::max(1e-16,glm::dot(line,line)),0.,1.);
        const double distance=glm::length(nearest);
        if(distance<=reach+thickness)edges.push_back({a,b,bodyRadius+thickness});
    }
    glm::dvec3 SlideMetres() const {
        if(IsSuit())return Sweep(step);
        glm::dvec3 position(0),motion=step;
        // Sweep the suit against the finite segment and its circular caps.
        // Only slide at the first hit, so internal triangle seams don't snag.
        for(int pass=0;pass<3;++pass){
            const double speed2=glm::dot(motion,motion);
            if(speed2<1e-16)break;
            double first=1;
            glm::dvec3 normal(0);
            for(const auto& edge:edges){
                const auto a=edge.a-position,b=edge.b-position,line=b-a;
                const double length2=glm::dot(line,line),radius=edge.radius;
                const auto cap=[&](glm::dvec3 point){
                    const double approach=glm::dot(point,motion);
                    if(approach<=1e-10)return;
                    const double square=approach*approach-speed2*(glm::dot(point,point)-radius*radius);
                    if(square<=0)return;
                    const double t=std::max(0.,(approach-std::sqrt(square))/speed2);
                    if(t<first){first=t;normal=glm::normalize(point-t*motion);}
                };
                cap(a);
                if(length2<1e-14)continue;
                cap(b);
                const auto n=glm::cross(up,line)/std::sqrt(length2);
                const double distance=glm::dot(a,n),approach=glm::dot(motion,n);
                if(distance*approach<=1e-10)continue;
                const double t=std::max(0.,(std::abs(distance)-radius)/std::abs(approach));
                if(t>=first)continue;
                const double along=glm::dot(t*motion-a,line);
                if(along>=0 && along<=length2){first=t;normal=n;}
            }
            position+=first*motion;
            if(first>=1)break;
            motion=(1-first)*(motion-normal*glm::dot(normal,motion));
        }
        return position;
    }
    glm::vec3 Slide()const{return glm::vec3(SlideMetres());}
    const glm::dvec3 centre,up,step;
    const double reach,bodyRadius,lookUp=0;
private:
    static V Closest(V p,V a,V b){
        const V line=b-a;
        return a+line*glm::clamp(glm::dot(p-a,line)/std::max(1e-18,glm::dot(line,line)),0.,1.);
    }
    // Closest pair of points on bounded segments, including parallel axes
    // and a zero-length segment (a sphere).
    static V Separation(V a,V b,V c,V d){
        const V u=b-a,v=d-c,w=a-c;
        const double uu=glm::dot(u,u),uv=glm::dot(u,v),vv=glm::dot(v,v);
        if(vv<1e-18)return Closest(c,a,b)-c;
        const double denom=uu*vv-uv*uv;
        const double t=denom>1e-14*uu*vv?
            glm::clamp((uv*glm::dot(v,w)-vv*glm::dot(u,w))/denom,0.,1.):0.;
        const V q=Closest(a+t*u,c,d);
        return Closest(q,a,b)-q;
    }
    struct Face {
        V a,b,c,n;
        bool Contains(V p)const{
            return glm::dot(glm::cross(b-a,p-a),n)>=-1e-8 &&
                   glm::dot(glm::cross(c-b,p-b),n)>=-1e-8 &&
                   glm::dot(glm::cross(a-c,p-c),n)>=-1e-8;
        }
    };
    Shape shape=Shape::Horizontal;
    V bottom{},top{};
    std::vector<Face> faces;
    struct Segment {glm::dvec3 a,b;double radius;};
    std::vector<Segment> edges,solids;
};

// Retain the mesh for suits. Ship sweeps still use a horizontal wall slice.
// Archways, courtyards and gaps between neighbouring buildings stay passable.
class SurfaceWalls {
public:
    template<class Vertex>
    void Build(const Vertex* data,std::size_t count){
        walls.clear();
        bounds.clear();
        blocks.clear();
        walls.reserve(count/3);
        bounds.reserve((count/3+batch-1)/batch);
        for(std::size_t i=0;i+2<count;i+=3){
            auto a=data[i].position,b=data[i+1].position,c=data[i+2].position;
            if(a.y>b.y)std::swap(a,b);
            if(b.y>c.y)std::swap(b,c);
            if(a.y>b.y)std::swap(a,b);
            if(walls.size()%batch==0)bounds.push_back({a,a});
            auto& box=bounds.back();
            box.low=glm::min(box.low,glm::min(a,glm::min(b,c)));
            box.high=glm::max(box.high,glm::max(a,glm::max(b,c)));
            walls.push_back({a,b,c,std::abs(data[i].normal.y)<=.8f && c.y-a.y>=.10f});
        }
        if(bounds.empty())return;
        // Keep the original triangle order for contact resolution. A long
        // bridge can span thousands of batches even inside its overall bounds.
        for(std::size_t group=0;group<bounds.size();++group){
            if(group%blockSize==0)blocks.push_back(bounds[group]);
            else blocks.back().Include(bounds[group]);
        }
        extent=blocks.front();
        for(const auto& block:blocks)extent.Include(block);
    }
    void Collect(SurfaceCollision& contacts,const glm::dmat3& frame,glm::dvec3 origin)const{
        if(walls.empty())return;
        const auto local=glm::transpose(frame)*(contacts.centre-origin);
        const glm::vec3 here(local);
        // Only test facets in nearby groups, even on densely detailed monuments.
        const auto margin=glm::vec3(float(contacts.reach)+.01f)+
            glm::abs(glm::vec3(glm::transpose(frame)*(contacts.up*contacts.lookUp)));
        const auto outside=[&](const Bounds& box){
            return glm::any(glm::lessThan(here,box.low-margin)) || glm::any(glm::greaterThan(here,box.high+margin));
        };
        if(outside(extent))return;
        for(std::size_t group=0;group<bounds.size();++group){
            if(group%blockSize==0 && outside(blocks[group/blockSize])){
                group+=blockSize-1;
                continue;
            }
            if(outside(bounds[group]))continue;
            for(std::size_t i=group*batch;i<std::min((group+1)*batch,walls.size());++i){
                const auto& [a,b,c,side]=walls[i];
                if(contacts.IsSuit()){
                    if(glm::any(glm::lessThan(here,glm::min(a,glm::min(b,c))-margin)) ||
                       glm::any(glm::greaterThan(here,glm::max(a,glm::max(b,c))+margin)))continue;
                    contacts.Triangle(frame*(glm::dvec3(a)-local),frame*(glm::dvec3(b)-local),frame*(glm::dvec3(c)-local));
                    continue;
                }
                if(!side || here.y<a.y || here.y>=c.y)continue;
                const auto cross=[&](glm::dvec3 low,glm::dvec3 high){
                    return frame*(glm::mix(low,high,(local.y-low.y)/(high.y-low.y))-local);
                };
                contacts.Edge(cross(a,c),here.y<b.y?cross(a,b):cross(b,c));
            }
        }
    }
private:
    static constexpr std::size_t batch=32;
    struct Wall {glm::vec3 a,b,c;bool side;};
    static constexpr std::size_t blockSize=16;
    struct Bounds {
        glm::vec3 low,high;
        void Include(const Bounds& other){
            low=glm::min(low,other.low);
            high=glm::max(high,other.high);
        }
    };
    Bounds extent{};
    std::vector<Wall> walls;
    std::vector<Bounds> bounds,blocks;
};
