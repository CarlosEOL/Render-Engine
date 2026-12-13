#pragma once
#include "WormholeTransit.h"

// Direct image seen from the entrance. The two sky cubes contain no players.
// Only a ship observed entering this mouth can produce a transmitted image.
struct WormholeSightline {
    unsigned owner{},generation{};
    int source=-1;
    glm::dvec3 entry{},axis{};

    // Apparent range in the near-mouth lens. Keep the close approach at
    // true scale, magnify distant hulls, then recover normal perspective
    // beyond the immediate neighbourhood of the throat.
    static glm::dvec3 Approach(glm::dvec3 delta){
        const double d=glm::length(delta);
        if(d<=200. || d>=80000.)return delta;
        const double gain=1.-glm::smoothstep(20000.,80000.,d);
        const double range=200.+(d-200.)/(1.+(d-200.)/550.);
        return delta*glm::mix(1.,range/d,gain);
    }

    // Keep the image inside the foreground depth range of the lens even
    // when magnified. Scaling both quantities preserves its angular size.
    static bool Fit(glm::dvec3& image,glm::mat3& axes,double focalPixels,bool carrier){
        const double d=glm::length(image);
        if(d<=(carrier?70.:20.)*focalPixels*4.){
            constexpr double depthLimit=WormholePhysics::ThroatRadiusKm*1000.*.09;
            if(d>depthLimit){
                image*=depthLimit/d;
                axes*=float(depthLimit/d);
            }
            return true;
        }
        return false; // less than a quarter pixel
    }

    // All inputs are in entrance-frame metres. Project the long embedded
    // arc into a short optical depth, then follow the real exit displacement.
    // The end of the arc and the first exterior sample share the same image.
    bool Project(glm::dvec3 eye,double arcFraction,glm::dvec3 beyond,glm::dvec3& image)const{
        const auto toEntry=entry-eye;
        if(glm::dot(toEntry,entry)>=0.)return false; // back face of this mouth
        const double half=-glm::dot(entry,axis);
        const auto displacement=axis*(half*.0006*arcFraction)+beyond;
        const auto sight=toEntry+displacement;
        const double distance=glm::length(sight);
        if(!(distance>0.))return false;
        const auto ray=sight/distance;
        const double along=-glm::dot(eye,ray);
        const auto nearest=eye+ray*along;
        if(along<=0. || glm::dot(nearest,nearest)>glm::dot(entry,entry))return false;
        image=ray*(glm::length(Approach(toEntry))+glm::length(displacement));
        return true;
    }

    glm::dvec3 Exit()const{return entry-2.*glm::dot(entry,axis)*axis;}
};
