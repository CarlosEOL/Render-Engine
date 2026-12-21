#pragma once
#include "CapitalYacht.h"
#include "FleetVariants.h"
#include "CombatDeck.h"
#include "HeavyFleetParts.h"
#include "VigilWing.h"
#include "NacreWing.h"
#include "Kingfisher.h"
#include "Lyra.h"
#include "Kite.h"
#include "Cirrus.h"
#include "Ibex.h"
#include "Sirocco.h"
#include <glm/glm.hpp>

// Dimensions in ship-local metres, measured from the flight origin. Beam
// is the half-width. Radius also covers the boarding ramp when lowered.
namespace FleetShapes {
struct Extents {
    double beam,roof,stern,bow,radius;
    constexpr double Length() const{return bow-stern;}
    constexpr double Centre() const{return (stern+bow)*.5;}
};

// New flight models and carriers. Wayfarer retains its variant-zero flag.
inline constexpr Extents Hull(unsigned variant){
    using namespace Multiplayer;
    switch(variant){
    case WrenHull:return {4.5,2.45,-6.4,6.534,12.};
    case PetrelHull:return {9.,3.3,-8.,13.,17.};
    case MantaHull:return {14.,3.6,-10.,28.,32.};
    case KestrelHull:return {8.5,2.87,-8.,15.,18.};
    case AlbatrossHull:return {26.,4.6,-10.,20.,30.};
    case HalcyonHull:return {72.,CapitalYacht::roof,CapitalYacht::stern,191.,200.};
    case PeregrineHull:return {10.2,3.6,-9.,16.,19.};
    case SundiverHull:return {12.,3.9,-9.,19.,23.};
    case VigilHull:return {14.5,3.5,-11.,16.,23.};
    case NacreHull:return {18.,4.4,-14.,18.,25.};
    case KingfisherHull:return {17.,4.2,-11.,17.,25.};
    case ShrikeHull:return {7.2,3.1,-8.,13.,16.};
    case LyraHull:return {8.5,2.43,-10.8,11.2,15.};
    case KiteHull:return {7.,2.32,-6.6,7.4,12.};
    case CirrusHull:return {13.,3.83,-8.9,11.1,17.};
    case IbexHull:return {9.,3.15,-9.,10.,14.};
    case SiroccoHull:return {11.5,3.6,-9.,13.,16.};
    case LongwaveHull:return {Longwave::beam,Longwave::roof,CapitalYacht::stern,Longwave::bow,87.};
    case SolsticeHull:return {HeavyFleet::solsticeBeam,CapitalYacht::roof,CapitalYacht::stern,HeavyFleet::solsticeBow,190.};
    case BreakwaterHull:return {HeavyFleet::breakwaterBeam,16.8,CapitalYacht::stern,HeavyFleet::breakwaterBow,83.};
    case ZenithHull:case ZenithOnyxHull:
        return {HeavyFleet::zenithBeam,CapitalYacht::roof,CapitalYacht::stern,HeavyFleet::zenithBow,163.};
    case MeridianHull:case VesperaHull:
        return {CapitalYacht::beam,CapitalYacht::roof,CapitalYacht::stern,CapitalYacht::bow,CapitalYacht::radius};
    default:return {33.,16.,CapitalYacht::stern,9.,80.};
    }
}

// Shared contact and projectile volumes. Leave space between the Manta's
// collector arms and above the Petrel's swept wings.
template<class Visit>
inline void LightBoxes(unsigned variant,Visit box){
    const auto shape=Hull(variant);
    const double bay=variant==Multiplayer::VigilHull?CombatDeck::wingBay:0.;
    box({0,.1,-.9},{1.63+bay,1.43,3.94});
    box({0,0,4},{1.13,.87,1});
    box({0,-.1,5.76},{.59,.38,.77});
    if(variant==Multiplayer::WrenHull)
        box({0,2.1,1.09},{.66,.35,1.13});
    if(variant==Multiplayer::PetrelHull)
        box({0,-.16,9.5},{.65,.2,3.5});
    if(variant==Multiplayer::SundiverHull)
        box({0,-.44,7.96},{.68,.31,1.62});
    if(variant==Multiplayer::KingfisherHull){
        box({0,1.68,-1.1},{1.34,.28,3.8});
        box({0,-.43,4.83},{1.94,.54,1.53});
        box({0,-.44,7.43},{.84,.40,2.57});
    }
    if(variant==Multiplayer::NacreHull){
        box({0,1.79,-.9},{1.22,.33,3.68});
        box({0,-.46,7.23},{.77,.37,1.86});
    }
    if(variant==Multiplayer::VigilHull){
        box({0,-.47,6.85},{1.14,.45,2.55});
        box({0,-.44,10.95},{.65,.31,1.55});
        box({0,-.38,14.25},{.31,.14,1.75});
        box({0,1.72,-1.1},{1.38+bay,.40,3.9});
        box({0,2.11,-1.45},{.70,.11,.70});
        box({0,2.86,-1.45},{.27,.64,.27});
    }
    if(variant==Multiplayer::PeregrineHull){
        box({0,-.39,8.35},{1.08,.45,3.05});
        box({0,-.30,13.7},{.60,.27,2.30});
    }
    if(variant==Multiplayer::ShrikeHull){
        box({0,1.87,-1.17},{1.33,.59,3.91});
        box({0,-.46,6.3},{1.13,.5,2.3});
        box({0,-.48,9.69},{.61,.35,1.09});
        box({0,-.46,11.89},{.28,.17,1.11});
    }
    if(variant==Multiplayer::KestrelHull){
        // The narrow heat shield runs ahead of the delta's leading edge.
        box({0,-.25,8.25},{.81,.33,2.5});
        box({0,-.31,12.875},{.39,.17,2.125});
    }
    for(double s:{-1.,1.}){
        box({s*(2.52+bay),.03,-1.24},{1.06,1.08,4.32});
        if(variant==Multiplayer::SiroccoHull){
            Sirocco::Contacts(s,box);
        }else if(variant==Multiplayer::IbexHull){
            Ibex::Contacts(s,box);
        }else if(variant==Multiplayer::CirrusHull){
            Cirrus::Contacts(s,box);
        }else if(variant==Multiplayer::KiteHull){
            Kite::Contacts(s,box);
        }else if(variant==Multiplayer::WrenHull){
            box({s*3.87,1.03,-1.7},{shape.beam-3.87,.47,4.7});
            box({s*3.25,.35,2.3},{.45,.58,1.});
        }else if(variant==Multiplayer::PetrelHull){
            box({s*5.5,-.025,-1.5},{3.5,.625,5.5});
            box({s*5.,1.65,-6.},{1.,1.65,2.});
        }else if(variant==Multiplayer::AlbatrossHull){
            // Keep the space below the gull wings and between the optics open.
            box({s*5.,.58,-1.5},{1.45,1.30,8.5});
            box({s*5.,.35,10.5},{.80,.75,4.5});
            box({s*5.,.31,17.5},{.50,.48,2.5});
            box({s*5.55,2.55,-6.9},{1.05,2.05,3.1});
            box({s*5.3,1.15,-.35},{3.2,1.5,4.85});
            box({s*11.25,2.21,-.8},{2.75,.58,4.30});
            box({s*17.5,1.49,-2.05},{3.5,.69,3.95});
            box({s*23.5,2.04,-4.32},{2.5,1.22,2.68});
        }else if(variant==Multiplayer::KingfisherHull){
            Kingfisher::Contacts(s,box);
        }else if(variant==Multiplayer::NacreHull){
            NacreWing::Contacts(s,box);
            box({s*4.85,.30,-1.19},{1.26,1.10,4.81});
            box({s*5.19,.19,4.83},{.78,.65,1.21});
            box({s*5.10,.98,-6.89},{.92,.72,1.26});
            box({s*1.64,-.32,4.7},{.65,.56,2.38});
        }else if(variant==Multiplayer::VigilHull){
            VigilWing::Contacts(s,box);
            box({s*4.68,-.13,-.63},{.71,.82,3.25});
            box({s*4.94,-.05,-5.19},{.64,.66,1.31});
            box({s*5.09,-.10,-7.35},{.46,.52,.85});
            box({s*14.1,.44,-9.45},{.40,.45,1.55});
            box({s*1.49,-.41,5.55},{.64,.47,2.75});
        }else if(variant==Multiplayer::SundiverHull){
            // Recess the collectors inside the crescent. Keep the pilot's
            // forward sightline and the gaps alongside each ore pod open.
            box({s*4.75,.43,-2.50},{1.40,1.28,6.50});
            box({s*5.75,2.45,-5.9},{.94,1.45,2.94});
            box({s*5.47,.46,-.55},{3.85,.55,3.25});
            box({s*8.30,.33,-1.10},{1.90,.86,3.6});
            box({s*10.01,.27,3.8},{1.99,.93,3.2});
            box({s*10.28,.28,9.10},{1.72,.86,2.1});
            box({s*9.28,.20,12.61},{1.62,.78,1.41});
            box({s*7.67,.17,15.12},{1.70,.68,1.12});
            box({s*5.68,.15,17.33},{1.06,.73,1.67});
        }else if(variant==Multiplayer::PeregrineHull){
            box({s*1.89,-.39,4.70},{1.22,.46,3.9});
            box({s*4.02,-.42,-.92},{1.07,.57,5.97});
            box({s*6.28,-.33,-3.17},{1.21,.62,5.49});
            box({s*8.85,.04,-4.9},{1.35,.53,3.16});
            box({s*6.56,1.70,-6.45},{1.03,1.90,2.55});
        }else if(variant==Multiplayer::LyraHull){
            Lyra::Contacts(s,box);
        }else if(variant==Multiplayer::ShrikeHull){
            box({s*1.50,-.42,4.91},{.73,.55,2.04});
            box({s*1.88,-.57,7.45},{1.36,.17,1.54});
            box({s*3.78,-.47,5.95},{.61,.22,1.10});
            box({s*4.2,.03,-1.55},{1.13,.82,4.05});
            box({s*5.57,.07,-2.80},{.86,.58,3.62});
            box({s*6.70,.19,-4.11},{.50,.46,3.14});
            box({s*4.92,1.11,-4.73},{.54,.84,2.27});
            box({s*5.51,2.46,-6.29},{.38,.64,1.71});
        }else if(variant==Multiplayer::KestrelHull){
            box({s*1.63,-.37,5.44},{1.03,.42,2.62});
            box({s*3.54,-.36,-.82},{.98,.47,5.02});
            box({s*4.68,-.42,-1.75},{.45,.48,4.37});
            box({s*5.61,-.32,-2.83},{1.12,.35,3.83});
            box({s*7.60,-.03,-5.27},{.9,.49,2.73});
            box({s*6.74,1.56,-6.20},{.83,1.31,1.61});
        }else{
            box({s*5.,.125,-1.25},{3.,.875,2.75});
            box({s*6.5,-.14,9.5},{1.3,1.3,18.5});
            box({s*11.,.9,2.},{3.,2.6,12.});
        }
    }
}
}
