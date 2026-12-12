#pragma once

namespace SurfaceMaterial {
// Shared by native GL and the DX12 GLSL translator. Inputs are linear
// reflectances, perceptual roughness and unit vectors pointing away from
// the surface. Existing light intensities include Lambert's 1/pi. Return
// pi * BRDF * N.L so light transport and exposure retain those units.
inline constexpr const char* GLSL = R"glsl(
vec3 pbrFresnel(vec3 f0,float cosine){
    float x=1.0-clamp(cosine,0.0,1.0);
    return f0+(1.0-f0)*(x*x*x*x*x);
}

// GGX distribution with height-correlated Smith masking and shadowing.
// Bound the minimum width to avoid unresolvable single-pixel sun glints.
float pbrLobe(float roughness,float nv,float nl,float nh){
    float r=clamp(roughness,.115,1.0);
    float a2=r*r*r*r;
    float d=(1.0-nh*nh)+nh*nh*a2;
    float v=nl*sqrt(nv*nv*(1.0-a2)+a2);
    float l=nv*sqrt(nl*nl*(1.0-a2)+a2);
    return (a2/(d*d))*(.5*nl/max(v+l,1e-6));
}

vec3 pbrSpecular(float roughness,vec3 f0,vec3 n,vec3 v,vec3 l){
    float nl=clamp(dot(n,l),0.0,1.0);
    float nv=clamp(dot(n,v),0.0,1.0);
    if(nl<=0.0 || nv<=0.0)return vec3(0);
    vec3 h=v+l;
    h*=inversesqrt(max(dot(h,h),1e-8));
    return pbrFresnel(f0,dot(v,h))*pbrLobe(roughness,nv,nl,clamp(dot(n,h),0.0,1.0));
}

vec3 pbrDirect(vec3 base,float roughness,float metallic,float f0,vec3 n,vec3 v,vec3 l){
    float nl=clamp(dot(n,l),0.0,1.0);
    if(nl<=0.0)return vec3(0);
    float nv=clamp(dot(n,v),0.0,1.0);
    vec3 h=v+l;
    h*=inversesqrt(max(dot(h,h),1e-8));
    vec3 albedo=clamp(base,0.0,1.0);
    vec3 F=pbrFresnel(mix(vec3(f0),albedo,metallic),dot(v,h));
    vec3 diffuse=(1.0-F)*(1.0-metallic)*albedo*nl;
    // Some double-sided geometry has a shading normal below the view
    // horizon. Suppress its specular lobe without losing diffuse coverage.
    float spec=nv>0.0?pbrLobe(roughness,nv,nl,clamp(dot(n,h),0.0,1.0)):0.0;
    return diffuse+F*spec;
}

// Approximate hemispherical response for a uniform ambient field. Occlusion,
// directional environment maps and any transmitted light are applied by callers.
vec3 pbrAmbient(vec3 base,float roughness,float metallic,float f0,vec3 n,vec3 v){
    vec3 albedo=clamp(base,0.0,1.0);
    vec3 normalF=mix(vec3(f0),albedo,metallic);
    float r=clamp(roughness,0.0,1.0);
    vec3 F=mix(pbrFresnel(normalF,abs(dot(n,v))),normalF,r);
    return (1.0-F)*(1.0-metallic)*albedo+F*(1.0-.65*r*r);
}
)glsl";
}
