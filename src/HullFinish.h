#pragma once
#include <glm/glm.hpp>
#include <cstdlib>
#include <cstdint>
#include <vector>

namespace HullFinish {
inline constexpr int size=256;

// Filter the stock along the rolling direction before taking derivatives.
// Both operations wrap on both axes, including across negative UVs.
inline std::vector<glm::u8vec4> Tile(){
    constexpr auto index=[](int u,int v){
        return ((v+size)%size)*size+(u+size)%size;
    };
    std::vector<float> stock(size*size),height(size*size);
    std::uint32_t seed=0x9cd45763u;
    for(float& f:stock){
        seed=1664525u*seed+1013904223u;
        f=float(seed>>8)*(2.f/16777216.f)-1.f;
    }
    for(int v=0;v<size;++v)for(int u=0;u<size;++u){
        float grain=0;
        for(int k=-15;k<=15;++k)grain+=stock[index(u+k,v)]*(16-std::abs(k));
        height[index(u,v)]=grain/64.f;
    }
    std::vector<glm::u8vec4> pixels(size*size);
    for(int v=0;v<size;++v)for(int u=0;u<size;++u){
        const int i=index(u,v);
        // RG stores signed slopes, B roughness and A colour variation.
        // Keep them linear so mip filtering converges to unperturbed metal.
        const glm::vec4 sample(height[index(u+1,v)]-height[index(u-1,v)],
                               height[index(u,v+1)]-height[index(u,v-1)],
                               height[i],.62f*height[i]+.38f*stock[i]);
        pixels[i]=glm::u8vec4(glm::clamp(128.5f+sample*88.f,0.f,255.f));
    }
    return pixels;
}

inline constexpr auto glsl=R"glsl(
uniform sampler2D hullGrain;
uniform bool fleetHull;

// Generate continuous UVs from the undeformed mesh in metres. U runs
// fore-aft over the deck and flanks. The end projection takes over as
// the bow turns, so the grain never pinches at a pole or a welded edge.
vec2 brushedAlloy(vec3 p,inout vec3 normal){
    vec3 uv=p/.512;
    vec3 w=normal*normal;
    w*=w;
    w/=dot(w,vec3(1.));
    // Leave coordinates unwrapped for mip selection. Blend samples and
    // surface gradients, never coordinates from unrelated projections.
    const vec4 neutral=vec4(128./255.);
    vec4 side=texture(hullGrain,uv.zy)-neutral;
    vec4 deck=texture(hullGrain,uv.zx)-neutral;
    vec4 endCap=texture(hullGrain,uv.xy)-neutral;
    vec3 slope=w.x*vec3(0.,side.g,side.r)+w.y*vec3(deck.g,0.,deck.r)+w.z*vec3(endCap.rg,0.);
    normal=normalize(normal-.042*(slope-normal*dot(normal,slope)));
    return w.x*side.ba+w.y*deck.ba+w.z*endCap.ba;
}
)glsl";
}
