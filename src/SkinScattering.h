#pragma once
#include <glm/glm.hpp>
#include <cmath>

namespace SkinScattering {
using V=glm::vec3;

// Estimated optical path in millimetres, evaluated once on the fitted bind
// mesh. Keep it attached to the skin as the head turns and fingers curl.
inline float Thickness(V p){
    const float x=std::abs(p.x);
    if(p.y>1.61f){
        // Include both the helmet fit and the slightly larger civilian head.
        const float cartilage=glm::smoothstep(.066f,.081f,x)*
            (1.f-glm::smoothstep(.022f,.044f,std::abs(p.z-.003f)))*
            (1.f-glm::smoothstep(.036f,.054f,std::abs(p.y-1.715f)));
        const float tip=glm::smoothstep(.084f,.108f,x)*
            (1.f-glm::smoothstep(.064f,.088f,std::abs(p.y-1.725f)));
        const float nose=glm::smoothstep(.102f,.121f,p.z)*
            (1.f-glm::smoothstep(.009f,.024f,x))*
            (1.f-glm::smoothstep(.015f,.042f,std::abs(p.y-1.704f)));
        const float ear=glm::max(cartilage,tip);
        return glm::mix(34.f,glm::mix(5.5f,2.4f,tip),ear)-nose*22.f;
    }
    if(p.y<.11f && p.z>.074f)return glm::mix(24.f,10.f,glm::smoothstep(.074f,.159f,p.z));
    if(p.y<.71f || p.y>.96f || x<.17f)return 38.f;
    // The digit roots overlap the lower palm at 0.804 m. Shorten the
    // transmission path there and at the tips, then thicken into the wrist.
    const float web=1.f-glm::smoothstep(.004f,.017f,std::abs(p.y-.808f));
    const float digit=glm::mix(6.f,13.f,glm::smoothstep(.733f,.78f,p.y))-web*8.f;
    const float palm=glm::mix(17.f,38.f,glm::smoothstep(.839f,.937f,p.y));
    const float hand=glm::smoothstep(.17f,.207f,x)*glm::smoothstep(.71f,.725f,p.y);
    return glm::mix(38.f,glm::mix(digit,palm,glm::smoothstep(.814f,.844f,p.y)),hand);
}

// A broad diffuse shoulder near the light terminator plus wavelength-
// dependent transmission through thin tissue. The caller supplies incident
// radiance and visibility, so unlit skin has no added glow.
inline V Response(float mm,V base,V n,V v,V light){
    const float nl=glm::dot(n,light);
    const float wrap=glm::max(0.f,1.f-1.9f*std::abs(nl));
    const float grazing=1.f-glm::clamp(glm::dot(n,v),0.f,1.f);
    const float back=glm::smoothstep(-.45f,.84f,-glm::dot(light,v))*
                     (1.f-glm::smoothstep(-.14f,.44f,nl));
    const float path=mm*(1.f-.44f*grazing*grazing);
    const V transmission=glm::exp(-path*V(.126f,.328f,.57f));
    return base*V(.19f,.071f,.045f)*(wrap*wrap)+
        glm::sqrt(glm::max(base,V(0)))*V(1.32f,.63f,.37f)*transmission*back*(.66f+.34f*grazing);
}

// Same response in the shared OpenGL / DX12 fragment shader.
inline constexpr const char* GLSL=R"glsl(
vec3 skinResponse(float mm,vec3 base,vec3 n,vec3 v,vec3 l){
    float nl=dot(n,l);
    float wrap=max(0.,1.-1.9*abs(nl));
    float grazing=1.-clamp(dot(n,v),0.,1.);
    float back=smoothstep(-.45,.84,-dot(l,v))*(1.-smoothstep(-.14,.44,nl));
    float path=mm*(1.-.44*grazing*grazing);
    vec3 transmission=exp(-path*vec3(.126,.328,.57));
    return base*vec3(.19,.071,.045)*(wrap*wrap)+
        sqrt(max(base,vec3(0.)))*vec3(1.32,.63,.37)*transmission*back*(.66+.34*grazing);
}
)glsl";
}
