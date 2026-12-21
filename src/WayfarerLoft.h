#pragma once
#include <glm/glm.hpp>
#include <array>
#include <iterator>
#include <utility>

namespace Wayfarer {
// Cubic station loft. Share the same tangent at each frame, allowing for
// irregularly spaced frames. Flatten extrema so the skin stays in bounds.
struct LoftSample {float value,dz;};
template<class Profile,class Member>
inline LoftSample SampleLoft(const Profile& rows,size_t i,float t,Member field){
    auto slope=[&](size_t k){
        return (rows[k+1].*field-rows[k].*field)/(rows[k+1].z-rows[k].z);
    };
    auto blend=[](float a,float b){return a*b>0 ? 2.f*a*b/(a+b) : 0.f;};
    const float delta=slope(i),span=rows[i+1].z-rows[i].z;
    const float left=i?blend(slope(i-1),delta):delta;
    const float right=i+2<std::size(rows)?blend(delta,slope(i+1)):delta;
    const float bend=(left-delta)*(1-t)+(delta-right)*t;
    // Differentiate with respect to metres along the hull, not the local
    // parameter. The tangent then agrees across unequal spans and LODs.
    return {glm::mix(rows[i].*field,rows[i+1].*field,t)+span*t*(1-t)*bend,
            delta+(1-2*t)*bend+t*(1-t)*(2*delta-left-right)};
}

template<class Profile,class Member>
inline float Loft(const Profile& rows,size_t i,float t,Member field){
    return SampleLoft(rows,i,t,field).value;
}

namespace CarrierSkin {
// The weather deck and aft fairing share their cross-section at the rear
// pressure wall. The centreline is tangent to its mirror, even at low LOD.
constexpr float halfRoof=9.25f;
inline constexpr float crownRadii[]={0,.132f,.182f,.202f,.33f,.469f,.48f,.61f,.744f,.762f,
                                     .783f,.84f,.89f,.93f,.96f,.98f,.991f,.998f,1};
inline constexpr float Crown(float u){return 12.612f-.666f*u*u*u*u*u;}

// Rows run aft, columns run outboard and down. Keep the smoothed normals
// through changes of coating and across joins between consecutive rows.
template<size_t N,class Builder,class Section,class Finish>
inline void Plating(Builder& b,float side,int spans,Section section,Finish finish){
    using V=glm::vec3;
    using Row=std::array<V,N>;
    Row p=section(0),prev=p,normal{},last{};
    for(int i=0;i<=spans;++i){
        const Row next=i<spans?section(i+1):p;
        for(size_t k=0;k<N;++k){
            const V left=k?glm::normalize(p[k]-p[k-1]):V(0);
            const V right=k+1<N?glm::normalize(p[k+1]-p[k]):V(0);
            const V across=!k && p[0].x==0.f?V(side,0,0):left+right;
            normal[k]=side*glm::normalize(glm::cross(across,next[k]-prev[k]));
        }
        if(i)for(size_t k=0;k+1<N;++k){
            const auto [color,material]=finish(i-1,int(k));
            const size_t a=side>0?k:k+1,c=side>0?k+1:k;
            b.vertex(prev[a],last[a],color,material);
            b.vertex(prev[c],last[c],color,material);
            b.vertex(p[c],normal[c],color,material);
            b.vertex(prev[a],last[a],color,material);
            b.vertex(p[c],normal[c],color,material);
            b.vertex(p[a],normal[a],color,material);
        }
        last=normal;prev=p;p=next;
    }
}
}
}
