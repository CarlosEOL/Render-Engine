#pragma once
#include <cstdint>
#include <glm/glm.hpp>

// The same terrain field runs in C++ and GLSL. The integer atlas cell plus the
// sub-cell offset retain precision along the shoreline at walking scale.
namespace EarthLandforms {
namespace {
using uint=std::uint32_t;
using glm::vec2,glm::vec3,glm::vec4,glm::ivec2;
using glm::mix,glm::smoothstep,glm::clamp,glm::abs,glm::min,glm::max,glm::floor,glm::fract,glm::length;
#define EARTH_KERNEL(...) __VA_ARGS__ constexpr char shader[]=#__VA_ARGS__;
EARTH_KERNEL(
float districtHash(ivec2 p){
    uint h=uint(p.x)*374761393u ^ uint(p.y)*668265263u;
    h=(h^(h>>13))*1274126177u;
    return float((h^(h>>16))&0x00ffffffu)/16777215.0f;
}
float erosionNoise(ivec2 block,vec2 p,float frequency,vec2 warp){
    ivec2 stride=ivec2(int(24.0f*frequency));
    vec2 q=p*frequency+warp;
    ivec2 a=block*stride+ivec2(floor(q));
    int period=900*stride.x;
    a.x=(a.x+period)%period;
    ivec2 b=ivec2((a.x+1)%period,a.y+1);
    vec2 f=fract(q);
    f=f*f*(3.0f-2.0f*f);
    return mix(mix(districtHash(a),districtHash(ivec2(b.x,a.y)),f.x),
        mix(districtHash(ivec2(a.x,b.y)),districtHash(b),f.x),f.y)-.5f;
}
float districtBlend(vec4 values,vec2 f){
    return mix(mix(values.x,values.y,f.x),mix(values.z,values.w,f.x),f.y);
}
// Returns elevation in metres, lake coverage and signed rock type.
vec3 sculptEarth(ivec2 cell,vec2 f,vec4 codes,float elevation,float wet){
    if(wet>=.24f || elevation<=60.0f)return vec3(elevation,0.0f,0.0f);
    vec2 blend=f*f*(3.0f-2.0f*f);
    float activeMask=districtBlend(clamp(codes,0.0f,1.0f),blend);
    float strength=activeMask*smoothstep(60.0f,210.0f,elevation)*(1.0f-smoothstep(.0f,.24f,wet));
    if(strength<=0.0f)return vec3(elevation,0.0f,0.0f);
    float desert=1.0f-districtBlend(clamp(abs(codes-2.0f),0.0f,1.0f),blend);
    ivec2 block=cell/24;
    vec2 p=vec2(cell-block*24)+f;
    float shear=erosionNoise(block,p,.375f,vec2(0.0f));
    float spine=erosionNoise(block,p,.625f,vec2(1.3f*shear,-.84f*shear));
    float spur=erosionNoise(block,p,2.0f,vec2(1.42f*spine,1.72f*shear));
    float gorge=erosionNoise(block,p,5.0f,vec2(spur,spine));
    float talus=erosionNoise(block,p,18.0f,vec2(.34f*gorge,-.45f*spur));
    float crest=max(0.0f,1.0f-3.3f*abs(spine+.17f*spur+.038f*gorge));
    float rib=max(0.0f,1.0f-3.1f*abs(spur+.18f*gorge));
    float relief=smoothstep(110.0f,1550.0f,elevation);
    float rock=(45.0f+495.0f*relief)*(crest*crest*(.61f+.46f*rib)-.18f)
        +(.24f+.76f*relief)*(93.0f*rib*rib+39.0f*gorge+8.0f*talus);
    if(desert>.0f){
        float cut=abs(spine+.24f*spur)+.115f*spur+.064f*gorge+.026f*talus;
        float ledges=45.0f*smoothstep(.056f,.092f,cut)+80.0f*smoothstep(.103f,.127f,cut)
            +26.0f*smoothstep(.132f,.166f,cut)+13.0f*smoothstep(.173f,.187f,cut);
        rock=mix(rock,ledges-73.0f+46.0f*gorge+18.0f*talus,desert);
    }
    float surface=elevation+strength*rock;
    float lake=0.0f;
    if(codes.x>=3.0f){
        ivec2 area=cell/12;
        vec2 valley=vec2(cell-area*12-ivec2(6))+f;
        float skew=districtHash(area)-.5f;
        valley.x+=1.36f*skew*valley.y;
        valley.y+=.26f*spur;
        float shore=length(valley*vec2(1.51f,.91f))-1.0f+.22f*spur+.14f*gorge+.036f*talus;
        float basin=strength*(1.0f-smoothstep(.12f,1.72f,shore));
        float bank=max(shore,0.0f);
        float ground=codes.x*12.0f+bank*(133.0f+68.0f*gorge+16.0f*talus)
            +bank*bank*(112.0f+128.0f*crest);
        surface=mix(surface,ground,basin);
        lake=smoothstep(.99f,1.0f,basin)*clamp(.5f-.18f*clamp(shore*30.0f,-1.0f,1.0f)-.47f*shore,0.0f,1.0f);
    }
    return vec3(surface,lake,strength*(1.0f-2.0f*desert));
}
)
#undef EARTH_KERNEL
}
}
