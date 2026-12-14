#pragma once

#include <cmath>
#include <glm/glm.hpp>

namespace SanFrancisco {

// The archive's tangent plane is east / elevation above sea level / south,
// in metres at 37.7749 N, 122.4194 W. Apply earth curvature once at upload.
// Pier locations follow NOAA chart 18649 and USCG Light List VI (2022).
// Approach grades and the skyway alignment are approximations.
template<class Box,class FinishCrossing>
void BuildBridges(Box box,FinishCrossing finishCrossing){
    using V=glm::dvec3;
    enum Material { orange,steel,asphalt,concrete,cable,white };
    const V up(0,1,0);
    struct Axis {
        V centre,along;
        V operator()(double distance,double elevation,double side=0)const{
            return centre+distance*along+V(-along.z*side,elevation,along.x*side);
        }
    };
    const auto deck=[&](const Axis& axis,double start,double end,double startY,double endY,bool golden){
        const double half=golden?13.715:10.1;
        const int paint=golden?orange:steel;
        box(axis(start,startY-.65),axis(end,endY-.65),2*half,1.30,asphalt);
        if(!golden)box(axis(start,startY-9.),axis(end,endY-9.),2*half,1.3,asphalt);
        for(double sign:{-1.,1.}){
            const double outer=sign*(half-.3);
            box(axis(start,startY,outer),axis(end,endY,outer),.62,2.65,paint);
            box(axis(start,startY-8.9,outer),axis(end,endY-8.9,outer),.74,1.15,paint);
            if(golden){
                box(axis(start,startY,sign*11.4),axis(end,endY,sign*11.4),3.3,.37,concrete);
                box(axis(start,startY+.54,sign*9.68),axis(end,endY+.54,sign*9.68),.38,1.12,orange);
            }
        }
    };
    // A main span and two side spans share the same cable and support
    // stations. Each hanger ends on the truss at the local roadway grade.
    const auto suspension=[&](const Axis& axis,double start,double end,double y0,double y1,
                              double cable0,double cable1,double sag,int bays,bool golden){
        const auto station=[&](double t){return start+(end-start)*t;};
        const auto grade=[&](double t){return y0+(y1-y0)*t;};
        const auto height=[&](double t){return cable0+(cable1-cable0)*t-4*sag*t*(1-t);};
        deck(axis,start,end,y0,y1,golden);
        for(double sign:{-1.,1.}){
            const double edge=sign*(golden?13.4:9.8),wire=sign*(golden?10.4:11.5);
            const double diameter=golden?.924:.73;
            for(int i=0;i<bays;++i){
                const double a=double(i)/bays,b=double(i+1)/bays;
                const double p=station(a),q=station(b);
                const V left=axis(p,height(a),wire),right=axis(q,height(b),wire);
                box(left,right,diameter,diameter,golden?orange:cable);
                if(i>0)box(left,axis(p,grade(a)-1,wire),.18,.18,golden?orange:cable);
                box(axis(p,grade(a)-(i%2?8.9:.6),edge),axis(q,grade(b)-(i%2?.6:8.9),edge),
                    .55,.55,golden?orange:steel);
                if(!golden || i%2==0)
                    box(axis(p,grade(a)-8.9,edge),axis(p,grade(a),edge),.66,.66,golden?orange:steel);
            }
        }
    };

    // Golden Gate Bridge Highway and Transportation District design stats.
    // 4,200 ft between towers, 1,125 ft side spans, 746 ft tower tops.
    const Axis gate{{-5191.21,0,-4986.51},glm::normalize(V(-.109,0,-1))};
    constexpr double tower=2100*.3048,anchor=tower+1125*.3048,top=746*.3048;
    suspension(gate,-tower,tower,75,75,top,top,143,84,true);
    for(double sign:{-1.,1.}){
        const double x=sign*tower;
        suspension(gate,x,sign*anchor,75,69,top,82,14,22,true);
        // Piers and the stepped, fluted legs of the Art Deco portals.
        box(gate(x-14,1),gate(x+14,1),56,19,concrete);
        for(double side:{-1.,1.}){
            for(int i=0;i<6;++i){
                const double h=10+i*(top-10)/6;
                const double outer=(14.-.65*i)*side;
                const double width=10.-.97*i,depth=16.-1.6*i;
                box(gate(x,h,outer),gate(x,h+(top-10)/6,outer),width,width,orange);
                for(double face:{-1.,1.}){
                    const double rib=x+face*depth*.32;
                    box(gate(rib,h,outer),gate(rib,h+(top-10)/6,outer),width*.70,depth*.37,orange);
                }
            }
        }
        for(double y:{29.,55.,98.,126.,151.,175.,197.,217.}){
            const double half=14.1-.016*y;
            box(gate(x,y,-half),gate(x,y,half),8.4,6.2,orange);
            box(gate(x,y+2.85,-half),gate(x,y+2.85,half),9.3,.85,orange);
        }
        // Anchor houses and shore viaducts. The southern approach includes
        // the open steel arch that straddles Fort Point.
        const double abutment=sign<0?1420.:8981*.3048-1420.;
        const double grade=sign<0?61.:73.;
        deck(gate,sign*anchor,sign*abutment,69,grade,true);
        for(double side:{-1.,1.})
            box(gate(sign*(anchor-16),43,side*13),gate(sign*(anchor+16),43,side*13),9,82,concrete);
        box(gate(sign*(anchor-16),28),gate(sign*(anchor+16),28),31,61,concrete);
        for(int i=1;i<=4;++i){
            const double t=i*.2;
            const double distance=sign*(anchor+(abutment-anchor)*t);
            if(sign<0 && i==1)continue;
            box(gate(distance,-5),gate(distance,68+(grade-69)*t),15,15,concrete);
        }
        if(sign<0){
            const auto arch=[&](double t,double side){return gate(-anchor-(abutment-anchor)*.4*t,
                10+45*4*t*(1-t),side);};
            for(double side:{-10.,10.})for(int i=0;i<16;++i){
                const V a=arch(i/16.,side);
                box(a,arch((i+1)/16.,side),2.4,3.6,orange);
                box(a,a+up*(66.-i*.2-a.y),.9,.9,orange);
            }
        }
    }

    finishCrossing();

    // West crossing, twin double-deck suspension bridges about Pier C.
    // USCG D11 PN 11-165-25, sheet 2. Each main span measures 2,310 ft.
    const Axis west{{3650.65,0,-2590.26},glm::normalize(V(454.71,0,-537.65))};
    box(west(-25,36),west(25,36),33,86,concrete);
    for(double sign:{-1.,1.}){
        constexpr double inner=379.5,outer=inner+2310*.3048,shore=outer+1160*.3048;
        suspension(west,0,sign*inner,79,79,83,158,10,20,false);
        suspension(west,sign*inner,sign*outer,79,77,158,158,72,40,false);
        suspension(west,sign*outer,sign*shore,77,68,158,71,10,20,false);
        for(double d:{inner,outer}){
            const double x=sign*d;
            box(west(x-10,0),west(x+10,0),39,19,concrete);
            for(double side:{-1.,1.})
                box(west(x,9,side*14),west(x,158,side*11.5),4.6,5.5,steel);
            for(int i=0;i<7;++i){
                const double bottom=(i<3?10.:91.)+(i<3?i:i-3)*16.;
                const double w=14.-bottom*.016;
                box(west(x,bottom,-w),west(x,bottom,w),3.8,2.5,steel);
                for(double side:{-1.,1.})box(west(x,bottom,side*w),west(x,bottom+16,-side*w),1.4,1.4,steel);
            }
            for(double y:{64.,90.,156.})box(west(x,y,-12),west(x,y,12),4,3.2,steel);
        }
        box(west(sign*shore-16,29),west(sign*shore+16,29),28,80,concrete);
        const double end=sign<0?2070.:1600.;
        const double grade=sign<0?44.:66.;
        deck(west,sign*shore,sign*end,68,grade,false);
        for(int i=1;i<=5;++i){
            const double t=i/5.,x=sign*(shore+(end-shore)*t);
            box(west(x,-5),west(x,59+(grade-68)*t),9,9,concrete);
        }
    }

    finishCrossing();

    // MTC East Span: 160 m single tower with splayed cables, 385 m
    // main span and two adjacent carriageways sweeping toward Oakland.
    const Axis east{{5360.27,0,-4503.57},glm::normalize(V(266.,0,-220.))};
    box(east(-14,0),east(14,0),28,18,concrete);
    for(double sign:{-1.,1.}){
        for(double side:{-1.,1.})
            box(east(sign*5.3,8,side*5.3),east(sign*2.35,160,side*2.35),4.5,4.5,white);
        for(double y=15;y<154;y+=12){
            const double w=5.45-y*.019;
            box(east(sign*w,y,-w),east(sign*w,y,w),1.7,1.2,white);
            box(east(-w,y,sign*w),east(w,y,sign*w),1.7,1.2,white);
        }
    }
    const auto skyway=[&](V a,V b,bool pier){
        box(a-up*2.25,b-up*2.25,28,4,concrete);
        box(a,b,28,.55,asphalt);
        const V edge=glm::normalize(glm::cross(b-a,up))*13.7;
        for(double sign:{-1.,1.})box(a+edge*sign,b+edge*sign,.64,2.45,white);
        if(pier)box(a-up*(a.y+6),a-up*4.,7.,8.,concrete);
    };
    for(double side:{-1.,1.}){
        const double lateral=side*22.;
        skyway(west(1890,65,side*10),east(-239,65,lateral),true);
        skyway(east(-239,65,lateral),east(0,63,lateral),true);
        skyway(east(0,63,lateral),east(385,56,lateral),false);
        for(double run:{-239.,385.}){
            const auto wire=[&](double t){return east(run*t,159.+((run<0?65.:56.)-159.)*t-78*t*(1-t),side*(3+33*t));};
            const int count=run<0?18:30;
            for(int i=0;i<count;++i){
                const double t=double(i)/count;
                box(wire(t),wire(double(i+1)/count),.8,.8,white);
                if(i)box(wire(t),east(run*t,63+(run<0?2.:-7.)*t,side*35),.19,.19,white);
            }
        }
        const V start=east(385,56),end(7720,9,-5250);
        const auto bend=[&](double t){
            const double u=1-t;
            const V a=start+east.along*670.-up*15.,b=end-V(665,-12,-34);
            const V normal=glm::normalize(glm::cross((a-start)*u*u+(b-a)*2.*t*u+(end-b)*t*t,up));
            return start*u*u*u+3.*a*u*u*t+3.*b*u*t*t+end*t*t*t+normal*lateral;
        };
        for(int i=0;i<24;++i)skyway(bend(i/24.),bend((i+1)/24.),i%2==0);
    }
    finishCrossing();
}
}
