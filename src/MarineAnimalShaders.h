#pragma once
#include "SurfaceMaterial.h"
#include <string>

namespace MarineAnimalShaders {
inline constexpr char Vertex[]=R"(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 skin;
layout(location=3) in vec4 centreScale;
layout(location=4) in vec4 heading;
layout(location=5) in vec4 motion;
layout(location=6) in float part;
layout(location=7) in vec4 inertia;
uniform mat4 viewProjection;
uniform vec3 localUp;
uniform int animalKind;
out vec3 fishPosition,relativeMetres,surfaceNormal,modelNormal,skinColor;
out float tint;
flat out int bodyPart;
mat2 rotation(float a){float c=cos(a),s=sin(a);return mat2(c,s,-s,c);}
void main(){
    vec3 point=position;
    vec3 n=normal;
    float phase=motion.y;
    bodyPart=int(part+.5);
    if(motion.x>0.){
        // The dead fish is skinned to the trunk and trailing joint, with no swim cycle.
        mat2 roll=rotation(motion.w);
        point.yz=roll*point.yz;n.yz=roll*n.yz;
        vec2 bend=vec2(heading.w,motion.y);
        float tail=max(0.,-point.x);
        point.yz+=bend*tail*smoothstep(0.,.26,tail);
        n.x+=dot(n.yz,bend)*smoothstep(0.,.26,tail);
    }else if(animalKind==3){
        if(bodyPart==2 || bodyPart==3){
            bool front=bodyPart==2;
            float side=sign(point.z);
            vec3 joint=vec3(front?.225:-.31,-.020,(front?.123:.100)*side);
            float span=abs(point.z-joint.z);
            float beat=phase+motion.z*.38;
            // The paddle bends behind the wrist on the power stroke and
            // rolls edge-on on recovery. Keep the collar buried in the shell.
            float reach=smoothstep(0.,front?.113:.072,span);
            float lift=front?heading.w:.22*sin(beat+1.4);
            float sweep=front?motion.w:.115*cos(beat+1.4);
            mat2 twist=rotation((front?.39:.13)*cos(beat-1.28*span)*smoothstep(.02,.34,span));
            point.xy=joint.xy+twist*(point.xy-joint.xy);
            n.xy=twist*n.xy;
            if(front && span>.222){
                vec2 wrist=vec2(-.030,side*.345);
                mat2 bend=rotation(side*.32*cos(beat-.31)*smoothstep(.222,.347,span));
                point.yz=wrist+bend*(point.yz-wrist);
                n.yz=bend*n.yz;
            }
            mat2 stroke=rotation(-side*lift*reach);
            point.yz=joint.yz+stroke*(point.yz-joint.yz);
            n.yz=stroke*n.yz;
            mat2 pull=rotation(side*sweep*reach);
            point.xz=joint.xz+pull*(point.xz-joint.xz);
            n.xz=pull*n.xz;
        }else if(bodyPart!=1 && point.x>.277){
            // Keep the eyelids, bill and nostrils rigid on the moving skull.
            float neck=smoothstep(.277,.394,point.x);
            mat2 gaze=rotation(.081*neck*sin(phase+motion.z*6.28-.6));
            point.xz=vec2(.277,0.)+gaze*(point.xz-vec2(.277,0.));
            n.xz=gaze*n.xz;
        }
        mat2 pitch=rotation(.041*sin(phase-.34));
        point.xy=pitch*point.xy;n.xy=pitch*n.xy;
        mat2 roll=rotation(.057*sin(phase+motion.z*6.28));
        point.yz=roll*point.yz;n.yz=roll*n.yz;
    }else{
        bool dolphin=animalKind==2;
        bool large=dolphin || animalKind==1;
        if(bodyPart==9){
            float side=sign(point.z);
            float fan=large?.07:animalKind==5?.39:animalKind==0?.19:.31;
            float cycle=phase+side*.45;
            vec2 hinge=vec2(large?.16:.114,side*.066);
            float spread=large?smoothstep(.074,dolphin?.173:.225,abs(point.z)):
                smoothstep(.025,.167,length(point.xz-hinge));
            mat2 stroke=rotation(side*fan*sin(cycle)*spread);
            point.xz=hinge+stroke*(point.xz-hinge);
            n.xz=stroke*n.xz;
            if(!large){
                mat2 cup=rotation(side*.28*cos(cycle)*spread);
                vec2 root=vec2(-.014,hinge.y);
                point.yz=root+cup*(point.yz-root);
                n.yz=cup*n.yz;
            }
        }
        // The wave travels towards the tail. Transform normals by the
        // inverse transpose of the same local shear as the spine.
        // Follow the spine up to the tail stock. Beyond it, rotate the
        // tail fan as a foil so the lobes cannot stretch with every beat.
        bool streamer=animalKind==6 && bodyPart==5 && point.y>.28;
        float spine=streamer?point.x:max(point.x,large?-.36:-.259);
        float u=max(0.,.19-spine);
        float k=large?5.8:animalKind==0?6.8:7.4;
        float amplitude=large?.238:animalKind==5?.247:animalKind==6?.175:.205;
        if(dolphin)amplitude*=1.-.76*motion.w;
        float wave=phase+k*spine;
        float shift=amplitude*u*u*sin(wave);
        float slope=amplitude*u*(k*u*cos(wave)-2.*sin(wave));
        if(point.x<spine){
            float trailing=spine-point.x;
            float flex=(large?.076:.094)*sin(wave-.86)*smoothstep(0.,.24,trailing);
            vec2 tangent=normalize(vec2(1.,slope));
            mat2 tail=rotation(flex)*mat2(tangent,vec2(-tangent.y,tangent.x));
            float join=smoothstep(0.,.076,trailing);
            vec2 foil=dolphin?point.xy:point.xz;
            vec2 axis=dolphin?n.xy:n.xz;
            vec2 swept=tail*vec2(-trailing,foil.y);
            foil=vec2(spine,shift)+mix(vec2(-trailing,foil.y-trailing*slope),swept,join);
            axis=mix(vec2(axis.x-axis.y*slope,axis.y),tail*axis,join);
            if(dolphin){point.xy=foil;n.xy=axis;}
            else{point.xz=foil;n.xz=axis;}
        }else if(dolphin){point.y+=shift;n.x-=n.y*slope;}
        else{point.z+=shift;n.x-=n.z*slope;}
        if(streamer){
            float pennant=point.y-.28;
            point.z+=pennant*.18*sin(wave-.9);
            n.y-=n.z*.18*sin(wave-.9);
            n.x-=n.z*pennant*.18*k*cos(wave-.9);
        }
        if(!large && bodyPart==0){
            // Local operculum motion, fading out before the eye socket.
            float gill=smoothstep(.082,.155,position.x)*(1.-smoothstep(.155,.213,position.x));
            point.z+=position.z*gill*.041*sin(phase+motion.z*6.28);
        }
        mat2 roll=rotation((large?.033:.067)*sin(phase+motion.z));
        point.yz=roll*point.yz;n.yz=roll*n.yz;
    }
    vec3 forward=normalize(heading.xyz);
    vec3 sideAxis=abs(dot(forward,localUp))>.995?vec3(0,1,0):localUp;
    if(abs(dot(forward,sideAxis))>.995)sideAxis=vec3(1,0,0);
    vec3 across=normalize(cross(forward,sideAxis));
    mat3 swimFrame=mat3(forward,cross(across,forward),across);
    // Shells, eyes and fins remain attached to the swimming rig. The soft
    // throat of a turtle has a much shorter span than a dolphin's abdomen.
    bool turtle=animalKind==3;
    if(inertia.w>0. && bodyPart==(turtle?4:0)){
        float lengthScale=turtle?.068:.216, depth=turtle?.047:.064;
        float u=(position.x-(turtle?.336:0.))/lengthScale;
        float h=clamp(-position.y/depth,0.,1.);
        float k=max(0.,1.-u*u), f=h*h*(3.-2.*h);
        vec3 shift=transpose(swimFrame)*inertia.xyz;
        vec3 gradient=vec3(-4.*u*k*f/lengthScale,-6.*h*(1.-h)*k*k/depth,0.);
        point+=shift*(k*k*f);
        n-=gradient*(dot(n,shift)/(1.+dot(gradient,shift)));
    }
    relativeMetres=centreScale.xyz+swimFrame*(point*centreScale.w);
    surfaceNormal=swimFrame*n;
    modelNormal=normal;
    fishPosition=position;
    tint=motion.z;
    skinColor=skin;
    gl_Position=viewProjection*vec4(relativeMetres/149597870700.0,1);
}
)";
inline std::string Fragment(){
    return std::string("#version 330 core\n")+SurfaceMaterial::GLSL+R"(
in vec3 fishPosition,relativeMetres,surfaceNormal,modelNormal,skinColor;
in float tint;
flat in int bodyPart;
uniform vec3 lightDirection,localUp;
uniform float daylight;
uniform int animalKind;
out vec4 color;
float hash(vec2 p){
    vec3 q=fract(p.xyx*vec3(.1031,.1030,.0973));
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
float skinNoise(vec2 uv){
    vec2 p=floor(uv),t=fract(uv);t=t*t*(3.-2.*t);
    return mix(mix(hash(p),hash(p+vec2(1,0)),t.x),
               mix(hash(p+vec2(0,1)),hash(p+vec2(1)),t.x),t.y);
}
// Distance to the two nearest cells. The gap controls seam relief and
// the local vector provides a separate grain direction for every plate.
vec4 cells(vec2 uv){
    vec2 cell=floor(uv),f=fract(uv),best=vec2(0);
    float first=8.,next=8.;
    for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){
        vec2 p=vec2(x,y);
        vec2 delta=f-p-.18-.64*vec2(hash(cell+p),hash(cell+p+31.43));
        float d=dot(delta,delta);
        if(d<first){next=first;first=d;best=delta;}
        else next=min(next,d);
    }
    return vec4(best,sqrt(first),sqrt(next)-sqrt(first));
}
float band(float distance,float width,float aa){
    return 1.-smoothstep(width-aa,width+aa,abs(distance));
}
vec3 shell(vec3 p,float footprint,out float relief){
    vec2 uv=vec2((p.x+.065)/.395,p.z/.31);
    uv.y/=1.+.19*uv.x;
    float r=length(uv);
    float aa=max(.001,footprint*2.2);
    vec2 panel=vec2(uv.x,abs(uv.y));
    float marble=skinNoise(uv*9.+tint*20.)+.48*skinNoise(uv*25.);
    panel+=.013*(marble-.68);
    // Five central scutes with four offset pairs along the ribs.
    float span=sqrt(max(.04,1.-panel.x*panel.x));
    float v=panel.y/span;
    float u=2.8*panel.x+.52;
    float rib=abs(fract(u)-.5);
    float line=.237+.18*rib;
    float row=v<line?u:2.48*panel.x+.065+.31*(v-.44);
    float endDist=.5-abs(fract(row)-.5);
    float seam=min(endDist*.39,abs(v-line)*span);
    vec2 q=vec2((fract(row)-.5)*1.67,(v-(v<line?.0:.58))*(v<line?2.76:2.52));
    float rim=smoothstep(.918-aa,.926+aa,r);
    float theta=atan(uv.y,uv.x);
    float margin=abs(fract(theta*3.81972+.5)-.5);
    seam=mix(seam,margin*.23,rim);
    seam=min(seam,abs(r-.922));
    float growth=length(q)+.18*marble;
    float rings=sin(growth*51.)*.5+.5;
    float fibers=sin(atan(q.y,q.x)*20.+7.*marble+2.7*growth)*.5+.5;
    float fine=1.-smoothstep(.003,.014,footprint);
    float vein=skinNoise(uv*vec2(32.,21.)+marble);
    float honey=clamp(.23*marble+.29*vein+.18*tint+fine*(.12*rings+.16*fibers),0.,1.);
    vec3 base=mix(vec3(.047,.026,.011),vec3(.74,.46,.125),honey*honey);
    base=mix(base,mix(base,vec3(.56,.37,.119)*(.35+.75*vein),.65),rim);
    float groove=band(seam,.010,aa);
    float lip=band(seam-.019,.005,aa);
    relief=.005*lip-.008*groove+fine*(.0006*rings+.0014*vein);
    base*=1.+.26*lip-.82*groove;
    return mix(base,vec3(.68,.48,.18),smoothstep(.978,1.026,r));
}
vec3 turtle(vec3 p,float footprint,out float relief){
    relief=0.;
    if(bodyPart==1){
        if(p.y<.006){
            float s=band(p.z,.003,.004)+band(fract((p.x+.09)*6.+.9*abs(p.z))-.5,.015,.02);
            return vec3(.71,.55,.26)*(1.-.23*s)*(.76+.27*skinNoise(p.xz*29.));
        }
        return shell(p,footprint,relief);
    }
    if(bodyPart<2 || bodyPart>4)return skinColor;
    bool head=bodyPart==4;
    vec2 uv=head?vec2(p.x,p.y-.47*abs(p.z)):vec2(p.x,abs(p.z));
    // A constant UV density keeps the scale rows from collapsing into
    // stripes halfway along the flipper.
    float scale=head?35.:29.;
    uv=uv*scale+tint*11.;
    float grain=skinNoise(uv*2.85);
    vec4 tile=cells(uv+.14*grain);
    float aa=clamp(footprint*scale,.012,.35);
    float gap=1.-smoothstep(.019-aa,.094+aa,tile.w);
    float patch=skinNoise((uv-tile.xy)*1.3);
    vec3 body=mix(vec3(.042,.046,.019),vec3(.40,.36,.119),.57*patch+.31*grain);
    vec3 plate=mix(body,vec3(.84,.67,.36)*(.61+.39*grain),gap);
    relief=.0016*(1.-gap)+.00038*grain;
    float top=head?smoothstep(-.043,.013,p.y):smoothstep(-.42,.34,modelNormal.y);
    return mix(vec3(.74,.62,.36),plate,top);
}
vec3 fish(vec3 p,float footprint,out float relief){
    vec3 ink=vec3(.004,.008,.015),white=vec3(1.,.96,.82),gold=vec3(1.32,.79,.018);
    float aa=max(.0016,.68*footprint);
    vec3 pigment;
    bool fin=bodyPart==5 || bodyPart==6 || bodyPart==9;
    float noise=skinNoise(p.xy*vec2(18.,28.)+tint*17.);
    float x=p.x+.006*(noise-.5);
    if(animalKind==4){
        float saddle=length((p.xy-vec2(-.052,.058))*vec2(3.39,8.74));
        float spot=length((p.xy-vec2(-.090,.047))*vec2(8.3,17.));
        pigment=mix(vec3(.009,.039,.66),vec3(.012,.42,1.27),.51*tint+.22+noise*.25);
        float stripe=1.-smoothstep(.034,.042,abs(p.y+.011+.09*x));
        float mark=(1.-smoothstep(.94,1.05,saddle))*smoothstep(.92,1.04,spot);
        mark=max(mark,stripe*(1.-smoothstep(-.13,-.025,x)));
        pigment=mix(pigment,ink,max(mark,smoothstep(.154,.177,p.y)));
        float yellow=1.-smoothstep(-.266-aa,-.266+aa,x+abs(p.y)*.68);
        if(bodyPart==9)yellow=smoothstep(.105,.126,abs(p.z));
        if(bodyPart==6)yellow=1.-smoothstep(.10,.152,abs(p.y));
        pigment=mix(pigment,gold,yellow);
    }else if(animalKind==5){
        float stripe=min(abs(x-.185+.21*p.y+.40*p.y*p.y),min(abs(x+.052-.029*cos(21.*p.y)),abs(x+.275)));
        pigment=mix(vec3(.86,.046,.003),vec3(1.39,.33,.009),.33+.28*tint+.26*noise-.48*p.y);
        pigment=mix(pigment,ink,max(band(stripe,.053,aa),smoothstep(.152,.177,abs(p.y))));
        pigment=mix(pigment,white,band(stripe,.037,aa)*(1.-smoothstep(.140,.169,abs(p.y))));
        if(bodyPart==6)pigment=mix(pigment,ink,smoothstep(.467,.495,-x+abs(p.y)*.37));
    }else if(animalKind==6){
        float s=x-.51*p.y+.46*p.y*p.y;
        pigment=mix(white,ink,max(band(s-.206,.056,aa),band(s+.047,.084,aa)));
        float yellow=(1.-smoothstep(-.22-aa,-.22+aa,s))*(1.-smoothstep(.226,.31,p.y));
        pigment=mix(pigment,gold,yellow);
        if(bodyPart==6 || bodyPart==9)pigment=gold;
        if(p.y>.25)pigment=mix(pigment,white,smoothstep(.25,.338,p.y));
    }else{
        float back=smoothstep(-.072,.116,p.y);
        pigment=mix(vec3(.75,.85,.85),mix(vec3(.015,.127,.19),vec3(.065,.238,.153),tint),back);
        pigment=mix(pigment,vec3(.58,.78,.77),.83*band(p.y+.025-.046*x,.008,aa));
        if(fin)pigment*=vec3(.41,.62,.74);
    }
    relief=0.;
    if(fin){
        vec2 root=bodyPart==6?vec2(-.29,0):bodyPart==9?vec2(.14,.01):vec2(.12,0);
        float ray=atan(p.y-root.y,p.x-root.x)*44.;
        float vane=.5+.5*cos(ray);
        float detail=1.-smoothstep(.002,.009,footprint);
        relief=.00075*vane*detail;
        return pigment*(.88+.19*vane*detail)*(.88+.2*noise);
    }
    // Interlocking rows of scale arcs and a curved gill cover.
    vec2 uv=vec2(33.*x,52.*(p.y-.14*x*x));
    uv.x+=.5*mod(floor(uv.y),2.);
    vec2 tile=fract(uv)-.5;
    float arc=length(vec2(tile.x+.34,tile.y*.82));
    float detail=(1.-smoothstep(.003,.014,footprint))*(1.-smoothstep(.131,.196,x));
    float edge=band(arc-.54,.044,.027+footprint*9.)*detail;
    float gill=band(x-.157-3.2*p.y*p.y,.004,aa)*(1.-smoothstep(.041,.095,abs(p.y)));
    float mouth=band(p.y+(animalKind==6?.064:animalKind==5?-.003:.013)+(.394-x)*.17,.0018,aa)*smoothstep(.333,.381,x);
    relief=.0009*edge-.0017*gill;
    pigment*=.94+.12*noise+.15*edge-.44*gill-.63*mouth;
    return pigment;
}
// Rest-space contact shadows stay attached to the moving joints. Only
// indirect light is occluded, so sunlit edges retain their highlights.
float ambientVisibility(vec3 p,float relief){
    float cavity=0.;
    if(animalKind==3){
        if(bodyPart==1){
            cavity=.28*smoothstep(.0,.006,-relief);
        }else if(bodyPart>=2 && bodyPart<=4){
            // Match the shell's tapered footprint and darken under its lip.
            float x=(p.x+.065)/.395;
            vec2 shellUV=vec2(x,p.z/(.31*(1.+.19*x)));
            cavity=.52*(1.-smoothstep(.84,1.68,dot(shellUV,shellUV)));
        }
    }else{
        bool large=animalKind==1 || animalKind==2;
        vec2 hinge=large?vec2(.145,-.037):vec2(.114,-.014);
        vec2 delta=(p.xy-hinge)/vec2(.107,.065);
        if(bodyPart==0){
            cavity=.35*(1.-smoothstep(.04,1.,dot(delta,delta)));
            cavity=max(cavity,.27*smoothstep(.0004,.0017,-relief));
        }else if(bodyPart==9){
            cavity=.43*(1.-smoothstep(.066,.143,abs(p.z)));
        }else if(bodyPart==6){
            cavity=.32*(1.-smoothstep(.0,.08,abs(p.x+(large?.436:.333))));
        }
    }
    return 1.-cavity;
}
void main(){
    vec3 p=fishPosition,n=normalize(surfaceNormal);
    vec3 view=normalize(-relativeMetres);
    if(dot(n,view)<0.)n=-n;
    float footprint=length(fwidth(p));
    float relief=0.;
    bool swimmer=animalKind==1 || animalKind==2;
    bool fishScales=animalKind==0 || animalKind>=4;
    bool eye=bodyPart==7;
    vec3 albedo=skinColor;
    if(eye){
        vec2 uv=modelNormal.xy;
        float r=length(uv);
        float iris=.42+.58*skinNoise(vec2(atan(uv.y,uv.x)*17.,r*3.));
        vec3 rim=animalKind==0?vec3(.44,.54,.49):animalKind==4?vec3(.12,.18,.23):
            animalKind==5?vec3(.55,.196,.030):animalKind==6?vec3(.26,.21,.073):vec3(.21,.091,.030);
        float pupil=fishScales?.56:.49;
        albedo=mix(vec3(.002,.003,.006),rim*iris,smoothstep(pupil-.04,pupil+.025,r)*(1.-smoothstep(.81,.93,r)));
    }else if(bodyPart!=8){
        if(animalKind==3)albedo=turtle(p,footprint,relief);
        if(fishScales)albedo=fish(p,footprint,relief);
        if(swimmer){
            vec2 q=vec2(p.x,p.y+.65*abs(p.z));
            float mottling=skinNoise(q*vec2(14.,43.)+tint*2.);
            float pores=skinNoise(q*vec2(195.,360.));
            float fine=1.-smoothstep(.001,.004,footprint);
            float crease=band(p.y+.013+.024*p.x,.0015,max(.0005,footprint))*(1.-smoothstep(.18,.27,p.x));
            albedo*=.89+.22*mottling+fine*(pores-.5)*.18-.20*crease;
            relief=.00019*pores*fine-.00035*crease;
        }
    }
    // Screen-space gradient of material height, in units of body length.
    // Evaluate derivatives before the distance fade so fine scales don't shimmer.
    vec3 dx=dFdx(relativeMetres),dy=dFdy(relativeMetres);
    vec3 s=cross(dy,n),t=cross(n,dx);
    float det=dot(dx,s);
    vec3 grad=(dFdx(relief)*s+dFdy(relief)*t)*sign(det)/max(1e-12,abs(det));
    float gain=(1.-smoothstep(.007,.026,footprint))*(fishScales?.13:.67);
    n=normalize(n-grad*min(gain,.46/max(.001,length(grad))));
    vec3 light=normalize(lightDirection);
    float incidence=dot(n,light);
    float sky=.5+.5*dot(n,localUp);
    bool membrane=fishScales && (bodyPart==5 || bodyPart==6 || bodyPart==9);
    bool shell=animalKind==3 && bodyPart==1;
    // The scute valleys and gill folds scatter more than the smooth plates.
    // Broaden unresolved highlights when scales shrink below one pixel.
    float roughness=eye?.20:shell?.40:swimmer?(animalKind==2?.32:.43):fishScales?.36:.62;
    roughness+=.16*smoothstep(.0002,.002,-relief)+.12*smoothstep(.005,.030,footprint);
    float f0=eye?.024:fishScales?.028:.018;
    if(fishScales && !eye){
        float grazing=1.-clamp(dot(n,view),0.,1.);
        albedo=mix(albedo,vec3(.14,.30,.39),.39*grazing*grazing*sky);
    }
    vec3 ambient=mix(vec3(.084,.12,.126),vec3(.34,.46,.53),sky);
    vec3 indirect=pbrAmbient(albedo,roughness,0.,f0,n,view)*(.036+daylight*ambient);
    vec3 direct=pbrDirect(albedo,roughness,0.,f0,n,view,light);
    if(membrane)direct+=albedo*.36*max(0.,-incidence);
    float visibility=ambientVisibility(p,relief);
    color=vec4(visibility*indirect+daylight*direct*vec3(.94,.83,.73),0);
    gl_FragDepth=log2(1.0+length(relativeMetres)*(1e12/149597870700.0))/log2(1.0+20000.0*1e12);
}
)";
}
}
