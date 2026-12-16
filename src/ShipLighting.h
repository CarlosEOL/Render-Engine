#pragma once

// Nearest points on the actual luminous strips, in ship-local metres.
// The finite source radius bounds both irradiance and specular highlights.
namespace ShipLighting {
inline constexpr char lamp[] = R"glsl(
vec3 shipLamp(vec3 delta,vec3 flux,float radius,float reach,vec3 base,vec3 finish,vec3 n,vec3 v){
    float d2=dot(delta,delta);
    if(d2>=reach*reach || dot(n,delta)<=0.)return vec3(0.);
    vec3 l=delta*inversesqrt(max(d2,.00001));
    float width=radius*radius/(radius*radius+d2);
    float rough=sqrt(min(1.,finish.x*finish.x+.55*width));
    float fade=1.-smoothstep(.4,1.,d2/(reach*reach));
    return flux*(fade/(d2+radius*radius))*pbrDirect(base,rough,finish.y,finish.z,n,v,l);
}
vec3 ringDelta(vec3 q,float radius){
    return vec3(q.xy*(radius/max(.001,length(q.xy))),0.)-q;
}
)glsl";

inline constexpr char mission[] = R"glsl(
vec3 missionLighting(bool ranger,vec3 p,vec3 n,vec3 v,vec3 base,vec3 f){
    vec3 guide=vec3(.12,.74,1.),warm=vec3(1.,.59,.26);
    vec3 sum=vec3(0.);
    float side=p.x<0.?-1.:1.;
    if(ranger){
        vec3 nav=side>0.?vec3(1.,.022,.01):vec3(.012,1.,.19);
        sum+=shipLamp(vec3(side*3.60,-.30,1.05)-p,nav*.13,.21,1.45,base,f,n,v);
        sum+=shipLamp(vec3(side*1.30,1.34,2.91)-p,warm*.33,.42,2.25,base,f,n,v);
        sum+=shipLamp(vec3(side*1.57,-.12,7.6)-p,vec3(.65,.86,1.)*.30,.28,1.6,base,f,n,v);
        sum+=shipLamp(ringDelta(p+vec3(0,0,.73),.83),guide*.12,.26,1.6,base,f,n,v);
    }else if(length(p.xy)<6.){
        float axial=p.z>0.?4.07:-5.17;
        sum+=shipLamp(ringDelta(p-vec3(0,0,axial),1.68),guide*.26,.34,2.6,base,f,n,v);
    }else{
        vec3 port=p-vec3(side*stationRadius,0,-1.23);
        sum+=shipLamp(ringDelta(port,1.55),guide*.29,.32,2.8,base,f,n,v);
        // Transform the nearest module's lamps back to station coordinates.
        float sector=floor(atan(p.y,p.x)*1.909859317);
        float angle=(sector+.5)*.523598776;
        vec3 x=vec3(cos(angle),sin(angle),0),y=vec3(-x.y,x.x,0);
        vec3 q=p-stationRadius*x;
        vec3 z=vec3(0,0,p.z>0.?1.:-1.);
        sum+=shipLamp(stationScale*(4.65*x-1.65*y)+4.2*z-q,vec3(.16,.19,.22),.49,2.,base,f,n,v);
        if(mod(sector,3.)<.5){
            vec3 rail=clamp(dot(q,x),-3.05*stationScale,2.75*stationScale)*x+.80*stationScale*y+4.53*z;
            sum+=shipLamp(rail-q,warm*.29,.4,2.6,base,f,n,v);
        }
        if(sector== -1.){
            vec3 hatch=stationScale*(-4.58*x+1.65*y)+.47*sign(dot(q,x)+4.58*stationScale)*x+vec3(0,0,4.32);
            sum+=shipLamp(hatch-q,guide*.23,.38,2.2,base,f,n,v);
        }
    }
    return sum;
}
)glsl";

// Each receiver uses the nearest occupied hull's rigid coordinate frame.
// Animated bones and moving doors must not drag the luminaires along.
inline constexpr char fleet[] = R"glsl(
uniform mat4 fixtureFrame;
uniform int fixtureType;
uniform vec2 fixtureThrust;
uniform float fixtureGain;
bool inConcourse(vec3 position,out vec3 p){
    p=vec3(0.);
    if(fixtureType!=6)return false;
    p=transpose(mat3(fixtureFrame))*(position-fixtureFrame[3].xyz);
    return p.y>=-.25 && p.y<11.5 && dot(p.xz,p.xz)<1600.;
}
// The twelve stalls share the same floor plan. Resolve one angular sector
// and the closest point on each diffuser rather than lighting every booth.
vec3 concourseLighting(vec3 p,vec3 n,vec3 v,vec3 base,vec3 f){
    float r=length(p.xz);
    vec2 radial=p.xz/max(.0001,r);
    float a=r<.0001?0.:atan(p.x,p.z);
    float sector=floor(a*1.909859317+.5);
    vec3 axis=vec3(sin(sector*.523598776),0.,cos(sector*.523598776));
    vec3 warm=vec3(1.,.79,.54),cool=vec3(.57,.83,1.);
    vec3 dome=vec3(radial.x*min(5.6,r),10.6,radial.y*min(5.6,r));
    vec3 rail=vec3(radial.x*12.,7.55,radial.y*12.);
    vec3 gate=axis*38.4+vec3(0,5.1,0);
    vec3 booth=axis*10.8+vec3(0,2.1,0);
    float under=1.-smoothstep(.2,2.8,p.y);
    float shade=under*(1.-smoothstep(.87,2.75,length(p.xz-12.*axis.xz)));
    vec3 sum=shipLamp(dome-p,warm*113.,4.75,21.,base,f,n,v);
    sum+=shipLamp(rail-p,mix(cool,vec3(.69,.87,1.),.5+.5*cos(6.*a))*62.,2.18,16.,base,f,n,v);
    vec3 halo=vec3(radial.x*25.16,8.05,radial.y*25.16);
    sum+=shipLamp(halo-p,warm*42.,2.3,13.,base,f,n,v);
    sum+=shipLamp(gate-p,cool*23.,1.9,12.,base,f,n,v);
    sum*=1.-shade*.75;
    sum+=shipLamp(booth-p,warm*5.1,.91,4.,base,f,n,v);
    return sum*fixtureGain;
}
vec3 fleetLighting(vec3 position,vec3 normal,vec3 viewDir,vec3 base,vec3 f){
    if(fixtureType==0)return vec3(0.);
    mat3 invHull=transpose(mat3(fixtureFrame));
    vec3 p=invHull*(position-fixtureFrame[3].xyz);
    vec3 n=invHull*normal,v=invHull*viewDir;
    if(fixtureType==6){
        if(p.y<-.25 || p.y>=11.5 || dot(p.xz,p.xz)>=1600.)return vec3(0.);
        return concourseLighting(p,n,v,base,f);
    }
    float side=p.x<0.?-1.:1.;
    float x=abs(p.x);
    bool yacht=fixtureType==3 || fixtureType==4;
    vec3 ice=vec3(.70,.89,1.),guide=vec3(.10,.57,1.);
    vec3 warm=fixtureType==4?vec3(1.,.51,.23):vec3(1.,.74,.47);
    vec3 sum=vec3(0.);
    if(fixtureType==2 && p.y>8.16 && p.y<11.72 && x<8.04 && p.z>=-18. && p.z<=6.){
        vec3 bulb=p.z< -10.?vec3(4.86,10.98,-17.57):p.z< -5.7?
                    vec3(4.55,10.45,-7.18):vec3(3.97,11.10,-1.48);
        bulb.x*=side;
        sum+=shipLamp(bulb-p,warm*3.1,.97,6.,base,f,n,v);
        vec3 rail=vec3(side*1.29,11.44,clamp(p.z,-17.68,1.56));
        sum+=shipLamp(rail-p,warm*1.9,1.,5.,base,f,n,v);
    }else if(fixtureType==2 && p.z< -11. && p.z> -61. && x<20.3 && p.y<7.4 && p.y> -1.72){
        // Nearest lit lane and transverse guide in the six cargo bays.
        float lane=x<6.63?3.12:x<12.33?10.14:14.526;
        float z=-11.11-7.736*clamp(floor((-p.z-11.11)/7.736),0.,5.);
        vec3 strip=vec3(side*lane,7.05,clamp(p.z,z-6.71,z-1.03));
        vec3 beam=vec3(side*clamp(x,1.33,18.67),6.61,p.z<z-3.868 && z> -49.?z-7.736:z);
        sum+=shipLamp(strip-p,warm*29.,3.35,15.,base,f,n,v);
        sum+=shipLamp(beam-p,ice*14.,2.84,12.,base,f,n,v);
        sum+=shipLamp(vec3(side*17.68,6.99,p.z)-p,guide*6.,1.9,7.,base,f,n,v);
    }else if(fixtureType==2 && p.z<= -5. && p.z>= -11. && x<2.1 && p.y<3.6 && p.y> -2.3){
        sum+=shipLamp(vec3(side*1.98,1.86,p.z)-p,ice*2.6,1.1,5.,base,f,n,v);
    }else if(x<(yacht?3.76:1.63) && p.y>= -1.10 && p.y<=1.63 && p.z>= -5. && p.z<3.05){
        float z=clamp(p.z,-4.42,2.15);
        for(int s=-1;s<=1;s+=2){
            vec3 rail=vec3(float(s)*(yacht?1.318:.91),1.48,z);
            sum+=shipLamp(rail-p,yacht?warm*1.35:ice*1.42,.83,4.7,base,f,n,v);
        }
        if(yacht){
            vec3 task=vec3(side*2.1,1.24,-.71);
            if(p.z< -1.97)task=p.x<0.?vec3(-3.16,.82,-3.24):vec3(3.09,.63,-3.16);
            sum+=shipLamp(task-p,warm*.80,.48,3.2,base,f,n,v);
        }else{
            sum+=shipLamp(vec3(side*1.42,1.34,z)-p,warm*.37,.45,2.15,base,f,n,v);
            sum+=shipLamp(vec3(side*.82,-1.02,z)-p,guide*.055,.21,1.,base,f,n,v);
        }
        vec3 panel=vec3(clamp(p.x,-.61,.61),.09,2.39);
        sum+=shipLamp(panel-p,guide*.23,.44,1.85,base,f,n,v);
    }else{
        if(p.z>3. && !yacht && fixtureType!=5)
            sum+=shipLamp(vec3(side*1.31,-.185,4.33)-p,ice*.24,.28,1.9,base,f,n,v);
        if(x>5. && !yacht && fixtureType!=2){
            vec3 tip=fixtureType==5?vec3(side*8.2,.12,-5.59):vec3(side*6.61,.38,-4.83);
            vec3 nav=side>0.?vec3(1.,.05,.02):vec3(.01,.90,.43);
            sum+=shipLamp(tip-p,nav*.21,.28,1.7,base,f,n,v);
        }
        if(fixtureType==2){
            // The carrier's main and lift outlets are on the outboard spars.
            if(fixtureThrust.x>0. && p.z< -59.){
                sum+=shipLamp(vec3(side*24.8,1.2,-63.32)-p,guide*fixtureThrust.x*9.,2.1,7.,base,f,n,v);
                sum+=shipLamp(vec3(side*30.,.48,-61.32)-p,guide*fixtureThrust.x*6.,1.29,5.,base,f,n,v);
            }
            if(fixtureThrust.y>0. && p.y< -1.9){
                float z=p.z< -37.?-45.:p.z< -21.?-29.:-13.;
                sum+=shipLamp(vec3(side*24.8,-2.26,z)-p,ice*fixtureThrust.y*4.,1.4,4.6,base,f,n,v);
            }
        }else{
            float engineX=side*(yacht?4.72:2.52);
            if(fixtureThrust.x>0. && p.z< -4.8)
                sum+=shipLamp(vec3(engineX,.03,-5.88)-p,guide*fixtureThrust.x*3.,.8,3.8,base,f,n,v);
            if(fixtureThrust.y>0. && p.y< -1.1)
                sum+=shipLamp(vec3(engineX,-1.49,p.z< -.89?-2.11:.33)-p,ice*fixtureThrust.y,.5,2.1,base,f,n,v);
        }
    }
    if(p.z< -3.6 && p.z> -6.7 && x<2.5)
        sum+=shipLamp(vec3(side*1.058,clamp(p.y,-.84,.98),-4.98)-p,ice*.15,.33,1.46,base,f,n,v);
    return sum*fixtureGain;
}
)glsl";
}
