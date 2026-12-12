#pragma once

namespace LuxuryMesh {
// Shared by the native and translated GLSL paths. All grain, inlay and
// reflected light positions are measured in the cabin's metre frame.
inline constexpr char finishes[]=R"glsl(
uniform float solenne;
float timberNoise(vec2 p){
    vec2 i=floor(p),f=fract(p);
    f=f*f*(3.-2.*f);
    vec4 t=dot(i,vec2(41.,289.))+vec4(0.,41.,289.,330.);
    vec4 h=fract(sin(t)*17839.3);
    return mix(mix(h.x,h.y,f.x),mix(h.z,h.w,f.x),f.y);
}
float stoneNoise(vec2 p){
    float sum=0.;
    for(int i=0;i<4;i++){
        sum+=timberNoise(p)*(.53/exp2(float(i)));
        p=mat2(1.73,-1.11,1.11,1.73)*p+vec2(.2,1.1);
    }
    return sum;
}
float furnitureShadow(vec2 p,vec2 halfSize){
    vec2 edge=max(abs(p)-halfSize,vec2(0.));
    return exp(-9.*length(edge));
}
vec3 salonSurface(vec3 pigment,vec3 p,vec3 normal,vec3 eye,float id,float sunlight,
                  out float rough,out float metallic,inout float ao,inout vec3 direct,inout vec3 ambient){
    vec3 an=abs(normal);
    vec2 uv=an.y>max(an.x,an.z)?p.xz:(an.x>an.z?p.zy:p.xy);
    vec2 dx=fwidth(uv);
    float closeFade=1.-smoothstep(.001,.008,max(dx.x,dx.y));
    bool night=solenne>1.5;
    metallic=0.;
    rough=.55;
    vec3 base=pigment;
    if(id>14.5 && id<15.5){
        float w=uv.x+.047*sin(uv.y*2.8+.6*sin(uv.x*14.))+.006*sin(uv.y*19.+uv.x*11.);
        float grain=timberNoise(vec2(w*85.,uv.y*1.74));
        float growth=sin(w*331.+grain*5.);
        float pores=timberNoise(vec2(w*740.,uv.y*24.));
        base*=.81+.33*grain+closeFade*(.087*growth+.16*(pores-.5));
        rough=.34+.12*grain;
    }else if(id>15.5 && id<16.5){
        float q=stoneNoise(uv*3.5);
        float veins=abs(sin(uv.x*8.+uv.y*3.6+5.7*q+1.14*stoneNoise(uv*17.)));
        float veinMask=1.-smoothstep(.009,.068+22.*max(dx.x,dx.y),veins);
        vec3 mineral=night?vec3(.52,.38,.31):vec3(.31,.22,.15);
        base=mix(base*(.77+.39*q),mineral,veinMask*.70*closeFade);
        rough=.21+.12*q;
    }else if(id>16.5 && id<17.5){
        base*=.96+.08*timberNoise(uv*325.);
        rough=.41+.12*timberNoise(uv*580.)*closeFade;
    }else if(id>17.5 && id<18.5){
        float thread=sin(uv.x*2070.)*cos(uv.y*2020.);
        base*=1.+.082*thread*closeFade;
        rough=.91;
    }else if(id>18.5 && id<19.5){
        rough=.245+.041*timberNoise(uv*vec2(880.,9.))*closeFade;
        metallic=.92;
    }else if(id>19.5){
        base+=vec3(.17,.127,.091)*pow(1.-abs(clamp(dot(eye,normal),-1.,1.)),3.);
        rough=.48;
    }
    // Local cove light, skylight and nearest ceiling fitting. The bedside
    // lamp and the galley task strip replace the pendant in the aft bay.
    vec3 bulb=vec3(sign(p.x)*2.1,2.33,-.71);
    if(p.z<-1.97)bulb=p.x<0.?vec3(-3.16,1.87,-3.24):vec3(3.09,1.68,-3.16);
    vec3 toLight=bulb-p;
    float pool=max(0.,dot(normal,normalize(toLight+vec3(.00001))))/(.52+.45*dot(toLight,toLight));
    float strip=exp(-2.9*length(vec2(abs(p.x)-3.54,p.y-2.24)));
    float wash=exp(-1.65*abs(abs(p.x)-1.31));
    float roof=exp(-.72*abs(p.x))*smoothstep(-2.9,-1.9,p.z)*(1.-smoothstep(1.,1.8,p.z));
    float contact=furnitureShadow(vec2(abs(p.x)-3.16,p.z-.02),vec2(.43,1.03));
    contact=max(contact,furnitureShadow(vec2(abs(p.x)-1.98,p.z+.76),vec2(.19,.32)));
    contact=max(contact,furnitureShadow(p.xz-vec2(-2.615,-3.27),vec2(.95,.76)));
    contact=max(contact,furnitureShadow(p.xz-vec2(3.27,-3.19),vec2(.36,1.19)));
    ao=(1.-.59*contact*exp(-6.*abs(p.y)))*(1.-.34*exp(-4.5*min(abs(3.73-abs(p.x)),abs(4.65+p.z))));
    vec3 golden=night?vec3(1.,.53,.27):vec3(1.,.758,.486);
    vec3 sky=night?vec3(.22,.27,.51):vec3(.36,.44,.56);
    ambient=(night?vec3(.148,.14,.17):vec3(.27,.259,.235))
             +golden*(.17+.89*pool+.87*strip+.21*wash)
             +sky*(max(normal.y,0.)*.22+roof*(.25+.88*sunlight));
    direct*=.075+.55*roof;
    if(metallic>.5 || rough<.40){
        vec3 reflected=reflect(-eye,normal);
        vec3 ceiling=p+reflected*(max(.0,2.61-p.y)/max(.02,reflected.y));
        float band=abs(abs(ceiling.x)-1.31);
        float highlight=.08+1.8*exp(-6.*band)*smoothstep(.03,.28,reflected.y);
        ambient+=golden*highlight*(.12+.88*metallic)+sky*(.23+.29*reflected.y);
    }
    return base;
}
)glsl";
}
