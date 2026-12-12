#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>
#include <vector>

// Planet-fixed metres. Keep the avatar origin in double precision and subtract
// it before reducing any site coordinates to the dimensions of a spacesuit.
class SurfaceCollision {
public:
    SurfaceCollision(glm::dvec3 waist,glm::dvec3 motion,double radius=.39)
        : centre(waist),up(glm::normalize(waist)),step(motion),reach(glm::length(step)+radius),bodyRadius(radius) {}

    // A point with thickness represents a trunk. Walls use a finite edge.
    void Edge(glm::dvec3 a,glm::dvec3 b,double thickness=0){
        a-=up*glm::dot(a,up);
        b-=up*glm::dot(b,up);
        const auto line=b-a;
        const auto nearest=a+line*glm::clamp(-glm::dot(a,line)/std::max(1e-16,glm::dot(line,line)),0.,1.);
        const double distance=glm::length(nearest);
        if(distance<=reach+thickness)edges.push_back({a,b,bodyRadius+thickness});
    }
    glm::dvec3 SlideMetres() const {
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
    const double reach,bodyRadius;
private:
    struct Segment {glm::dvec3 a,b;double radius;};
    std::vector<Segment> edges;
};

// Slice steep facets at suit height instead of blocking whole bounding boxes.
// Archways, courtyards and gaps between neighbouring buildings stay passable.
class SurfaceWalls {
public:
    template<class Vertex>
    void Build(const Vertex* data,std::size_t count){
        walls.clear();
        bounds.clear();
        for(std::size_t i=0;i+2<count;i+=3){
            if(std::abs(data[i].normal.y)>.8f)continue;
            auto a=data[i].position,b=data[i+1].position,c=data[i+2].position;
            if(a.y>b.y)std::swap(a,b);
            if(b.y>c.y)std::swap(b,c);
            if(a.y>b.y)std::swap(a,b);
            if(c.y-a.y<.10f)continue;
            if(walls.size()%batch==0)bounds.push_back({a,a});
            auto& box=bounds.back();
            box.low=glm::min(box.low,glm::min(a,glm::min(b,c)));
            box.high=glm::max(box.high,glm::max(a,glm::max(b,c)));
            walls.push_back({a,b,c});
        }
    }
    void Collect(SurfaceCollision& contacts,const glm::dmat3& frame,glm::dvec3 origin)const{
        if(walls.empty())return;
        const auto local=glm::transpose(frame)*(contacts.centre-origin);
        const glm::vec3 here(local);
        // Only test facets in nearby groups, even on densely detailed monuments.
        const glm::vec3 margin(float(contacts.reach)+.01f);
        for(std::size_t group=0;group<bounds.size();++group){
            const auto& box=bounds[group];
            if(glm::any(glm::lessThan(here,box.low-margin)) || glm::any(glm::greaterThan(here,box.high+margin)))continue;
            for(std::size_t i=group*batch;i<std::min((group+1)*batch,walls.size());++i){
                const auto& [a,b,c]=walls[i];
                if(here.y<a.y || here.y>=c.y)continue;
                const auto cross=[&](glm::dvec3 low,glm::dvec3 high){
                    return frame*(glm::mix(low,high,(local.y-low.y)/(high.y-low.y))-local);
                };
                contacts.Edge(cross(a,c),here.y<b.y?cross(a,b):cross(b,c));
            }
        }
    }
private:
    static constexpr std::size_t batch=32;
    struct Wall {glm::vec3 a,b,c;};
    struct Bounds {glm::vec3 low,high;};
    std::vector<Wall> walls;
    std::vector<Bounds> bounds;
};
