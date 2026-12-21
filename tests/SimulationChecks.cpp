#ifndef GLM_ENABLE_EXPERIMENTAL
#define GLM_ENABLE_EXPERIMENTAL
#endif
#include "Astronomy.h"
#include "AuroraPhysics.h"
#include <glm/gtx/intersect.hpp>
#include "ExplorerFlight.h"
#include "ExplorerCabin.h"
#include "ExplorerInteraction.h"
#include "LoungeGames.h"
#include "HatchDisplay.h"
#include "Astronaut.h"
#include "CrewOutfit.h"
#include "CrewGrip.h"
#include "FacePresets.h"
#include "PickupGeometry.h"
#include "HybridCompanion.h"
#include "HybridMesh.h"
#include "WildlifeTissue.h"
#include "MammalMesh.h"
#include "VehicleRider.h"
#include "ExplorerMesh.h"
#include "HullFinish.h"
#include "FleetCollisionChecks.h"
#include "Longwave.h"
#include "ShrikeSlalom.h"
#include "ShipDocking.h"
#include "StationDock.h"
#include "HubDeck.h"
#include "BedOccupancy.h"
#include "HubLift.h"
#include "ShipCatalogue.h"
#include <sstream>
#include "StationMesh.h"
#include "DockingMotionChecks.h"
#include "RangerBerth.h"
#include "SuitPack.h"
#include "FighterMesh.h"
#include "CargoMesh.h"
#include "LightFleetMesh.h"
#include "LyraRamp.h"
#include "CirrusWeather.h"
#include "IbexTerrainChecks.h"
#include "SiroccoEntryChecks.h"
#include "HelmTelemetry.h"
#include "GrassPressure.h"
#include "HelmDisplay.h"
#include "Economy.h"
#include "MiningMesh.h"
#include "LuxuryMesh.h"
#include "MineField.h"
#include "CargoFlight.h"
#include "SpawnCatalog.h"
#include "ShipDeployment.h"
#include "FighterGame.h"
#include "PracticeFlight.h"
#include "EnduranceModel.h"
#include "EnduranceEva.h"
#include "VehicleInterior.h"
#include "CameraMotion.h"
#include "QuantumStates.h"
#include "StarSystem.h"
#include "SystemFlight.h"
#include "UniverseCatalog.h"
#include "PlanetTerrain.h"
#include "EarthExcavation.h"
#include "EarthLandforms.h"
#include "InterstellarWorlds.h"
#include "KerrSpacetime.h"
#include "MilkyWayModel.h"
#include "NavigationCatalog.h"
#include "GalacticCore.h"
#include "FlightUnits.h"
#include "AtmosphericFlight.h"
#include "FlightWake.h"
#include "StellarPhotometry.h"
#include "CelestialPhenomena.h"
#include "WormholePhysics.h"
#include "CameraZoom.h"
#include "WormholeTransit.h"
#include "BlackHoleJourney.h"
#include "TesseractSpace.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "AppearancePreset.h"
#include "BodyPresets.h"
#include "CrewHealthChecks.h"
#include "CrewRemains.h"
#include "CrewMetabolismChecks.h"
// Windows legacy type macros shadow identifiers in the geometry checks.
#ifdef _WIN32
#undef near
#undef small
#endif
#include <algorithm>
#include <array>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <set>
#ifdef _MSC_VER
#include <crtdbg.h>
#include <cstdlib>
#endif

// The catalogue is exercised without creating an OpenGL context.
unsigned int compileShaderProgram(const char *, const char *)
{
    return 0;
}
void Require(bool result, const char *message)
{
    if (!result)
        throw std::runtime_error(message);
}
#include "AuroraLiveChecks.inl"

void CheckAuroraDeposition(){
    using namespace AuroraPhysics;
    const auto profile=BuildProfile();
    Require(profile.size()==heights*energies,"Unexpected aurora deposition table dimensions");
    std::array<int,energies> peak{};
    for(int e=0;e<energies;++e){
        const auto* row=profile.data()+e*heights;
        for(int i=0;i<heights;++i){
            const auto& p=row[i];
            Require(std::isfinite(p.x) && std::isfinite(p.y) && p.x>=0 && p.y>=0,
                "Invalid auroral electron energy deposition");
            Require(p.w>=0 && p.w<=p.z && p.z<=1,"Invalid red or green radiative yield");
            if(i)Require(p.z>=row[i-1].z && p.w>=row[i-1].w,
                "Auroral quenching increased with altitude");
            if(p.x>row[peak[e]].x)peak[e]=i;
        }
        Require(peak[e]>0 && peak[e]<heights-1,"Auroral deposition peak outside the emitting layer");
    }
    Require(peak.front()>peak[energies/2] && peak[energies/2]>peak.back(),
        "Harder electron spectra must penetrate deeper");
    const auto& low=profile[100-75];
    const auto& high=profile[250-75];
    Require(low.w<low.z && low.z<high.z && low.w<high.w && high.y>0,
        "Expected stronger red quenching and a high-altitude soft electron component");
    std::cout<<"Auroral deposition peaks from "<<75+peak.front()<<" to "<<75+peak.back()
             <<" km as electron energy rises, quenching checked\n";
}

void CheckEarthTerrain(){
    using V=glm::dvec3;
    const V up(0,1,0);
    constexpr double r=6371008.4;
    const auto surface=[](V){return 6371008.4;};
    EarthExcavation::Field field;
    const auto eye=up*(r+2.);
    const auto ray=-up*12.;
    Require(std::abs(field.Trace(eye,ray,surface)-2./12.)<.0001,"Tool missed uncut surface");
    Require(field.Add(up*(r-5.),2.),"Buried gallery was rejected");
    Require(field.Floor(up,r,r+1.)==r,"Closed gallery pulled player through roof");
    Require(std::abs(field.Floor(up,r,r-5.)-(r-7.))<1.e-6,"Gallery floor misplaced");
    const auto ceiling=field.Trace(up*(r-5.),up*6.,surface,.2);
    Require(std::abs(ceiling-.3)<.0001,"Boom crossed gallery ceiling");
    Require(field.Add(up*(r-2.),1.65) && field.Add(up*r,1.5),"Shaft cuts rejected");
    Require(std::abs(field.Floor(up,r,r+1.)-(r-7.))<1.e-6,"Shaft failed to connect to gallery");
    Require(std::abs(field.Trace(eye,ray,surface)-.75)<.0001,"Tool cannot reach through shaft");
    Require(!field.Add(up*r,1.5),"Duplicate stroke consumed budget");

    // The same edit must survive stream-out and return, but stay out of multiplayer.
    using EarthExcavation::earthBody;
    EarthExcavation::Terrain world;
    const auto plain=[](V){return 0.;};
    world.Prepare(earthBody,up,r,0.,false,plain);
    Require(world.Mine(earthBody,up*r) && world.Local(earthBody).Contains(up*r),"Solo mining failed");
    world.Prepare(earthBody,up,r,0.,true,plain);
    Require(!world.Local(earthBody).Contains(up*r) && !world.Mine(earthBody,up*r),"Solo excavation leaked online");
    world.Prepare(earthBody,V(1,0,0),r,0.,false,plain);
    world.Prepare(earthBody,up,r,0.,false,plain);
    Require(world.Local(earthBody).Contains(up*r),"Mined ground lost on return");

    // Identical coordinates on another body or in another system must never reuse the local field.
    constexpr EarthExcavation::Body mars{-2,3},other{4,3},large{5,3};
    world.Prepare(mars,up,r,0.,false,plain);
    Require(world.Local(mars).Volumes().empty() && world.Local(earthBody).Volumes().empty() &&
            !world.Mine(earthBody,up*r),"Cross-body excavation leak");
    for(int i=0;i<64;++i)
        Require(world.Mine(mars,up*r+V(4.*(i%8),0,4.*(i/8))),"Another body consumed the site's cut budget");
    Require(!world.Mine(mars,up*r+V(32,0,0)),"Exceeded the local cut limit");
    world.Prepare(other,up,r,0.,false,plain);
    Require(world.Local(other).Volumes().empty() && world.Mine(other,up*r),"Cross-system excavation leak");
    world.Prepare(large,up,2*r,0.,false,plain);
    Require(world.Mine(large,up*(2*r)) && world.Local(large).Floor(up,2*r,2*r+1.)<2*r-1.5,
            "Larger planet did not support excavation");
    world.Deactivate();
    Require(!world.Mine(large,up*(2*r)+V(5,0,0)) && world.Local(large).Volumes().empty(),"Unloaded body kept its cuts active");
    world.Prepare(mars,up,r,0.,false,plain);
    Require(world.Local(mars).Volumes().size()==64,"Returning to a planet lost or mixed excavations");

    // These points are successive examples of a winding tube, a fork and
    // a vaulted chamber on a constant-height reference globe.
    for(int row:{1,10,0}){
        EarthExcavation::Terrain terrain;
        const V n=glm::normalize(V(13273,row,0));
        const auto plateau=[](V){return 900.;};
        terrain.Prepare(other,n,r,900.,false,plateau);
        Require(terrain.Local(other).Volumes().empty(),"Earth cave generated on another planet");
        terrain.Prepare(earthBody,n,r,900.,false,plateau);
        const auto& local=terrain.Local(earthBody);
        Require(local.Contains(n*(r+900.)) && local.Floor(n,r+900.,r+901.)<r+900.,
            "Natural cave failed to open at the surface");
        const auto& cuts=local.Volumes();
        Require(cuts.size()<=EarthExcavation::maxCuts-64,"Cave consumed the player's excavation budget");
        const bool vaulted=std::any_of(cuts.begin(),cuts.end(),[](const auto& c){return c.radius>=4.;});
        Require(vaulted==(row==0) && (cuts.size()>25)==(row==10),"Missing cavern or fork");
        const auto first=cuts.front();
        terrain.Prepare(earthBody,up,r,900.,false,plateau);
        terrain.Prepare(earthBody,n,r,900.,false,plateau);
        Require(!cuts.empty() && glm::distance(first.centre,cuts.front().centre)<.0001,
            "Cave moved after reloading its neighbourhood");
    }

    // A synthetic native elevation lets these checks run without Earth assets.
    const glm::ivec2 cell(12*300+6,12*704+6);
    const auto sample=[&](float code,float wet,glm::vec2 f){
        return EarthLandforms::sculptEarth(cell,f,glm::vec4(code),1500.f,wet);
    };
    const auto a=sample(125,0,{0,0}),b=sample(125,0,{.12f,.1f});
    Require(a.y>.9f && b.y>.9f && a.x==1500 && a.x==b.x,"Lake surface tilted");
    Require(sample(2,0,{0,0}).z<0 && sample(1,0,{0,0}).z>0,"Terrace material lost");
    Require(sample(2,1,{0,0}).x==1500 && sample(0,0,{0,0}).x==1500,"Protected land was sculpted");
    const auto edge=[](int x,float f){
        return EarthLandforms::sculptEarth({x,8400},{f,.27f},glm::vec4(1.f),1500.f,0.f).x;
    };
    Require(std::abs(edge(21599,1)-edge(0,0))<.02f,"Relief broke at the dateline");
}

static void CheckRemainsAge(){
    using namespace CrewRemains;
    Age age;
    Require(age.days==0 && age.Visual()==fresh && Wear(awake)==0 && Wear(unconscious)==0 &&
            Wear(fresh)==0 && Wear(255)==1 && std::string_view(age.Stage())=="Fresh",
            "Living crew or fresh remains showed decay");
    const double normal=Age::Rate(20,false,false,false);
    const double damp=Age::Rate(20,false,true,false);
    const double protectedRate=Age::Rate(20,false,true,true);
    const double vacuum=Age::Rate(20,true,false,false);
    Require(normal==1 && damp>normal && protectedRate<normal && vacuum<protectedRate &&
            vacuum==Age::Rate(90,true,true,true) && Age::Rate(-40,false,false,false)<normal &&
            Age::Rate(35,false,false,false)>normal,"Remains ignored their environment");
    age.Advance(0);
    age.Advance(-86400.);
    age.Advance(std::numeric_limits<double>::infinity());
    Require(age.days==0 && age.equivalentDays==0,"Paused or invalid time aged remains");
    age.Advance(43200.);
    Require(age.days==.5 && age.equivalentDays==.5 && age.Visual()>fresh &&
            std::string_view(age.Stage())=="Early decay","Partial day of decay was lost");
    const auto initial=age.Visual();
    age.rate=damp;
    age.Advance(2.*86400.);
    Require(age.days==2.5 && age.equivalentDays==3 && age.Visual()>initial &&
            std::string_view(age.Stage())=="Active decay","Changing conditions rewrote previous ageing");
    auto frames=age;
    age.Advance(12.*86400.);
    for(int i=0;i<1440;++i)frames.Advance(720.);
    Require(std::abs(frames.days-age.days)<1.e-9 && std::abs(frames.equivalentDays-age.equivalentDays)<1.e-9 &&
            frames.Visual()==age.Visual() && std::string_view(age.Stage())=="Advanced decay",
            "Remains ageing depended on the frame rate");
    age.Advance(1.e9*86400.);
    Require(age.days>1.e9 && age.equivalentDays==90 && age.Visual()==255 && Wear(age.Visual())==1 &&
            std::string_view(age.Stage())=="Dry remains","Extreme time warp wrapped the remains state");
}

static void CheckCrewConditions(){
    using namespace CrewHealth;
    State healthy;
    State leak;
    leak.Exposure(1,true);
    Require(leak.Hypoxia()>0 && !leak.Stunned() && std::string_view(leak.Warning())=="Vacuum exposure",
            "Unprotected crew did not receive an early warning");
    leak.Exposure(9,true);
    Require(leak.Stunned() && !leak.Unconscious(),"Pressure loss skipped disorientation");
    leak.Exposure(4,true);
    Require(leak.Hypoxia()==.5 && leak.Unconscious() && leak.RecoverySeconds()==0 &&
            std::string_view(leak.Cause())=="Vacuum exposure","Missing vacuum blackout at the rescue threshold");
    const auto leakSave=leak.Encode();
    leak.Exposure(0,false);
    leak.Advance(0,false,true);
    Require(leak.Encode()==leakSave && !leak.Apply(Remedy::Antidote),"Pause or antidote restored pressure");
    State aided;
    Require(aided.Decode(leakSave) && aided.Unconscious() && aided.Encode()==leakSave,"Lost hypoxia on save");
    aided.Exposure(58,true);
    Require(!aided.Dead() && aided.Unconscious(),"Vacuum rescue window closed too early");
    aided.Exposure(1,false);
    Require(aided.RecoverySeconds()>0,"Restored pressure did not enable recovery");
    aided.Exposure(12,false);
    Require(!aided.Stunned() && !aided.Unconscious() && aided.Hypoxia()==0,"Pressure rescue failed");
    State frames;
    for(int i=0;i<60*74;++i)frames.Exposure(1./60.,true);
    leak.Exposure(60,true);
    Require(leak.Dead() && frames.Encode()==leak.Encode() && leak.Hypoxia()==1 &&
            std::string_view(leak.Cause())=="Vacuum exposure","Vacuum death depended on the frame rate");
    leak.Exposure(90,false);
    Require(leak.Dead() && leak.Hypoxia()==1,"Pressure restored a deceased crew member");
    for(const auto remedy:{Remedy::Coagulant,Remedy::TraumaGel,Remedy::Antidote,Remedy::Stimulant})
        Require(!healthy.Apply(remedy),"Unneeded treatment consumed an item");
    State fall;
    Require(fall.Hit(Head,Injury::Blunt,.46) && fall.Stunned() && !fall.Unconscious() &&
            fall.SpeedScale()==0 && fall.RecoverySeconds()>0,"Moderate impact did not stun");
    const auto paused=fall.Encode();
    fall.Advance(0,false,false);
    Require(fall.Encode()==paused,"Paused condition advanced");
    fall.Advance(fall.RecoverySeconds()+.01,false,false);
    Require(!fall.Stunned() && fall.SpeedScale()>0,"Stun did not resolve");
    State crash;
    crash.Hit(Chest,Injury::Blunt,.93);
    Require(crash.Unconscious() && !crash.Stunned() && crash.RecoverySeconds()>4. &&
            crash.SpeedScale()==0 && !crash.Dead(),"Severe impact did not cause transient unconsciousness");
    auto waiting=crash;
    waiting.Advance(waiting.RecoverySeconds()+.01,false,false);
    Require(!waiting.Unconscious() && !waiting.Stunned() && !waiting.Dead(),"Unconsciousness did not resolve");
    Require(crash.Apply(Remedy::Stimulant) && !crash.Unconscious() && crash.Pain()>0,
            "Stimulant did not restore alertness independently of injury");
    const auto untreated=crash.Pain();
    Require(crash.Apply(Remedy::Morphine) && crash.Morphine()>0 && crash.Pain()<untreated &&
            crash[Chest].trauma==.93 && !crash.Unconscious(),"Pain relief healed or incapacitated the wearer");
    Require(crash.Apply(Remedy::Morphine) && crash.Stunned() && crash.Toxicity()>0,
            "Repeated morphine did not cause impairment");
    auto mixed=crash;
    Require(mixed.Drink(5) && mixed.Toxicity()>crash.Toxicity() && mixed.Unconscious() &&
            mixed.Apply(Remedy::Antidote) && !mixed.Unconscious() && mixed.Alcohol()==0 &&
            mixed.Morphine()==0 && mixed.Toxicity()==0,"Mixed intoxication or antidote failed");
    State alcohol;
    Require(alcohol.Drink(6) && alcohol.Unconscious() && alcohol.RecoverySeconds()>0,
            "Intoxication did not cause a recoverable blackout");
    alcohol.Advance(alcohol.RecoverySeconds()+.1,false,false);
    Require(!alcohol.Unconscious() && !alcohol.Stunned(),"Alcohol blackout persisted after recovery");
    Require(crash.Apply(Remedy::Morphine) && crash.Unconscious() && !crash.Dead() &&
            crash.RecoverySeconds()==0,"Overdose did not provide a rescue window");
    const auto danger=crash.Toxicity();
    crash.Advance(3,false,false);
    Require(crash.Toxicity()>danger && !crash.Dead(),"Overdose did not worsen during active play");
    State restored;
    Require(restored.Decode(crash.Encode()) && restored.Encode()==crash.Encode() && restored.Unconscious(),
            "Saving an overdose lost its progression");
    auto rescued=crash;
    rescued.Advance(30,false,true);
    Require(!rescued.Dead() && !rescued.Unconscious() && rescued.Toxicity()==0 && rescued.Pain()==0,
            "Medbay failed to rescue a living crew member");
    Require(restored.Apply(Remedy::Antidote) && !restored.Unconscious() && restored.Toxicity()==0,
            "Antidote did not reverse a worsening overdose");
    auto byFrame=crash;
    crash.Advance(600,false,false);
    for(int i=0;i<900;++i)byFrame.Advance(1./60.,false,false);
    Require(crash.Dead() && byFrame.Encode()==crash.Encode() &&
            std::string_view(crash.Cause())=="Morphine overdose","Missed overdose peak or frame-dependent death");
    State injury,bleeding;
    State lowBlood;
    lowBlood.Hit(LeftHand,Injury::Puncture);
    lowBlood.Hit(RightHand,Injury::Puncture,.56);
    auto stable=lowBlood;
    lowBlood.Advance(300,false,false);
    Require(lowBlood.Unconscious() && lowBlood.RecoverySeconds()>0,
            "A survivable bleed caused an indefinite blackout");
    const auto recovery=lowBlood.RecoverySeconds()+1.;
    lowBlood.Advance(recovery,false,false);
    stable.Advance(300+recovery,false,false);
    Require(!lowBlood.Dead() && !lowBlood.Unconscious() && !lowBlood.Stunned() &&
            lowBlood.Encode()==stable.Encode(),"Spontaneous stabilization depended on time step");
    injury.Hit(Head,Injury::Blunt,1.);
    bleeding.Hit(LeftThigh,Injury::Puncture);
    bleeding.Hit(RightThigh,Injury::Puncture);
    auto bandaged=bleeding;
    bandaged.Advance(30,false,false);
    const auto loss=bandaged.BloodLoss(),wound=bandaged[LeftThigh].puncture;
    Require(bandaged.Apply(Remedy::Coagulant) && bandaged.InternalBleeding()==0 &&
            bandaged.Apply(Remedy::TraumaGel) && bandaged.BloodLoss()<loss && bandaged[LeftThigh].puncture<wound,
            "Bleeding control and wound treatment failed");
    bandaged.Advance(600,false,false);
    bleeding.Advance(600,false,false);
    Require(!bandaged.Dead() && bleeding.Dead() && std::string_view(bleeding.Cause())=="Blood loss" &&
            injury.Dead() && std::string_view(injury.Cause())=="Critical injury","Critical injury mortality failed");
    for(auto dead:{injury,bleeding,crash,leak}){
        const auto record=dead.Encode();
        State saved;
        Require(saved.Decode(record) && saved.Dead() && saved.Encode()==record && dead.Health()==0 &&
                !dead.Stunned() && !dead.Unconscious() && dead.SpeedScale()==0,"Fatal condition was not saved");
        dead.Advance(60,false,true);
        Require(!dead.Hit(Chest,Injury::Blunt) && !dead.Drink() && !dead.Apply(Remedy::Antidote) &&
                !dead.Decode(healthy.Encode()) && dead.Encode()==record,"Death was reversible");
    }
    auto old=bandaged.Encode().substr(0,21+13*Count);
    old[0]='1';
    State legacy;
    Require(legacy.Decode(old) && legacy.Encode().substr(1,old.size()-1)==old.substr(1) &&
            !legacy.Dead() && legacy.Morphine()==0,"Existing health record failed to migrate");
    auto corrupt=legacy.Encode();
    corrupt.back()='9';
    const auto safe=legacy.Encode();
    Require(!legacy.Decode(corrupt) && legacy.Encode()==safe,"Invalid fatal cause accepted");
}

void CheckAppearanceProfiles(){
    using namespace Appearance;
    Require(CrewHealthChecks()==0,"Health simulation checks failed");
    CheckCrewConditions();
    CheckRemainsAge();
    Require(CrewMetabolismChecks()==0,"Metabolism checks failed");
    for(bool woman:{false,true}){
        Look preset;
        preset[EyeColor]=2;preset[Suit]=3;preset[Personality]=4;
        for(int i=0;i<BodyPresets::count;++i){
            BodyPresets::Apply(preset,woman,i);
            Require(preset.Valid() && BodyPresets::Find(preset,woman)==i && preset[EyeColor]==2 &&
                    preset[Suit]==3 && preset[Personality]==4,"Body preset altered styling or activity");
            const auto full=preset.Worn(50,100);
            Require(full[Fat]>=preset[Fat] && full[Abdomen]==100 && full.Valid() &&
                    BodyPresets::Find(preset,woman)==i,"Temporary fullness altered a base preset");
        }
        for(int tone=0;tone<=100;++tone){
            preset[Skin]=std::uint8_t(tone);
            auto before=AstronautMesh::CrewSkin(woman,preset);
            if(tone==100)break;
            preset[Skin]++;
            const auto after=AstronautMesh::CrewSkin(woman,preset);
            Require(glm::length(before-after)<.08f && before.r>after.r,"Skin ramp discontinuity");
        }
    }
    std::cout<<"Adult presets, skin interpolation, metabolism and health checks passed\n";
    const auto roundTrip=[](const Profile& source){
        Profile restored;
        Require(source.Valid() && Parse(Xml(source),restored) && restored==source,
                "Appearance XML lost a field");
    };
    Profile sample;
    roundTrip(sample);
    for(int index=0;index<FacePresets::count;++index){
        Profile p;
        p.look[Skin]=34;p.look[HairColor]=2;
        FacePresets::Apply(p.look,index);
        Require(FacePresets::Find(p.look)==index && p.look[Skin]==34 && p.look[HairColor]==2,
                "Face preset changed hair or skin");
        p.look[Jaw]=100;
        Require(FacePresets::Find(p.look)==-1,"Face presets locked the jaw slider");
        roundTrip(p);
    }
    for(const auto& set:collection){
        Profile p;
        p.look[HairColor]=3;
        set.Wear(p.look);
        Require(set.Matches(p.look) && p.look[HairColor]==3,"Clothing set changed character identity");
        roundTrip(p);
        auto legacy=Xml(p);
        legacy.erase(legacy.find("\n  hosiery="));
        Profile loaded;
        Require(Parse(legacy+"\n/>",loaded) && !loaded.look[Hosiery] && !loaded.look[Footwear] &&
                loaded.look[Top]==p.look[Top],"Older preset failed to restore with default footwear");
        Require(!Parse(legacy+"\n  hosiery=\"1\"\n/>",loaded),"Partial legwear import accepted");
    }
    for(int inches=59;inches<=83;++inches){
        Profile p;
        p.look[Height]=HeightSetting(inches);
        Require(HeightInches(p.look)==inches,"Height slider skipped an inch");
        roundTrip(p);
    }
    {
        CrewHealth::State injury;
        injury.Hit(CrewHealth::Head,CrewHealth::Injury::Blunt,.4);
        injury.Hit(CrewHealth::RightLeg,CrewHealth::Injury::Blunt,.6);
        const auto marks=injury.Bruising();
        Require(marks[0] && !marks[1] && !marks[2] && !(marks[3]&7) && marks[3]>>3,"Bruise location mismatch");
        Profile hurt,restored;
        hurt.look=sample.look.Worn(0,0,marks);
        Require(hurt.look[Bruises] && Parse(Xml(hurt),restored) && restored==sample,"Bruises saved as cosmetics");
        injury.Advance(35,false,true);
        Require(injury.Bruising()==std::array<std::uint8_t,4>{},"Bruises remained after healing");
    }
    for(unsigned i=0;i<Bruises;++i){
        const auto field=Field(i);
        const auto& spec=options[i];
        Require(spec.key && *spec.key && spec.label && *spec.label,"Missing appearance label or XML key");
        if(spec.Slider())Require(sample.look.Unit(field)==0.f,"Default body slider is not neutral");
        for(int n=0;n<=spec.Max();++n){
            sample.look[field]=std::uint8_t(n);
            if(spec.Slider())
                Require(std::abs(sample.look.Unit(field)-(n/50.f-1.f))<1.e-6f,"Incorrect slider normalization");
            roundTrip(sample);
        }
        auto bad=sample;
        bad.look[field]=std::uint8_t(spec.Max()+1);
        const auto before=sample;
        Require(!bad.Valid() && !Parse(Xml(bad),sample) && sample==before,"Out-of-range appearance accepted");
    }
    for(unsigned body=0;body<2;++body)for(unsigned hair=0;hair<CrewStyles::Count;++hair){
        sample.body=body;sample.hair=hair;roundTrip(sample);
    }
    // A rejected import must leave the active character untouched.
    auto reject=[&](std::string_view text){
        auto live=sample;
        Require(!Parse(text,live) && live==sample,"Malformed appearance accepted or live outfit changed");
    };
    auto invalid=sample;
    invalid.body=2;reject(Xml(invalid));
    invalid=sample;invalid.hair=CrewStyles::Count;reject(Xml(invalid));
    const auto xml=Xml(sample);
    const auto version=xml.find("version=\"1\"");
    Require(version!=std::string::npos,"Missing XML format version");
    for(const auto replacement:{"version=\"2\"","body=\"0\"","unknown=\"0\"","version=\"-1\"",
                                "version=\"4294967297\"","version=\"1.0\"","version=\"&x;\"","version=1",""})
        reject(std::string(xml).replace(version,11,replacement));
    reject("");reject(xml.substr(0,xml.find("/>")));reject(xml+xml);
    reject("<!DOCTYPE appearance>"+xml);reject(xml+std::string(4097,' '));
#ifdef _WIN32
    Require(PresetPath(slots+1).empty(),"Appearance slot outside the catalogue");
    // Never read or overwrite an actual player's roaming presets.
    struct TempPreset {
        wchar_t path[MAX_PATH]{};
        ~TempPreset(){if(*path)DeleteFileW(path);}
    } file;
    Require(GetTempFileNameW(std::filesystem::temp_directory_path().c_str(),L"app",0,file.path)!=0,
            "Cannot allocate a temporary appearance file");
    Profile loaded;
    Require(Save(file.path,Profile{}) && Save(file.path,sample) && Load(file.path,loaded) && loaded==sample,
            "Appearance file replacement or load failed");
    Require(!Save(file.path,invalid) && Load(file.path,loaded) && loaded==sample,
            "Invalid save changed a good appearance file");
    std::ofstream(std::filesystem::path(file.path),std::ios::binary)<<xml<<std::string(4097,' ');
    Require(!Load(file.path,loaded) && loaded==sample,"Oversize appearance loaded from disk");
#endif
    std::cout<<"Appearance fields, XML round trips and invalid preset checks passed\n";
}
void CheckBerthAndEva(){
    RangerBerth ranger;
    Require(ranger.Toggle(),"Release shuttle");
    for(int i=0;i<100;++i)ranger.Advance({},.05);
    Require(ranger.phase==RangerBerth::Flying && ranger.offset.z==10.,"Launch corridor");
    {
        RangerBerth low,full=ranger;
        Require(low.Toggle(),"Release shuttle without manual power");
        for(int i=0;i<100;++i)low.Advance({},.05,0.);
        Require(low.phase==ranger.phase && low.offset==ranger.offset && low.time==ranger.time,
                "Manual power changed shuttle release");
        full.Advance({1,0,1},.1);
        low.Advance({1,0,1},.1,.25);
        Require(glm::length(low.speed-.25*full.speed)<1.e-10 && low.time==full.time,
                "Ranger power changed the clock or diagonal thrust");
        low.Advance({1,0,1},.1,0.);
        Require(glm::length(low.speed)<1.e-10 && low.Toggle(),"Power cutoff disabled Ranger braking");
        for(int i=0;i<190;++i)low.Advance({1,0,1},.05,0.);
        Require(low.phase==RangerBerth::Latched && low.offset==glm::dvec3(0),
                "Power cutoff interrupted automatic capture");
    }
    for(int i=0;i<60;++i)ranger.Advance({0,0,1},.05);
    Require(!ranger.Toggle(),"Fast or distant capture");
    for(int i=0;i<86;++i)ranger.Advance({0,0,-1},.05);
    for(int i=0;i<35;++i)ranger.Advance({},.05);
    Require(ranger.Toggle(),"Capture on return");
    for(int i=0;i<190;++i){
        const auto before=ranger.offset;
        ranger.Advance({},.05);
        Require(glm::distance(ranger.offset,before)<.25,"Shuttle jumped during capture");
    }
    Require(ranger.phase==RangerBerth::Latched && ranger.offset==glm::dvec3(0),"Failed to latch");
    for(auto style:{AstronautMesh::Style::Man,AstronautMesh::Style::Woman}){
        auto actor=std::make_unique<Astronaut>();
        actor->style=style;
        actor->visorRaised=true;
        actor->FloatEva(100,{0,-65,0},{0,0,1},0);
        auto fall=[&]{
            actor->SetDescent(0,true);
            actor->Step({},false,.025f,{0,0,1},{0,1,0},0,9.81f,[](glm::vec3){return 0.f;});
            return actor->Gait().BrakeOutput();
        };
        Require(fall()>.9f,"Raising the visor disabled a worn space suit");
        const float speed=actor->Gait().VerticalSpeed();
        actor->look[Appearance::Mode]=1;
        Require(fall()==0 && actor->Gait().VerticalSpeed()<speed-.24f,
                "Civilian kept the descent brake after removing the space suit");
        ExplorerCabin cabin;
        cabin.walking=true;
        cabin.feet={0,-2.5f};
        cabin.StandOn(cabin.deck);
        Require(cabin.WalkingGravity({},false,false,actor->Helmeted())==0 &&
                cabin.WalkingGravity({0,-9.81f,0},false,false,actor->Helmeted())==9.81f,
                "Civilian cabin gravity should come from the ship's acceleration alone");
        actor->look[Appearance::Mode]=0;
        Require(cabin.WalkingGravity({},false,false,actor->Helmeted())==MagneticBoots::traction &&
                cabin.WalkingGravity({},true,false,actor->Helmeted())==0,
                "Re-equipping the suit failed to restore boot and flight modes");
    }
    SuitPack::Attitude jets;
    SuitPack::GasMeter gas;
    for(int i=0;i<60;++i)gas.Advance(true,SuitPack::acceleration/60.,1./60.);
    const double normal=gas.usedKg;
    gas.Advance(true,0.,10.);
    Require(normal>0 && gas.kgPerSecond==0 && gas.usedKg==normal,"EVA coast consumed gas");
    gas.Advance(true,2.*SuitPack::acceleration,1.);
    Require(std::abs(gas.kgPerSecond-2.*normal)<1e-9 && std::abs(gas.usedKg-3.*normal)<1e-9,
            "EVA boost gas rate or integrated consumption");
    gas.Advance(false,0.,0.);
    Require(gas.usedKg==0 && gas.kgPerSecond==0,"EVA gas meter did not reset on exit");
    glm::vec3 gaze(0,0,1),up(0,1,0);
    jets.aim={0,glm::pi<float>()};
    for(int i=0;i<240;++i)jets.Turn(gaze,up,0,.01f);
    Require(gaze.z<-.999f && up.y<-.999f,"EVA was clamped at the pole");
    jets.aim={1.f,0};
    for(int i=0;i<120;++i)jets.Turn(gaze,up,1,.01f);
    Require(std::abs(gaze.x)>.8f && std::abs(up.y)<.2f && std::abs(glm::dot(gaze,up))<.00001f,
        "EVA body-relative yaw and roll");
    const auto bones=SuitPhysics::EvaPose(1);
    for(const auto& bone:bones)Require(std::abs(glm::determinant(bone)-1.f)<.001f,"EVA pose lost a joint");
}
void CheckManualDocking(){
    using D=ShipDocking;
    using V=glm::dvec3;
    Require(!D::AutoEquipped(false,0) && !D::AutoEquipped(false,3) &&
            D::AutoEquipped(true,0),"Docking computer tier mismatch");
    for(unsigned variant:{1u,2u,4u,5u,6u,7u,8u})
        Require(D::AutoEquipped(false,variant),"Higher-tier ship lost automatic docking");
    // Base Explorer, inverted for a floor-to-floor seal. No command may
    // steer the ship or close the distance before the pilot requests it.
    Multiplayer::ShipState a,b;
    a.owner=0;b.owner=1;a.body=b.body=2;
    a.velocity=b.velocity={7600,0,0};
    b.position={0,6900000,0};
    a.axes=glm::mat3(D::MatingFrame(a,b));
    a.position=D::Port(b)-glm::dmat3(a.axes)*D::Tip(a,a.rampFoot)-V(0,2.,0);
    D link;
    link.manual=true;
    link.Begin(a,b,5);
    Require(link.ManualApproach() && !link.CanLatch(a),"Manual pilot skipped final approach");
    ExplorerFlight flight;
    flight.body=a.body;flight.radius=6371000.;flight.mu=3.986e14;
    flight.position=a.position;flight.velocity=a.velocity;
    auto receiver=flight;
    receiver.position=b.position;
    const double dt=1./60.;
    bool captured=false;
    for(int i=0;i<480;++i){
        receiver.Advance(dt,{},[&](V){return receiver.radius;});
        b.velocity=receiver.velocity;b.position=receiver.position;
        link.AimAt(b);
        auto atStep=a;
        atStep.position+=a.velocity*dt;
        if(link.CanLatch(atStep)){
            Require(i>=30 && D::Stable(atStep,b) && glm::distance(D::Port(atStep),D::Port(b))<.35,
                    "Manual capture outside seal tolerance");
            auto bad=atStep;bad.velocity.z+=2.;
            Require(!link.CanLatch(bad),"Manual latch allowed excessive closing speed");
            bad=atStep;bad.axes=glm::mat3(1);
            Require(!link.CanLatch(bad),"Manual latch allowed wrong orientation");
            captured=true;
            break;
        }
        const auto thrust=link.ManualThrust(flight,V(a.axes[2]),V(a.axes[1]),
            i<30?V{}:V(0,-1,0),false,false,dt);
        flight.Advance(dt,thrust,[&](V){return flight.radius;});
        a.position=flight.position;a.velocity=flight.velocity;
        if(i==29)Require(std::abs(glm::distance(D::Port(a),D::Port(b))-2.)<.01,
                         "Idle manual approach closed the gap");
    }
    Require(captured && !link.Locked(),"Manual pilot could not reach moving port");

    // Approach stern first with the boarding ramp stowed.
    for(auto variant:{Multiplayer::ShrikeHull,Multiplayer::LyraHull,Multiplayer::CirrusHull,Multiplayer::IbexHull,Multiplayer::SiroccoHull}){
        D::Ship solo,partner;
        solo.owner=0;partner.owner=1;solo.body=partner.body=2;
        solo.variant=partner.variant=variant;
        solo.velocity=partner.velocity={0,0,7500};
        partner.position={0,6900000,0};
        solo.axes=glm::mat3(D::MatingFrame(solo,partner));
        const auto seal=D::Port(partner)-glm::dmat3(solo.axes)*D::Tip(solo,solo.rampFoot);
        solo.position=seal-V(0,0,2.);
        D approach;
        approach.manual=true;
        approach.Begin(solo,partner,1,false);
        Require(!approach.floorLink && approach.InCaptureLane(solo) && !approach.CanLatch(solo),
                "Manual docking failed to approach a stern port");
        solo.position=seal;
        Require(approach.CanLatch(solo),"Manual docking could not capture aligned stern ports");
    }
}
void CheckDockedFlight(){
    using D=ShipDocking;
    D::Ship light,heavy;
    light.owner=0;light.body=2;light.variant=Multiplayer::RangerHull;
    light.floorDock=1;light.position={0,6900000.,0};
    light.powered=1;
    heavy.owner=1;heavy.body=2;heavy.carrier=1;
    heavy.open=heavy.cargoOpen=heavy.rampEnabled=1;heavy.hatch=heavy.ramp=1;
    D::Follow(heavy,light);
    const auto lightDrive=D::TowLoad(light,heavy),heavyDrive=D::TowLoad(heavy,light);
    const double total=lightDrive.fixedKg+light.fuel;
    Require(total==heavyDrive.fixedKg+heavy.fuel && lightDrive.driveN<heavyDrive.driveN &&
            lightDrive.steeringAuthority<heavyDrive.steeringAuthority,"Paired drive ignored active helm");
    auto loaded=heavy;
    loaded.minerals={5000,2000,1000};loaded.fuel-=2000;
    Require(D::TowLoad(light,loaded).fixedKg==lightDrive.fixedKg+6000,"Tow omitted minerals or propellant");
    ExplorerFlight flight;
    flight.body=2;flight.load=lightDrive;flight.position=light.position;flight.inertial=true;
    Require(std::abs(flight.AvailableAcceleration(.1)-lightDrive.driveN/total)<1.e-10,"Incorrect towing acceleration");
    const auto com=flight.position+flight.load.centre;
    const double dt=1./60.;
    auto axes=glm::dmat3(1.);
    for(int i=0;i<240;++i){
        const auto next=glm::mat3_cast(glm::angleAxis(.003,glm::dvec3(0,1,0)))*axes;
        axes=D::AdvancePair(flight,axes,next,dt,{},[](auto){return 0.;});
        light.axes=axes;light.position=flight.position;light.velocity=flight.velocity;
        light.angularVelocity=flight.angularVelocity;
        D::Follow(heavy,light);
        Require(D::Joined(heavy,light) && D::Stable(heavy,light) &&
                glm::distance(com,light.position+axes*lightDrive.centre)<1.e-6 &&
                glm::length(D::VelocityAt(light,axes*lightDrive.centre))<1.e-8,
                "A steering command translated the docked centre of mass or broke the seal");
    }
    Require(flight.fuel<light.fuel && glm::length(flight.angularVelocity)>.01,"Steering did not expend jet fuel");
    flight.fuel=light.fuel;flight.velocity=flight.angularVelocity={};
    axes=D::AdvancePair(flight,axes,axes,dt,{0,0,1},[](auto){return 0.;});
    const double burned=lightDrive.driveN*dt/ExplorerFlight::exhaustMps;
    const auto drift=flight.velocity+glm::cross(flight.angularVelocity,axes*lightDrive.centre);
    Require(std::abs(flight.fuel-light.fuel+burned)<1.e-8 &&
            std::abs(glm::length(drift)+ExplorerFlight::exhaustMps*std::log1p(-burned/total))<1.e-8,
            "Docked burn used the partner's propellant or incorrect inertial mass");
    auto burn=[&](int fps,bool assist,double sign){
        auto ship=flight;
        auto receiver=heavy;
        receiver.powered=1;receiver.inertial=!assist;
        ship.load=D::TowLoad(light,receiver);
        ship.fuel=light.fuel;ship.velocity=ship.angularVelocity={};ship.boost=true;
        glm::dmat3 frame(1.);
        for(int i=0;i<fps;++i)
            frame=D::AdvancePair(ship,frame,frame,1./fps,frame[2]*sign,[](auto){return 0.;});
        const auto rate=ship.angularVelocity;
        Require((ship.load.mateFuel<receiver.fuel)==assist,"Wrong tank charged for corrective torque");
        const auto velocity=ship.velocity+glm::cross(rate,frame*ship.load.centre);
        for(int i=0;i<fps*6;++i)
            frame=D::AdvancePair(ship,frame,frame,1./fps,{},[](auto){return 0.;});
        Require(glm::distance(velocity,ship.velocity+glm::cross(ship.angularVelocity,frame*ship.load.centre))<1.e-6,
                "Rotation assist moved the mass centre");
        Require(assist?glm::length(ship.angularVelocity)<1.e-6:glm::length(ship.angularVelocity)>.01,
                "Counterjets did not respect drift mode");
        return rate;
    };
    const auto torque=burn(60,false,1.);
    Require(glm::dot(torque,burn(60,false,-1.))<0. && glm::length(burn(60,true,1.))<glm::length(torque),
            "Off-axis boost did not respond to direction or partner counterthrust");
    Require(glm::distance(burn(30,false,1.),burn(120,false,1.))<.002,"Booster torque depends on frame rate");
    flight.fuel=0;
    Require(flight.AvailableAcceleration(dt)==0.,"Partner fuel enabled an empty drive");
}
void CheckCatalogue(){
    using namespace ShipCatalogue;
    const auto count=int(Pages().size());
    Require(count>0 && PageCount()==2*count,"No catalogue spreads");
    SpawnCatalog fleet;
    fleet.AddShips(false);
    Require(Pages().size()==fleet.entries.size(),"Ship catalogue spread count differs from the spawn menu");
    for(const auto& ship:fleet.entries){
        Require(std::any_of(Pages().begin(),Pages().end(),[&](const Spread& page){
            return page.name==ship.name && (ship.maker.empty() || page.maker==ship.maker);
        }),"Flyable ship missing or misidentified in the Ship Catalogue");
    }
    for(auto& p:Pages()){
        Require(p.exterior!=p.interior,"Catalogue spread reused one photo for both views");
        auto photos=p.extraInteriors;
        photos.insert(photos.end(),{p.exterior,p.interior,p.BlueprintFile()});
        std::sort(photos.begin(),photos.end());
        Require(std::adjacent_find(photos.begin(),photos.end())==photos.end(),"Duplicate catalogue view");
        for(auto& image:photos){
            Require(Token(image,true),"Unexpected catalogue image path");
            std::ifstream file(Manifest().parent_path()/image,std::ios::binary);
            Require(file.get()==255 && file.get()==216,"Missing JPEG in ship catalogue");
        }
    }
    std::istringstream invalid("id\tname\tmaker\trole\tsummary\toperation\texterior\tinterior\n"
                               "one\tScout\tA\tB\tC\tD\t../photo.jpg\tcabin.jpg\n");
    Require(Parse(invalid).empty(),"Catalogue accepted an outside photo");
    Require(Thickness(2)<Thickness(22) && Thickness(22)<Thickness(192),"Fixed catalogue thickness");
    Reader r{true};
    r.Toggle(Reader::Blueprint);
    r.Flip(1,count);
    Require(r.view==Reader::Blueprint && r.spread==1 && !r.turn,"Blueprint browsing started a paper turn");
    r.Flip(-1,count);
    r.Toggle(Reader::Interior);
    for(int i=0;i<int(Pages().front().extraInteriors.size());++i){
        r.Toggle(Reader::Interior);
        Require(r.view==Reader::Interior && r.photo==i+1,"Interior sequence skipped an image");
    }
    r.Toggle(Reader::Interior);
    Require(!r.photo && r.view==Reader::Book,"Interior sequence did not return to the book");
    r.Toggle(Reader::Interior);r.Flip(1,count);
    Require(r.view==Reader::Interior && r.spread==1 && !r.photo,"A photo carried over to the next ship");
    r.Flip(-1,count);r.Toggle(Reader::Book);
    r.Flip(-1,count);
    Require(!r.turn,"Turned past first leaf");
    for(int i=1;i<count;++i){
        const float start=r.Stack(false,count);
        r.Flip(1,count);
        r.Toggle(Reader::Blueprint);
        Require(r.view==Reader::Book,"Opened a blueprint during a page turn");
        r.Advance(.27f);
        Require(r.Stack(false,count)>start && std::abs(r.Stack(true,count)+r.Stack(false,count)-Thickness())<1e-6f,
                "Thickness lost during turn");
        r.Flip(-1,count);
        r.Advance(.28f);
        Require(r.spread==i && !r.turn,"Page flip skipped a spread");
    }
    r.Flip(1,count);
    Require(!r.turn,"Turned past last leaf");
    for(int i=count-1;i>0;--i){r.Flip(-1,count);r.Advance(1);}
    Require(!r.spread && !r.turn,"Could not turn back to start");
    std::cout<<"Ship catalogue photos, pagination and binding checked for "<<count<<" spreads\n";
}

void CheckHubLift(){
    namespace H=HubLift;
    using P=glm::dvec2;
    using V=glm::dvec3;
    const auto at=[](P p,double y){return V(p.x,y,p.y);};
    const auto flat=[](V v){return P(v.x,v.z);};
    const V hip(0,.91,0);
    for(int id:{H::central,H::express}){
        const auto centre=H::centres[id];
        const double r=H::radii[id],leg=id==H::central?11.:22.;
        for(int stop=0;stop<(id==H::central?4:2);++stop){
            const double t=leg*stop;
            const int floor=id==H::central?(stop==3?1:stop):stop+2;
            const auto landing=H::Sample(id,t);
            Require(landing.floor==floor && landing.y==H::Height(floor) && landing.open==1. &&
                    H::Sample(id,t+4).open==1. && H::Sample(id,t-44).floor==floor,
                    "Hub elevator missed an open dwell");
            const auto moving=H::Sample(id,t+leg*.75);
            Require(moving.floor==-1 && moving.open==0. && moving.y!=landing.y &&
                    std::abs(moving.y-H::Sample(id,t+leg*.75+44.).y)<1.e-8,
                    "Hub lift doors or travel depend on frame history");
            for(P dir:{P(1,0),P(-1,0),P(0,1),P(0,-1)}){
                int car=-1;
                const auto start=at(centre+dir*(r+1.),landing.y);
                const auto aboard=H::Walk(start,-dir*2.,t,car);
                Require(car==id && glm::distance(flat(aboard),centre+dir*(r-1.))<1.e-6,
                        "A cardinal hub lift entrance is blocked");
                const auto out=H::Walk(aboard,dir*2.,t+1.,car);
                Require(car<0 && glm::distance(out,start)<1.e-6,"Hub lift exit failed");
                const auto stopShort=H::Walk(start,-dir*4.,t+leg*.75,car);
                Require(car<0 && stopShort.y==landing.y && glm::distance(flat(stopShort),centre)>r+.5 &&
                        H::Camera(stopShort+hip,at(-dir*3.,0.),t+leg*.75,car)<.2,
                        "A waiting suit or camera fell into the empty shaft");
                car=id;
                const auto ride=H::Walk(aboard,dir*3.,t+leg*.75,car);
                Require(car==id && ride.y==moving.y && glm::distance(flat(ride),centre)<r-.4 &&
                        H::Camera(ride+hip,at(dir*3.,0.),t+leg*.75,car)<.2,
                        "Suit or camera escaped a moving lift");
                const auto exit=H::Walk(ride,dir*2.,t+leg,car);
                Require(car<0 && exit.y==H::Sample(id,t+leg).y,"Hub lift failed to hand off at destination");
            }
            int car=-1;
            const auto direction=glm::normalize(P(1.,1.));
            const auto rail=H::Walk(at(centre+direction*(r+1.),landing.y),-direction*3.,t,car);
            Require(car<0 && glm::distance(flat(rail),centre)>r+.5,"Walked through the circular guardrail");
        }
    }
    int car=H::central;
    const auto ride=H::Walk({0,0,2.},{1.,0},8.,car);
    Require(car==H::central && ride.x>.99 && ride.y>0 && ride.y<H::promenade,
            "Hub elevator immobilized the player");
    const auto bowl=H::Walk(ride,-flat(ride)*2.,8.,car);
    Require(glm::length(flat(bowl))>1.28 && H::Camera(bowl+hip,-bowl+V(0,bowl.y,0),8.,car)<.3,
            "Hub elevator central planter intersects the player");
    for(int i=1;i<int(H::pots.size());++i){
        const auto start=H::pots[i]*.5;
        const auto edge=H::Walk(at(start,0.),start,0.,car);
        Require(car==H::central && glm::distance(flat(edge),H::pots[i])>.97,
                "Hub lift perimeter planter clearance");
    }
    car=-1;
    for(auto desk:H::desks){
        const auto edge=H::Walk(at(desk+P(0,-3),H::command),{0,4},0.,car);
        Require(std::abs(glm::distance(flat(edge),desk)-H::clearance)<1.e-6 &&
                H::Camera(edge+hip,{0,0,3},0.,car)<.1,"Command desk clearance");
    }
    for(double y:{H::promenade,H::command,H::crown}){
        const auto edge=H::Walk({0,y,12},{0,14},0.,car);
        Require(edge.z>19. && edge.z<19.4 && H::Camera(edge+hip,{0,0,4},0.,car)<.15 &&
                H::Camera(edge+hip,{0,-8,0},0.,car)<.2 && H::Camera(edge+hip,{0,8,0},0.,car)<.5,
                "Upper hub wall, floor or light rig clipped the camera");
    }
}
void CheckHubDeck(){
    CheckHubLift();
    using namespace HubDeck;
    for(int i=0;i<int(HubCommand::desks.size());++i){
        const auto desk=HubCommand::desks[i];
        int car=-1;
        const auto edge=HubLift::Walk(Lift(desk-Point(0,4),HubLift::command),Point(0,6),0,car);
        const auto crew=edge+glm::dvec3(0,.91,0);
        Require(HubCommand::DeskAt(crew)==i && HubCommand::DeskAt(Lift(Flat(edge),.91))<0 &&
                std::abs(glm::distance(Flat(edge),desk)-HubCommand::clearance)<1.e-6 &&
                Camera(crew,{0,0,4})<.1,"Command desk collision or interaction missing");
    }
    // Walk around the lift on the clear ring, then approach each counter.
    const auto approach=[](Point goal){
        const auto dir=glm::normalize(goal);
        const auto radians=std::atan2(dir.x,dir.y);
        Point at(0,7.4);
        int car=-1;
        for(int step=1;step<=12;++step){
            const auto angle=radians*step/12.;
            const auto next=Point(std::sin(angle),std::cos(angle))*7.4;
            at=Flat(HubLift::Walk(Lift(at,0),Walk(at,next-at)-at,8.,car));
            Require(car<0 && glm::distance(at,next)<1.e-6,"Lift blocks the central ring");
        }
        return Walk(at,goal-at);
    };
    for(int i=0;i<int(axes.size());++i){
        const auto dir=axes[i],shop=shops*dir,pad=pads*dir;
        const auto stop=approach(dir*20.);
        Require(Counter(stop)==i && std::abs(glm::distance(stop,shop)-counter)<1.e-6,
                "Counter inaccessible or long walk tunneled through it");
        const auto aisle=glm::normalize(dir+axes[(i+1)%axes.size()])*18.;
        const auto clear=approach(aisle);
        const auto arrival=Walk(clear,pad-clear);
        Require(glm::distance(clear,aisle)<1.e-6 && Port(arrival)==i &&
                glm::distance(arrival,pad)<1.e-6,"No clear path to the numbered pad");
        const auto edge=Walk(arrival,dir*20.);
        Require(std::abs(glm::length(edge)-wall)<1.e-6,"Walked through the pressure wall");
        Require(Port(edge)==i && CrossedDoor(arrival,edge,i) && !CrossedDoor(edge,arrival,i),
                "Station lift inaccessible at its actual door or triggered on return");
        const auto jamb=dir*(wall-.25)+Point(-dir.y,dir.x)*.95;
        Require(!CrossedDoor(arrival,jamb,i) && CrossedDoor(jamb,edge,i) && !CrossedDoor(edge,edge,i),
                "Station lift pulled an off-centre walker through the wall or missed lateral entry");
        // Calling the car from either side of a pad must guide the player
        // through this opening regardless of which way the camera faces.
        for(double side:{-1.,1.}){
            Point at=pad+Point(-dir.y,dir.x)*side*2.2;
            const glm::vec2 gaze(axes[(i+4)%axes.size()]);
            for(int step=0;step<200 && !InDoor(at,i);++step){
                const auto input=GuideInput(glm::vec2(dir*(threshold+.32)-at),gaze);
                const auto stride=gaze*input.y-glm::vec2(gaze.y,-gaze.x)*input.x;
                at=Walk(at,Point(stride)*.04);
                Require(Port(at)==i,"Assisted approach wandered into another port");
            }
            Require(InDoor(at,i),"Assisted approach did not reach the pressure door");
        }
        auto camera=[](Point start,glm::dvec3 boom){
            auto pelvis=Lift(start,.91);
            return pelvis+glm::dvec3(0,.78,0)+boom*Camera(pelvis,boom);
        };
        Require(glm::distance(Flat(camera(stop,Lift(dir*5.,0))),shop)>=1.91 &&
                glm::length(Flat(camera(edge,Lift(dir*5.,0))))<38. &&
                camera(pad,{0,-7,0}).y>.21 && camera(pad,{0,7,0}).y<6.71,
                "Third person camera crossed a kiosk, wall, floor or light rig");
    }
    Require(PassageCamera({0,.88,.1},{0,0,-4},true,false)>.99 &&
            PassageCamera({0,.88,2.48},{0,0,-4},false,false)<.16 &&
            PassageCamera({0,.88,4.42},{0,0,4},false,false)<.16,
            "Pressure car camera hit an open door or crossed a sealed door");
    // Every service is reachable from the open side of its bay. The
    // lounge approach goes around the coffee table before turning in.
    for(int j=0;j<int(HubRooms::fixtures.size());++j){
        const auto& f=HubRooms::fixtures[j];
        const auto& room=HubRooms::rooms[f.room];
        const auto p=room.Local(Flat(f.point));
        const auto seat=f.action==HubRooms::Action::Seat;
        const auto bed=f.action==HubRooms::Action::Bed || f.action==HubRooms::Action::Medical;
        const auto start=room.World({seat?.74:p.x,-3.9});
        const auto turn=room.World({seat?.74:p.x,bed?-.5:.95});
        const auto at=HubRooms::Walk(start,turn-start);
        const auto near=HubRooms::Walk(at,room.World({p.x,bed?-.5:.95})-at);
        Require(HubRooms::Near(near)==j,"Station amenity cannot be reached");
        Require(glm::distance(HubRooms::Walk(near,Flat(f.point)-near),Flat(f.point))>.1,
                "Walked through a station fixture");
        Require(Camera(Lift(near,.91),Lift(room.right*8.,0))<1.,"Chase camera crossed room wall");
        if(f.action!=HubRooms::Action::Bed){
            Require(HubRooms::BedLane(f,f.point,0)<0,"Non-bed station fixture acquired a sleep slot");
            continue;
        }
        const auto one=HubRooms::BedPoint(f,1,.14),two=HubRooms::BedPoint(f,2,.14);
        Require(HubRooms::BedLane(f,one,.14)==1 && HubRooms::BedLane(f,two,.14)==2 &&
                HubRooms::BedLane(f,one,.43)<0 &&
                std::abs(glm::distance(one,two)-2*HubRooms::pillowSide)<.001,
                "Suite sleeper missed the pillow or occupied the wrong lane");
        const glm::vec3 along(Lift(f.facing,0)),up(0,1,0);
        const glm::mat3 frame(along,up,glm::cross(along,up));
        Multiplayer::Visitor guest{};
        guest.id=2;guest.pose.mode=Multiplayer::Pose::Suit;guest.pose.sleepSlot=2;
        guest.pose.look[Appearance::Mode]=1;guest.pose.crew=glm::vec3(two);
        BedOccupancy spots;
        spots.Claim(1,guest);
        CrewCuddle::Partner partner{};
        auto tick=[&](const BedOccupancy& state){state.Animate(partner,0,glm::vec3(one),frame,.05f);};
        tick(spots);
        Require(partner.weight>0 && partner.weight<1 && std::abs(partner.delta.z-.904f)<.001f &&
                std::abs(partner.delta.x)<.001f,"Suite pairing ignored the rotated bed frame");
        for(int i=0;i<35;++i)tick(spots);
        Require(partner.weight==1,"Two sleepers never settled");
        BedOccupancy empty;
        tick(empty);
        Require(partner.weight>0 && partner.weight<1,"Partner snapped to idle when a sleeper woke");
        for(int i=0;i<16;++i)tick(empty);
        Require(partner.weight==0,"Departed sleeper left the other player in a paired pose");
        guest.id=1;spots.Claim(1,guest);
        tick(spots);
        Require(spots.occupants[1]==1 && partner.weight==0,"Crossed bed claims paired three sleepers");
    }
    // Test the rendered vertices, including the hidden spoke roots and
    // the moving camera's overhead clearance, against the gameplay bounds.
    using namespace Multiplayer;
    std::vector<AstronautMesh::Vertex> mesh;
    for(bool detail:{false,true})for(unsigned id=StationHub;id<=StationLab;++id){
        ShipState hub;hub.variant=std::uint16_t(id);
        const ShipDeployment::Envelope box(hub);
        mesh.clear();
        StationMesh::Append(mesh,detail,id);
        Require(!mesh.empty() && mesh.size()%3==0,"Station mesh missing or incomplete");
        const auto ports=StationDock::PortCount(hub);
        std::array<unsigned,3> lanes{};
        for(const auto& v:mesh){
            const glm::dvec3 p(v.position);
            Require(box.Contains(p,.001) && std::abs(glm::length(v.normal)-1.f)<.001f,
                    "Station piece outside its deployment bounds or invalid surface normal");
            if(id==StationHub && detail && p.y>.016 && p.y<=6.7 && glm::length(Flat(p))<38.){
                const bool room=p.y<=HubRooms::height+.001 && std::any_of(HubRooms::rooms.begin(),HubRooms::rooms.end(),
                    [&](const auto& bay){
                        const auto local=glm::abs(bay.Local(Flat(p)));
                        return local.x<=HubRooms::width+.001 && local.y<=HubRooms::depth+.001;
                    });
                const bool guard=p.y<1.22 && std::abs(glm::length(Flat(p))-HubLift::radii[0])<.3 &&
                    std::min(std::abs(p.x),std::abs(p.z))>=HubLift::gates[0]-.12;
                Require(room || guard || Nearest(Flat(p),shops,counter-.47)>=0,"Geometry obstructs the concourse");
            }
            if(id==StationHub && detail && v.material>=StationInterior::guide && v.material<=StationInterior::vacant){
                const int port=Nearest(Flat(p),glm::length(Flat(p)),glm::length(Flat(p))*.26);
                Require(port>=0,"Port light overlaps the adjacent terminal");
                lanes[int(v.material)-StationInterior::guide]|=1u<<port;
            }
        }
        if(id==StationHub && detail)for(unsigned group:lanes)
            Require(group==(1u<<HubPorts)-1,"Port missing route guide or docking status");
        for(unsigned j=0;j<ports;++j){
            const auto axis=StationDock::Direction(hub,j);
            double end=0;
            for(const auto& v:mesh)end=std::max(end,glm::dot(axis,glm::dvec3(v.position)));
            Require(std::abs(end-StationDock::Reach(hub))<.001,"Gap or protrusion at station collar");
        }
    }
}
void CheckStationApproach(){
    using namespace Multiplayer;
    using V=glm::dvec3;
    {
        ShipState ring;
        ring.variant=EnduranceHull;
        Require(ShipDocking::FloorPad({0,ShipDocking::floorZ-.42f}) &&
                !ShipDocking::FloorPad({0,RingDeck::padZ}) &&
                ShipDocking::Tip(ring,0,true)==V(0,ShipDocking::floorTip,ShipDocking::floorZ) &&
                ShipDocking::Lift::Pad(ring).z<ExplorerCabin::sill,
                "Endurance ventral, aft and rotating ring transfers must stay distinct");
    }
    {
        ShipState hub,lab,crew;
        hub.owner=ShipId(3,1);hub.variant=StationHub;
        lab.owner=ShipId(2,0);lab.variant=StationLab;
        crew.owner=ShipId(1,1);
        crew.body=lab.body=hub.body=2;
        lab.stationParent=std::uint8_t(hub.owner);lab.stationPort=7;
        crew.stationParent=std::uint8_t(lab.owner);crew.stationPort=1;
        std::vector<ShipState> ships{lab,crew,hub};
        int port=-1;
        Require(HubDeck::Destination(ships,crew,port)==&ships[2] && port==7 &&
                HubDeck::Occupant(ships,hub.owner,port)==&ships[1],"Station transfer lost an extension's ship");
        ships[0].stationParent=MaxShips;
        Require(!HubDeck::Destination(ships,crew,port) && !HubDeck::Occupant(ships,hub.owner,7),
                "Station transfer crossed a detached module");
    }
    for(int id:{SpawnCatalog::Ship,SpawnCatalog::Ranger,SpawnCatalog::Endurance,SpawnCatalog::Meridian,
                SpawnCatalog::Vespera,SpawnCatalog::Aurelia,SpawnCatalog::Nocturne,SpawnCatalog::Carrier,
                SpawnCatalog::Wren,SpawnCatalog::Petrel,SpawnCatalog::Manta,SpawnCatalog::Breakwater,
                SpawnCatalog::Zenith,SpawnCatalog::ZenithOnyx,SpawnCatalog::Kestrel,SpawnCatalog::Solstice,
                SpawnCatalog::Halcyon,SpawnCatalog::Peregrine,SpawnCatalog::Albatross,SpawnCatalog::Sundiver,
                SpawnCatalog::Vigil,SpawnCatalog::Nacre,SpawnCatalog::Shrike,SpawnCatalog::Longwave,
                SpawnCatalog::Kingfisher,SpawnCatalog::Lyra,SpawnCatalog::Kite,SpawnCatalog::Cirrus,SpawnCatalog::Ibex,SpawnCatalog::Sirocco}){
        ShipState hub;
        hub.variant=StationHub;hub.body=2;hub.owner=ShipId(1,2);
        hub.position={7.e6,22.,0};hub.velocity={0,0,7500};hub.angularVelocity={0,.01,0};
        const auto spin=glm::angleAxis(.01/60.,V(0,1,0));
        ShipState ship;
        ship.owner=ShipId(2,1);ship.body=hub.body;ship.variant=std::uint16_t(SpawnCatalog::Variant(id));
        ship.carrier=SpawnCatalog::IsCarrier(id);ship.gearUp=1;
        ship.position=StationDock::Port(hub,0)+V(9,8,120);
        ship.axes=glm::mat3_cast(glm::angleAxis(.53f,glm::vec3(0,1,0)));
        ship.velocity=ShipDocking::VelocityAt(hub,ship.position-hub.position)+V(0,0,-2);
        ship.angularVelocity=hub.angularVelocity;
        ShipDocking path;
        const auto start=ship.position;
        Require(StationDock::Begin(path,ship,hub,0,42,{}) && path.duration>=3. &&
                path.generation==42 && !ship.Moored() && ship.position==start,
                "Station approach snapped or could not begin");
        if(LightFleet(ship.variant) || ship.variant==BreakwaterHull || ship.variant==LongwaveHull ||
           ZenithVariant(ship.variant) || ship.variant==SolsticeHull || ship.variant==HalcyonHull){
            glm::dmat3 axes;
            path.Pose(StationDock::Collar(hub,0),path.duration,ship.position,axes);
            ship.axes=glm::mat3(axes);
            ship.velocity=ShipDocking::VelocityAt(hub,ship.position-hub.position);
            Require(StationDock::CanLatch(ship,hub,0),"New hull cannot seal at station collar");
            continue;
        }
        auto occupied=ship;occupied.owner=ShipId(2,2);occupied.stationParent=std::uint8_t(hub.owner);
        Require(!StationDock::Advance(path,ship,hub,.01,{occupied}) && !ship.Moored() &&
                path.elapsed==0. && ship.position==start,"Station approach stole an occupied berth");
        auto blocker=occupied;blocker.stationParent=MaxShips;
        blocker.position=StationDock::Port(hub,0)+V(0,0,85);
        Require(!StationDock::Begin(path,ship,hub,0,42,{blocker}),"Station path ignored a blocking ship");
        for(int frame=0;frame<2400 && !ship.Moored();++frame){
            const auto before=ship;
            // Five milliseconds of sampling jitter is 37.5 m at this speed.
            const double skew=frame%2?.005:-.005;
            hub.position+=hub.velocity*(1./60.+skew);
            hub.axes=glm::mat3_cast(glm::normalize(spin*glm::quat_cast(glm::dmat3(hub.axes))));
            Require(StationDock::Advance(path,ship,hub,1./60.,{}),"Station approach lost a moving hub");
            Require(glm::distance(ship.position,before.position+before.velocity/60.+hub.velocity*skew)<.04 &&
                    glm::length(ship.axes[2]-before.axes[2])<.04f &&
                    !ShipCollision::Intersects(ship,ship.position,hub,hub.position),
                    "Station capture jumped or penetrated the hub");
            if(!path.Locked())Require(!ship.Moored(),"Station transmitted a hard lock before arrival");
        }
        Require(path.Locked() && ship.stationParent==hub.owner &&
                glm::distance(ship.position+StationDock::Arm(ship),StationDock::Port(hub,0))<.001 &&
                glm::distance(ship.velocity,ShipDocking::VelocityAt(hub,ship.position-hub.position))<1.e-6,
                "Station capture missed its moving socket");
        auto incoming=ship;
        incoming.stationParent=MaxShips;
        hub.position+=hub.velocity*.15;
        hub.axes=glm::mat3_cast(glm::angleAxis(.0015f,glm::vec3(0,1,0)))*hub.axes;
        Require(StationDock::CanLatch(incoming,hub,0),"Orbital network delay rejected an aligned ship");
        incoming.position.x+=18.;
        Require(!StationDock::CanLatch(incoming,hub,0),"Station accepted a sideways snap");
    }
}
void CheckDocking(){
    CheckStationApproach();
    CheckCatalogue();
    CheckHubDeck();
    {
        using namespace Multiplayer;
        ShipState hub;
        hub.variant=StationHub;hub.owner=ShipId(3,2);hub.body=2;
        hub.position={7.e6,22.,0};hub.velocity={0,0,7500};hub.angularVelocity={0,.01,0};
        hub.axes=glm::mat3_cast(glm::angleAxis(.43f,glm::vec3(1,0,0)));
        std::vector<ShipState> cluster{hub};
        for(unsigned i=0;i<HubPorts;++i){
            ShipState child;
            child.owner=ShipId(1,i);child.body=2;child.variant=i==0?StationLab:i==6?StationHub:RangerHull;
            child.stationParent=std::uint8_t(hub.owner);child.stationPort=std::uint8_t(i);
            Require(StationDock::Free(hub,i,cluster),"Free berth reported occupied");
            StationDock::Follow(child,hub);
            cluster.push_back(child);
            const auto seam=Station(child.variant)?StationDock::Port(child,0):ShipDocking::Port(child);
            Require(!StationDock::Free(hub,i,cluster) && glm::distance(seam,StationDock::Port(hub,i))<.001 &&
                    glm::distance(child.velocity,ShipDocking::VelocityAt(hub,child.position-hub.position))<1.e-6,
                    "Station port gap or lost orbital motion");
        }
        Require(!StationDock::ValidPort(hub,12) && !StationDock::ValidPort(cluster[1],0) &&
                StationDock::Free(cluster[1],1,cluster) && StationDock::Cycle(hub.owner,cluster[1],cluster),
                "Invalid port or cyclic station link accepted");
        auto ship=cluster.back();
        std::array<ShipState,VehiclesPerPlayer> local{};
        local[2]=hub;
        Require(StationDock::Resolve(ship,{},local,3) && StationDock::Resolve(ship,cluster,local,1),
                "Mooring lookup confused local and remote slots");
        StationDock::Release(cluster.back());
        Require(!cluster.back().Moored() && StationDock::Free(hub,11,cluster),"Station berth did not release");
    }
    CheckDockedFlight();
    CheckManualDocking();
    using S=SpawnCatalog;
    Multiplayer::ShipState a,b;
    a.owner=0;b.owner=1;a.body=b.body=1;
    a.variant=S::Variant(S::Aurelia);b.variant=S::Variant(S::Nocturne);
    b.axes=glm::mat3(glm::angleAxis(.7f,glm::vec3(0,1,0)));
    b.position={6200000.,12000.,-30000.};
    a.position=b.position+glm::dvec3(b.axes[0])*22.;
    Require(ShipDocking::InRange(a,b),"Side deployment missed docking envelope");
    ShipDocking link;
    link.Begin(a,b,4);
    Require(link.Active() && !link.Locked(),"Premature docking latch");
    auto orbit=a;
    orbit.velocity={0,7600,0};
    orbit.position-=orbit.velocity*.05;
    Require(link.Nearby(orbit,b,.05),"Common orbital velocity broke docking");
    for(int i=0;i<=100;++i){
        glm::dvec3 p;glm::dmat3 axes;
        b.position.y+=.4;
        link.elapsed=i*link.duration/100.;
        link.Pose(b,link.elapsed,p,axes);
        Require(glm::distance(p,b.position)>21.5,"Docking path cuts through hull");
        if(i==100){
            const glm::dvec3 tip(.36,ExplorerCabin::deck,ExplorerCabin::edge);
            const auto other=ShipDocking::Across({tip.x,tip.z});
            Require(glm::distance(p+axes*tip,b.position+glm::dmat3(b.axes)*glm::dvec3(other.x,tip.y,other.y))<.0001,
                    "Ramp tips diverged on a moving ship");
            auto obstacle=b;obstacle.owner=2;obstacle.position=p;
            auto probe=a;probe.position=p;probe.axes=glm::mat3(axes);
            Require(!ShipDocking::Clear(probe,b,{a,b,obstacle}),"Docking path missed a third ship");
        }
    }
    // Carrier and Fighter use flags instead of their own variant numbers.
    std::array<int,S::variants.size()+2> hulls{};
    std::copy(S::variants.begin(),S::variants.end(),hulls.begin());
    hulls[S::variants.size()]=S::Carrier;hulls.back()=S::Fighter;
    const auto hull=[](Multiplayer::ShipState ship,int id){
        ship.carrier=S::IsCarrier(id);ship.fighter=id==S::Fighter;ship.variant=S::Variant(id);
        return ship;
    };
    // Check both edges of the physical seal, including the floor-to-ceiling
    // join on inverted rings and the slope of the long loading gates.
    const auto seal=[](const Multiplayer::ShipState& ship,float x,float y){
        const auto local=ShipDocking::Bottom(ship)?
            glm::vec3(x,ShipDocking::floorTip,ShipDocking::floorZ-y):
            glm::vec3(ExplorerCabin::HallTransform(ship.carrier!=0,ship.rampFoot)*
                      glm::vec4(x,ExplorerCabin::deck+float(ShipDocking::portCenter)+y,ExplorerCabin::edge,1));
        return ship.position+glm::dmat3(ship.axes)*glm::dvec3(local);
    };
    for(int first:hulls)for(int second:hulls){
        auto ship=hull(a,first),other=hull(b,second);
        ship.axes=other.axes;
        const bool largeA=first==S::Endurance || ship.carrier,largeB=second==S::Endurance || other.carrier;
        const bool roll=largeA && largeB && !(ship.carrier && other.carrier);
        const auto separation=largeA && largeB?72.:largeA || largeB?49.:26.;
        ship.position=other.position+glm::dvec3(other.axes[0])*separation;
        Require(ShipDocking::InRange(ship,other),"Spawned ship outside docking range");
        link.Begin(ship,other,5);
        glm::dmat3 axes;
        glm::dvec3 p;
        link.Pose(other,link.duration,p,axes);
        ship.position=p;ship.axes=glm::mat3(axes);
        for(auto* port:{&ship,&other}){
            ShipDocking::SetPort(*port,true);
            if(ShipDocking::Bottom(*port))
                Require(port->floorDock && !port->open && !port->rampEnabled,"Floor port exposed the aft airlock");
            else port->hatch=port->ramp=1;
        }
        ship.cargoOpen=ship.carrier;other.cargoOpen=other.carrier;
        ship.rampFoot=other.rampFoot=link.bridge;
        Require(ShipDocking::Joined(ship,other) && ShipDocking::Joined(other,ship),"Asymmetric docking latch");
        Require(ShipDocking::Enclosed(ship,other)==!(ship.carrier && other.carrier),"Incorrect bridge width");
        for(float y:{-1.08f,1.08f})
            Require(glm::distance(seal(ship,.37f,y),seal(other,roll?.37f:-.37f,roll?-y:y))<.0001,
                    "Transfer corridor ends do not meet");
        if(link.floorLink){
            ShipDocking::Lift lift;
            lift.t=1;
            Require(glm::distance(ship.position+glm::dmat3(ship.axes)*glm::dvec3(lift.Position(ship)),
                                  other.position+glm::dmat3(other.axes)*glm::dvec3(lift.Position(other)))<.0001,
                    "Lift passenger jumped at the seal");
            const auto outward=ship.axes*ShipDocking::Lift::Basis(ShipDocking::Bottom(ship)?1.f:0.f,false);
            const auto inward=other.axes*ShipDocking::Lift::Basis(ShipDocking::Bottom(other)?1.f:0.f,true);
            Require(glm::dot(outward[1],inward[1])>.99999f && glm::dot(outward[2],inward[2])>.99999f,
                    "Docking transition reversed the camera at the seal");
        }else{
            const glm::vec2 atTip(.37f,ShipDocking::Edge(ship.carrier)-.18f);
            const auto there=ShipDocking::Across(atTip,ship.carrier,other.carrier,roll);
            const auto back=ShipDocking::Across(there,other.carrier,ship.carrier,roll);
            Require(there.y>ShipDocking::Edge(other.carrier) && glm::distance(atTip,back)<.0001f,
                    "Walking transfer flipped or dropped a crew member");
        }
        auto nearShip=ship;
        nearShip.position-=glm::dmat3(other.axes)*ShipDocking::Socket(other)[2]*1.25;
        Require(!ShipDocking::Joined(nearShip,other) && ShipDocking::InRange(nearShip,other),
                "Short final approach rejected or latched early");
        ShipDocking direct;
        direct.Begin(nearShip,other,6,false);
        direct.Pose(other,direct.duration,nearShip.position,axes);
        nearShip.axes=glm::mat3(axes);
        Require(direct.direct && ShipDocking::Joined(nearShip,other),"Manual approach missed an open port");
        if(other.carrier){
            other.cargoOpen=0;
            Require(!ShipDocking::Joined(ship,other),"Closed cargo gate allowed a transfer");
            other.cargoOpen=1;
        }
        if(ShipDocking::Bottom(other)){
            ShipDocking::SetPort(other,false);
            other.open=other.rampEnabled=1;other.hatch=other.ramp=1;
            Require(!ShipDocking::Joined(ship,other),"An open rear ramp enabled a sealed floor port");
            continue;
        }
        other.rampEnabled=0;
        Require(!ShipDocking::Joined(ship,other),"Retracting ramp allowed a transfer");
        other.rampEnabled=1;other.ramp=.5f;
        Require(!ShipDocking::Joined(ship,other),"Half-extended ramp allowed a transfer");
        other.ramp=1;
        other.open=0;
        Require(!ShipDocking::Joined(ship,other),"Closed hatch allowed a transfer");
    }
    b.axes=glm::mat3(1);b.variant=Multiplayer::EnduranceHull;a.variant=Multiplayer::RangerHull;
    a.position=b.position+glm::dvec3(0,0,95);
    Require(ShipDocking::InRange(a,b),"Front approach to Endurance rejected");
    link.Begin(a,b,6);
    for(int i=0;i<=40;++i){
        glm::dvec3 p;glm::dmat3 axes;
        link.Pose(b,link.turn*i/40.,p,axes);
        Require(glm::distance(p,b.position)>=link.clearance-.001 && glm::determinant(axes)>.9999,
                "Head-on alignment entered the ring or lost its orientation");
    }
    auto obstacle=b;obstacle.owner=2;obstacle.position+=link.end;
    Require(!link.ClearApproach(a,b,{a,b,obstacle}),"Occupied port accepted a second approach");
    a.velocity.x=ShipDocking::speed+1.;
    Require(!ShipDocking::InRange(a,b),"Fast flyby captured by docking");
    b.grounded=1;Require(!ShipDocking::Compatible(a,b),"Landed docking permitted");
    b.grounded=0;b.body=2;Require(!ShipDocking::Compatible(a,b),"Cross-body docking permitted");
    link={};Require(!link.Active(),"Dock did not release");
}

void CheckPilotHands(){
    using namespace AstronautMesh;
    using V=glm::vec3;
    using Rig=CabinMotion::ArmRig;
    for(bool woman:{false,true})for(bool detailed:{false,true}){
        Appearance::Look look;
        look[Appearance::Mode]=1;
        look[Appearance::Top]=woman?2:4;
        const auto mesh=Appearance::Dressed(detailed,woman?Style::Woman:Style::Man,0,look);
        std::vector<V> rest(mesh.vertices.size()),normal(mesh.vertices.size());
        for(float throwX:{0.f,-1.f,1.f})for(float throwY:{0.f,-1.f,1.f}){
            const glm::vec4 sticks(throwX,throwY,-throwY,-throwX);
            auto bones=Appearance::CasualPose(Astronaut::PilotPose(sticks,ExplorerInteraction::CockpitLook(),
                1.f,woman?Rig::Woman:Rig::Man),woman);
            const Appearance::NeckRig rig(bones);
            const Appearance::HandGrip hands(bones,woman,sticks,PilotSeat::pelvis);
            for(int i=0;i<2;++i){
                const float side=i?-1.f:1.f;
                const auto inv=glm::inverse(PilotSeat::GripFrame(side,sticks));
                const auto tip=PilotSeat::GripHeadOffset(side)+PilotSeat::GripFace(side)*PilotSeat::ThumbPad(side);
                const auto& digits=mesh.digits[i];
                Require(digits.first<digits.thumb && digits.thumb<digits.end && digits.end<=mesh.vertices.size(),
                        "Missing pilot hand geometry");
                float closest=1;
                for(unsigned j=digits.first;j<digits.end;++j){
                    const auto& v=mesh.vertices[j];
                    const auto digit=digits.At(j,detailed);
                    const auto m=hands.Apply(v,digit,rig(v));
                    const V local=V(inv*glm::vec4(V(m*glm::vec4(v.position,1))+PilotSeat::pelvis,1));
                    if(throwX==0 && throwY==0){
                        rest[j]=local;
                        normal[j]=glm::mat3(inv*m)*v.normal;
                        const auto shading=hands.Normal(v,digit,m);
                        Require(std::abs(glm::length(shading)-1.f)<.02f,"Invalid hand shading normal");
                    }else Require(glm::distance(local,rest[j])<.0001f,"Fingers slipped during steering");
                    if(digit==Digits::Thumb)closest=std::min(closest,glm::distance(local,tip));
                }
                Require(closest<.008f,"Pilot thumb missed its control pad");
            }
            if(throwX==0 && throwY==0){
                for(size_t k=0;k<mesh.indices.size();k+=3){
                    const auto a=mesh.indices[k],b=mesh.indices[k+1],c=mesh.indices[k+2];
                    if(mesh.digits[0].At(a,detailed)==Digits::Palm && mesh.digits[1].At(a,detailed)==Digits::Palm)continue;
                    Require(glm::dot(glm::cross(rest[b]-rest[a],rest[c]-rest[a]),normal[a]+normal[b]+normal[c])>0,
                            "Folded finger surface in pilot grip");
                }
                bones[ForearmX][3].y+=.10f;
                const Appearance::HandGrip reaching(bones,woman,sticks,PilotSeat::pelvis);
                Require(reaching.sides[0].weight==0 && reaching.sides[1].weight==1,"Pilot released the wrong hand");
            }
        }
    }
}

void CheckGroundRampStride(){
    using V=glm::vec3;
    const V up(0,1,0),front(0,0,1);
    auto actor=std::make_unique<Astronaut>();
    const auto deck=glm::mat3_cast(glm::angleAxis(1.17f,up));
    for(bool running:{false,true}){
        for(int i=0;i<47;++i)
            actor->Step({0,0,1},running,1.f/60,front,up,0,9.81f,[](V){return 0.f;});
        const auto velocity=actor->EvaVelocity();
        const auto before=actor->Gait();
        ExplorerCabin cabin;
        actor->BoardOnFoot(cabin,deck,before.Height()-2.25f);
        Require(glm::length(velocity)>.5f && glm::distance(deck*cabin.Velocity(),velocity)<.001f,
                "Lost stride on boarding");
        actor->DisembarkOnFoot(cabin,deck,before.Height());
        Require(glm::distance(actor->EvaVelocity(),velocity)<.001f,"Lost momentum stepping off ramp");
        for(int i=0;i<2;++i){
            const auto& foot=actor->Gait().Boot(i);
            Require(glm::distance(foot.offset,before.Boot(i).offset)<.0001f &&
                    std::abs(foot.height-before.Boot(i).height)<.0001f &&
                    foot.planted==before.Boot(i).planted,"Lost planted boot at ship boundary");
        }
    }
}

void CheckCivilianGunHandling(){
    using namespace AstronautMesh;
    using Kind=PickupMesh::Kind;
    using V=glm::vec3;
    constexpr float dt=1.f/60.f;
    const V up(0,1,0),ahead(0,0,1);
    for(int inches:{59,71,83})for(bool woman:{false,true})for(auto kind:{Kind::Heritage,Kind::Ridge,Kind::Pulse,Kind::Arc}){
        auto actor=std::make_unique<Astronaut>();
        actor->style=woman?Style::Woman:Style::Man;
        actor->look[Appearance::Mode]=1;
        actor->look[Appearance::Height]=Appearance::HeightSetting(inches);
        actor->active=true;
        const int model=PickupMesh::Id(kind);
        const auto mount=PickupMesh::mount(kind);
        const auto frame=[&](V view,float action=0.f){
            actor->pickupView.Advance(model,true,dt);
            actor->Step({},false,dt,view,up,0,9.81f,[](V){return 0.f;});
            actor->Follow(view,up,glm::mat3(1),0,0,0,dt,[](glm::dvec3,glm::dvec3){return 1.;});
            const auto gun=actor->HoldPickup(model,view,up,GearMods::Default(model),action);
            const auto socket=glm::translate(gun,mount.origin)*glm::mat4(mount.rest());
            // Measure the final civilian bones after the renderer changes their pivots.
            Multiplayer::Pose avatar{};
            actor->Export(avatar);
            const auto scale=Appearance::HeightScale(avatar.look);
            Require(std::abs(scale-inches/71.f)<.0001f,"Lost civilian height in network pose");
            const auto inverse=glm::scale(glm::mat4(1),V(1.f/scale));
            for(auto& joint:avatar.bones)joint=inverse*joint;
            const auto bones=Appearance::CasualPose(avatar.bones,woman);
            const auto body=glm::scale(glm::translate(glm::mat4(1),actor->RootOffset())*glm::mat4(avatar.axes),V(scale));
            const Appearance::HandGrip grip(bones,woman,model,glm::inverse(body)*socket);
            for(int hand=0;hand<2;++hand){
                Require(grip.sides[hand].weight==1.f,"Civilian weapon hand lost its socket");
                Require(std::abs(glm::determinant(glm::mat3(grip.sides[hand].stick))-1.f)<.001f,
                        "Civilian weapon grip changed hand size");
                const auto& form=*grip.sides[hand].form;
                for(const auto& digit:form.fingers)for(const auto& joint:digit)
                    Require(std::abs(glm::determinant(glm::mat3(joint))-1.f)<.001f,"Mirrored civilian weapon finger");
                const auto arm=CabinMotion::BindArm(hand,actor->PilotRig());
                const auto palm=CabinMotion::Point(body*bones[ForearmX+2*hand],arm.palm);
                const auto target=CabinMotion::Point(socket,PickupView::CivilianPalm(model,hand));
                Require(glm::distance(palm,target)<.004f,hand?"Civilian trigger hand slipped":"Civilian support hand slipped");
            }
            const V barrel(socket[2]);
            Require(std::abs(glm::determinant(glm::mat3(socket))-1.f)<.001f && glm::dot(barrel,view)>.94f,
                    "Civilian weapon lost its orientation");
            if(actor->pickupView.Focus()==1.f && action==0.f)
                Require(glm::dot(barrel,view)>.9999f,"Civilian sights diverged from the camera");
            return barrel;
        };
        frame(ahead);
        Require(!actor->HelmetView(),"Ready weapon forced a first-person view");
        actor->firstPerson=true;
        frame(ahead);
        actor->firstPerson=false;
        actor->pickupView.pressed=model;
        for(int i=0;i<12;++i)frame(ahead);
        Require(actor->pickupView.Focus()==1.f && actor->HelmetView(),"Civilian weapon failed to raise");
        const auto turn=glm::normalize(V(.93f,.16f,-.28f));
        const auto aimed=frame(turn);
        const auto kicked=frame(turn,.23f);
        Require(glm::distance(kicked,aimed)>.0001f,"Civilian weapon had no recoil");
    }
}

void CheckCrewModels(){
    using namespace AstronautMesh;
    using Rig=CabinMotion::ArmRig;
    for(int model:{0,1,2,3,4,5,Formula::first})for(float side:{-1.f,1.f})
    for(auto rig:{Rig::Suit,Rig::Man,Rig::Woman}){
        const auto style=rig==Rig::Woman?Style::Woman:Style::Man;
        const auto start=VehicleSeats::Stand(model,side)+glm::vec3(.46f*side,0,-.84f);
        glm::vec3 motion(-1,side,0),last=start;
        for(int tick=0;tick<=360;++tick){
            const auto frame=VehicleRider::Sample(model,motion,style,rig,start);
            Require(glm::distance(frame.pelvis,last)<(tick?.066f:.0001f),"Mount skipped an approach step");
            last=frame.pelvis;
            const auto bones=rig==Rig::Suit?frame.bones:Appearance::CasualPose(frame.bones,style==Style::Woman);
            for(int i=0;i<2;++i){
                const auto arm=CabinMotion::BindArm(i,rig);
                const auto& sleeve=bones[ForearmX+2*i];
                Require(glm::distance(CabinMotion::Point(bones[ArmX+2*i],arm.elbow),
                                      CabinMotion::Point(sleeve,arm.elbow))<.001f,"Rider sleeve detached");
                if(motion.x==1){
                    const auto palm=last+CabinMotion::Point(sleeve,arm.palm);
                    const auto grip=VehicleSeats::Grip(model,i?-1.f:1.f);
                    Require(glm::distance(palm,grip)<.035f,"Rider missed vehicle controls");
                }
            }
            if(motion.x==1)break;
            VehicleRider::Advance(motion,1.f/120,3,true,model,start);
        }
        Require(motion.x==1 && glm::distance(last,VehicleSeats::Pelvis(model))<.0001f,"Driver missed seat");
    }
    auto finite=[](glm::vec3 v){return std::isfinite(glm::dot(v,v));};
    Require(Blink::Closure(1.91,0)==1.f && Blink::Closure(1.91,1)==0.f &&
            Blink::Closure(2.07,0)==0.f,"Crew blink timing or staggering failed");
    for(unsigned wearer:{0u,1u,5u}){
        auto previous=Blink::Motion(0.,wearer);
        int holds=0,moves=0;
        for(int frame=1;frame<=1800;++frame){
            const double time=frame/120.;
            const auto sample=Blink::Motion(time,wearer);
            const float shift=glm::length(glm::vec2(sample.y-previous.y,sample.z-previous.z));
            Require(finite(sample) && sample.x==Blink::Closure(time,wearer) &&
                    std::abs(sample.y)<.0007f && std::abs(sample.z)<.0002f && shift<.00019f,
                    "Crew eye motion exceeded the lid clearance or jumped across a fixation");
            if(shift==0)++holds;else ++moves;
            previous=sample;
        }
        Require(holds>1600 && moves>35,"Crew gaze should settle between movements");
    }
    auto checkEyes=[](const Mesh& model){
        // Corneas and eyelids meet at a duplicated edge. A mixed triangle
        // would use a different flat material on OpenGL and DX12.
        constexpr float eye=28.f;
        float inner[2]={1,1},outer[2]={0,0};
        for(size_t i=0;i<model.indices.size();i+=3){
            const auto& a=model.vertices.at(model.indices[i]);
            const auto& b=model.vertices.at(model.indices[i+1]);
            const auto& c=model.vertices.at(model.indices[i+2]);
            if(a.material!=eye && b.material!=eye && c.material!=eye)continue;
            Require(a.material==eye && b.material==eye && c.material==eye,"Mixed eyelid material");
            Require(glm::cross(b.position-a.position,c.position-a.position).z>0,"Folded cornea");
            for(auto v:{&a,&b,&c}){
                int side=v->position.x>0;
                inner[side]=std::min(inner[side],std::abs(v->position.x));
                outer[side]=std::max(outer[side],std::abs(v->position.x));
            }
        }
        for(int i=0;i<2;++i){
            const float width=outer[i]-inner[i],spacing=outer[i]+inner[i];
            Require(width>.026f && width<.035f && spacing>.056f && spacing<.071f,
                    "Eyes missing or out of scale");
            // The two lids meet over the pupil. Check the same quantized
            // offsets used by the vertex shader, including the helmet mesh.
            float upper=2.f,lower=0.f;
            for(const auto& v:model.vertices){
                // The centre column is shared with the cornea. Lash tips
                // sweep inwards close to this column but extend past the rim.
                if(!Blink::IsLid(v.material) ||
                   std::abs(v.position.x-(i?.5f:-.5f)*spacing)>.000003f)continue;
                const auto shift=Blink::Offset(v.material);
                if(shift.x<-.003f)upper=std::min(upper,v.position.y+shift.x);
                if(shift.x>.0004f)lower=std::max(lower,v.position.y+shift.x);
            }
            Require(upper<=lower && lower-upper<.0006f,"Lids did not close at the pupil");
        }
    };
    for(auto style:{Style::Man,Style::Woman}){
        int baseCount=0;
        const auto body=BuildUnderlayer(style,&baseCount);
        for(const auto& set:Appearance::collection)for(bool detailed:{true,false}){
            Appearance::Look look;
            set.Wear(look);
            const auto model=BuildUnderlayer(style,nullptr,look,detailed);
            const auto detail=Wardrobe(detailed,style,look);
            Require(!model.indices.empty(),"Missing civilian wardrobe model");
            float sole[2]={2,2},toe[2]={2,2},heel[2]={2,2},arch[2]={2,2};
            for(const auto* piece:{&model,&detail}){
                Require(piece->indices.size()%3==0,"Incomplete clothing triangle");
                for(auto index:piece->indices){
                    const auto& v=piece->vertices.at(index);
                    Require(finite(v.position) && finite(v.color) && finite(v.normal) &&
                            v.joint>=0 && v.joint<JointCount,"Invalid garment vertex or attachment");
                    if(v.joint==BootX || v.joint==BootNegX){
                        const int foot=int(v.joint)==BootNegX;
                        const auto p=v.position;
                        sole[foot]=std::min(sole[foot],p.y);
                        if(p.z>.07f)toe[foot]=std::min(toe[foot],p.y);
                        if(p.z<-.025f)heel[foot]=std::min(heel[foot],p.y);
                        if(std::abs(p.z)<.02f)arch[foot]=std::min(arch[foot],p.y);
                    }
                }
            }
            for(float y:sole)Require(std::abs(y)<.012f,"Footwear no longer rests on the floor");
            if(look[Appearance::Footwear])for(int i=0;i<2;++i)
                Require(toe[i]<.006f && heel[i]<.006f && arch[i]>.025f && arch[i]<.17f,
                        "Heels lost their arch or a ground contact");
        }
        for(auto child:{Style::Boy,Style::Girl}){
            Appearance::Look look;Appearance::collection[0].Wear(look);
            Require(BuildUnderlayer(child,nullptr,look).indices.empty() &&
                    Wardrobe(true,child,look).indices.empty(),"Adult garments leaked to a child model");
        }
        Require(baseCount>0 && baseCount%3==0 && size_t(baseCount)<=body.indices.size() &&
                (style==Style::Woman)==(size_t(baseCount)<body.indices.size()),"Invalid hairstyle range");
        for(size_t i=baseCount;i<body.indices.size();++i)
            Require(body.vertices.at(body.indices[i]).joint==Head,"Non-hair mesh hidden when replacing bun");
        Require(!body.indices.empty() && body.indices.size()%3==0,"Incomplete changing pod model");
        std::array<bool,JointCount> present{};
        float floor=2,top=0;
        float shoulder=0,span=0,fingers=2,chin=2;
        float neckWidth=0,chinFront=0,lipFront=0;
        for(unsigned index:body.indices){
            Require(index<body.vertices.size(),"Changing pod index out of range");
            const auto& v=body.vertices[index];
            Require(finite(v.position) && finite(v.color) && std::abs(glm::length(v.normal)-1.f)<.001f,
                    "Invalid changing pod vertex");
            Require(v.joint>=0 && v.joint<JointCount && v.joint==int(v.joint),"Invalid base layer joint");
            present[int(v.joint)]=true;
            floor=std::min(v.position.y,floor);
            top=std::max(v.position.y,top);
            const auto p=v.position;
            if(int(v.joint)==ArmX || int(v.joint)==ArmNegX){
                // A misplaced flat wrist cap can look fine at rest, then
                // separate from the sleeve as soon as the elbow bends.
                Require(p.y>1.10f,"Civilian cuff bound to upper arm");
                shoulder=std::max(shoulder,p.y);
                if(p.y>1.39f)span=std::max(span,2.f*std::abs(p.x));
            }
            if(int(v.joint)==ForearmX || int(v.joint)==ForearmNegX){
                Require(p.y<1.24f,"Civilian upper sleeve bound to forearm");
                fingers=std::min(fingers,p.y);
            }
            if(int(v.joint)==Head && p.z>.077f)chin=std::min(chin,p.y);
            if(style==Style::Woman && int(v.joint)==Head && v.material==27.f){
                if(p.y>1.613f && p.y<1.635f)neckWidth=std::max(neckWidth,2.f*std::abs(p.x));
                if(p.y>1.641f && p.y<1.664f)chinFront=std::max(chinFront,p.z);
                if(p.y>1.678f && p.y<1.690f)lipFront=std::max(lipFront,p.z);
            }
        }
        for(bool visible:present)Require(visible,"Changing pod model missing a joint");
        Require(std::abs(floor)<.001f && top>1.8f && top<1.94f,"Changing pod model out of scale");
        Require(shoulder/top>.79f && shoulder/top<.85f && span>.42f && span<.53f &&
                fingers/top>.37f && fingers/top<.42f && top-chin>.222f && top-chin<.25f,
                "Adult model landmarks out of proportion");
        if(style==Style::Woman){
            Require(neckWidth>.068f && neckWidth<.094f,"Invalid neck width above collar");
            Require(lipFront-chinFront>.004f && lipFront-chinFront<.019f,"Invalid chin projection");
            // The short roots at the nape are below the long-hair cutoff.
            // They must stay attached to the head when loose ends settle
            // on the shoulders, even after switching to the distant mesh.
            Appearance::Look casual;
            casual[Appearance::Mode]=1;
            SuitPhysics::Pose tilted;
            tilted.fill(glm::mat4(1));
            const glm::vec3 pivot(0,1.59f,0);
            tilted[Head]=glm::translate(glm::rotate(glm::translate(tilted[Head],pivot),
                               -.8f,glm::vec3(0,1,0)),-pivot);
            const Appearance::HairAnchor anchor(tilted);
            for(bool detailed:{false,true}){
                const auto braided=Appearance::Dressed(detailed,style,3,casual);
                unsigned roots=0;
                for(auto index:braided.indices){
                    auto v=braided.vertices[index];
                    const auto p=v.position;
                    if(int(v.material)!=8 || std::abs(p.x)>.032f || p.z>-.05f ||
                       p.y>=Appearance::HairAnchor::root)continue;
                    anchor.Apply(v);
                    Require(v.position==p,"Shoulder motion detached the fitted hairline");
                    ++roots;
                }
                Require(roots>0,"No fitted hairline at the nape");
            }
        }
        checkEyes(body);
        for(int face=0;face<FacePresets::count;++face){
            Appearance::Look look;
            Appearance::collection[2].Wear(look);
            FacePresets::Apply(look,face);
            look[Appearance::FacialHair]=std::uint8_t(face%6);
            look[Appearance::Scars]=std::uint8_t(face%5);
            look[Appearance::Blemishes]=std::uint8_t((face+2)%5);
            const auto clear=BuildUnderlayer(style,nullptr,look);
            checkEyes(clear);
            const auto bruised=BuildUnderlayer(style,nullptr,look.Worn(0,0,{100,63,63,63}));
            Require(clear.vertices.size()==bruised.vertices.size(),"Bruising changed body topology");
            int headMarks=0,bodyMarks=0;
            for(size_t i=0;i<clear.vertices.size();++i){
                const auto& a=clear.vertices[i];const auto& b=bruised.vertices[i];
                Require(finite(b.position) && finite(b.normal) && finite(b.color),"Invalid facial detail vertex");
                if(a.color!=b.color)(a.joint==Head?headMarks:bodyMarks)++;
            }
            Require(headMarks>0 && bodyMarks>0,"Damage did not reach exposed skin");
        }
        for(int inches:{59,71,83}){
            Appearance::Look look;
            look[Appearance::Height]=Appearance::HeightSetting(inches);
            SuitPhysics::Pose test{};
            test.fill(glm::mat4(1));
            const glm::vec3 pivot(0,-.91f,0);
            SuitPhysics::SizePose(test,style,pivot,look);
            Require(glm::distance(CabinMotion::Point(test[BootX],pivot),pivot)<.0001f &&
                    std::abs(glm::length(glm::vec3(test[Head][1]))-inches/71.f)<.0001f,
                    "Height adjustment moved the feet or lost the head scale");
        }
        // Exercise the actual clothing fit as well as the undressed bind mesh.
        // Hair, hats and loose braids must not change the height measurement.
        Appearance::Look everyday;
        everyday[Appearance::Mode]=1;
        const auto fitted=BuildUnderlayer(style,nullptr,everyday);
        checkEyes(fitted);
        float crown=0,jaw=2,breadth=0;
        for(const auto& v:fitted.vertices)if(int(v.joint)==Head && v.material==27.f){
            const auto p=v.position;
            crown=std::max(crown,p.y);
            if(p.z>.083f)jaw=std::min(jaw,p.y);
            if(p.y>1.70f && p.y<1.79f)breadth=std::max(breadth,2.f*std::abs(p.x));
        }
        const float heads=crown/(crown-jaw);
        Require(heads>7.2f && heads<8.05f && breadth>.15f && breadth<.20f,
                "Civilian head no longer fits the adult silhouette");
        const glm::vec3 collar(.065f,1.55f,.04f);
        Require(CasualHeadPoint(collar)==collar,"Head fit pulled the neckline away from the shirt");
        // Exercise the same seam transforms as the editor and both
        // renderers. A skewed shoulder frame must not alter gaze or pull
        // the clavicles away from the garment.
        for(float turn:{-1.33f,0.f,1.33f})for(float nod:{-.85f,0.f,.95f}){
            SuitPhysics::Pose bones;
            const auto root=glm::rotate(glm::mat4(1),.41f,glm::vec3(0,0,1));
            bones.fill(root);
            const glm::vec3 neck(0,1.59f,0),elbow(.34f,1.16f,0);
            auto head=glm::rotate(glm::translate(root,neck),turn,glm::vec3(0,1,0));
            bones[Head]=glm::translate(glm::rotate(head,nod,glm::vec3(1,0,0)),-neck);
            bones[ForearmX]=glm::translate(glm::rotate(glm::translate(root,elbow),-1.14f,glm::vec3(1,0,0)),-elbow);
            const auto posed=Appearance::CasualPose(bones,style==Style::Woman);
            const Appearance::NeckRig rig(posed);
            const Appearance::HairAnchor locks(posed);
            for(const auto p:{glm::vec3(.05f,1.754f,-.05f),glm::vec3(.08f,Appearance::HairAnchor::anchored,.144f)}){
                Vertex v{p,{0,0,1},{1,1,1},float(Head),8.f};
                locks.Apply(v);
                const auto anchor=p.y>1.7f?Head:Body;
                Require(glm::distance(posed[Head]*glm::vec4(v.position,1),posed[anchor]*glm::vec4(p,1))<1.e-5f &&
                        std::abs(glm::length(v.normal)-1.f)<1.e-5f,"Long hair lost its head or shoulder anchor");
            }
            Vertex wisp{{.08f,1.468f,.144f},{0,0,1},{1,1,1},float(Head),8.f};
            const auto contact=posed[Body]*glm::vec4(wisp.position,1);
            locks.Apply(wisp);
            Require(glm::distance(posed[Head]*glm::vec4(wisp.position,1),contact)<.022f,
                    "Loose braid end swung through the shoulder");
            auto point=[&](glm::vec3 p,Joint joint){
                const Vertex v{p,{0,0,1},{1,1,1},float(joint),27.f};
                const auto m=rig(v);
                Require(std::abs(glm::determinant(glm::mat3(m))-1.f)<.002f,"Civilian joint collapsed");
                return glm::vec3(m*glm::vec4(p,1));
            };
            const glm::vec3 collar(0,1.546f,.069f),chin(0,1.615f,.087f);
            Require(glm::distance(point(collar,Head),glm::vec3(root*glm::vec4(collar,1)))<1.e-5f &&
                    glm::distance(point(chin,Head),glm::vec3(posed[Head]*glm::vec4(chin,1)))<1.e-5f &&
                    posed[Head][2]==bones[Head][2],"Neck detached at the collar or moved the jaw independently");
            glm::vec3 prev=point(collar,Head);
            for(int k=1;k<=150;++k){
                const auto next=point(glm::mix(collar,chin,k/150.f),Head);
                Require(glm::distance(prev,next)<.002f,"Stepped neck skinning");
                prev=next;
            }
            const glm::vec3 pivot(style==Style::Woman?.209f:.222f,1.17f,-.034f);
            Require(glm::distance(point(pivot,ForearmX),glm::vec3(root*glm::vec4(pivot,1)))<1.e-5f,
                    "Elbow blending moved the hinge");
            // A close pair either side of a lookup interval must stay
            // neighbours as the sleeve bends around the outside of the arm.
            const auto sleeve=pivot+glm::vec3(0,-.068f/32.f,-.044f);
            const glm::vec3 dy(0,.00005f,0);
            Require(glm::distance(point(sleeve-dy,ForearmX),point(sleeve+dy,ForearmX))<.00025f,
                    "Visible step in the bent sleeve");
        }
        SuitPhysics::Pose stride;
        stride.fill(glm::mat4(1));
        stride[ThighX]=glm::rotate(stride[ThighX],-.85f,glm::vec3(1,0,0));
        const Appearance::Drape cloth(stride);
        const Appearance::Drape gust(stride,{14,0},.75f);
        const glm::vec3 freeHem(.26f,.6f,-.012f),belt(.2f,.95f,0);
        Require(gust.ClothPoint(freeHem).x>cloth.ClothPoint(freeHem).x+.008f &&
                glm::distance(gust.ClothPoint(belt),cloth.ClothPoint(belt))<1e-5f,
                "Wind must move a free hem while keeping the belt fixed");
        const glm::vec3 p(.05f,.72f,.18f),dy(0,.001f,0);
        const Vertex hem{p,{0,0,1},{1,1,1},float(Body),float(Fabric)+.25f};
        const auto m=cloth(hem);
        const auto along=glm::normalize(cloth.ClothPoint(p+dy)-cloth.ClothPoint(p-dy));
        Require(glm::distance(glm::vec3(m*glm::vec4(p,1)),cloth.ClothPoint(p))<1.e-5f &&
                std::abs(glm::dot(along,glm::mat3(m)*hem.normal))<.012f,
                "Cloth shading detached from the moving hem");
        checkEyes(Wearable(true,style,Part::UnderHelmet));
        for(unsigned cut=0;cut<CrewStyles::Count;++cut){
            Appearance::Look outfit;
            outfit[Appearance::Mode]=1;
            outfit[Appearance::Top]=2;
            outfit[Appearance::Bottom]=cut%2?5:2;
            const auto distant=Appearance::Dressed(false,style,cut,outfit);
            Require(!distant.indices.empty() && distant.indices.size()<=12000u*3,
                    "Distant civilian mesh omitted or exceeded the near suit budget");
            for(auto i:distant.indices){
                const auto& v=distant.vertices.at(i);
                Require(finite(v.position) && finite(v.normal) && finite(v.color),
                        "Invalid distant civilian clothing or hair");
            }
        }
        for(bool detail:{false,true}){
            const auto stowed=Wearable(detail,style,Part::RaisedVisor);
            Require(!stowed.indices.empty() && stowed.indices.size()%3==0,"Missing raised visor");
            for(const auto i:stowed.indices){
                const auto& v=stowed.vertices.at(i);
                Require(v.joint==float(Head) && finite(v.position) && finite(v.normal) && v.material!=29.f,
                        "Invalid stowed visor geometry or active lens");
                Require(std::abs(v.position.x)>.115f || v.position.y>1.842f || v.position.z<0.f,
                        "Raised visor covers the face");
            }
        }
    }
    for(unsigned id=1;id<=Hybrid::speciesCount;++id){
        Hybrid::Companion pod;
        pod.Start(id,10);
        Require(!pod.Advance(69.99,100) && !pod.Riding(),"Companion hatched early");
        Require(pod.Advance(70,100) && pod.Riding()==id,"Wrong hatchling");
        Require(!pod.Advance(71,1000) && !pod.Advance(72,0) && pod.age==900,"Clock reset lost growth");
        Require(pod.Advance(73,900) && pod.Riding()==id+Hybrid::speciesCount &&
                !pod.Advance(74,901),"Wrong adult or repeated maturity event");
        for(bool adult:{false,true})for(bool detail:{false,true}){
            std::vector<Vertex> vertices;
            Fleet::Builder builder{vertices,detail};
            HybridMesh::Build(builder,id-1,adult);
            Require(!vertices.empty() && vertices.size()%3==0,"Incomplete companion mesh");
            for(const auto& v:vertices)
                Require(finite(v.position) && finite(v.normal) && finite(v.color),"Invalid companion vertex");
        }
    }
    for(auto style:{Style::Man,Style::Woman,Style::Boy,Style::Girl,Style::Aurora}){
        for(bool detail:{false,true}){
            auto suit=Build(detail,style);
            Require(!suit.indices.empty() && suit.indices.size()%3==0,"Incomplete crew mesh");
            Require(suit.indices.size()<=12000u*3,"Player triangle budget exceeded");
            for(auto i:suit.indices)
                Require(i<suit.vertices.size() && finite(suit.vertices[i].position) &&
                        finite(suit.vertices[i].normal),"Invalid crew vertex");
            for(int bike:{2,3})for(float side:{-1.f,1.f}){
                glm::vec3 motion(0,side,0);
                const auto advance=[&](int frames,float speed,bool grounded=true){
                    for(int k=0;k<frames;++k)VehicleRider::Advance(motion,1.f/60,speed,grounded);
                    return VehicleRider::Sample(bike,motion,style);
                };
                Require(advance(30,0).folded==0,"Stand folded before the rider stepped up");
                const auto idle=advance(60,0);
                Require(idle.folded==1 && motion.y==side*.5f,"Rider did not balance at rest");
                const auto boot=side>0?BootX:BootNegX;
                float low=10;
                for(const auto& v:suit.vertices)if(v.joint==float(boot)){
                    const auto p=idle.pelvis+glm::vec3(idle.bones[boot]*glm::vec4(v.position,1));
                    low=std::min(low,(idle.chassis*glm::vec4(p,1)).y);
                }
                Require(std::abs(low-idle.extension)<.005f,"Support boot missed the ground");
                const auto riding=advance(30,4);
                Require(riding.folded==1 && riding.extension==0 && motion.y==side,"Boot failed to retract");
                for(float sign:{-1.f,1.f}){
                    const glm::vec4 ankle(sign*.145f,.13f,0,1);
                    const auto p=riding.pelvis+glm::vec3(riding.bones[sign>0?BootX:BootNegX]*ankle);
                    const auto peg=Scale(style)<1?VehicleSeats::JuniorAnkle(bike,sign):VehicleSeats::Ankle(bike,sign);
                    Require(glm::distance(p,peg)<.001f,"Cruising boot missed its peg");
                }
                advance(30,0);
                Require(motion.y==side*.5f,"Support boot stayed on peg after braking");
                advance(30,0,false);
                Require(motion.y==side,"Support boot extended in the air");
            }
        }
        SuitPhysics::Pose pose;
        pose.fill(glm::mat4(1));
        const glm::vec3 floor(0,-.91f,0);
        SuitPhysics::SizePose(pose,style,floor);
        Require(glm::distance(glm::vec3(pose[BootX]*glm::vec4(floor,1)),floor)<1e-5f &&
                std::abs(pose[Head][1][1]-Scale(style))<1e-5f,"Suit lost its ground anchor");
    }
    for(int model=0;model<int(std::size(VehicleSeats::stations));++model)
        for(float side:{-1.f,1.f})for(int step=0;step<=100;++step){
            const auto rider=VehicleRider::Sample(model,{step*.01f,side,side});
            Require(finite(rider.pelvis),"Invalid rider position");
            if(step==100)Require(glm::distance(rider.pelvis,VehicleSeats::Pelvis(model))<1e-5f,
                                 "Rider missed the saddle");
            for(const auto& m:rider.bones)
                Require(finite(m[3]) && std::abs(glm::determinant(m)-1.f)<.001f,"Invalid rider joint");
        }
}
void CheckLiveApproach(StarSystem& solar){
    glm::vec3 front{},up{};
    for(int i:{2,13}){
        const double radius=solar.Planets()[i].radiusEarth*Astronomy::earthRadiusAu;
        solar.SelectPlanet(i);
        glm::dvec3 offset(0,0,5*radius);
        solar.camera=solar.Position(i,0)+solar.WeatherFrame(i,0)*offset;
        front=-glm::vec3(solar.WeatherFrame(i,0)[2]);up=glm::vec3(solar.WeatherFrame(i,0)[1]);
        Require(solar.FollowArrival(i,0) && solar.IsRotationFollowing(),"G arrival missed rotation follow");
        for(double now:{1.,1001.,86400.,85000.}){
            solar.Update(now,front,up);
            const auto inverse=glm::transpose(solar.WeatherFrame(i,now));
            Require(glm::length(inverse*(solar.camera-solar.Position(i,now))-offset)*Astronomy::metresPerAu<.01,
                    "Free camera slipped off moving landing site");
            Require(glm::length(inverse*glm::dvec3(front)+glm::dvec3(0,0,1))<1e-5 &&
                    glm::length(inverse*glm::dvec3(up)-glm::dvec3(0,1,0))<1e-5,
                    "Approach did not carry camera orientation");
            // Descend manually, then let the shared clock advance again.
            offset.z=radius+50/Astronomy::metresPerAu;
            solar.camera=solar.Position(i,now)+solar.WeatherFrame(i,now)*offset;
        }
        solar.ToggleRotationFollow(85000.);
        const auto released=solar.camera;
        solar.Update(85001.,front,up);
        Require(!solar.IsFollowing() && solar.camera==released,"Released G lock moved camera");
    }
    solar.SelectPlanet(4);
    Require(!solar.FollowArrival(4,0),"Gas giant captured landing camera");
    solar.ClearSelection();
    Require(!solar.FollowArrival(2,0),"Cleared selection captured landing camera");
    std::cout<<"Live landing: rotating Earth and Moon, descent, clock corrections and release passed\n";
}
void CheckLoungeGames(){
    using namespace Lounge;
    Require(Hand{{12,9},2}.Natural() && Hand{{12,25,8},3}.Sum()==12,"Blackjack soft aces");
    Require(Hand{{12,0,1,2,3},5}.Score()==(8u<<20)+5 &&
            Hand{{0,13,26,1,14},5}.Score()>Hand{{1,3,5,8,9},5}.Score(),"Draw poker ranking");
    Economy::Wallet a{},b{100};
    Accounts accounts{&a,&b};
    std::mt19937 rng(42);
    Table t;
    t.Reset(5,7,poker);
    auto act=[&](unsigned id,Move move,unsigned discard=0){
        return t.Act(id,{5,7,t.game.station,1,t.game.round,move,discard},1,accounts,rng);
    };
    Require(act(0,Move::Join)==Result::Funds,"Unfunded poker entry");
    a.credits=100;
    Require(act(0,Move::Join)==Result::Ok && act(0,Move::Deal)==Result::NeedTwo &&
            act(1,Move::Join)==Result::Ok && act(0,Move::Deal)==Result::Ok,"Shared poker deal");
    Require(a.credits==90 && b.credits==90 && t.For(0,1).hands[1].count==0 &&
            act(0,Move::Draw,15)==Result::Unavailable && act(0,Move::Draw,7)==Result::Ok,
            "Poker privacy, ante or discard limit");
    t.Update(47,3,accounts);
    Require(t.game.Finished() && t.For(0,47).hands[1].count==5 && a.credits+b.credits==200,
            "Poker timeout did not settle the pot");
    t.Reset(5,7,2);
    auto balance=a.credits;
    Require(act(0,Move::FreeSpin)==Result::Ok && a.credits==balance &&
            act(0,Move::Spin)==Result::Wait && Table::Multiplier({5,5,5})==36,"Slot practice and spin lock");
    for(int i=0;i<4;++i){
        const auto& s=GrandDeck::stations[i];
        glm::vec3 p(s.x,GrandDeck::floor+.88f,GrandDeck::origin+s.z+s.hz+.58f);
        Require(GrandDeck::Station(p)==i && GrandDeck::CanStand({p.x,p.z}),"Game station is inaccessible");
    }
}
void CheckCabinClearance(){
    ExplorerCabin c;
    c.walking=true;
    c.feet={0,-1.5f};
    for(float side:{-1.f,1.f}){
        Require(c.CanStand({side*.98f,-1.5f}) && !c.CanStand({side*1.06f,-1.5f}),
                "Cabin handles do not clear the suit");
    }
    Require(!c.CanStand({-.94f,-3.84f}) && c.CanStand({.94f,-3.84f}),
            "Refreshment shelf clearance should be restricted to the port side");
    c.chairs=true;
    for(int i=0;i<PassengerSeats::count;++i){
        const auto seat=PassengerSeats::Origin(i);
        const float side=PassengerSeats::Side(i);
        Require(c.CanStand({.30f*side,seat.z}) && !c.CanStand({.39f*side,seat.z}),
                "Passenger seat pans must clear the centre aisle");
    }
    c.chairs=false;
    for(unsigned tier:{1u,2u}){
        c.luxury=tier;
        Require(c.CanStand({2.71f,2.f}) && !c.CanStand({2.71f,2.15f}) &&
                c.CanStand({-1.f,LuxuryMesh::berthZ}) && !c.CanStand({-1.10f,LuxuryMesh::berthZ}),
                "Luxury tray and berth must be reachable without walking through them");
    }
    c.luxury=0;
    c.carrier=true;
    c.feet={0,-8};
    for(float side:{-1.f,1.f})
        Require(c.CanStand({side*1.28f,-8}) && !c.CanStand({side*1.36f,-8}),
                "Cargo passage handrail intersects suit");
}
void CheckYachtFridges(){
    using Action=ExplorerInteraction::Action;
    ExplorerCabin c;
    c.carrier=c.grand=c.sky=c.upper=c.walking=true;
    c.StandOn(GrandDeck::floor);
    ExplorerInteraction menu;
    for(int index=0;index<2;++index){
        c.feet={GrandDeck::fridgeX[index],GrandDeck::origin-6.35f};
        Require(c.CanStand(c.feet) && c.Fridge()==index && !c.CanStand(c.feet-glm::vec2(0,.6f)),
                "Fridge aisle or counter clearance");
        c.fridges=0;
        menu.Layout(c,true,false,false,false,{0,0,-1},68,{1600,900});
        Require(menu.count==1 && menu.targets[0].action==Action::Fridge,"Closed fridge offered a serving");
        c.fridges=std::uint8_t(1u<<index);
        menu.Layout(c,true,false,false,false,{0,0,-1},68,{1600,900});
        Require(menu.count==4 && menu.targets[1].action==Action::TakeUpper && menu.targets[3].action==Action::TakeLower,
                "Fridge shelf controls missing");
        auto opening=GrandDeck::FridgeTravel({},c.fridges,.31f);
        Require(std::abs(opening[index]-.5f)<.001f && opening[1-index]==0 &&
                GrandDeck::FridgeTravel(opening,0,.31f)==glm::vec2(0),"Fridge doors did not reverse independently");
        c.feet.y+=1.2f;
        Require(c.Fridge()<0,"Reached the fridge through the island");
    }
}
void CheckPromenade(){
    using namespace Wayfarer::Promenade;
    {
        Disco::Mix mix;
        Require(mix.Valid() && !mix.Command(0) && !mix.Command(5) && !mix.Command(7),
                "Invalid control started an empty DJ queue");
        for(int track:{2,1,4,3,4,3,2,1})
            Require(mix.Command(track) && mix.Valid(),"DJ queue rejected a valid request");
        Require(mix.Count()==8 && !mix.Command(1) && mix.Track()==2,"Full DJ queue lost its current track");
        mix.Advance(Disco::Duration(2)+Disco::Duration(1)+.5f);
        Require(mix.Track()==4 && mix.Count()==6 && std::abs(mix.elapsed-.5f)<.001f,
                "DJ queue lost playback time across track boundaries");
        Require(mix.Command(5) && mix.Track()==3 && mix.elapsed==0 && mix.Command(6) &&
                mix.Valid() && mix.Count()==0,"DJ skip and clear did not reset playback");
        mix.Command(3);
        mix.Advance(Disco::Duration(3));
        Require(mix.Valid() && !mix.Track(),"Music continued after the queue ended");
    }
    ExplorerCabin c;
    c.walking=c.carrier=c.upper=true;
    c.feet={0,-2.5f};
    c.StandOn(c.upperDeck);
    Require(!c.CanStand({0,gateZ}) && !c.CanStand({0,fore}),"Ordinary Wayfarer gained a phantom bow");
    Require(c.CanStand({0,7.1f}) && c.CanStand({7.97f,-5.15f}) && !c.CanStand({6.f,7.f}),
            "Wayfarer observation deck lost its side aisle or curved window clearance");
    c.grand=true;
    for(int i=PassengerSeats::firstPromenade;i<PassengerSeats::endPromenade;++i){
        const auto seat=PassengerSeats::Pelvis(i,true),stand=PassengerSeats::Stand(i,true);
        Require(c.CanStand({stand.x,stand.z}) && glm::distance(stand,seat)<PassengerSeats::Reach(true),
                "Solstice promenade seat has a blocked exit or is out of reach");
        for(int j=PassengerSeats::firstPromenade;j<i;++j)
            Require(glm::distance(seat,PassengerSeats::Pelvis(j,true))>1.f,"Overlapping Solstice promenade seats");
    }
    for(float s:{-1.f,1.f}){
        Require(c.CanStand({s*2.1f,gateZ}) && c.CanStand({s*10.6f,Centre(1)}) &&
                !c.CanStand({s*11.1f,Centre(1)}),"Yacht promenade expansion lost walking space or glazing");
        Require(GrandDeck::CanStand({s*10.7f,GrandDeck::origin+14.f}) &&
                !GrandDeck::CanStand({s*10.7f,GrandDeck::origin+20.f}),"Panoramic bridge profile");
        Require(c.CanStand({s*1.24f,gateZ}) && !c.CanStand({s*2.3f,gateZ}) &&
                !c.CanStand({s*5.f,neck}) && !c.CanStand({s*6.9f,bow-2.f}),"Yacht promenade glazing");
        for(int i=0;i<bays;++i){
            const float z=Centre(i);
            Require(!c.CanStand({s*seatX,z}) && !c.CanStand({s*seatX,z-1.65f}) &&
                    !c.CanStand({s*potX,z}) && c.CanStand({s*5.41f,z}) && c.CanStand({s*9.6f,z}),
                    "Promenade bay furnishings or side aisle");
        }
        for(float z:{31.f,59.f,91.f}){
            const bool desk=s>0 && z==31.f;
            for(int j=0;j<=(desk?26:95);++j)
                Require(c.CanStand({s*.1f*j,z}),"Cross aisle between promenade tables blocked");
            if(desk)Require(!c.CanStand({reception.x,z}) && c.CanStand({4.7f,z}),
                            "Reception counter footprint or staff access mismatch");
        }
        for(int j=0;j<=48;++j)
            Require(c.CanStand({s*.1f*j,21.55f}),"Engineering doorway obstructed");
        Require(!c.CanStand({s*3.12f,19.7f}) && !c.CanStand({s*6.1f,24.32f}),
                "Engineering partition or end wall allows walk-through");
        Require(!c.CanStand({s*Wayfarer::Club::console.x,Wayfarer::Club::center.y}) &&
                !c.CanStand({s*Wayfarer::Club::speaker.x,Wayfarer::Club::speaker.z}),
                "DJ booth, bar or speaker collision missing");
    }
    Require(c.CanStand({4.7f,20.3f}) && !c.CanStand(Wayfarer::Engineering::core) &&
            c.CanStand({-6.76f,22.1f}) && c.CanStand({-6.4f,20.75f}) &&
            !c.CanStand({-6.6f,19.24f}) && !c.CanStand({-8.06f,22.02f}),
            "Port drive and starboard workshop must have distinct floor plans");
    for(const auto& room:Wayfarer::Suites::rooms){
        const auto bed=room.center();
        const float door=room.aft+room.entry();
        for(int j=0;j<=80;++j){
            const float t=j/80.f;
            Require(c.CanStand({bed.x*t,door}) && c.CanStand({bed.x,glm::mix(door,bed.y+2.05f,t)}),
                    "Suite entrance or bed approach blocked");
        }
        Require(!c.CanStand(bed) && !c.CanStand({room.side*room.locker().x,room.aft+room.locker().z}) &&
                !c.CanStand({room.side*room.desk().x,room.aft+room.desk().z}),
                "Suite furniture missing collision");
        for(int slot:{0,1}){
            auto sleeper=c;
            const auto rig=CabinMotion::ArmRig::Woman;
            sleeper.feet={bed.x+(slot?-1.f:1.f)*Wayfarer::Rooms::pillowSide,bed.y+2.05f};
            sleeper.StandOn(c.upperDeck);
            const auto start=sleeper.Pelvis();
            const glm::vec3 target(bed.x,c.upperDeck,bed.y);
            Require(sleeper.CanStand(sleeper.feet) && sleeper.BedCenter()==target &&
                    sleeper.CanReachAmenity(LuxuryAmenities::bed),"Wrong suite selected for sleep");
            const auto look=glm::normalize(target-sleeper.Eye());
            sleeper.SleepInBed(look,slot,rig);
            sleeper.AnimateCrewTime(sleeper.bedDuration);
            const auto hip=sleeper.Pelvis();
            Require(sleeper.OnBed(hip,1,slot,rig) && !sleeper.OnBed(hip,1,1-slot,rig) &&
                    std::abs(hip.x-start.x)<.01f && std::abs(hip.z-bed.y)<.1f,
                    "Suite sleeper missed their own pillow");
            sleeper.WakeFromBed(look);
            sleeper.AnimateCrewTime(sleeper.bedDuration);
            Require(glm::distance(start,sleeper.Pelvis())<.01f && !sleeper.BedView(),"Suite exit moved the sleeper");
        }
    }
    const auto flat=[](glm::vec2){return 0.f;};
    {
        namespace Water=Wayfarer::Pool;
        auto swimmer=c;
        swimmer.gravity=true;
        for(int j=0;j<=120;++j){
            const glm::vec2 p(Water::x,glm::mix(Water::approach-.1f,Water::z,j/120.f));
            Require(swimmer.CanStand(p),"Promenade pool stairs blocked");
        }
        Require(!swimmer.CanStand({Water::x+Water::rail,Water::landing}) &&
                !swimmer.CanStand({Water::x+Water::halfX,Water::z}) &&
                swimmer.CanStand({-Water::x,Water::z+4.f}),"Pool rail, coping or opposite VIP room mismatch");
        swimmer.feet={Water::x,Water::mouth+2.5f*Water::run};
        swimmer.StandOn(swimmer.Floor(swimmer.feet,0));
        Require(Water::Depth(swimmer.feet)>0 && swimmer.PoolStroke()==0,"Started swimming on the steps");
        swimmer.feet={Water::x,Water::z};
        swimmer.StandOn(swimmer.Floor(swimmer.feet,0));
        swimmer.Walk(1.f/60,{0,1},{0,1},false,9.81f,flat);
        const float surface=c.upperDeck+Water::water;
        Require(swimmer.PoolStroke()>.99f && swimmer.Pelvis().y<surface && swimmer.Eye().y>surface,
                "Swim pose lost the waterline");
        swimmer.sky=true;
        Require(!swimmer.PoolStroke(),"Swim pose leaked onto the bridge deck");
    }
    {
        auto dj=c;
        dj.feet=Wayfarer::Club::booth;
        dj.StandOn(c.upperDeck);
        Require(dj.CanStand(dj.feet) && dj.AtDjBooth(),"Cannot stand at the DJ controls");
        dj.feet.x=-dj.feet.x;
        Require(!dj.AtDjBooth(),"DJ controls reachable across the dance floor");
        dj.feet.x=-3.f;
        Require(dj.CanStand(dj.feet) && dj.BarServing()>=0,"Club bar service unreachable");
    }
    for(int i=0;i<2100 && c.feet.y<bow-1.36f;++i)
        c.Walk(1.f/30,{0,1},{0,1},true,9.81f,flat);
    Require(c.feet.y>bow-1.5f && c.CanStand(c.feet) && c.Eye().y<c.upperCeiling,
            "Cannot walk from crew lift to promenade bow");
    Require(c.ChaseOffset({0,0,-1},c.Eye()).z<.7f,"Chase boom passed through bow window");
    c.gravity=false;
    for(int i=0;i<1200 && c.feet.y>0;++i)c.Float(1.f/30,{0,0,1},{0,0,-1},true);
    Require(c.feet.y<=0 && c.CanStand(c.feet),"Freefall return through promenade arch");
}
void CheckResidenceBeds(){
    using Rig=CabinMotion::ArmRig;
    using Action=ExplorerInteraction::Action;
    using namespace Wayfarer::Rooms;
    const glm::vec2 size(1600,900);
    for(bool grand:{false,true})for(float side:{-1.f,1.f})for(int slot:{0,1}){
        ExplorerCabin c;
        c.walking=c.carrier=c.upper=true;
        c.grand=grand;
        const float x=side*bed.x+(slot?-pillowSide:pillowSide);
        c.feet={x,-14.3f};
        c.StandOn(c.upperDeck);
        const auto aisle=c.Pelvis();
        const glm::vec3 pillow(x,c.upperDeck+.899f,pillowZ);
        Require(!c.CanStand({side*wardrobe.x,wardrobe.z}) &&
                !c.CanStand({side*wardrobe.x,wardrobe.z-.49f}) &&
                c.CanStand({side*wardrobe.x,wardrobe.z-.88f}),
                "Dressing cabinet reach or clearance");
        for(int i=0;i<=32;++i)
            Require(c.CanStand({side*bed.x*i/32.f,-12.8f}),"Residence door or cross aisle obstructed");
        Require(c.CanStand({0,8.95f})==grand && c.CanStand({side*8.94f,-2.f})==grand,
                "Residence envelope does not match the carrier");
        if(grand){
            glm::vec2 start(0,-2.5f);
            for(auto end:{glm::vec2(0,7.4f),glm::vec2(side*8.76f,2.2f),glm::vec2(side*8.76f,-8.82f)}){
                for(int i=0;i<=160;++i)Require(c.CanStand(glm::mix(start,end,float(i)/160)),
                    "Yacht promenade blocked between the lift and the galley");
                start=end;
            }
            Require(!c.CanStand({side*8.76f,-10.125f}) && !c.CanStand({side*8.76f,7.5f}),
                    "Walked through the extended suite wall or curved glazing");
        }
        const auto look=glm::normalize(pillow-c.Eye());
        ExplorerInteraction controls;
        const auto action=[&](){
            controls.Layout(c,true,false,false,false,look,68,size);
            return controls.Quick(size);
        };
        Require(c.CanStand(c.feet) && c.BedPlaces()==2 && action()==Action::Sleep,
                "Residence pillow did not offer sleep");
        c.SleepInBed(look,slot,Rig::Man);
        c.AnimateCrewTime(c.bedDuration);
        const auto hip=c.Pelvis();
        const auto head=hip+CabinMotion::Point(c.WalkingPose(look)[AstronautMesh::Head],{0,1.71f,-.095f});
        Require(glm::distance(head,pillow)<.07f && c.Eye().z<hip.z-.65f &&
                c.InitialCrewLook().z>.8f && action()==Action::Sleep,"Residence bed faces away from its pillow");
        Require(c.OnBed(hip,1,slot,Rig::Man) && !c.OnBed(hip,1,1-slot,Rig::Man) &&
                !c.OnBed(hip,1,2,Rig::Man),"Double bed occupancy leaked across pillows");
        c.WakeFromBed(look);
        c.AnimateCrewTime(c.bedDuration);
        Require(glm::distance(aisle,c.Pelvis())<.001f && !c.BedView(),"Failed to leave residence bed");
        c.feet.x=-c.feet.x;
        Require(!c.OnBed(hip,1,slot,Rig::Man),"Sleeper occupied the opposite cabin");
        if(grand){
            c.sky=true;
            Require(c.BedPlaces()==3 && !c.OnBed(hip,1,slot,Rig::Man),"Sleeper occupied a different deck");
        }
        c.sky=false;
        c.feet={side*1.f,bed.z};
        Require(!c.CanReachAmenity(LuxuryAmenities::bed),"Reached a residence bed through the corridor wall");
    }
}
void CheckCivilianRest(){
    using namespace AstronautMesh;
    using Rig=CabinMotion::ArmRig;
    using CabinMotion::Point;
    const glm::vec3 look(-1,0,0);
    for(bool woman:{false,true})for(bool upper:{false,true})for(int slot=0;slot<LuxuryMesh::berthSpots;++slot){
        const auto rig=woman?Rig::Woman:Rig::Man;
        ExplorerCabin cabin;
        cabin.walking=true;cabin.luxury=1;
        cabin.carrier=cabin.upper=cabin.grand=cabin.sky=upper;
        cabin.suit.style=woman?Style::Woman:Style::Man;
        const auto offset=cabin.BedOffset();
        cabin.feet={offset.x-1.f,offset.z+LuxuryMesh::BerthLane(slot)};
        cabin.StandOn(cabin.LiftFloor());
        const auto stand=cabin.Pelvis();
        Require(cabin.CanReachAmenity(LuxuryAmenities::bed),"Bed unreachable from its aisle");
        cabin.SleepInBed(look,slot,rig);
        Require(cabin.SleepSlot()==0 && glm::distance(stand,cabin.SeatPelvis())<.001f,
                "Crew member fell asleep before reaching the mattress");
        cabin.AnimateCrewTime(cabin.bedDuration);
        Require(!cabin.FreeToFly() && cabin.SleepSlot()==slot+1 && cabin.amenities.Advance(1.f,true,{}),
                "Sleeping civilian detached from the berth");
        const auto hip=cabin.Pelvis()-offset-glm::vec3(LuxuryMesh::berthX,cabin.deck,LuxuryMesh::BerthLane(slot));
        const auto pose=cabin.WalkingPose(look);
        const auto fitted=Appearance::CasualPose(pose,woman);
        const auto back=hip+Point(fitted[Body],{0,.917f,-.143f});
        const auto head=hip+Point(fitted[Head],CasualHeadPoint({0,1.73f,-.088f}));
        Require(std::abs(back.y-.70f)<.018f && std::abs(head.y-(upper?.93f:.89f))<.05f &&
                std::abs(head.x+.72f)<.09f && std::abs(head.z)<.05f,"Civilian missed the quilt or pillow");
        Require(cabin.Eye().y>cabin.Pelvis().y+.24f,"Reclined camera buried in the pillow");
        for(int i=0;i<2;++i){
            const float side=i?-1.f:1.f;
            const auto heel=hip+Point(fitted[BootX+i],{side*.145f,.021f,-.089f});
            const auto palm=Point(fitted[ForearmX+2*i],CabinMotion::BindArm(i,rig).palm);
            Require(std::abs(heel.y-.73f)<.015f && heel.x<LuxuryMesh::berthHalfLength,
                    "Resting civilian shoe missed the runner");
            Require(glm::distance(palm,Point(fitted[Body],{side*.103f,1.12f+.022f*side,.166f}))<.003f,
                    "Sleeping civilian hands missed the abdomen");
        }
        Require(Blink::Motion(.4,1,cabin.SleepSlot()!=0)==glm::vec3(1,0,0),"Sleeping civilian eyes stayed open");
        cabin.WakeFromBed(look);
        Require(cabin.SleepSlot()==0 && cabin.BedView() && cabin.startBones[Head]==pose[Head],
                "Wake animation lost its starting pose");
        cabin.AnimateCrewTime(cabin.bedDuration);
        Require(!cabin.BedView() && cabin.FreeToFly() && glm::distance(stand,cabin.Pelvis())<.001f,
                "Waking civilian did not return to the aisle");
    }
    Require(std::abs(LuxuryAmenities::Berth(0).y-1.13f)<.001f,"Pressure-pack clearance changed");
}
void CheckSharedRest(){
    using namespace AstronautMesh;
    using CabinMotion::Point;
    using Rig=CabinMotion::ArmRig;
    using Bed=LuxuryAmenities::Bed;
    constexpr glm::vec3 pelvis(0,.91f,0);
    // Sample both sides, a two-lane gap, unequal wearers and the taller
    // pressure packs. Bed-space anchors must remain valid when they part.
    for(auto rig:{Rig::Man,Rig::Woman,Rig::Suit})for(auto other:{Rig::Man,Rig::Woman,Rig::Suit})
    for(auto pitch:{.82f,.98f,1.64f})for(float side:{-1.f,1.f}){
        const bool residence=pitch==.98f;
        const auto bed=residence?Bed::Residence:Bed::Yacht;
        const int last=pitch>1?2:1;
        const float scale=residence?.84f:1.f,peer=residence?1.16f:1.f;
        LuxuryAmenities rest{LuxuryAmenities::bed,1.3f,side>0?0:last,rig};
        const auto solo=rest.RestPose(scale,bed);
        const auto eye=rest.RestEye(scale,bed)/scale;
        const glm::vec3 localEye=glm::transpose(glm::mat3(solo[Head]))*(eye-glm::vec3(solo[Head][3]));
        const float lift=LuxuryAmenities::BackClearance(peer,other)-LuxuryAmenities::BackClearance(scale,rig);
        rest.partner={{(peer-scale)*(residence?.82f:.845f),lift,pitch*side},other,peer,0};
        for(int frame=0;frame<=24;++frame){
            rest.partner.weight=frame/24.f;
            const auto pose=rest.RestPose(scale,bed);
            if(!frame)Require(pose==solo,"A zero-weight partner changed the resting pose");
            for(const auto& m:pose){
                const glm::mat3 r(m);
                Require(std::abs(glm::determinant(r)-1.f)<.001f && glm::length(glm::vec3(m[3]))<5.f,
                        "Shared rest produced an invalid or stretched bone");
            }
            Require(glm::distance(rest.RestEye(scale,bed),scale*Point(pose[Head],localEye))<.001f,
                    "Shared rest eye left its head");
            const auto fitted=rig==Rig::Suit?pose:Appearance::CasualPose(pose,rig==Rig::Woman);
            for(int i=0;i<2;++i){
                const int arm=ArmX+2*i,leg=ThighX+2*i;
                const auto bind=CabinMotion::BindArm(i,rig);
                Require(glm::distance(Point(fitted[arm],bind.elbow),Point(fitted[arm+1],bind.elbow))<.001f,
                        "Shared rest separated the forearm from its sleeve");
                const glm::vec3 knee(i?-.145f:.145f,.49f,0),ankle(knee.x,.13f,0);
                Require(glm::distance(Point(pose[leg],knee),Point(pose[leg+1],knee))<.001f &&
                        glm::distance(Point(pose[leg+1],ankle),Point(pose[BootX+i],ankle))<.001f,
                        "Shared rest separated the knee or ankle");
                if(frame!=24)continue;
                const auto palm=Point(fitted[arm+1],bind.palm);
                const float reach=side*(palm.z-Point(pose[Body],pelvis).z);
                if((i?-1.f:1.f)==side){
                    Require(reach>.16f && palm.y>0,"Shared rest upper arm did not reach inward");
                    if(rig!=Rig::Suit && other!=Rig::Suit && !residence)
                        Require(side*palm.z>.5f*pitch+.13f,"Shared rest palm missed the other sleeper");
                }else{
                    Require(side*Point(fitted[arm],bind.elbow).z*scale<.5f*pitch-.04f,
                            "Shared rest lower elbows crossed the bed centre");
                }
            }
            if(frame==24)Require(side*pose[Head][2].z>.64f &&
                std::abs(side*scale*Point(pose[Body],pelvis).z-.5f*pitch)<.38f,
                "Shared sleepers did not turn and move together");
        }
        rest.partner.weight=0;
        Require(rest.RestPose(scale,bed)==solo,"Releasing a partner left a residual pose");
    }
}
void CheckCabinMotion(){
    using namespace AstronautMesh;
    using Rig=CabinMotion::ArmRig;
    for(int chair:{-1,0,1})for(auto rig:{Rig::Suit,Rig::Man,Rig::Woman}){
        ExplorerCabin rider;
        rider.walking=true;
        rider.feet={0,chair<0?PilotSeat::stand:PassengerSeats::Origin(chair).z};
        rider.StandOn(rider.deck);
        const glm::vec3 ahead(0,0,1);
        rider.Transfer(rider.Eye(),ahead,chair<0,false,rig);
        rider.helmSeated=chair<0;
        rider.passenger=chair;
        const auto seated=chair<0?Astronaut::PilotPose({},ahead,1,rig):rider.ChairPose(rig);
        for(int frame=0;frame<=120;++frame){
            auto bones=seated;
            auto pelvis=rider.Pelvis();
            glm::vec3 anchor{};
            rider.AnimateCrew(bones,pelvis,anchor,{},rig);
            for(int i=0;i<2;++i){
                const glm::vec3 ankle(i?-.145f:.145f,.13f,0);
                const auto foot=CabinMotion::Point(bones[BootX+i],ankle);
                Require(glm::distance(foot,CabinMotion::Point(bones[ShinX+2*i],ankle))<.001f,
                        "Seat transfer detached a boot");
                if(frame>=111){
                    auto target=rider.Pelvis()+CabinMotion::Point(seated[BootX+i],ankle);
                    if(chair<0)target=CabinMotion::Point(PilotSeat::Turn(rider.PilotYaw()),target);
                    Require(glm::distance(pelvis+foot,target)<.005f,"Boot slid while settling into seat");
                }
            }
            rider.AnimateCrewTime(rider.TransferDuration()/120);
        }
    }
    ExplorerCabin c;
    c.walking=true;c.feet={0,PilotSeat::stand};c.StandOn(c.deck);
    glm::vec3 look(0,0,1);
    auto pose=c.WalkingPose(look);
    c.gesture.Wrist();c.gesture.Advance(.3f);
    c.gesture.Apply(pose,{},1.f,{0,-.91f,0});
    for(int i=0;i<2;++i){
        glm::vec3 elbow(i?-.34f:.34f,1.16f,0);
        Require(glm::distance(CabinMotion::Point(pose[ArmX+2*i],elbow),
                              CabinMotion::Point(pose[ForearmX+2*i],elbow))<.001f,"Detached suit sleeve");
    }
    Require(c.SitAtHelm(look),"Pilot cannot approach the helm");
    auto previous=c.SeatPelvis();
    for(int i=0;i<=120;++i){
        const auto p=c.SeatPelvis();
        Require(glm::distance(previous,p)<.08f,"Helm transfer skipped a step");
        ShipLifts observed;
        observed.Sample(p,c.LiftSignal());
        Require(std::abs(observed.helmYaw.x-c.PilotYaw())<1.e-5f && observed.helmYaw.y==0,
                "Pilot chair state did not reach the right deck");
        if(i==13 || i==92){
            auto bones=Astronaut::PilotPose({},look);
            glm::vec3 pelvis=c.HelmPelvis(),anchor{};
            c.AnimateCrew(bones,pelvis,anchor,{});
            const auto turn=PilotSeat::Turn(c.PilotYaw());
            for(int hand=0;hand<2;++hand){
                const auto palm=CabinMotion::BindArm(hand,Rig::Suit).palm;
                const auto contact=pelvis+CabinMotion::Point(bones[ForearmX+2*hand],palm);
                const auto grip=CabinMotion::Point(turn,PilotSeat::Hold(hand?-1.f:1.f,i==13));
                Require(glm::distance(contact,grip)<.012f,"Pilot lost contact with rotating chair");
            }
        }
        if(i==60)Require(c.PilotYaw()>1.43f,"Helm did not turn towards the aisle");
        if(p.z>.90f && p.z<1.25f)Require(std::abs(p.x)>.80f,"Pilot crossed through seat back");
        previous=p;
        c.AnimateCrewTime(c.TransferDuration()/120);
    }
    Require(glm::distance(previous,PilotSeat::pelvis)<.001f,"Helm transfer missed cushion");
    // Start from the panel and from both passenger orbit cameras, including
    // a near-180-degree change in aim while the hull is rotating.
    for(int chair:{-1,0,1}){
        ExplorerCabin exit;
        exit.walking=true;
        exit.helmSeated=chair<0;
        exit.passenger=chair;
        exit.feet={0,chair<0?PilotSeat::stand:PassengerSeats::Origin(chair).z};
        const auto view=chair<0?PilotSeat::eye:exit.CrewFraming().pivot+exit.CrewFraming().boom;
        exit.lastView={view,{0,0,-1},55.f};
        exit.Transfer(exit.Eye(),look,chair<0);
        exit.ReleaseControl();
        exit.passenger=-1;
        exit.StandOn(exit.deck);
        const auto goal=exit.Eye()+(chair<0?glm::vec3(0):glm::vec3(0,.1f,-1.5f));
        glm::vec3 lastEye=view,lastStep(0),lastLook(0,0,-1);
        for(int i=0;i<=240;++i){
            auto eye=goal;
            auto gaze=glm::vec3(i%2?1.e-6f:-1.e-6f,0,1);
            float fov=68.f;
            exit.BlendSeat(eye,gaze,&fov);
            const auto step=eye-lastEye;
            Require(glm::distance(step,lastStep)<.0025f && glm::distance(lastLook,gaze)<.025f,
                    "Seat exit camera jerked or reversed turn");
            if(!i)Require(glm::distance(eye,view)<1.e-5f && fov==55.f,"Seat exit lost the rendered camera");
            lastStep=step;lastEye=eye;lastLook=gaze;
            exit.AnimateCrewTime(exit.TransferDuration()/240);
        }
        Require(glm::distance(lastEye,goal)<.001f && glm::length(lastStep)<.001f,
                "Seat exit did not settle into walking view");
    }
    const auto small=Build(true,Style::Boy);
    for(int seat:{0,1}){
        ExplorerCabin child;
        child.passenger=seat;child.suit.style=Style::Boy;
        auto bones=child.ChairPose();
        SuitPhysics::SizePose(bones,child.suit.style,child.ChairAnchor());
        for(const auto& vertex:small.vertices){
            const int joint=int(vertex.joint);
            if(joint!=ShinX && joint!=ShinNegX && joint!=BootX && joint!=BootNegX)continue;
            const auto point=CabinMotion::Point(bones[joint],vertex.position);
            if(point.y<-.19f)Require(glm::dot(point,PassengerSeats::Facing(seat))>.25f,
                                     "Small suit's lower leg crossed the passenger seat frame");
        }
    }
}
void CheckGrassPressure(){
    const glm::dvec3 root(6371000.,0,0);
    const glm::dmat3 frame({0,0,-1},{1,0,0},{0,-1,0});
    GrassPressure field;
    auto sample=[&](double t,double altitude,int planet=3){
        field.Begin(-2,t);
        if(altitude>=0)field.Add(planet,root+frame*glm::dvec3(-.12,altitude,0),frame,{.22,.18,.32});
        field.Prepare(3,root);
        return field.Sample(root,frame,.84,.25);
    };
    Require(sample(0,1.2)==glm::vec2(0) && sample(.1,.15,4)==glm::vec2(0),"Remote or high object bent grass");
    Require(sample(1,.16).x>.99f && sample(1.25,-1).x>.99f,"Contact or recovery hold missing");
    const auto half=sample(2.28,-1).x;
    Require(half>.44f && half<.56f,"Grass did not progressively rebound");
    Require(sample(2.35,.16).x>.99f && sample(2.62,-1).x>.99f,"Renewed contact did not reset recovery");
    Require(sample(4.5,-1)==glm::vec2(0),"Stale grass contact");
    sample(5,.18);
    field.Begin(9,5.1);field.Prepare(3,root);
    Require(field.Sample(root,frame,.84,.25)==glm::vec2(0),"Grass tracks leaked across systems");
}

void CheckHelmTelemetry(){
    using V=glm::dvec3;
    using Frame=glm::dmat3;
    using HelmTelemetry::Sample;
    // Equator at longitude zero. Increasing longitude points towards -Z.
    constexpr V radial(1,0,0),north(0,1,0),east(0,0,-1);
    constexpr double radius=6371000.;
    const auto position=radial*(radius+12.25);
    int bearing=0;
    for(V nose:{north,east,-north,-east}){
        const Frame level(glm::cross(radial,nose),radial,nose);
        const auto data=Sample(position,level,radial*3.+north*4.,radius);
        Require(data.valid && std::abs(data.heading-bearing)<.001 && std::abs(data.pitch)<.001 &&
                glm::distance(data.up,glm::vec2(0,1))<.001f,"Helm cardinal heading or level horizon mismatch");
        Require(data.altitude==12.25f && data.speed==5 && data.climb==3 && data.main==0 && data.lift==0,
                "Helm confused ground motion with nose direction or lost altitude precision");
        bearing+=90;
    }
    const auto bank=Sample(radial*(radius-7.),Frame(radial,east,north),-radial*2.,radius);
    Require(bank.valid && glm::distance(bank.up,glm::vec2(-1,0))<.001f && bank.altitude==-7 && bank.climb==-2,
            "Helm mirrored pilot right or discarded negative altitude and descent");
    const auto nose=glm::normalize(north+radial);
    const auto rising=Sample(position,Frame(-east,glm::cross(nose,-east),nose),{},radius);
    Require(rising.valid && std::abs(rising.pitch-45)<.001 && std::abs(rising.heading)<.001 &&
            glm::distance(rising.up,glm::vec2(0,1))<.001f,"Pitched helm lost its bearing or normalized sky axis");
    for(double sign:{-1.,1.}){
        const auto vertical=Sample(position,Frame(-east,-sign*north,sign*radial),{},radius);
        Require(vertical.valid && vertical.heading<0 && std::abs(vertical.pitch-sign*90)<.001 &&
                vertical.up==glm::vec2(0,1),"Vertical helm invented a bearing or produced an invalid horizon");
        const auto pole=Sample(sign*radius*north,Frame(sign*east,sign*north,radial),{},radius);
        Require(pole.valid && pole.heading<0 && pole.up==glm::vec2(0,1),"Polar helm lost the sky or invented north");
    }
    Require(!Sample({},Frame(1),{},radius).valid && !Sample(position,Frame(1),{},0).valid &&
            !Sample(position,Frame(0),{},radius).valid &&
            !Sample(position,Frame(1),V(std::numeric_limits<double>::infinity()),radius).valid,
            "Helm accepted a missing planet, degenerate frame or invalid velocity");
    std::vector<AstronautMesh::Vertex> face;
    for(int roll=0;roll<360;roll+=15)for(float pitch:{-90.f,-28.f,0.f,19.f,90.f}){
        auto data=Sample(position,Frame(glm::cross(radial,north),radial,north),north*7241.,radius);
        const float angle=glm::radians(float(roll));
        data.up={std::sin(angle),std::cos(angle)};
        data.pitch=pitch;data.heading=float(roll);
        data.altitude=roll%2?-1037.f:1.3e7f;
        data.climb=-1276;data.main=roll/360.f;data.lift=1-data.main;
        face.clear();
        HelmDisplay::Append(face,data);
        bool visible[3]{};
        for(const auto& v:face){
            const int panel=v.position.x<-.31f?-1:v.position.x>.31f?1:0;
            const glm::vec2 point(v.position.x-panel*.625f,v.position.y-.216f);
            const float depth=PilotSeat::Screen(panel,point).z-v.position.z;
            Require(std::abs(point.x)<.2421f && std::abs(point.y)<.1081f && depth>.003f && depth<.012f,
                    "Helm symbology escaped its screen or clipped through the glass");
            visible[panel+1]=true;
        }
        Require(visible[0] && visible[1] && visible[2],"One helm display is missing");
    }
}
void CheckExplorerFlight(){
    CheckHelmTelemetry();
    CheckGrassPressure();
    CheckCabinClearance();
    CheckYachtFridges();
    CheckResidenceBeds();
    CheckPromenade();
    CheckCivilianRest();
    CheckSharedRest();
    CheckCabinMotion();
    CheckLoungeGames();
    ExplorerCabin cabin;
    cabin.walking=true;
    using Action=ExplorerInteraction::Action;
    ExplorerInteraction controls;
    const glm::vec2 screen(1600,900);
    auto target=[&](glm::vec3 look){
        controls.Layout(cabin,true,false,false,false,look,68,screen);
        return controls.Quick(screen);
    };
    Require(target({0,0,1})==Action::Hatch && controls.count==2 &&
            controls.targets[0].action==Action::Hatch && controls.targets[1].action==Action::Ramp,
            "Keypads expose separate door and ramp controls");
    using Display=HatchDisplay::State;
    Require(HatchDisplay::Action(0,true,true,true)==Display::Dock &&
            HatchDisplay::Action(0,true,false,true)==Display::Open &&
            HatchDisplay::Action(0,false,true,true)==Display::Open &&
            HatchDisplay::Action(.5f,true,true,true)==Display::Cycling,"Dock alert masked hatch state or leaked outside");
    Require(HatchDisplay::Action(0,true,false)==Display::Open &&
            HatchDisplay::Action(.5f,true,false)==Display::Cycling &&
            HatchDisplay::Action(1,true,false)==Display::Close,"Hatch display follows actual door travel");
    Require(HatchDisplay::Action(0,false,false)==Display::Locked &&
            HatchDisplay::Action(0,false,true)==Display::Open &&
            HatchDisplay::Action(1,false,true)==Display::Locked,"Revoked crew may still exit");
    for(float side:{-1.f,1.f})for(float boom:{1.f,4.f}){
        const auto face=ExplorerCabin::HatchPad(side,false)-glm::vec3(0,0,.018f);
        ExplorerInteraction::ExteriorPad pad;
        pad.pelvis=face+glm::vec3(0,-1.2f,-.95f);
        pad.eye=face+glm::vec3(.3f,.15f,-boom);
        pad.cameraToHull=glm::transpose(glm::mat3(glm::lookAt(pad.eye,face,glm::vec3(0,1,0))));
        const auto centre=screen*.5f;
        const auto miss=centre+glm::vec2(250,0);
        Require(pad.Test(screen) && pad.Test(screen,&centre) && !pad.Test(screen,&miss),
                "Exterior touch uses the projected panel in both camera views");
        pad.pelvis.z=face.z+.1f;
        Require(!pad.Test(screen,&centre),"Cannot reach through a hatch");
        pad.pelvis.z=face.z-3.f;
        Require(!pad.Test(screen,&centre),"Camera position cannot extend keypad reach");
    }
    Require(target({0,0,-1})==Action::None,"Cannot interact behind you");
    cabin.feet.y=-18;
    Require(target({0,0,1})==Action::None,"Cannot open from a distance");
    cabin.feet.y=-14;
    auto march=[&](float goal,float direction){
        for(int i=0;i<1000 && (goal-cabin.feet.y)*direction>0;++i){
            auto before=cabin.Eye();
            cabin.Walk(1.f/60,{0,direction},{0,1},false,9.81f,[](glm::vec2){return -2.25f;});
            if(i>0)Require(glm::distance(before,cabin.Eye())<.09f,"Continuous boarding");
        }
    };
    {
        ExplorerCabin lyra{};
        lyra.foldingRamp=lyra.walking=true;
        lyra.feet={0,-3.88f};
        Require(lyra.ToggleDoor(true) && lyra.open && lyra.rampEnabled,"Lyra hatch and extension share one control");
        lyra.Animate(1.5f);
        const auto pose=LyraRamp::Sample(lyra.door,lyra.ramp,lyra.rampFoot);
        const auto toe=pose.panels[1]*glm::vec4(0,0,-LyraRamp::length,1);
        Require(lyra.door==1 && std::abs(lyra.ramp-.275f)<.0001f && pose.extended &&
                std::abs(toe.z-lyra.RampTip())<.0001f && !lyra.CanStand({0,ExplorerCabin::sill}),
                "Lyra must lower before extending and keep the threshold closed during deployment");
        Require(lyra.ToggleRamp(true) && !lyra.open && !lyra.rampEnabled,"Reverse Lyra extension mid-stroke");
        lyra.Animate(.2f);
        Require(lyra.door==1 && std::abs(lyra.ramp-.105f)<.0001f,"Lyra slides in before lifting");
        lyra.Animate(.5f);
        Require(std::abs(lyra.door-.68f)<.0001f && lyra.ramp==0,"Lyra lifts after the extensions stow");
        Require(lyra.ToggleDoor(true),"Reverse Lyra hinge mid-stroke");
        lyra.Animate(2.f);
        Require(lyra.door==1 && lyra.ramp==1 && lyra.CanStand({0,ExplorerCabin::sill}),
                "Lyra fully deployed ramp permits boarding");
        for(float z:{ExplorerCabin::sill,-6.f,-9.f}){
            lyra.feet.y=z;
            Require(!lyra.ToggleDoor(true) && !lyra.ToggleRamp(true) && lyra.open && lyra.rampEnabled,
                    "Lyra ramp cannot retract beneath boots at the sill, leaf or extension");
        }
        lyra.feet.y=-3.88f;
        Require(lyra.ToggleRamp(true),"Lyra ramp may retract after the suit steps clear");
        lyra.Animate(1.5f);
        Require(std::abs(lyra.door-.725f)<.0001f && lyra.ramp==0,"Lyra reverse stroke preserves time across the hinge");
        lyra.Animate(1.f);
        Require(lyra.door==0 && lyra.ramp==0,"Lyra completes closure");
    }
    Require(!cabin.CanStand({0,-4.85f}) && !cabin.ToggleDoor(false),"Closed hatch and no airborne exterior keypad access");
    Require(cabin.ToggleDoor(true) && !cabin.rampEnabled,"Hatch opens independently");
    Require(cabin.ToggleRamp(true) && cabin.open,"Ramp extends independently");
    cabin.Animate(2);
    march(-7,1);
    Require(cabin.OnRamp() && !cabin.ToggleRamp(true),"Ramp interlock");
    Require(target(glm::normalize(ExplorerCabin::HatchPad(1,false)-cabin.Eye()))==Action::Hatch &&
            !controls.targets[1].enabled,
            "Can use the doors without retracting the ramp underfoot");
    march(PilotSeat::stand,1);
    Require(cabin.AtControls() && !cabin.CanStand({0,2.5f}),"Reach flight deck");
    Require(cabin.CanStand({0,PilotSeat::stand}) && !cabin.CanStand({0,PilotSeat::pelvis.z}),
            "Pilot seat must block walking but leave space to disembark");
    Require(target({0,0,1})==Action::None && controls.count==1 &&
            controls.targets[0].action==Action::Sit && !cabin.TakeControl(),
            "Flight control must be unavailable from behind the chair");
    const auto entry=cabin.Pelvis();
    const auto eye=cabin.Eye();
    Require(cabin.SitAtHelm({0,0,1}) && cabin.walking && cabin.SeatedPilot() && !cabin.TakeControl(),
            "Sitting must not engage flight control");
    cabin.Animate(ExplorerCabin::helmDuration*.5f);
    Require(std::abs(cabin.SeatWeight()-.5f)<.001f && !cabin.CanTakeControl(),"Smooth helm transfer");
    cabin.Animate(ExplorerCabin::helmDuration*.5f);
    Require(target({0,0,1})==Action::None && controls.targets[0].action==Action::FlightControl &&
            controls.targets[1].action==Action::Leave && cabin.Eye()==PilotSeat::eye &&
            cabin.SeatPelvis()==PilotSeat::pelvis && cabin.SeatWeight()==1.f,"Pilot ready at helm");
    Require(cabin.TakeControl() && !cabin.walking && cabin.SeatedPilot() && !cabin.consolePilot &&
            cabin.PilotEye()==PilotSeat::eye && !cabin.TakeControl(),"Stay in the chair while taking control");
    // Cover the interior of the throw too. The elbow can change its bend
    // direction near full extension even when the palm stays on target.
    constexpr int halfSteps=16;
    using Rig=CabinMotion::ArmRig;
    for(auto rig:{Rig::Suit,Rig::Man,Rig::Woman})for(int row=-halfSteps;row<=halfSteps;++row){
        const bool woman=rig==Rig::Woman;
        glm::vec3 lastElbow[2]{};
        for(int col=-halfSteps;col<=halfSteps;++col){
            const float x=float(col)/halfSteps,y=float(row)/halfSteps;
            const glm::vec4 sticks(x,y,-y,-x);
            auto pose=Astronaut::PilotPose(sticks,ExplorerInteraction::CockpitLook(),1.f,rig);
            if(rig!=Rig::Suit)pose=Appearance::CasualPose(pose,woman);
            for(int i=0;i<2;++i){
                const float side=i?-1.f:1.f;
                const auto& lower=pose[AstronautMesh::ForearmX+2*i];
                glm::vec4 elbow(.34f*side,1.16f,0,1),palm(.355f*side,.85f,.016f,1);
                if(rig!=Rig::Suit){
                    // The civilian palm is rotated within its cuff.
                    const float arm=woman?.89f:1.f;
                    elbow={(woman?.209f:.222f)*side,1.17f,-.034f,1};
                    palm={side*((woman?.245f:.249f)+arm*(.924f*.005f-.383f*.014f)),.851f,
                          .075f+arm*(.383f*.005f+.924f*.014f),1};
                }
                Require(glm::distance(pose[AstronautMesh::ArmX+2*i]*elbow,lower*elbow)<.001f,
                        "Pilot elbow separated");
                const auto bend=glm::vec3(lower*elbow);
                if(col!=-halfSteps)Require(glm::distance(lastElbow[i],bend)<.025f,
                        "Pilot elbow jumped during continuous steering");
                lastElbow[i]=bend;
                const auto grip=PilotSeat::GripFrame(side,sticks)*glm::vec4(.033f*side,.124f,-.035f,1);
                Require(glm::distance(glm::vec3(lower*palm)+PilotSeat::pelvis,glm::vec3(grip))<.001f,
                        "Glove detached from stick");
            }
        }
    }
    Require(ExplorerInteraction::GripInput({2,0},900)==glm::vec2(0) &&
            ExplorerInteraction::GripInput({0,-110},900).y>.99f &&
            ExplorerInteraction::GripInput({120,0},900).x<-.99f,"Stick dead zone and axis direction");
    for(float width:{540.f,1280.f,2560.f}){
        controls.Layout(cabin,true,true,false,false,{},ExplorerInteraction::PanelFov(width/900),{width,900});
        Require(controls.count==9 && controls.targets[7].action==Action::Markers &&
            controls.targets[8].action==Action::Ramp && !controls.targets[8].enabled &&
            controls.targets[4].action==Action::Sticks && controls.targets[0].action==Action::Power &&
            controls.targets[1].action==Action::Leave && !controls.targets[2].enabled &&
            controls.targets[3].action==Action::Gravity,"Powered hatch interlock and docked gravity control");
        controls.Layout(cabin,false,true,false,false,{},ExplorerInteraction::PanelFov(width/900),{width,900});
        Require(controls.count==12 && controls.targets[8].action==Action::Markers &&
            controls.targets[9].action==Action::Ramp && controls.targets[9].enabled &&
            controls.targets[8].pixel.y>controls.targets[3].pixel.y &&
            controls.targets[5].action==Action::Sticks && controls.targets[0].action==Action::Mode &&
            controls.targets[4].action==Action::Gravity &&
            controls.targets[2].action==Action::Land && controls.targets[3].action==Action::Hatch &&
            controls.targets[3].enabled && controls.targets[1].pixel.y>controls.targets[3].pixel.y,
            "In-flight hatch control is independent of landing and seat exit");
        Require(controls.targets[10].action==Action::Dock && controls.targets[10].enabled &&
            controls.targets[10].pixel.y>controls.targets[8].pixel.y && controls.Quick({width,900})!=Action::Dock,
            "Docking requires a click on its own button below markers");
        Require(controls.targets[11].action==Action::Gear && controls.targets[11].enabled &&
            controls.targets[11].pixel.y>controls.targets[2].pixel.y &&
            controls.targets[11].pixel.y<controls.targets[1].pixel.y && controls.Quick({width,900})!=Action::Gear,
            "Landing gear has its own flight control between auto land and seat exit");
        controls.Layout(cabin,false,true,false,false,{},ExplorerInteraction::PanelFov(width/900),{width,900},
                        false,true,true,true,{},{0,1,0},true);
        Require(controls.count==ExplorerInteraction::maxTargets && controls.targets[12].action==Action::Dock &&
            controls.targets[14].action==Action::AutoDock &&
            controls.targets[13].action==Action::Gear &&
            controls.targets[10].action==Action::FlightNav &&
            controls.targets[11].action==Action::Rename &&
            controls.targets[11].pixel.x<controls.targets[10].pixel.x &&
            controls.Quick({width,900})!=Action::Rename,"Rename uses a separate owner-only helm target");
        for(int i=0;i<controls.count;++i){
            const auto& t=controls.targets[i];
            Require(t.pixel.x>=0 && t.pixel.x<width && t.pixel.y>=0 && t.pixel.y<900,"Helm target offscreen");
            if(t.panel<0)continue;
            const auto& glass=controls.screens[t.panel];
            const auto rect=glass.Button(t.panel,t.row);
            Require(glass.Contains(t.pixel) && rect.Contains(t.pixel),"Helm button outside its display");
            for(int j=0;j<controls.count;++j)if(i!=j)
                Require(!rect.Contains(controls.targets[j].pixel),"Overlapping helm buttons");
        }
        const auto center=controls.orbitGlass.Center(),button=controls.screens[1].Center();
        Require(controls.orbitGlass.size.x>0 && center.y<controls.screens[1].origin.y &&
                !controls.orbitGlass.Contains(button),"Map obscures the flight console");
        using Scope=ExplorerInteraction::DockControl;
        for(auto scope:{Scope::Own,Scope::Pair,Scope::Busy,Scope::Pending,Scope::Offered}){
            controls.Layout(cabin,false,true,false,false,{},ExplorerInteraction::PanelFov(width/900),{width,900},
                            false,true,true,true,{},{0,1,0},true,scope);
            const bool paired=scope==Scope::Pair || scope==Scope::Busy;
            Require(ExplorerInteraction::ControlChange(scope)==(paired?Action::ControlOwn:
                    scope==Scope::Pending?Action::CancelPair:scope==Scope::Offered?Action::None:Action::ControlPair),
                    "Wrong dock control operation");
            int options=0,selected=0;
            for(int i=0;i<controls.count;++i){
                const auto& t=controls.targets[i];
                Require(t.action!=Action::FlightNav && t.action!=Action::Land && t.action!=Action::AutoDock,
                        "Locked pair still offers independent travel");
                if(!ExplorerInteraction::ControlChoice(t.action))continue;
                const bool second=t.action!=Action::ControlOwn;
                const auto rect=controls.screens[1].Button(1,int(second));
                const bool disabled=second && (scope==Scope::Busy || scope==Scope::Offered);
                Require(t.panel==1 && rect.Contains(t.pixel) && t.enabled!=disabled &&
                        (t.action==Action::CancelPair)==(second && scope==Scope::Pending) &&
                        t.selected==(second==paired),"Invalid helm control scope");
                for(int j=0;j<controls.count;++j)if(i!=j)
                    Require(!rect.Contains(controls.targets[j].pixel),"Overlapping docked flight controls");
                ++options;
                selected+=t.selected;
            }
            Require(options==2 && selected==1 && !ExplorerInteraction::ControlChoice(controls.Quick({width,900})),
                    "Dock control requires an explicit flight display click");
        }
        controls.Layout(cabin,false,true,false,false,{.16f,-.48f,1},ExplorerInteraction::PanelFov(width/900),{width,900});
        Require(controls.orbitGlass.Center().x>center.x && controls.screens[1].Center().x>button.x,
                "Map and cockpit buttons must follow the same free-look camera");
        controls.Layout(cabin,false,true,false,false,{0,0,-1},68,{width,900});
        Require(controls.orbitGlass.size.x==0 && controls.screens[1].size.x==0,"Helm behind camera");
    }
    cabin.ReleaseControl();
    Require(cabin.walking && cabin.Pelvis()==entry && cabin.Eye()==eye && !cabin.consolePilot,
            "Releasing control moved the pilot");
    march(-3.65f,-1);
    Require(cabin.ToggleDoor(true),"Hatch closes inside");
    cabin.Animate(2);
    march(-12,-1);
    Require(cabin.Inside() && cabin.ToggleDoor(true),"Closed hatch blocks exit");
    cabin.Animate(2);
    march(-12,-1);
    Require(!cabin.Inside() && cabin.feet.y<=-12,"Walk back onto terrain");
    constexpr double earth=6371000;
    auto sea=[](glm::dvec3){return 6371000.;};
    ExplorerFlight ship;
    Require(ship.Spawn(2,1,1,1,{0,earth,0},earth) && ship.grounded,"Ship launch pad");
    Require(!ship.ToggleGear() && !ship.gearUp,"Grounded landing gear must stay down");
    Require(!ship.Spawn(3,.5,.1,.006,{0,earth,0},earth) && ship.body==2,"Duplicate ship");
    Require(std::abs(ship.EscapeSpeed()-11186)<10,"Earth escape speed");
    auto escape=ship;
    {
        auto vertical=ship;
        const auto command=[&](double lift){
            const auto drive=vertical.Controls({0,0,1},{0,1,0},{0,lift,0},false,false);
            vertical.Advance(1./60,drive,sea);
        };
        for(int i=0;i<90;++i)command(1);
        Require(!vertical.grounded && vertical.Altitude()>25 && vertical.gearUp,"Vertical launch retracts gear");
        Require(vertical.ToggleGear() && !vertical.gearUp,"Extend landing gear");
        command(1);
        Require(!vertical.gearUp && vertical.ToggleGear() && vertical.gearUp,"Manual gear stays down until retracted");
        vertical.landingMode=true;
        for(int i=0;i<1200 && !vertical.grounded;++i)command(-1);
        Require(vertical.grounded && vertical.Speed()==0 && !vertical.gearUp && !vertical.manualGear,
            "Touchdown deploys gear and resets the override");
    }
    auto manual=ship;
    auto fly=[&](int frames,bool thrust,bool brake,bool boost){
        for(int i=0;i<frames;++i){
            auto drive=manual.Controls({0,0,1},{0,1,0},{0,0,thrust?1.:0.},brake,boost);
            manual.Advance(1./60,drive,sea);
        }
    };
    fly(150,true,false,false);
    Require(!manual.grounded && manual.Altitude()>12,"Powered takeoff");
    double initialSpeed=manual.Speed();
    fly(90,true,false,true);
    Require(manual.Speed()>initialSpeed+75,"Boost");
    fly(1000,false,true,false);
    Require(manual.Speed()<.1 && manual.Altitude()>12,"Brake and hover");
    {
        auto test=manual;
        test.density=0;
        test.speedLimit=15;
        const auto manoeuvre=[&](glm::dvec3 stick,bool stop=false){
            for(int i=0;i<240;++i){
                auto drive=test.Controls({0,0,1},{0,1,0},stick,stop,false);
                test.Advance(1./60,drive,sea);
            }
        };
        manoeuvre({1,0,0});
        Require(std::abs(test.velocity.x+15)<.1 && std::abs(test.velocity.z)<.1,"Local strafe and speed limit");
        manoeuvre({0,0,-1});
        Require(test.velocity.z<-14.9 && std::abs(test.velocity.x)<.1,"Reverse thrust");
        manoeuvre({});
        Require(test.Speed()<.1,"Assisted release should hover");
        test.ToggleInertial();
        manoeuvre({0,1,0});
        const auto before=test.fuel;
        manoeuvre({});
        Require(test.Speed()>100 && test.fuel==before,"Drift applied unwanted braking");
        manoeuvre({},true);
        Require(test.Speed()<10 && test.Speed()>0,"Brake exceeded available thrust or failed to slow");
        manoeuvre({},true);
        Require(test.Speed()<1 && test.fuel<before,"Space brake did not arrest drift");
        glm::dvec3 nose(0,0,1),up(0,1,0);
        test.steering={.3,.2};
        test.Steer(.01,0,nose,up);
        Require(nose.x>0 && nose.y>0 && nose.z>.999,"Hard steering snap");
        for(int i=0;i<120;++i)test.Steer(1./120,1,nose,up);
        Require(nose.x>.25 && nose.y>.15 && std::abs(up.x)>.8 &&
                std::abs(glm::dot(nose,up))<1e-8,"Independent pitch, yaw and roll");
    }
    manual.Toggle(ExplorerFlight::Assist::Landing,{});
    {
        auto approach=manual;
        approach.position=glm::normalize(approach.position)*(earth+15.);
        approach.Advance(1./60,{},sea);
        Require(!approach.grounded && !approach.gearUp,"Auto land lowers gear on final approach");
        Require(approach.ToggleGear(),"Gear override on final approach");
        approach.Advance(1./60,{},sea);
        Require(approach.gearUp,"Approach guidance cancelled the manual gear selection");
    }
    fly(900,false,false,false);
    Require(manual.grounded && manual.Speed()==0 && !manual.gearUp,"Assisted landing with gear down");
    auto drift=manual;
    drift.ToggleInertial();
    drift.density=0;
    drift.Advance(2,{0,1,0},sea);
    drift.Advance(1,{1,0,0},sea);
    auto lateral=drift.velocity.x;
    auto remaining=drift.fuel;
    drift.Advance(1,{},sea);
    Require(drift.inertial && lateral>60 && std::abs(drift.velocity.x-lateral)<.01 &&
        drift.fuel==remaining,"Independent lateral drift");
    ship.Toggle(ExplorerFlight::Assist::Orbit,{0,0,1});
    for(int i=0;i<900 && ship.assist!=ExplorerFlight::Assist::Manual;++i)
        ship.Advance(1,{},sea);
    Require(ship.assist==ExplorerFlight::Assist::Manual && !ship.grounded &&
            std::abs(ship.Altitude()-ship.OrbitHeight())<15 && !ship.Escaping(),"Orbit insertion");
    auto vacuum=ship;
    vacuum.density=0;
    auto air=ship;
    // Insertion clears the atmosphere. Compare identical lower orbits in air and vacuum.
    air.position=vacuum.position=glm::normalize(ship.position)*(ship.radius+120000.);
    air.Advance(10,{},sea);
    vacuum.Advance(10,{},sea);
    Require(air.Speed()<vacuum.Speed(),"Atmospheric drag");
    ship.density=0;
    double fuel=ship.fuel,initial=ship.Speed()*ship.Speed()*.5-ship.mu/glm::length(ship.position);
    for(int i=0;i<600;++i)ship.Advance(1,{},sea);
    double energy=ship.Speed()*ship.Speed()*.5-ship.mu/glm::length(ship.position);
    Require(std::abs(energy/initial-1)<1e-8 && ship.fuel==fuel,"Ballistic coast");
    for(auto* craft:{&escape,&ship}){
        craft->Toggle(ExplorerFlight::Assist::Escape,{0,0,1});
        for(int i=0;i<900 && craft->assist!=ExplorerFlight::Assist::Manual;++i)
            craft->Advance(1,{},sea);
        Require(craft->Escaping() && craft->fuel>0 && craft->fuel<ExplorerFlight::capacityKg &&
                craft->throttle==0,"Escape and engine cutoff");
    }
    ship.Toggle(ExplorerFlight::Assist::Orbit,{0,1,0});
    ship.fuel=.001;
    ship.Advance(1,{0,1,0},sea);
    Require(ship.fuel==0 && ship.throttle==0 && ship.assist==ExplorerFlight::Assist::Manual,"Propellant exhausted");
    ExplorerFlight moon;
    moon.Spawn(0,.2727,.0123,0,{0,earth*.2727+100,0},earth*.2727);
    Require(moon.gearUp,"Airborne spawn starts with gear retracted");
    auto rock=[](glm::dvec3){return 6371000.*.2727;};
    moon.Advance(1,{},rock);
    Require(std::abs(moon.Speed()-1.62)<.02,"Moon gravity");
    moon.Advance(12,{},rock);
    Require(moon.grounded && moon.Speed()==0,"Landing");
    std::cout<<"Explorer ship orbit, escape, thrust cutoff and landing passed\n";
}
void CheckAtmosphericFlight(){
    using AtmosphericFlight::Sample;
    const auto vacuum=Sample(7800,0,1,1,.1f);
    const auto stopped=Sample(0,1.225f,1,1,.1f);
    Require(!vacuum.heat && !vacuum.trail && !stopped.heat && !stopped.trail,
            "Vacuum or stationary hull generated an atmospheric wake");
    const auto cloud=Sample(80,1.225f,1,1,0);
    const auto loaded=Sample(80,1.225f,1,1,.15f);
    const auto transonic=Sample(320,.7f,.85f,1,0);
    Require(cloud.trail>.3f && loaded.trail>cloud.trail && !loaded.heat &&
            transonic.trail>.8f && !transonic.heat && !Sample(320,.7f,0,1,.2f).trail &&
            !Sample(80,.001f,1,1,.15f).trail && !Sample(700,1.225f,0,.1f,0).heat,
            "Wingtip condensation did not follow moisture, speed, density and lift");
    const auto entry=Sample(3800,.001f,1,1,0);
    const auto orbital=Sample(7800,.001f,0,1,0);
    Require(!entry.trail && entry.heat>.3f && orbital.heat>entry.heat && orbital.heat<=1 &&
            Sample(3800,.0001f,1,1,0).heat<entry.heat &&
            Sample(3800,.001f,1,4,0).heat<entry.heat &&
            Sample(3800,.001f,0,1,0).heat==entry.heat,
            "Entry glow must respond to speed, atmospheric density and nose curvature");
    const auto extreme=Sample(std::numeric_limits<float>::max(),1,2,0,2);
    const auto invalid=Sample(std::numeric_limits<float>::quiet_NaN(),1,1,1,1);
    Require(extreme.heat==1 && extreme.trail==0 && !invalid.heat && !invalid.trail,
            "Atmospheric strengths escaped their finite range");
    AtmosphericFlight::Coating coat;
    const glm::dvec3 descent(0,-470,7200);
    coat.Expose(descent,0,.72f,90.);
    coat.Expose({0,0,500},1.225,.72f,120.);
    Require(coat.charred==AtmosphericFlight::Coating{}.charred,"Cold flight charred the hull");
    coat.Expose(descent,.001,.72f,5.);
    const auto after=coat.charred;
    Require(after[2]>after[4] && after[4]>0 && !after[0] && !after[1] && !after[3] && !after[5],
            "Heating reached the lee side of the hull");
    coat.Expose({},1.225,.72f,60.);
    Require(coat.charred==after,"Cooling erased the burnt coating");
    for(int i=0;i<32;++i)coat.Expose(descent,.001,.72f,1.);
    Require(coat.charred[2]==65535 && coat.charred[4]>after[4],"Outer coating failed to saturate");
    // Exercise the live history rather than the steady-state photo path.
    // Queue builds vertices on the CPU and does not require a GL context.
    struct TestHull {
        glm::mat4 transform=glm::translate(glm::mat4(1),glm::vec3(0,0,-30));
        glm::vec3 airflow{0,0,1},radial{0,1,0};
        float density=1,groundDistance=1000,airSpeed=126,trail=1,heat=0;
        unsigned variant=Multiplayer::PetrelHull,wakeId=1,generation=1;
        bool fighter=false,carrier=false;
    };
    std::array<TestHull,1> ships{};
    auto& hull=ships.front();
    FlightWake wake;
    const auto drawn=[&](double t){
        return wake.Queue(ships,ExplorerExhaust::View{glm::mat4(1),700,t},[](const auto&){return 1.f;});
    };
    Require(!drawn(0.) && drawn(.06) && drawn(.06),"The air passes disagree on a new contrail");
    hull.transform=glm::rotate(hull.transform,.35f,glm::vec3(0,1,0));
    hull.trail=0;
    Require(drawn(.12),"A bank out of cloud erased the existing trail");
    for(int i=2;i<16;++i)drawn(i*.1);
    Require(!drawn(1.6),"A contrail survived beyond its lifetime");
    hull.trail=1;
    Require(!drawn(1.7) && drawn(1.8),"Re-entering cloud failed to restart the wake");
    ++hull.generation;
    Require(!drawn(1.9) && drawn(2.),"A replacement inherited the previous hull's trail");
    hull.density=hull.trail=0;
    Require(!drawn(2.1),"Atmospheric trail continued into vacuum");
    hull.density=.001f;hull.heat=orbital.heat;hull.airSpeed=7800;
    Require(drawn(2.2),"Unpowered entry produced no plasma");
    std::cout<<"Wingtip condensation, live wake history, atmospheric entry heating and directional coating loss passed\n";
}
void CheckSystemFlight(){
    for(double range:{1.,1e8,1e15}){
        SystemFlight trip;
        trip.start={0,.00005,0};
        trip.fromAnchor={1e15,0,0};
        trip.toAnchor=trip.fromAnchor+glm::dvec3(0,range,0);
        trip.initialFocus={0,0,0};
        trip.offset={0,-.0001,0};
        trip.Plan({0,0,-1},{0,1,0},.00004);
        auto delayed=trip;
        for(int frame=0;frame<420;++frame){
            const auto before=delayed.elapsed;
            delayed.Advance(trip.duration/600,false);
            Require(delayed.elapsed>before,"Travel paused waiting for a system load");
        }
        Require(delayed.elapsed>delayed.duration*.5,"Travel froze at midpoint");
        for(int frame=0;frame<600;++frame)delayed.Advance(1./30,true);
        Require(delayed.elapsed==delayed.duration,"Flight did not finish after loading");
        double previous=range;
        for(int i=0;i<=1000;++i){
            const double f=i/1000.;
            const auto p=trip.Evaluate(f,i>=500,trip.initialFocus);
            Require(p.remainingAu<=previous && p.remainingAu>=0,"Flight overshot or reversed");
            Require(std::abs(glm::dot(p.front,p.up))<1e-5f && std::abs(glm::length(p.front)-1)<1e-5f,
                "Flight lost its camera frame on a polar approach");
            if(i==0)Require(p.local==trip.start,"Flight moved the camera before takeoff");
            if(i==500){
                const auto outgoing=trip.Evaluate(f,false,trip.initialFocus);
                Require(glm::length((trip.fromAnchor-trip.toAnchor)+outgoing.local-p.local)<1e-14*range,
                    "Changing systems displaced the camera");
            }
            if(i==1000)Require(p.local==trip.offset && p.remainingAu==0,"Lost local arrival precision");
            previous=p.remainingAu;
        }
    }
    double lastDuration=0;
    for(double distance:{.001,10.,1e8,1e15}){
        SystemFlight warp;
        warp.drive=SystemFlight::Drive::FTL;
        warp.start={0,0,.00005};
        warp.toAnchor={distance,0,0};
        warp.offset={-.0001,0,0};
        warp.Plan({1,0,0},{0,1,0},.00004);
        Require(warp.duration>lastDuration && warp.WarpEnvelope()==0 && warp.WarpSpeedAu()==0,
            "Warp launch duration and initial speed");
        lastDuration=warp.duration;
        auto loaded=warp;
        loaded.Plan({1,0,0},{0,1,0},.00004,30.);
        Require(loaded.duration>warp.duration,"Warp ignores thrust to mass ratio");
        auto following=warp;
        following.FollowLaunch({.000002,0,0},.01);
        Require(following.start.x==.000002,"Launch planet moved through hull");
        auto first=warp.Evaluate(warp.Advance(1./60,true),false,{});
        Require(first.local.x>0 && first.local.x<1.e-8,"Warp skipped departure orbit");
        double prior=0,peak=0;
        for(int i=0;i<=1000;++i){
            const double t=i*.001;
            warp.elapsed=warp.duration*t;
            const auto outgoing=warp.Evaluate(t,false,{});
            const auto incoming=warp.Evaluate(t,true,{});
            const double v=warp.WarpSpeedAu();
            Require(std::isfinite(v) && v>=0 && (i<=500?v>=prior:v<=prior),"Warp impulse or reversal");
            if(i==400)peak=v;
            if(i>=400 && i<=600)Require(v==peak && warp.WarpEnvelope()==1.,"Warp cruise drift");
            if(i==500)Require(glm::length(outgoing.local-warp.toAnchor-incoming.local)<1.e-13*distance,
                "Warp handoff displaced the ship");
            if(!i)Require(outgoing.local==warp.start,"Warp skipped launch");
            if(i==1000)Require(v==0 && warp.WarpEnvelope()==0 && incoming.local==warp.offset,
                "Warp failed to brake at local arrival");
            prior=v;
        }
    }
    std::cout<<"Camera and FTL flights: smooth launch, cruise, handoff and local arrival through 1e15 AU passed\n";
}
void CheckPracticeFlight(){
    using namespace Multiplayer;
    using Phase=PracticeFlight::Phase;
    using V=glm::dvec3;
    ShipState pilot,target;
    pilot.body=2;pilot.owner=1;pilot.fighter=pilot.powered=1;
    pilot.position={0,7000000,0};pilot.velocity={7500,0,0};
    PracticeFlight trainer;
    const auto begin=[&](){
        target.owner=MaxShips-1;
        target.position=pilot.position+V(0,15,240);
        trainer.Begin(target,pilot);
    };
    const auto ground=[](V){return 6370000.;};
    constexpr double dt=1./60.;
    begin();
    Require(trainer.active && target.owner==MaxShips-1 && target.fighter && target.gearUp &&
            target.velocity==pilot.velocity && target.body==pilot.body && target.system==pilot.system,
            "Practice fighter failed to spawn in the pilot's orbital frame");
    int breaks=0,attacks=0,shots=0,lastShot=0;
    for(int frame=1;frame<=45*60;++frame){
        const auto prior=trainer.phase;
        const auto before=target.position-pilot.position;
        pilot.position+=pilot.velocity*dt;
        const auto shot=trainer.Advance(target,pilot,dt,ground);
        const auto offset=target.position-pilot.position;
        Require(trainer.active && glm::distance(before,offset)<3 && glm::length(offset)>40 &&
                glm::length(offset)<350 && std::abs(glm::determinant(target.axes)-1)<.001 &&
                target.throttle>=0 && target.throttle<=1.001,
                "Practice pass lost separation, orientation or relative motion");
        if(trainer.phase==Phase::Break && prior==Phase::Attack)++breaks;
        if(trainer.phase==Phase::Attack && prior==Phase::Recover)++attacks;
        if(!shot)continue;
        Require(trainer.phase==Phase::Attack && frame>=57 && frame-lastShot>=27 &&
                shot->owner==target.owner && shot->target==MaxShips && shot->start==target.position &&
                shot->end==pilot.position && pilot.health==1,"Practice pulse cadence, aim or damage");
        lastShot=frame;
        ++shots;
    }
    Require(breaks>=5 && attacks>=4 && shots>=4,"Practice fighter failed to attack repeatedly");
    target.health=0;
    Require(!trainer.Advance(target,pilot,dt,ground) && !trainer.active && target.body<0,
            "Destroyed practice fighter kept flying");
    begin();
    pilot.warp=1;
    Require(!trainer.Advance(target,pilot,dt,ground) && !trainer.active && target.body<0,
            "Practice fighter followed the pilot through warp");
    pilot.warp=0;pilot.velocity={};
    begin();
    const auto ridge=[&](V){return glm::length(target.position)-5.;};
    Require(!trainer.Advance(target,pilot,dt,ridge) && !trainer.active && target.body<0,
            "Practice fighter flew into terrain");
    begin();
    pilot.grounded=1;
    Require(!trainer.Advance(target,pilot,dt,ground) && !trainer.active && target.body<0,
            "Practice fighter kept attacking after landing");
    std::cout<<"Practice flight orbital passes, harmless return fire and cleanup passed\n";
}
void CheckPulseLead(){
    using namespace Multiplayer;
    using V=glm::dvec3;
    const V delta(0,0,1200),crossing(800,0,0);
    const double time=PulseLead(delta,crossing);
    const auto aim=delta+crossing*time;
    Require(time>0 && std::abs(glm::length(aim)-time*PulseSpeed)<1.e-8 &&
            std::abs(PulseLead(delta,V(0,0,-PulseSpeed))-600./PulseSpeed)<1.e-9,
            "Pulse lead failed lateral or head-on intercept");
    Require(!PulseLead(V(0),crossing) && !PulseLead(delta,V(PulseSpeed+1,0,0)) &&
            !PulseLead(delta,V(0,0,PulseSpeed)) && !PulseLead(delta,V(0,0,.75*PulseSpeed)),
            "Pulse sight offered unreachable intercept");

    ShipState fighter,target;
    fighter.owner=1;fighter.fighter=1;target.owner=2;
    fighter.body=target.body=2;
    fighter.position={0,6800000,0};
    target.position=fighter.position+delta;target.velocity=crossing;
    const auto shoot=[&](){return TracePulse(fighter,std::span<const ShipState>(&target,1));};
    Require(shoot().target==MaxShips,"Unled shot hit crossing hull");
    const auto yaw=float(std::atan2(aim.x,aim.z));
    fighter.axes=glm::mat3_cast(glm::angleAxis(yaw,glm::vec3(0,1,0)));
    const auto hit=shoot();
    const double travel=glm::distance(hit.start,hit.end);
    const V contact=hit.end-target.position-crossing*(travel/PulseSpeed);
    Require(hit.target==target.owner && travel<PulseRange && glm::distance(contact,V(0,0,-6))<.001,
            "Led tracer missed projected aft hull");
    const V orbit(7500,0,-1350);
    fighter.velocity+=orbit;target.velocity+=orbit;
    const auto boosted=shoot();
    Require(boosted.target==hit.target && glm::distance(boosted.end,hit.end)<1.e-7,
            "Common orbital velocity changed pulse impact");
    fighter.fighter=0;fighter.variant=KestrelHull;
    Require(shoot().target==target.owner,"Kestrel pulse missed moving target at Vesper lead");
    fighter.variant=VigilHull;
    const auto escortHit=shoot();
    Require(escortHit.target==hit.target && glm::distance(escortHit.end,hit.end)<1.e-7,
            "Vigil did not apply orbital lead to its paired weapons");
    fighter.axes=glm::mat3(1);
    Require(shoot().target==MaxShips,"Vigil ignored motion of a crossing target");
    fighter.fighter=1;fighter.variant=0;

    fighter.grounded=1;
    Require(shoot().target==target.owner,"Ground training unexpectedly required lead");
    fighter.grounded=0;fighter.fighter=0;fighter.variant=StationHub;
    Require(shoot().target==target.owner,"Station battery unexpectedly required lead");
    fighter.fighter=1;fighter.variant=0;
    target.velocity=orbit+V(0,0,.75*PulseSpeed);
    Require(shoot().target==MaxShips,"Receding hull hit beyond pulse range");
    target.velocity=orbit+V(0,0,.25*PulseSpeed);
    auto incoming=target;
    incoming.owner=3;incoming.position.z=1600;incoming.velocity=orbit-V(0,0,.5*PulseSpeed);
    std::array ships{target,incoming};
    Require(TracePulse(fighter,ships).target==incoming.owner,"First moving hull failed to block pulse");
    ships[1].warp=1;
    Require(TracePulse(fighter,ships).target==target.owner,"Warping hull intercepted pulse");
    fighter.warp=1;
    Require(shoot().target==MaxShips,"Fighter fired in transit");
    fighter.warp=0;fighter.body=target.body=127;target.orbitNormal=V(0,0,1);
    Require(shoot().target==MaxShips,"Wormhole traveller intercepted pulse");
    std::cout<<"Vesper, Kestrel and Vigil lead, relative impacts, range and transit checks passed\n";
}
void CheckLoadingGate(){
    using Ship=Multiplayer::ShipState;
    using V=glm::dvec3;
    static_assert(sizeof(Ship)==256);
    for(unsigned variant=0;variant<=Multiplayer::LastHull;++variant){
        if(variant && !Multiplayer::CarrierVariant(variant))continue; // Wayfarer uses the carrier flag alone.
        Ship door;
        door.carrier=1;door.owner=0;door.variant=std::uint16_t(variant);
        door.body=2;door.position={0,6800000,0};
        door.open=door.rampEnabled=1;door.hatch=door.ramp=1;
        const V local(0,CargoDeck::Level({0,0,-65})+.88,-65);
        auto passage=[&](bool expected){
            double support=0;
            FleetCollision::GroundBoarding walk;
            walk.Consider(door,local,{},true);
            ExplorerDrop suit;
            suit.position=door.position+local;
            HullWalk::Boarding eva;
            eva.Consider(door,suit,true);
            Require(bool(walk.ship)==expected && bool(eva.ship)==expected &&
                    CargoDeck::Supported(door,suit.position,support)==expected &&
                    ShipDocking::Ready(door)==expected,"Cargo access did not track the lowered ramp");
        };
        Require(door.GateSealed() && door.GateOpening()==0,"Cargo gate initial pose");
        door.TargetGate(true);
        Require(!door.GateSealed() && !door.GateReady() && door.GateOpening()==0,"Gate snapped when commanded");
        passage(false);
        CargoDeck::AdvanceGate(door,CargoDeck::gateSeconds*.5f);
        const float phase=door.GateOpening();
        const CargoDeck::GatePose panel(door);
        const V tip=panel.hinge+panel.axes*V(0,0,-CargoDeck::GateLength());
        // At half travel the toe has extended and the leaf bisects its
        // closed and deployed directions, including the new swept stern.
        const double rake=(!variant || Multiplayer::GrandYacht(variant))?CargoDeck::rake:0.;
        const V closed(0,std::cos(rake),-std::sin(rake));
        const V deployed(0,CargoDeck::ground-CargoDeck::floor,-CargoDeck::rampLength);
        const V midpoint=V(0,CargoDeck::floor,CargoDeck::rear)+
                         glm::normalize(closed+glm::normalize(deployed))*glm::length(deployed);
        Require(std::abs(phase-.5f)<.0001f && glm::distance(tip,midpoint)<.001,
                "Cargo gate failed to lower from the top around its fixed hinge");
        passage(false);
        Ship source;
        source.owner=1;source.body=door.body;source.position=door.position+V(6,2,-82);
        const auto pulse=Multiplayer::TracePulse(source,std::span<const Ship>(&door,1));
        const V hit=glm::transpose(panel.axes)*(pulse.end-door.position-panel.hinge);
        Require(pulse.target==door.owner && std::abs(hit.y-(panel.centre.y-panel.half.y))<.001 &&
                hit.z<0 && hit.z> -CargoDeck::leafLength,
                "Shot missed moving cargo gate");
        door.TargetGate(false);
        Require(door.GateOpening()==phase,"Reversing gate changed its position");
        CargoDeck::AdvanceGate(door,.5f);
        Require(door.GateOpening()<phase && !door.GateSealed(),"Cargo gate failed to reverse");
        door.TargetGate(true);
        CargoDeck::AdvanceGate(door,CargoDeck::gateSeconds);
        Require(door.GateReady() && door.GateOpening()==1,"Loading ramp never reached ground");
        passage(true);
        door.TargetGate(false);
        passage(false);
        CargoDeck::AdvanceGate(door,CargoDeck::gateSeconds);
        Require(door.GateSealed(),"Blast door failed to reseal");
    }
}
void CheckHangarLanding(){
    using Ship=Multiplayer::ShipState;
    using V=glm::dvec3;
    constexpr double deck=CargoDeck::floor+CargoFlight::gear;
    const V spot(-6.,deck,-36.),above=spot+V(0,.08,0),below=spot-V(0,.02,0);
    for(unsigned variant:{Multiplayer::MeridianHull,Multiplayer::VesperaHull,Multiplayer::ZenithHull,
                          Multiplayer::ZenithOnyxHull,Multiplayer::SolsticeHull,Multiplayer::HalcyonHull}){
        Ship yacht;
        yacht.owner=0;yacht.body=2;yacht.variant=std::uint16_t(variant);
        yacht.carrier=yacht.cargoOpen=1;
        yacht.position={0,6700000,0};
        yacht.axes=glm::mat3_cast(glm::angleAxis(.73f,glm::vec3(0,1,0)));
        if(variant==Multiplayer::MeridianHull)yacht.grounded=1;
        else yacht.velocity={7640,0,80};
        const glm::dmat3 axes(yacht.axes);
        const auto world=[&](V local){return yacht.position+axes*local;};
        Ship craft;
        craft.owner=1;craft.body=yacht.body;craft.powered=1;craft.axes=yacht.axes;
        // Compare trajectories in the same tick, including common orbital travel.
        const auto sweep=[&](Ship& incoming,V from,V to,V speed,bool parentFirst=false,CargoFlight::Bindings* freight=nullptr){
            Ship parent=yacht;
            incoming.position=world(to);
            incoming.velocity=parent.velocity+axes*speed;
            ShipCollision::Previous a(world(from)-parent.velocity*.05,incoming.velocity,true),b(parent);
            b.position-=parent.velocity*.05;
            return parentFirst?ShipCollision::Advance(parent,b,incoming,a,false,false,{},nullptr,nullptr,freight):
                               ShipCollision::Advance(incoming,a,parent,b,false,false,{},nullptr,nullptr,freight);
        };
        for(bool parentFirst:{false,true})for(bool fighter:{false,true}){
            auto incoming=craft;
            incoming.fighter=fighter;incoming.gearUp=1;incoming.landingMode=1;
            CargoFlight::Bindings freight;
            Require(sweep(incoming,above,below,{0,-2,0},parentFirst,&freight) && incoming.grounded &&
                    !incoming.gearUp && !incoming.landingMode && incoming.health==1 &&
                    glm::distance(incoming.position,world(spot))<.001 &&
                    glm::distance(incoming.velocity,yacht.velocity)<.001,
                    "Gentle hangar touchdown failed to settle on the parking deck");
            CargoFlight::Mount mount;
            Require(freight.Linked(yacht.owner,incoming.owner) && CargoFlight::Latch(incoming,yacht,mount,9) &&
                    !CargoFlight::BlocksGate(yacht,incoming),
                    "Parked hull could not latch clear of the loading gate");
            auto moved=yacht;
            moved.grounded=moved.cargoOpen=0;moved.position+=V(5,0,1);moved.angularVelocity={0,.1,0};
            freight.Place(incoming,moved);
            Require(glm::distance(incoming.position,moved.position+axes*spot)<.001 &&
                    glm::distance(incoming.velocity,moved.velocity+glm::cross(moved.angularVelocity,axes*spot))<.001,
                    "Parked hull lost its position or momentum after closing the hangar");
        }
        auto incoming=craft;
        sweep(incoming,below,above,{0,2,0});
        Require(!incoming.grounded,"Lifting off recaptured a parked ship");
        incoming=craft;
        sweep(incoming,above+V(22,0,0),below+V(22,0,0),{0,-2,0});
        Require(!incoming.grounded,"Hangar accepted a wing through the side wall");
        incoming=craft;incoming.variant=Multiplayer::EnduranceHull;
        sweep(incoming,above,below,{0,-2,0});
        Require(!incoming.grounded,"Hangar accepted an oversized ring ship");
        incoming=craft;
        sweep(incoming,above+V(0,12,0),below,{0,-2,0});
        Require(!incoming.grounded,"Roof crossing was mistaken for an interior touchdown");
        incoming=craft;
        Require(sweep(incoming,spot+V(0,.58,0),below,{0,-12,0}) && !incoming.grounded && incoming.health<1,
                "Hard hangar impact bypassed collision damage");
        if(yacht.grounded){
            // Terrain may already have stopped the craft below the deck this tick.
            incoming=craft;incoming.grounded=1;incoming.position=world({spot.x,0,spot.z});
            Require(ShipCollision::Advance(incoming,{world(above),{0,-3,0},true},yacht,ShipCollision::Previous(yacht)) &&
                    incoming.grounded && glm::distance(incoming.position,world(spot))<.001,
                    "Terrain landing hid earlier parking deck contact");
        }
        const V entry(0,1.4,CargoDeck::rear-15),inside(0,1.4,-36);
        ExplorerFlight approach;
        approach.body=yacht.body;
        approach.position=world(entry)-yacht.velocity*.05;
        approach.launching=approach.boost=true;
        approach.requestedVelocity=axes[2]*16.;
        Require(CargoFlight::Guide(approach,yacht,yacht.system,.05) && !approach.launching && !approach.boost &&
                glm::distance(approach.requestedVelocity,yacht.velocity+axes[2]*3.)<.001,
                "Hangar guidance failed to match the moving carrier or suppress launch assist");
        incoming=craft;
        Require(!sweep(incoming,entry,inside,{0,0,3}),"Open loading gate blocked an airborne approach");
        yacht.TargetGate(false);
        CargoDeck::AdvanceGate(yacht,CargoDeck::gateSeconds*.5f);
        incoming=craft;
        Require(!CargoFlight::Guide(approach,yacht,yacht.system,.05) && sweep(incoming,entry,inside,{0,0,3}),
                "Moving cargo gate admitted an assisted approach");
        CargoDeck::AdvanceGate(yacht,CargoDeck::gateSeconds);
        incoming=craft;
        Require(!CargoFlight::Guide(approach,yacht,yacht.system,.05),"Hangar guidance engaged outside a closed gate");
        Require(sweep(incoming,entry,inside,{0,0,3}) && !incoming.grounded,
                "Closed loading gate admitted a ship");
        incoming=craft;
        Require(sweep(incoming,above,below,{0,-2,0}) && incoming.grounded,
                "Closing the gate blocked touchdown for a ship already inside");
        CargoFlight::Bindings replica;
        CargoFlight::RecoverLanding(replica,incoming,std::span<const Ship>(&yacht,1));
        Require(replica.Linked(yacht.owner,incoming.owner),"Host landing lost its deck attachment on the replica");
    }
}
void CheckFleetClasses(SpawnCatalog& picker){
    using namespace Multiplayer;
    using S=SpawnCatalog;
    struct Entry {
        int id;
        unsigned variant;
        const char *name,*size;
        Economy::Money price;
        double length,beam,hitX,hitY;
        bool ftl,automatic,carrier;
    };
    const Entry ships[]{
        {S::Wren,WrenHull,"Wren","Snub",6500,12.934,4.5,3.87,1.03,false,false,false},
        {S::Petrel,PetrelHull,"Petrel","Small",19500,21,9,8,0,true,false,false},
        {S::Manta,MantaHull,"Manta","Medium",46000,38,14,6.5,-.14,false,true,false},
        {S::Breakwater,BreakwaterHull,"Breakwater","Large",68000,90,37,33,4.6,true,true,true},
        {S::Zenith,ZenithHull,"Zenith","Capital",145000,210,56,52,5,true,true,true},
        {S::ZenithOnyx,ZenithOnyxHull,"Zenith Onyx","Capital",145000,210,56,52,5,true,true,true},
        {S::Kestrel,KestrelHull,"Kestrel","Small",28000,23,8.5,5.5,-.32,true,false,false},
        {S::Solstice,SolsticeHull,"Solstice","Capital",185000,236,62,57,7,true,true,true},
        {S::Albatross,AlbatrossHull,"Albatross","Medium",52000,30,26,17.5,1.49,true,false,false},
        {S::Halcyon,HalcyonHull,"Halcyon","Capital",198000,250,72,67,8,true,true,true},
        {S::Peregrine,PeregrineHull,"Peregrine","Small",26500,25,10.2,6.2,-.32,true,false,false},
        {S::Sundiver,SundiverHull,"Sundiver","Medium",58500,28,12,5.5,.15,true,true,false},
        {S::Vigil,VigilHull,"Vigil","Medium",49500,27,14.5,10,.10,true,false,false},
        {S::Nacre,NacreHull,"Nacre","Medium",58000,32,18,17,1.,true,true,false},
        {S::Shrike,ShrikeHull,"Shrike","Small",31000,21,7.2,5.8,0,false,false,false},
        {S::Longwave,LongwaveHull,"Longwave","Large",92000,101,47,40,7,true,true,true},
        {S::Kingfisher,KingfisherHull,"Kingfisher","Medium",55500,28,17,5.3,0,true,true,false},
        {S::Lyra,LyraHull,"Lyra","Small",42000,22,8.5,6.15,.88,true,false,false},
        {S::Kite,KiteHull,"Kite","Snub",9800,14,7,5.125,.13,false,false,false},
        {S::Cirrus,CirrusHull,"Cirrus","Small",43000,20,13,8.4,1.1,true,false,false},
        {S::Ibex,IbexHull,"Ibex","Small",38500,19,9,7.35,0,true,false,false},
        {S::Sirocco,SiroccoHull,"Sirocco","Small",47500,22,11.5,7.5,-.62,true,false,false}
    };
    picker.Choose(S::Ships);
    for(const auto& entry:ships){
        picker.role=entry.size;
        picker.query=entry.id==S::ZenithOnyx?"onyx black":entry.id==S::Kestrel?"interceptor":
            entry.id==S::Solstice?"cruise liner":entry.id==S::Albatross?"telescope":
            entry.id==S::Peregrine?"rescue":entry.id==S::Halcyon?"flagship":
            entry.id==S::Sundiver?"prospecting":entry.id==S::Vigil?"escort fighter combat":
            entry.id==S::Nacre?"botanical greenhouse research":entry.id==S::Shrike?"racer racing slalom":
            entry.id==S::Longwave?"radio observatory astronomy":entry.id==S::Kingfisher?"ocean":
            entry.id==S::Lyra?"solenne touring ramp":entry.id==S::Kite?"eva recovery":
            entry.id==S::Cirrus?"weather wind":entry.id==S::Ibex?"terrain survey lander lidar":
            entry.id==S::Sirocco?"reentry thermal shield":"";
        picker.Filter();
        const auto matches=entry.id==S::Petrel?8u:entry.id==S::Manta?6u:entry.id==S::Zenith?4u:
                           entry.id==S::Breakwater || entry.id==S::Wren?2u:1u;
        Require(picker.hits.size()==matches && picker.Selected()==entry.id && S::IsShip(entry.id) &&
                !S::IsStation(entry.id) && S::Variant(entry.id)==entry.variant &&
                S::VariantId(entry.variant)==entry.id && std::string(S::ShipName(entry.id))==entry.name,
                "Ship class filter or hull identity");
        ShipState ship,other;
        ship.owner=1;other.owner=2;
        ship.variant=std::uint16_t(entry.variant);ship.carrier=S::IsCarrier(entry.id);
        ship.grounded=other.grounded=other.carrier=1;
        ship.health=other.health=1;
        Require(ship.carrier==entry.carrier && ship.HasFtl()==entry.ftl &&
                PulseEquipped(ship.variant,ship.fighter)==(entry.id==S::Kestrel || entry.id==S::Vigil) &&
                ShipDocking::AutoEquipped(ship.carrier,ship.variant)==entry.automatic &&
                Economy::HullPrice(ship)==entry.price,"Hull capabilities or price");
        if(entry.id==S::Vigil){
            const auto drive=ShipDocking::Drive(ship);
            const auto shape=FleetShapes::Hull(ship.variant);
            Require(drive.dryKg==67100 && drive.newtons==7200000 && shape.roof==3.5 &&
                    shape.stern==-11 && shape.bow==16 && ShipDocking::Radius(ship)==23,
                    "Vigil drive or docking clearance differs from the flight model");
            ExplorerFlight flight{};
            flight.load={ShipDocking::DryAndCargo(ship),drive.newtons};
            const double acceleration=7200000./(67100.+ExplorerFlight::capacityKg);
            Require(std::abs(flight.AvailableAcceleration(1.)-acceleration)<1.e-8,
                    "Vigil loaded acceleration differs from the paired wing engine rating");
            flight.boost=true;
            Require(std::abs(flight.AvailableAcceleration(1.)-2.25*acceleration)<1.e-8,
                    "Vigil boost did not include both wing engines");
            flight.boost=false;
            const double before=flight.fuel;
            flight.Burn({0,0,2.*acceleration},1.);
            Require(std::abs(before-flight.fuel-72.)<1.e-8 && flight.throttle==1.f,
                    "Vigil full-power propellant flow differs from its rated thrust");
            const auto tow=ShipDocking::TowLoad(ship,other);
            Require(tow.fixedKg==67100.+ShipDocking::DryAndCargo(other)+other.fuel && tow.driveN==7200000.,
                    "Vigil towing load omitted the added engine mass or force");
            const std::span<const ShipState> escort(&ship,1);
            for(float side:{-1.f,1.f}){
                // A shot between the foil and its return arch used to pass through.
                const auto outlet=ship.position+glm::dvec3(VigilWing::Outlet(side));
                auto attacker=other;
                attacker.position=outlet+glm::dvec3(0,.65,-40);
                const auto hit=TracePulse(attacker,escort);
                Require(hit.target==ship.owner && std::abs(hit.end.z-outlet.z)<.25,
                        "Vigil wing engine did not intercept a pulse at its aft end");
            }
            // Give the ray a different owner so collision cannot skip the firing hull.
            for(float pitch:{-.052f,0.f})for(int i=0;i<CombatDeck::sectors;++i){
                const auto d=CombatDeck::Direction(i);
                const auto aim=glm::normalize(glm::vec3(d.x,pitch,d.y));
                if(!TurretAim(aim))continue;
                auto gun=TurretSource(ship,aim);
                gun.owner=other.owner;
                Require(TracePulse(gun,escort).target==MaxShips,
                        "Vigil gunner can hit the escort's own engine or wing");
            }
        }
        if(entry.id==S::Nacre){
            ExplorerFlight sampler{};
            sampler.radius=6371000.;
            sampler.density=1.225;
            Require(std::abs(sampler.AmbientDensity(sampler.radius+8500)-1.225/std::exp(1.))<1e-9 &&
                    sampler.AmbientDensity(sampler.radius-200)==1.225 &&
                    sampler.AmbientDensity(sampler.radius+ExplorerFlight::atmosphereTop)==0.,
                    "Research sampler diverges from flight density profile");
            sampler.density=0;
            Require(sampler.AmbientDensity(sampler.radius)==0,"Gas on an airless world");
            const auto drive=ShipDocking::Drive(ship);
            const auto shape=FleetShapes::Hull(ship.variant);
            Require(picker.entries[picker.hits.front()].maker=="Northstar" && SurveyCabin(ship.variant) &&
                    PassengerSeats::count==4 && MineralCapacity(ship.variant)==0,
                    "Nacre manufacturer, research cabin or payload mismatch");
            Require(drive.dryKg==72000 && drive.newtons==5300000 && shape.roof==4.4 &&
                    shape.stern==-14 && shape.bow==18 && ShipDocking::Radius(ship)==25,
                    "Nacre drive or docking clearance differs from the flight model");
        }
        if(entry.id==S::Shrike){
            const auto drive=ShipDocking::Drive(ship);
            const auto shape=FleetShapes::Hull(ship.variant);
            Require(picker.entries[picker.hits.front()].maker=="Vector" && LightFleet(ship.variant) &&
                    !StandardCabin(ship.variant) && MineralCapacity(ship.variant)==0,
                    "Shrike manufacturer, single-seat layout or payload mismatch");
            Require(drive.dryKg==16600 && drive.newtons==4600000 && shape.roof==3.1 &&
                    shape.stern==-8 && shape.bow==13 && ShipDocking::Radius(ship)==16,
                    "Shrike drive or docking clearance differs from the flight model");
        }
        if(entry.id==S::Longwave){
            const auto drive=ShipDocking::Drive(ship);
            const auto shape=FleetShapes::Hull(ship.variant);
            Require(picker.entries[picker.hits.front()].maker=="Helios" && CarrierVariant(ship.variant) &&
                    !GrandYacht(ship.variant) && !MineralCapacity(ship.variant),
                    "Longwave manufacturer or carrier layout mismatch");
            Require(drive.dryKg==816000 && drive.newtons==41000000 && shape.roof==19.5 &&
                    shape.stern==-59 && shape.bow==42 && ShipDocking::Radius(ship)==87,
                    "Longwave drive or docking clearance differs from the flight model");
            ShipState tender;
            tender.owner=other.owner;tender.variant=WrenHull;tender.grounded=1;
            tender.position=ship.position+glm::dvec3(0,CargoDeck::floor+CargoFlight::gear,-35);
            CargoFlight::Mount berth;
            Require(CargoFlight::Latch(tender,ship,berth,1) && !CargoFlight::BlocksGate(ship,tender),
                    "Longwave cannot stow a tender clear of the gate");
        }
        if(entry.id==S::Kingfisher){
            const auto drive=ShipDocking::Drive(ship);
            const auto shape=FleetShapes::Hull(ship.variant);
            Require(picker.entries[picker.hits.front()].maker=="Northstar" && LightFleet(ship.variant) &&
                    SurveyCabin(ship.variant) && PassengerSeats::count==4 && MineralCapacity(ship.variant)==0,
                    "Kingfisher manufacturer, survey cabin or payload mismatch");
            Require(drive.dryKg==64000 && drive.newtons==5100000 && shape.roof==4.2 &&
                    shape.stern==-11 && shape.bow==17 && ShipDocking::Radius(ship)==25,
                    "Kingfisher drive or docking clearance differs from the flight model");
        }
        if(entry.id==S::Kite){
            const auto drive=ShipDocking::Drive(ship);
            const auto shape=FleetShapes::Hull(ship.variant);
            Require(drive.dryKg==10500 && drive.newtons==2060000 && shape.roof==2.32 &&
                    shape.stern==-6.6 && shape.bow==7.4 && ShipDocking::Radius(ship)==12 &&
                    !MineralCapacity(ship.variant) && PassengerSeats::JumpSeatCount(ship.variant)==1,
                    "Kite flight load, landing envelope or rescue seat mismatch");
        }
        if(entry.id==S::Lyra){
            const auto drive=ShipDocking::Drive(ship);
            const auto shape=FleetShapes::Hull(ship.variant);
            Require(picker.entries[picker.hits.front()].maker=="Solenne" && LightFleet(ship.variant) &&
                    !StandardCabin(ship.variant) && !ShipDocking::Bottom(ship) && !MineralCapacity(ship.variant),
                    "Lyra manufacturer, single-seat cabin or stern docking hardware mismatch");
            Require(drive.dryKg==25000 && drive.newtons==3300000 && shape.roof==2.43 &&
                    shape.stern==-10.8 && shape.bow==11.2 && ShipDocking::Radius(ship)==15,
                    "Lyra flight load or docking clearance mismatch");
            Require(ShipLandingGear::Duration(ship.variant,false,false)==ShipLandingGear::Duration(0,false,false),
                    "Lyra landing gear lost its Explorer timing");
        }
        if(entry.id==S::Cirrus){
            const auto drive=ShipDocking::Drive(ship);
            const auto shape=FleetShapes::Hull(ship.variant);
            Require(picker.entries[picker.hits.front()].maker=="Helios" && LightFleet(ship.variant) &&
                    !PassengerSeats::JumpSeatCount(ship.variant) && !ShipDocking::Bottom(ship) &&
                    !MineralCapacity(ship.variant),"Cirrus must be a solo research ship with a stern port");
            Require(drive.dryKg==25500 && drive.newtons==3550000 && shape.roof==3.83 &&
                    shape.stern==-8.9 && shape.bow==11.1 && ShipDocking::Radius(ship)==17,
                    "Cirrus drive or docking clearance differs from the flight model");
        }
        if(entry.id==S::Ibex){
            const auto drive=ShipDocking::Drive(ship);
            const auto shape=FleetShapes::Hull(ship.variant);
            Require(picker.entries[picker.hits.front()].maker=="Strata Works" && LightFleet(ship.variant) &&
                    StandardCabin(ship.variant) && PassengerSeats::JumpSeatCount(ship.variant)==1 &&
                    !ShipDocking::Bottom(ship) && !MineralCapacity(ship.variant),
                    "Ibex must carry a surveyor alongside the pilot and dock stern first");
            Require(drive.dryKg==18400 && drive.newtons==2840000 && shape.roof==3.15 &&
                    shape.stern==-9 && shape.bow==10 && ShipDocking::Radius(ship)==14,
                    "Ibex drive or docking clearance differs from the flight model");
        }
        if(entry.id==S::Sirocco){
            const auto drive=ShipDocking::Drive(ship);
            const auto shape=FleetShapes::Hull(ship.variant);
            Require(LightFleet(ship.variant) && !PassengerSeats::JumpSeatCount(ship.variant) &&
                    !ShipDocking::Bottom(ship) && !MineralCapacity(ship.variant) &&
                    drive.dryKg==27800 && drive.newtons==3920000 && shape.roof==3.6 &&
                    shape.stern==-9 && shape.bow==13 && ShipDocking::Radius(ship)==16,
                    "Sirocco drive, survey lab or clearance differs from the flight model");
        }
        const auto footprint=CargoFlight::Dimensions(false,ship.variant);
        Require(std::abs(2*footprint.length-entry.length)<.001 && footprint.width==entry.beam,
                "Spawned hull footprint differs from class dimensions");
        CargoFlight::Mount mount;
        ship.position={0,CargoDeck::floor+CargoFlight::gear,-35.-footprint.z};
        const bool fits=!entry.carrier && entry.beam<CargoDeck::halfWidth;
        Require(CargoFlight::Latch(ship,other,mount,1)==fits,"Carrier centre deck fit");
        ship.position.x=CargoDeck::halfWidth-entry.beam+.1;
        Require(!CargoFlight::Latch(ship,other,mount,1),"Overhanging wing allowed through cargo rail");
        other.position=ship.position+glm::dvec3(entry.hitX,entry.hitY,-100);
        const std::span<const ShipState> targets(&ship,1);
        Require(TracePulse(other,targets).target==ship.owner,"Pulse missed outboard hull");
        other.position.x=ship.position.x+entry.beam+1;
        Require(TracePulse(other,targets).target==MaxShips,"Pulse hit empty space beyond hull");
    }
    picker.ResetFilters();
}
void CheckSubmersibles(){
    using namespace Multiplayer;
    using V=glm::dvec3;
    constexpr V forward(0,0,1),up(0,1,0);
    SpawnCatalog catalogue;
    catalogue.AddShips(false);
    catalogue.Choose(SpawnCatalog::Ships);
    catalogue.query="submarine";
    catalogue.Filter();
    Require(catalogue.hits.size()==2 && std::all_of(catalogue.hits.begin(),catalogue.hits.end(),[&](int hit){
        return Submersible(SpawnCatalog::Variant(catalogue.entries[hit].id));
    }),"Submarine search must find both survey hulls");
    for(unsigned type=0;type<=LastHull;++type)
        Require(Submersible(type)==(type==NacreHull || type==KingfisherHull),"Unexpected dive capability");
    for(unsigned type:{NacreHull,KingfisherHull})for(double dt:{1./120.,1./15.}){
        ShipState ship{};
        ship.variant=type;
        const auto drive=ShipDocking::Drive(ship);
        ExplorerFlight hull{};
        const ExplorerFlight::Water sea{6371000.,60.};
        const auto floor=[&](V){return sea.Floor();};
        const double contact=sea.Floor()+ExplorerFlight::clearance;
        Require(!sea.Wet(sea.surface+ExplorerFlight::clearance) && sea.Wet(contact) &&
                !ExplorerFlight::Submerged(contact,sea.surface,0.),"Underwater hatch lock boundary");
        hull.Spawn(2,1,1,1,up*(sea.surface+1.),sea.Floor());
        hull.load={drive.dryKg,drive.newtons};
        hull.inertial=true;
        auto dive=[&](double seconds,V input,bool brake=false){
            for(int i=0;i<std::lround(seconds/dt);++i){
                hull.DiveControls(glm::normalize(forward-up*.7),up,input,brake);
                hull.Advance(dt,{},floor,nullptr,true);
                Require(glm::length(hull.position)>=contact-.001,"Submersible penetrated the seabed");
            }
        };
        dive(2,{0,-1,0});
        Require(hull.velocity.y<-6 && hull.fuel<ExplorerFlight::capacityKg,"Dive jets or fuel missing");
        dive(4,{});
        const double hold=glm::length(hull.position);
        dive(6,{});
        Require(hull.Speed()<.001 && std::abs(glm::length(hull.position)-hold)<.001 &&
                !hull.grounded && hold<sea.surface-10,"Hands-off hover lost depth");
        dive(2,{0,0,1});
        Require(hull.velocity.z>12 && std::abs(glm::length(hull.position)-hold)<.002,
                "Pitch caused unintended dive");
        dive(4,{},true);
        Require(hull.Speed()<.01,"Submersible failed to brake");
        hull.Toggle(ExplorerFlight::Assist::Landing,{});
        dive(20,{});
        Require(hull.grounded && !hull.gearUp && std::abs(glm::length(hull.position)-contact)<.001,
                "Seabed approach missed touchdown");
        dive(1,{0,1,0});
        Require(!hull.grounded && hull.velocity.y>4,"Submersible failed to lift off");
        const auto reserve=hull.fuel;
        hull.Advance(1.,{},floor,nullptr,true,false);
        Require(hull.fuel==reserve && hull.throttle==0,"Unpowered water jets burned fuel");
    }
    std::cout<<"Kingfisher and Nacre dive, hover, pitched cruise, seabed and ballast checks passed\n";
}
void CheckKingfisherProfile(){
    // A known depth gradient along a great circle exposes chord-distance
    // errors, use of the camera direction or accidental pitch scaling.
    using V=glm::dvec3;
    constexpr double radius=50000.;
    const V pole(0,1,0);
    int calls=0;
    const auto sample=[&](V n){
        ++calls;
        Require(std::abs(glm::length(n)-1.)<1e-12 && std::abs(n.x)<1e-12,"Kingfisher profile left its bearing");
        return 2300.-radius*std::atan2(n.z,n.y);
    };
    const auto profile=Kingfisher::Profile(pole,V(0,.8,.6),radius,sample);
    Require(profile.ahead && calls==9,"Kingfisher should sound directly below and eight points ahead");
    for(int i=0;i<9;++i)
        Require(std::abs(profile.depth[i]-(2300.-250.*i))<1.e-6,"Kingfisher sounding interval differs from 250 m");
    calls=0;
    const auto vertical=Kingfisher::Profile(pole,-pole,radius,sample);
    Require(!vertical.ahead && calls==1 && vertical.depth.front()==2300.,"Kingfisher plotted an undefined heading");
}
void CheckLongwaveReceiver(){
    using V=glm::dvec3;
    const V midpoint(0,Longwave::vertex,Longwave::fore);
    const V primary=midpoint+V(0,Astronomy::metresPerAu,0);
    const auto overhead=Longwave::Measure(primary,midpoint-V(0,7.e6,0),6371000.);
    Require(!overhead.occulted && overhead.direction.y>.999999 && overhead.angle<1e-5 &&
            std::abs(overhead.seconds-499.004784)<1e-6 && std::abs(overhead.delayNs)<1e-6,
            "Longwave boresight, light time or zero-delay reading");
    // Opposite ends of the 48 m baseline should give equal and opposite delays.
    for(double side:{-1.,1.}){
        const auto end=Longwave::Measure(midpoint+V(side*299792458.,0,0),midpoint+V(0,7.e6,0),6371000.);
        Require(!end.occulted && std::abs(end.angle-90.)<1e-7 && std::abs(end.seconds-1.)<1e-8 &&
                std::abs(end.delayNs-side*48.e9/299792458.)<1e-6,
                "Longwave delay sign, baseline or units");
    }
    Require(Longwave::Measure(primary,midpoint+V(0,7.e6,0),6371000.).occulted &&
            !Longwave::Measure(primary,midpoint+V(6.4e6,7.e6,0),6371000.).occulted &&
            !Longwave::Measure(primary,primary+V(0,7.e6,0),6371000.).occulted,
            "Longwave signal lost outside the occulting body's limb or beyond the source");
    std::cout<<"Longwave pointing, delay, light time and occultation passed\n";
}
void CheckShrikeSlalom(){
    using Phase=ShrikeSlalom::Phase;
    using V=glm::dvec3;
    ExplorerFlight flight;
    flight.body=2;flight.radius=6371000.;flight.mu=3.986e14;flight.density=1.225;
    flight.position={7000000,0,0};
    flight.velocity={0,std::sqrt(flight.mu/7000000.),0};
    const glm::dmat3 axes{{0,0,1},{1,0,0},{0,1,0}};
    ShrikeSlalom run;
    run.Begin(flight,axes);
    const V before=flight.position;
    Require(KeplerCoast::Advance(flight.position,flight.velocity,flight.mu,10.,run.Floor(flight)),
            "Shrike orbital setup failed");
    run.Advance(flight,before,10.);
    Require(run.phase==Phase::Ready && run.origin==flight.position && run.time==0,
            "Orbital drift tripped the start gate");
    const V coast=flight.position;
    Require(KeplerCoast::Advance(flight.position,flight.velocity,flight.mu,1.1,run.Floor(flight)),
            "Shrike drift setup failed");
    flight.position+=axes[2]*1100.;
    run.Advance(flight,coast,1.1);
    Require(run.phase==Phase::Timed && run.gate==1 && std::abs(run.time-.1)<1e-6,
            "Shrike did not time the crossing in the launch frame");
    run.Sweep({0,0,1100},{0,0,900},.2);
    Require(run.gate==1,"Backward pass changed the split");
    run.Sweep({0,0,900},{0,0,7100},6.2);
    Require(run.phase==Phase::Missed && run.gate==1,"Shrike skipped an off-axis gate");
    for(int samples:{1,60}){
        run.Begin(flight,axes);
        V last{};
        for(const V gate:run.course){
            V from=last;
            for(int i=1;i<=samples;++i){
                const V to=glm::mix(last,gate,double(i)/samples);
                run.Sweep(from,to,(gate.z-last.z)/500./samples);
                from=to;
            }
            last=gate;
        }
        Require(run.phase==Phase::Finished && run.gate==run.course.size() && std::abs(run.time-12.)<1e-8,
                "Shrike timing depends on frame rate or includes the approach");
    }
    run.Begin(flight,axes);
    run.Advance(flight,flight.position,181.);
    Require(run.phase==Phase::Idle,"Stale course persisted");
    run.Begin(flight,axes);
    ++flight.body;
    run.Advance(flight,flight.position,.1);
    Require(run.phase==Phase::Idle,"Course followed a change of primary");
    std::cout<<"Shrike slalom drift, crossings, misses, finish and reset passed\n";
}
void CheckPassengerLift(){
    namespace D=CruiseDeck;
    const glm::vec2 centre(0,D::passengerZ);
    ExplorerCabin c;
    c.walking=c.carrier=c.grand=true;
    auto start=[&](int d,glm::vec2 p){
        c.SetCruiseLevel(d);
        c.feet=p;
        c.StandOn(D::levels[d].floor);
    };
    for(int d:{1,2,7}){
        start(d,centre);
        Require(!c.AtPassengerLift() && !c.RidePassengerLift(4),"Passenger car reached a restricted deck");
    }
    start(4,centre);
    c.grand=false;
    Require(!c.AtPassengerLift() && !c.RidePassengerLift(3),"Wayfarer gained a passenger lift");
    c.grand=true;
    for(int d=3;d<=6;++d){
        const int other=d==3?6:3;
        for(float side:{-1.f,1.f}){
            start(d,centre+glm::vec2(0,side*1.48f));
            Require(!c.AtPassengerLift() && !c.RidePassengerLift(other),"Passenger car summoned from outside");
            for(int j=0;j<=30;++j){
                c.feet=centre+glm::vec2(0,side*(1.48f-j*(1.48f/30)));
                Require(c.CanStand(c.feet),"Passenger lift entrance obstructed");
            }
            for(float z:{-.81f,0.f,.81f})
                Require(c.CanStand(centre+glm::vec2(side*.56f,z)) &&
                        !c.CanStand(centre+glm::vec2(side*.69f,z)) &&
                        !c.CanStand(centre+glm::vec2(side*.97f,z)),"Passenger lift glass clearance");
        }
        start(d,centre);
        Require(c.AtPassengerLift() && !c.AtSkyLift() && !c.AtLift() && !c.SelectDeck(other),
                "Passenger car confused with a crew lift");
        using Action=ExplorerInteraction::Action;
        for(const auto size:{glm::vec2(900,1600),glm::vec2(1600,900),glm::vec2(3440,1440)}){
            const ExplorerInteraction::PassengerTouch touch{size,d};
            Require(touch.Hit({0,0})==Action::None,"Passenger panel accepted an off-glass click");
            for(int deck=3;deck<=6;++deck){
                const auto row=touch.Row(deck);
                const auto action=touch.Hit(row.Center());
                Require(glm::all(glm::greaterThanEqual(row.origin,glm::vec2(0))) &&
                        glm::all(glm::lessThanEqual(row.origin+row.size,size)) &&
                        ExplorerInteraction::PassengerDestination(action)==deck,"Hold-F lift row clipped or misrouted");
                Require(ExplorerInteraction::GuestAction(action,c)==(deck!=3 && deck!=d),
                        "Guest lift should serve only the lobby, engineering and promenade");
            }
        }
        for(int invalid:{-1,0,1,2,d,7,8})
            Require(!c.RidePassengerLift(invalid) && c.liftTime==0,"Invalid passenger destination accepted");
        for(int destination=3;destination<=6;++destination){
            if(destination==d)continue;
            start(d,centre);
            const float from=D::levels[d].floor,to=D::levels[destination].floor;
            Require(c.RidePassengerLift(destination),"Missing passenger lift route");
            bool triedExit=false,closing=false,opening=false;
            float lastClosed=0;
            for(int tick=0;tick<600 && c.liftTime>0;++tick){
                const auto signal=c.LiftSignal();
                const float closed=signal.x-ExplorerCabin::passengerCar;
                Require(closed>=-.0001f && closed<=.2001f && (tick || closed<.001f),"Passenger car door signal");
                Require(std::abs(glm::mix(D::levels[6].floor,D::levels[3].floor,signal.y)-c.LiftFloor())<.001f,
                        "Passenger car height signal disagrees with suit support");
                const float t=(c.LiftFloor()-from)/(to-from);
                if(closed>.005f && closed<.195f){
                    closing|=t<.001f && closed>lastClosed;
                    opening|=t>.999f && closed<lastClosed;
                }
                lastClosed=closed;
                if(t>.001f && t<.999f)
                    Require(closed>.199f && c.CruiseLevel()==d,"Open doors or deck change between landings");
                const bool midRide=t>.22f && t<.72f;
                if(midRide && !triedExit){
                    int alternate=3;
                    while(alternate==d || alternate==destination)++alternate;
                    Require(!c.RidePassengerLift(alternate),"Passenger lift rerouted while moving");
                    c.suit.Jump();
                    triedExit=true;
                }
                c.RideLift(1.f/60,midRide?glm::vec2(0,destination>d?1.f:-1.f):glm::vec2(0));
                if(midRide)Require(c.liftTime>0 && std::abs(c.feet.y-D::passengerZ)<.61f,
                                   "Hopped out of the passenger car between decks");
            }
            Require(closing && opening && lastClosed<.003f,"Passenger doors did not close and reopen");
            Require(triedExit && c.liftTime==0 && c.CruiseLevel()==destination &&
                    std::abs(c.LiftFloor()-to)<.001f && c.CanStand(c.feet) && c.LiftSignal().x==0,
                    "Passenger lift missed the selected landing");
        }
    }
    std::cout<<"Passenger lift entrances, glass walls and all twelve directed routes passed\n";
}
void CheckCruiseDecks(){
    CheckPassengerLift();
    namespace D=CruiseDeck;
    namespace L=CruiseLiving;
    namespace P=PassengerSeats;
    static_assert(P::firstGunner-P::firstBoard==L::chairs && P::firstGunner==CruiseGunnery::firstSeat);
    for(unsigned variant:{Multiplayer::MeridianHull,Multiplayer::VesperaHull,Multiplayer::ZenithHull,
                          Multiplayer::ZenithOnyxHull,Multiplayer::SolsticeHull,Multiplayer::HalcyonHull}){
        ExplorerCabin c;
        c.walking=true;
        c.carrier=Multiplayer::CarrierVariant(variant);
        c.grand=Multiplayer::GrandYacht(variant);
        c.SetFittings(variant,false,c.carrier);
        c.feet={0,-2.5f};
        c.StandOn(ExplorerCabin::deck);
        Require(c.AtLift() && !c.SelectDeck(7) && !c.SelectDeck(3),"Wrong loading deck lift destinations");
        // Both banks meet on deck four. Visit intermediate floors, bypass
        // stops, and return to the loading deck on the same suit support.
        for(int destination:{6,7,4,3,2,1,4,7}){
            if(c.CruiseLevel()==4){
                const float z=destination<4?GrandDeck::origin:-2.5f;
                const auto start=c.feet;
                for(int i=1;i<=50;++i){
                    c.feet=glm::mix(start,glm::vec2(0,z),.02f*i);
                    Require(c.CanStand(c.feet),"Promenade lift interchange blocked");
                }
            }
            const auto from=c.LiftFloor(),to=D::levels[destination].floor;
            Require(c.SelectDeck(destination) && !c.SelectDeck(4),"Cruise lift refused or changed destination");
            const float travel=c.SkyRide()?ExplorerCabin::skyTravel:ExplorerCabin::crewTravel;
            const float peakStep=1.5f*std::abs(to-from)/(60*travel);
            float previous=from;
            for(int i=0;i<360 && c.liftTime>0;++i){
                c.RideLift(1.f/60);
                const float y=c.LiftFloor();
                Require((y-previous)*(to-from)>=-.0002f && std::abs(y-previous)<peakStep+.001f &&
                        std::abs(c.Pelvis().y-y-.88f)<.01f,"Cruise lift dropped or jumped a passenger");
                previous=y;
            }
            Require(c.liftTime==0 && c.CruiseLevel()==destination && D::At(to)==destination &&
                    std::abs(c.LiftFloor()-to)<.001f && c.CanStand(c.feet) && !c.SelectDeck(destination),
                    "Cruise lift landed inside a wall or on the wrong deck");
        }
    }
    ExplorerCabin c;
    c.walking=c.carrier=c.grand=true;
    auto land=[&](int d){
        c.SetCruiseLevel(d);
        c.feet={0,d<=3?GrandDeck::origin:-2.5f};
        c.StandOn(D::levels[d].floor);
        Require(c.CanStand(c.feet),"Cruise landing obstructed");
    };
    auto path=[&](glm::vec2 end,const char* error){
        const auto start=c.feet;
        const int n=1+int(glm::distance(start,end)*16);
        for(int j=1;j<=n;++j){
            const auto p=glm::mix(start,end,float(j)/n);
            Require(c.CanStand(p),error);
            c.feet=p;
        }
    };
    for(float side:{-1.f,1.f}){
        land(6);
        path({0,1.50f},"Lobby centre aisle");
        path({side*D::stairX,1.50f},"Lobby stair landing");
        for(float dir:{-1.f,1.f}){
            const auto target=dir<0?D::top-.31f:D::bottom+.31f;
            for(int j=0;j<480 && dir*(target-c.feet.y)>0;++j){
                const float before=c.Floor(c.feet,0);
                c.Walk(1.f/60,{0,dir},{0,1},false,9.81f,[](glm::vec2){return 0.f;});
                const float after=c.Floor(c.feet,0);
                Require(std::abs(after-before)<.08f && c.HeightLimit(c.feet)>after+.88f,
                        "Stair headroom or floor discontinuity");
                if(std::abs(c.feet.y-.5f*(D::top+D::bottom))<.1f)
                    Require(!c.CanStand({side*(D::stairX-1.15f),c.feet.y}),"Side exit through stairwell");
            }
            Require(dir*(c.feet.y-target)>=0 && c.CruiseLevel()==(dir<0?5:6),"Stairs failed to change decks");
        }
        land(3);
        path({0,L::officeDoor},"Officers' passage");
        path({side*3.04f,L::officeDoor},"Office or dressing room inaccessible");
        path({0,L::officeDoor},"Office or dressing room exit");
        path({0,L::meeting},"Garden passage blocked");
        path({side*3.13f,L::meeting},"Boardroom or lounge entrance blocked");
        Require(!c.CanStand({side*L::gardenX,L::gardenZ}),"Walked through a garden planter");
    }
    for(int d:{3,5})for(int i=0;i<(d==3?L::beds:CruiseLower::beds);++i){
        land(d);
        const auto mattress=d==3?L::Bed(i):CruiseLower::Bed(i);
        const float aisle=d==3?-7.53f:-5.36f;
        path({0,aisle},"Sleeping quarters corridor");
        path({mattress.x,aisle},"Sleeping quarters entrance");
        path({mattress.x,mattress.z+2.05f},"Bed foot unreachable");
        Require(!c.CanStand({mattress.x,mattress.z}) && c.CanReachAmenity(LuxuryAmenities::bed) &&
                glm::distance(c.BedCenter()+glm::vec3(0,Wayfarer::Rooms::quilt,0),mattress)<.001f &&
                c.BedPlaces()==(d==3 && i?1:2),"Wrong mattress, height or sleep capacity");
    }
    for(int i=P::firstBoard;i<P::endGunner;++i){
        const auto stand=P::Stand(i,true),seat=P::Pelvis(i,true);
        if(P::Board(i)){
            land(3);
            path({0,L::meeting},"Boardroom approach");
            path({3.13f,L::meeting},"Boardroom threshold");
            if(stand.x>L::tableX){
                path({3.13f,22.4f},"Inboard table aisle");
                path({stand.x,22.4f},"Forward end of meeting table");
            }
            Require((L::tableX-seat.x)*P::Facing(i,true).x>1.f,"Board chair faces away from the table");
        }else{
            land(2);
            path({0,-1.15f},"Gunnery centre aisle");
            path({stand.x,-1.15f},"Gunnery chart passage");
        }
        path({stand.x,stand.z},"Chair exit unreachable from the lift");
        Require(!c.CanStand({seat.x,seat.z}) && glm::distance(stand,seat)<P::Reach(true) &&
                std::abs(c.Floor(c.feet,0)-stand.y)<.001f,"Seat reach, collision or deck mismatch");
        c.passenger=i;
        Require(glm::distance(c.Pelvis(),seat)<.001f && c.Eye().y<c.UpperCeiling(),"Wrong seated pose");
        c.passenger=-1;
    }
    std::cout<<"Six cruise hulls, both lift banks, stairs, living spaces and crew seats passed\n";
}
void CheckFleet(){
    CheckCruiseDecks();
    CheckSubmersibles();
    CheckKingfisherProfile();
    CheckLongwaveReceiver();
    CheckShrikeSlalom();
    CheckPulseLead();
    CheckPracticeFlight();
    CheckLoadingGate();
    CheckHangarLanding();
    for(int model:{0,4})for(bool detail:{false,true}){
        std::vector<AstronautMesh::Vertex> vertices;
        std::vector<Fleet::WheelPart> sections;
        Fleet::Builder body{vertices,detail,&sections};
        Fleet::Get(model).generate(body);
        body.finishSections();
        for(float side:{-1.f,1.f}){
            const auto entry=VehicleRider::Sample(model,{.50f,side,0});
            Require(entry.door==side && VehicleRider::Sample(model,{1,side,0}).door==0,
                    "Cab door timing did not follow driver");
            int open=0,closed=0;
            for(const auto& part:sections)if(part.motion==Fleet::Motion::Door){
                const auto moved=part.Transform(glm::mat4(1),{},entry.door);
                if(part.hub.x==side && moved[3].z<-1.f && moved[3].x*side>.2f)++open;
                if(part.hub.x==-side && moved==glm::mat4(1))++closed;
            }
            Require(open==1 && closed==1,"Driver opened the wrong side of the cab");
        }
    }
    ExplorerCabin cabin;
    cabin.walking=cabin.carrier=true;
    cabin.feet={0,-2.5f};
    cabin.StandOn(ExplorerCabin::deck);
    Require(cabin.CallLift(),"Wayfarer lower landing");
    float previous=ExplorerCabin::deck;
    for(int i=0;i<360;++i){
        cabin.RideLift(1.f/60);
        Require(cabin.LiftFloor()>=previous && cabin.LiftFloor()-previous<.05f &&
                std::abs(cabin.Pelvis().y-cabin.LiftFloor()-.88f)<.01f,"Lift height");
        previous=cabin.LiftFloor();
    }
    Require(cabin.upper && cabin.Inside() && !cabin.AtDoor() && !cabin.AtControls(),"Upper deck control isolation");
    for(int i=0;i<4;i++){
        const auto stand=PassengerSeats::Stand(i,true);
        Require(cabin.CanStand({stand.x,stand.z}),"Blocked Wayfarer seat aisle");
    }
    Require(!cabin.CanStand({4.86f,-16.35f}) && cabin.CanStand({0,6.f}) &&
            !cabin.CanStand({0,Wayfarer::Bow(false)}),"Upper deck collision");
    Require(cabin.CallLift(),"Wayfarer upper landing");
    for(int i=0;i<360;++i)cabin.RideLift(1.f/60);
    Require(!cabin.upper && std::abs(cabin.Pelvis().y+.17f)<.01f,"Lift return");
    SpawnCatalog picker;
    picker.AddShips(true);
    CheckFleetClasses(picker);
    picker.query="strata mining";
    picker.Filter();
    Require(picker.hits.size()==4 && picker.Selected()==SpawnCatalog::Prospector &&
            picker.entries[picker.hits[1]].id==SpawnCatalog::Borealis &&
            picker.entries[picker.hits[2]].id==SpawnCatalog::Manta &&
            picker.entries[picker.hits[3]].id==SpawnCatalog::Sundiver,"Mining ship catalog");
    {
        using S=SpawnCatalog;
        static_assert(S::BabyBoy==-10 && S::BabyGirl==-11 && !S::IsShip(S::BabyBoy) && !S::IsShip(S::BabyGirl));
        static_assert(S::Variant(S::Ranger)==Multiplayer::RangerHull && S::Variant(S::Endurance)==Multiplayer::EnduranceHull);
        picker.AddCompanions();
        picker.query="#docking";
        picker.Filter();
        Require(picker.hits.size()==S::variants.size()+2,"Docking search must include all hulls, fighter and carrier");
        for(int hit:picker.hits){
            const auto& entry=picker.entries[hit];
            Require(S::IsShip(entry.id) && entry.id!=S::Practice && entry.info.find("Alt+D")!=std::string::npos,
                    "Docking result must be a flyable ship with controls");
        }
        picker.Choose(S::Ships);
        picker.query="#interstellar #dock";
        picker.Filter();
        constexpr int interstellar[]={S::Ranger,S::Endurance,S::Meridian,S::Vespera,S::Zenith,S::ZenithOnyx,
                                     S::Kestrel,S::Solstice,S::Halcyon,S::Albatross,S::Peregrine,S::Sundiver,
                                     S::Vigil,S::Nacre,S::Longwave,S::Kingfisher,S::Lyra,S::Cirrus,S::Ibex,S::Sirocco};
        Require(picker.hits.size()==std::size(interstellar) && picker.Selected()==S::Ranger,
                "Interstellar ships missing from docking search");
        for(size_t i=0;i<std::size(interstellar);++i)
            Require(picker.entries[picker.hits[i]].id==interstellar[i] &&
                    Multiplayer::FtlEquipped(S::Variant(interstellar[i]),false),
                    "Unexpected ship or missing FTL drive in interstellar docking search");
        Require(std::none_of(picker.hits.begin(),picker.hits.end(),[&](int hit){
                    return picker.entries[hit].id==S::Shrike;
                }),"Local Shrike racer listed in interstellar docking search");
        picker.Move(1);
        Require(picker.Selected()==S::Endurance && S::VariantId(S::Variant(picker.Selected()))==S::Endurance,
                "Endurance catalog round trip");
        Multiplayer::ShipState ring,other;
        ring.variant=Multiplayer::EnduranceHull;
        other.variant=Multiplayer::RangerHull;
        other.position.x=22.;
        Require(ShipDeployment::Overlap(ring,other),"Small ship placement intersects ring");
        Require(RingDeck::circumference>330.f && RingDeck::Clear(1.9f,0) && RingDeck::Clear(-1.9f,0) &&
                RingDeck::maxHeight>3.f,"Station-sized Endurance passage too narrow");
        other.position.x=RingDrive::envelope+15.;
        Require(!ShipDeployment::Overlap(other,ring),"Clear Ranger deployment blocked");
        other.variant=Multiplayer::EnduranceHull;
        Require(ShipDeployment::Overlap(ring,other),"Two ring ships intersect");
        other.position.x=2.*RingDrive::envelope+2.;
        Require(!ShipDeployment::Overlap(ring,other),"Clear Endurance deployment blocked");
        Require(!ShipDeployment::ClearRim({0,1002.25,0},glm::dmat3(1),
            [](glm::dvec3 up){return up.x>.03?1010.:1000.;}),"Endurance rim intersects terrain");

        for(auto variant:{Multiplayer::MeridianHull,Multiplayer::VesperaHull}){
            Multiplayer::ShipState yacht,probe;
            yacht.variant=std::uint16_t(variant);
            yacht.carrier=1;
            yacht.axes=glm::mat3_cast(glm::angleAxis(1.2f,glm::vec3(0,1,0)));
            probe.position=glm::dmat3(yacht.axes)*glm::dvec3(16.,0.,CapitalYacht::bow-2.);
            Require(ShipDeployment::Overlap(probe,yacht) && ShipDeployment::Overlap(yacht,probe),
                    "Ship placement ignored the rotated capital yacht bow");
            probe.position=glm::dmat3(yacht.axes)*glm::dvec3(CapitalYacht::beam+23.,0.,35.);
            Require(!ShipDeployment::Overlap(probe,yacht),"Clear placement alongside capital yacht blocked");
            yacht.variant=0;
            probe.position=glm::dmat3(yacht.axes)*glm::dvec3(0.,0.,110.);
            Require(!ShipDeployment::Overlap(probe,yacht),"Wayfarer inherited a capital yacht bow");
        }

        static_assert(S::Variant(S::StationHub)==Multiplayer::StationHub &&
                      S::Variant(S::StationHabitat)==Multiplayer::StationHabitat &&
                      S::Variant(S::StationSolar)==Multiplayer::StationSolar &&
                      S::Variant(S::StationLab)==Multiplayer::StationLab);
        picker.AddStations();
        picker.query="#station #docking";
        picker.Choose(S::Stations);
        Require(picker.hits.size()==S::stationVariants.size(),"Missing station parts");
        for(int id:S::stationVariants){
            Require(picker.Selected()==id && S::IsStation(id) && S::VariantId(S::Variant(id))==id,
                    "Station catalog round trip");
            picker.Move(1);
        }
        Multiplayer::ShipState hub,ship;
        hub.variant=Multiplayer::StationHub;
        ship.position={254,0,254};
        Require(ShipDeployment::Overlap(hub,ship) && ShipDeployment::Overlap(ship,hub),"Diagonal station rim ignored");
        ship.position={280,0,280};
        Require(!ShipDeployment::Overlap(ship,hub),"Clear diagonal station approach blocked");
        ship.position={0,155,0};
        Require(ShipDeployment::Overlap(ship,hub),"Station tower ignored");
        ship.position={0,190,0};
        Require(!ShipDeployment::Overlap(ship,hub),"Clear overhead deployment blocked");
        std::array<Multiplayer::ShipState,Multiplayer::HubPorts> modules{};
        for(unsigned i=0;i<modules.size();++i){
            auto& part=modules[i];
            part.variant=Multiplayer::StationSolar;
            part.axes=glm::mat3_cast(glm::angleAxis(glm::two_pi<float>()*i/modules.size(),glm::vec3(0,1,0)));
            part.position=glm::dvec3(part.axes[2])*(Multiplayer::HubRadius+Multiplayer::ModuleReach);
            for(unsigned j=0;j<i;++j)
                Require(!ShipDeployment::Overlap(part,modules[j]),"Adjacent solar arrays block each other");
            ship.position=part.position+glm::dvec3(part.axes[0])*45.;
            Require(ShipDeployment::Overlap(ship,part),"Solar wing ignored");
        }
    }
    MineField::Field field;
    const glm::dvec3 here(0,6700000,0);
    field.Survey(0,2,here,glm::dmat3(1));
    double depth=0;
    const int rock=field.Aim(here,{0,0,1},&depth);
    Require(rock==0 && depth>70 && depth<80,"Survey surface hit");
    const auto before=field.rocks[rock].remaining;
    std::array<unsigned,3> load{};
    Require(field.Extract(rock,3,1.f,load) && load[field.rocks[rock].material]==50,"Prospector rate");
    field.Survey(0,2,here,glm::dmat3(1));
    Require(field.rocks[rock].remaining==before-50,"Resurvey replenished ore");
    load={11990,0,0};
    Require(field.Extract(rock,4,1.f,load) && load[0]+load[1]+load[2]==12000 &&
            !field.Extract(rock,4,1.f,load),"Borealis capacity");
    load={};
    Require(field.Extract(rock,Multiplayer::MantaHull,1.f,load) && load[field.rocks[rock].material]==150,
            "Manta mining rate");
    load={23990,0,0};
    Require(field.Extract(rock,Multiplayer::MantaHull,1.f,load) && load[0]+load[1]+load[2]==24000 &&
            !field.Extract(rock,Multiplayer::MantaHull,1.f,load),"Manta capacity");
    {
        Multiplayer::ShipState miner{},mate{};
        miner.variant=Multiplayer::SundiverHull;
        const auto empty=ShipDocking::TowLoad(miner,mate);
        const auto stock=field.rocks[rock].remaining;
        for(int i=0;i<4;++i)
            Require(field.Extract(rock,miner.variant,.25f,miner.minerals),"Sundiver extraction stopped early");
        Require(miner.minerals[field.rocks[rock].material]==85,"Sundiver fractional mining rate");
        miner.minerals={4000,3000,990};
        Require(field.Extract(rock,miner.variant,1.f,miner.minerals) &&
                !field.Extract(rock,miner.variant,1.f,miner.minerals) &&
                field.rocks[rock].remaining==stock-95,"Full Sundiver hold consumed excess stock");
        ExplorerFlight flight;
        flight.load=empty;
        const double acceleration=flight.AvailableAcceleration(1./60);
        flight.load=ShipDocking::TowLoad(miner,mate);
        Require(flight.load.fixedKg==empty.fixedKg+8000 && flight.load.driveN==empty.driveN &&
                flight.AvailableAcceleration(1./60)<acceleration,"Sundiver ore mass missing from coupled flight");
    }
    Multiplayer::ShipState parent{},child{};
    parent.owner=1;parent.carrier=parent.grounded=child.grounded=1;
    parent.health=child.health=1;parent.position=here;
    child.owner=2;child.variant=1;child.position=here+glm::dvec3(12,.60,-25);
    CargoFlight::Mount mount;
    Require(!CargoFlight::Latch(child,parent,mount,1),"Solenne wing extends over cargo rail");
    child.position.x=9.;
    Require(CargoFlight::Latch(child,parent,mount,1),"Fitting yacht cannot park");
    child.position=here+glm::dvec3(24,0,-90);
    const auto hit=Multiplayer::TracePulse(child,std::span<const Multiplayer::ShipState>(&parent,1));
    Require(hit.target==parent.owner,"Carrier side missed");
    std::cout<<"Fleet search, survey, mining capacity, deck fit and carrier hits passed\n";
}
void CheckHullFinish(){
    constexpr int n=HullFinish::size;
    const auto tile=HullFinish::Tile();
    Require(tile.size()==size_t(n)*n && tile==HullFinish::Tile(),"Invalid or unstable hull finish tile");
    for(int channel=0;channel<4;++channel){
        double sum=0,energy=0;
        for(const auto& texel:tile){
            const double value=texel[channel]-128.;
            sum+=value;
            energy+=value*value;
        }
        const double mean=sum/tile.size();
        Require(std::abs(mean)<4. && energy/tile.size()>mean*mean,"Biased or constant hull finish channel");
        // Opposite edge texels are neighbours, not copies. Compare their
        // RMS step to normal one-texel variation along the same axis.
        for(bool rows:{false,true}){
            const auto sample=[&](int i,int j){return double(tile[rows?i*n+j:j*n+i][channel]);};
            double seam=0,inside=0;
            for(int j=0;j<n;++j)for(int i=0;i<n;++i){
                const double step=sample((i+1)%n,j)-sample(i,j);
                (i+1==n?seam:inside)+=step*step;
            }
            Require(std::sqrt(seam/n)<=1.+2.*std::sqrt(inside/(n*(n-1))),
                    rows?"Hull finish row seam":"Hull finish column seam");
        }
    }
    std::cout<<"Hull finish repeatability, channel balance and both texture seams passed\n";
}
void CheckFlightModels(bool detailed){
    if(detailed)CheckFleet();
    using namespace AstronautMesh;
    const auto checkFace=[](const auto& a,const auto& b,const auto& c){
        const auto face=glm::cross(b.position-a.position,c.position-a.position);
        const float area=glm::dot(face,face);
        Require(std::isfinite(area) && area>0,"Invalid or collapsed flight model triangle");
        return face;
    };
    const auto checkNormals=[](const auto& vertices){
        for(const auto& v:vertices)
            Require(std::abs(glm::length(v.normal)-1)<.001f,"Invalid flight model normal");
    };
    const auto suit=AstronautMesh::Build(detailed);
    Require(suit.indices.size()%3==0,"Incomplete suit triangle");
    Require(suit.indices.size()/3<=(detailed?12000u:2000u),"Suit LOD exceeded its triangle budget");
    checkNormals(suit.vertices);
    std::array<bool,JointCount> joints{};
    for(size_t i=0;i<suit.indices.size();i+=3){
        const auto& a=suit.vertices.at(suit.indices[i]);
        const auto& b=suit.vertices.at(suit.indices[i+1]);
        const auto& c=suit.vertices.at(suit.indices[i+2]);
        Require(a.joint==b.joint && a.joint==c.joint && a.joint>=0 && a.joint<float(JointCount) &&
                a.joint==std::floor(a.joint),"Suit triangle splits across rigid draw ranges");
        joints[static_cast<size_t>(a.joint)]=true;
        Require(glm::dot(checkFace(a,b,c),a.normal+b.normal+c.normal)>0,"Folded suit triangle");
    }
    for(bool present:joints)Require(present,"Missing articulated suit part");

    // The displays are separately instanced, outside the fixed hull ranges.
    float displayDepth=0;
    for(int i=0;i<int(HatchDisplay::State::Count);++i){
        std::vector<Vertex> panel;
        Fleet::Builder builder{panel,detailed};
        HatchDisplay::Append(builder,HatchDisplay::State(i));
        Require(!panel.empty() && panel.size()%3==0,"Incomplete jamb display");
        checkNormals(panel);
        bool luminousLabel=false;
        for(const auto& v:panel){
            displayDepth=std::max(displayDepth,-v.position.z);
            Require(std::abs(v.position.x)<=.1551f && std::abs(v.position.y)<=.2151f,
                    "Hatch display exceeds touch area");
            if(v.material==Fleet::Light && v.position.y<0 && std::abs(v.position.z-.018f)<.0001f)
                luminousLabel=true;
        }
        Require(luminousLabel,"Hatch action text missing at this LOD");
    }
    // A centre ray alone misses landing feet grazing the rim of a lift jet.
    const auto checkOutlets=[&](const std::vector<Vertex>& ship,int doors,const auto& jets){
        for(const auto& jet:jets){
            const auto x=jet.direction.x!=0 ? glm::vec3(0,1,0) : glm::vec3(1,0,0);
            const auto y=glm::cross(jet.direction,x);
            for(int sample=0;sample<=8;++sample){
                const float angle=glm::radians(45.f*sample);
                const auto start=jet.outlet+(x*std::cos(angle)+y*std::sin(angle))*
                    (sample==0 ? 0.f : .9f*jet.radius);
                for(int i=0;i<doors;i+=3){
                    glm::vec2 bary;
                    float t=0;
                    const bool hit=glm::intersectRayTriangle(start,jet.direction,ship[i].position,
                        ship[i+1].position,ship[i+2].position,bary,t);
                    Require(!hit || t<=.0001f || t>=1.f,"Ship hull obstructs exhaust outlet");
                }
            }
        }
    };
    // The renderer splits the hatch into two telescoping leaves per jamb.
    const auto validateShip=[&](const std::vector<Vertex>& ship,int doors,int ramp){
        Require(doors>0 && doors%3==0 && ramp>doors && (ramp-doors)%(3*ExplorerCabin::leafCount)==0 &&
                size_t(ramp)<ship.size() && ship.size()%3==0,"Invalid Explorer draw ranges");
        checkNormals(ship);
        for(size_t i=0;i<ship.size();i+=3)checkFace(ship[i],ship[i+1],ship[i+2]);
        checkOutlets(ship,doors,ExplorerNozzles::mainJets);
        checkOutlets(ship,doors,ExplorerNozzles::liftJets);
        checkOutlets(ship,doors,ExplorerNozzles::brakeJets);
        checkOutlets(ship,doors,ExplorerNozzles::sideJets);
        checkOutlets(ship,doors,ExplorerNozzles::topJets);
    };
    const auto validateHatch=[&](const std::vector<Vertex>& ship,int doors,int ramp){
    Require((ramp-doors)%(3*ExplorerCabin::leafCount)==0,"Unequal hatch draw ranges");
    const int leafSize=(ramp-doors)/ExplorerCabin::leafCount;
    float previousZ=0;
    for(int leaf=0;leaf<ExplorerCabin::leafCount;++leaf){
        const float side=leaf<2?-1.f:1.f;
        const int first=doors+leaf*leafSize;
        auto lo=ship[first].position,hi=lo;
        for(int i=first;i<first+leafSize;++i){
            lo=glm::min(lo,ship[i].position);
            hi=glm::max(hi,ship[i].position);
        }
        Require(lo.z>ExplorerCabin::sill && (!(leaf%2) || lo.z>previousZ+.01f),
                "Explorer leaf hits ramp or neighbouring track");
        Require(ExplorerCabin::HatchPad(side,false).z+displayDepth<lo.z &&
                ExplorerCabin::HatchPad(side,true).z-displayDepth>hi.z,
                "Moving hatch leaf intersects jamb display");
        previousZ=hi.z;
        const auto travel=ExplorerCabin::LeafOffset(leaf,1.f);
        const float inner=side<0?-hi.x:lo.x;
        Require(inner>=0 && inner+side*travel>ExplorerCabin::halfDoor,
                "Explorer leaf crosses centre or blocks the open doorway");
        // Motion is monotonic along X. Its full swept box must clear every
        // fixed triangle, including both keypads and the chamfered shoulders.
        lo.x+=std::min(0.f,travel);hi.x+=std::max(0.f,travel);
        const auto center=(lo+hi)*.5f,half=(hi-lo)*.5f;
        for(int i=0;i<doors;i+=3){
            const auto a=ship[i].position,b=ship[i+1].position,c=ship[i+2].position;
            if(glm::any(glm::greaterThan(glm::min(a,glm::min(b,c)),hi)) ||
               glm::any(glm::lessThan(glm::max(a,glm::max(b,c)),lo)))continue;
            const auto n=glm::cross(b-a,c-a);
            Require(std::abs(glm::dot(center-a,n))>glm::dot(half,glm::abs(n)),
                    "Explorer door sweep intrudes into fixed hull or hatch controls");
        }
    }
    };
    const auto validateLyraRamp=[&](const std::vector<Vertex>& mesh,int doors,int ramp){
        using C=ExplorerCabin;
        Require((ramp-doors)%3==0 && (mesh.size()-ramp)%6==0,
                "Lyra pressure door or paired extension draw ranges are incomplete");
        const glm::vec4 hinge(LyraRamp::hinge,1),lip=hinge+glm::vec4(0,LyraRamp::length,0,0);
        const glm::vec4 tip(0,0,-LyraRamp::length,1);
        for(float foot:{C::deck,-C::belly,-3.5f}){
            const auto closed=LyraRamp::Sample(0,0,foot);
            Require(!closed.extended && closed.leaf==glm::mat4(1),"Lyra hatch did not seal");
            float previous=lip.y;
            for(int step=1;step<=20;++step){
                const auto opening=LyraRamp::Sample(step/20.f,0,foot);
                const auto edge=opening.leaf*lip;
                Require(!opening.extended && glm::distance(opening.leaf*hinge,hinge)<.0001f &&
                        edge.z<C::sill && edge.y<previous,"Lyra leaf did not lower about its bottom hinge");
                previous=edge.y;
            }
            Require(!LyraRamp::Sample(.5f,1,foot).extended,"Lyra extended through a half-open door");
            auto pose=LyraRamp::Sample(1,1,foot);
            const glm::vec4 toe(0,foot,C::edge,1);
            Require(pose.extended && glm::distance(pose.panels[1]*tip,toe)<.0001f &&
                    glm::distance(pose.leaf*lip,hinge+LyraRamp::length*glm::normalize(toe-hinge))<.0001f,
                    "Lyra boarding surface missed its landing or docking grade");
            auto end=pose.leaf*lip;
            for(const auto& panel:pose.panels){
                const auto start=panel*glm::vec4(0,0,0,1);
                const auto next=panel*tip;
                Require(start.z>end.z && next.z<end.z,"Lyra ramp opened a gap between treads");
                end=next;
            }
        }
    };
    std::vector<Vertex> ship,fighter;
    int doors=0,ramp=0;
    ExplorerMesh::Append(ship,doors,ramp,detailed);
    validateShip(ship,doors,ramp);
    validateHatch(ship,doors,ramp);
    float treadEdge=0,railInner=2;
    for(size_t i=ramp;i<ship.size();++i){
        const auto p=ship[i].position;
        if(std::abs(p.y-.013f)<.0001f)treadEdge=std::max(treadEdge,std::abs(p.x));
        if(std::abs(p.y-.086f)<.0001f)railInner=std::min(railInner,std::abs(p.x));
    }
    Require(treadEdge>.8f && railInner<.9f && treadEdge+.01f<railInner,
            "Crew ramp treads penetrate sliding runners");
    FighterMesh::Append(fighter,doors,ramp,detailed);
    validateShip(fighter,doors,ramp);
    validateHatch(fighter,doors,ramp);
    Require(fighter.size()!=ship.size(),"Fighter incorrectly uses Explorer mesh");
    std::vector<Vertex> hull;
    FighterMesh::AppendAirframe(hull,detailed);
    // A swept panel can cross from below the roof cove into the aisle
    // even when both ends of the edge are outside the pressure shell.
    for(size_t i=0;i<hull.size();i+=3)for(int k=0;k<3;++k){
        const auto a=hull[i+k].position,b=hull[i+(k+1)%3].position;
        for(int t=0;t<8;++t){
            const auto p=glm::mix(a,b,t/8.f);
            if(p.z< -4.78f || p.z>3 || p.y<ExplorerCabin::deck || p.y>ExplorerCabin::ceiling)continue;
            const float cove=glm::max(p.y-1.09f,0.f)/.51f;
            Require(std::abs(p.x)>=ExplorerCabin::liningX-.29f*cove,"Vesper armour penetrates cabin lining");
        }
    }
    hull.clear();
    int gate=0;
    if(detailed)for(bool night:{false,true}){
        Fleet::Builder service{hull,true};
        LuxuryMesh::TeaTray(service,night);
        Require(!hull.empty() && hull.size()%3==0 && hull.size()<=6000*3,"Invalid yacht tray budget");
        checkNormals(hull);
        for(size_t k=0;k<hull.size();k+=3)checkFace(hull[k],hull[k+1],hull[k+2]);
        for(auto centre:{LuxuryMesh::decanter,LuxuryMesh::confections}){
            // A long face on the pot spans the target without a vertex at
            // its midpoint. Probe the actual surface along the cabin sightline.
            const glm::vec3 front(0,0,1);
            bool hit=false;
            for(size_t k=0;k<hull.size() && !hit;k+=3){
                glm::vec2 uv;
                float distance;
                hit=glm::intersectRayTriangle(centre-.055f*front,front,hull[k].position,
                        hull[k+1].position,hull[k+2].position,uv,distance) && distance>=0 && distance<=.11f;
            }
            Require(hit,"Yacht service missing at the interaction target");
        }
        hull.clear();
    }
    const auto validateFleetModel=[&](unsigned variant,const ShipLandingGear::Parts& gear){
        using namespace ShipLandingGear;
        const auto shape=FleetShapes::Hull(variant);
        const bool carrier=Multiplayer::CarrierVariant(variant);
        Require(doors>0 && doors%3==0 && doors<ramp && size_t(ramp)<hull.size() && hull.size()%3==0,
                "Incomplete hull or hatch draw ranges");
        float bow=0,beam=0,stern=0;
        for(int i=0;i<doors;++i){
            const auto p=hull[i].position;
            Require(std::isfinite(glm::dot(p,p)),"Non-finite hull vertex");
            bow=std::max(bow,p.z);
            stern=std::min(stern,p.z);
            beam=std::max(beam,std::abs(p.x));
        }
        const double tolerance=Multiplayer::GrandYacht(variant)?.01:.1;
        Require(std::abs(bow-shape.bow)<tolerance && std::abs(beam-shape.beam)<tolerance &&
                (carrier || std::abs(stern-shape.stern)<.2),"Fleet silhouette differs from collision dimensions");
        // Carriers support the aft hull on skids instead of the compact rear legs.
        for(int part=0;part<ShipLandingGear::Count;++part){
            const auto& mesh=gear[part];
            const bool required=part<=FrontFoot || (carrier?part>=LeftSkids:part<=RearFoot);
            Require(mesh.empty()!=required && mesh.size()%3==0,"Incorrect landing gear components");
            if(!required)continue;
            checkNormals(mesh);
            for(float phase:{0.f,.5f,1.f}){
                const auto transform=Transform(part,phase,detailed,variant,false,carrier);
                float low=0;
                for(const auto& vertex:mesh){
                    const auto p=transform*glm::vec4(vertex.position,1);
                    Require(std::isfinite(glm::dot(p,p)),"Non-finite moving gear vertex");
                    low=std::min(low,p.y);
                }
                Require(low>=CargoDeck::ground-.01,"Gear swept below landing plane");
                if(phase==1)Require(low>CargoDeck::ground+.35,"Gear did not retract");
            }
        }
    };
    std::cout<<(detailed?"Near":"Far")<<" fleet triangles:";
    for(unsigned variant=1;variant<=Multiplayer::LastHull;++variant){
        if(!Multiplayer::LightFleet(variant))continue;
        hull.clear();
        ShipLandingGear::Parts gear;
        LightFleetMesh::Append(hull,doors,ramp,detailed,variant,&gear);
        validateFleetModel(variant,gear);
        if(variant==Multiplayer::KingfisherHull){
            // The crown crosses both an interpolated wing station and the
            // mirrored joint on each float. A paint split may duplicate a
            // vertex but must not introduce a crease into the reflection.
            auto checkCrown=[&](glm::vec3 point){
                int hits=0;
                glm::vec3 normal{};
                for(int k=0;k<doors;++k){
                    const auto& v=hull[k];
                    if(glm::distance(v.position,point)>.0001f)continue;
                    if(!hits)normal=v.normal;
                    Require(glm::dot(normal,v.normal)>.9999f,"Kingfisher crown has a shading seam");
                    ++hits;
                }
                Require(hits>=4 && normal.y>.8f,"Kingfisher crown missing or inverted");
            };
            for(float side:{-1.f,1.f}){
                const auto& wing=Kingfisher::wing[7];
                checkCrown({side*wing.x,wing.y+wing.thickness,glm::mix(wing.aft,wing.fore,.64f)});
                const auto& keel=Kingfisher::keel[6];
                checkCrown({side*keel.x,keel.y+keel.h,keel.z});
            }
        }
        if(variant==Multiplayer::LyraHull)validateLyraRamp(hull,doors,ramp);
        else validateHatch(hull,doors,ramp);
        if(variant==Multiplayer::VigilHull){
            for(const auto& jet:ExplorerNozzles::vigilDrives)
                Require(ExplorerNozzles::ShipOutlet(jet,variant)==jet.outlet && jet.radius>ExplorerNozzles::radius,
                        "Vigil wing exhaust is offset or smaller than its original drive");
            checkOutlets(hull,doors,ExplorerNozzles::vigilDrives);
        }
        if(variant==Multiplayer::KiteHull){
            checkOutlets(hull,doors,ExplorerNozzles::kiteSideJets);
            checkOutlets(hull,doors,ExplorerNozzles::kiteLift);
        }else if(variant==Multiplayer::CirrusHull || variant==Multiplayer::SiroccoHull){
            checkOutlets(hull,doors,ExplorerNozzles::sideJets);
        }else if(variant==Multiplayer::IbexHull){
            checkOutlets(hull,doors,ExplorerNozzles::ibexSideJets);
            checkOutlets(hull,doors,ExplorerNozzles::ibexLift);
        }
        if(variant==Multiplayer::KiteHull || variant==Multiplayer::CirrusHull || variant==Multiplayer::IbexHull ||
           variant==Multiplayer::SiroccoHull){
            checkOutlets(hull,doors,ExplorerNozzles::mainJets);
            checkOutlets(hull,doors,ExplorerNozzles::brakeJets);
            checkOutlets(hull,doors,ExplorerNozzles::topJets);
            checkOutlets(hull,doors,ExplorerNozzles::liftJets);
        }
        checkNormals(hull);
        std::cout<<" variant "<<variant<<"="<<hull.size()/3;
    }
    for(unsigned variant=0;variant<=Multiplayer::LastHull;++variant){
        if(variant && !Multiplayer::CarrierVariant(variant))continue;
        hull.clear();
        int chairEnd=0,fridgeEnd=0;
        ShipLandingGear::Parts gear;
        CargoMesh::Append(hull,doors,ramp,gate,detailed,variant,nullptr,&chairEnd,variant?&gear:nullptr,&fridgeEnd);
        if(variant)validateFleetModel(variant,gear);
        Require(doors>0 && doors<ramp && ramp<gate && size_t(gate)<hull.size(),"Carrier ramp draw ranges");
        if(Multiplayer::GrandYacht(variant)){
            for(int i=0;i<doors;++i){
                const auto p=hull[i].position;
                if(p.z>16.f)Require(p.y>CargoDeck::ground,"Forward keel below landing gear");
            }
            for(float x:{-1.2f,0.f,1.2f}){
                const glm::vec3 eye(x,.65f,5.7f),ray(0,0,1);
                for(int i=0;i<doors;i+=3){
                    glm::vec2 uv;float t;
                    if(glm::intersectRayTriangle(eye,ray,hull[i].position,hull[i+1].position,hull[i+2].position,uv,t))
                        Require(t<=0,"Lower docking view obstructed by the new forebody");
                }
            }
            bool left=false,right=false;
            GrandDeck::ForebodyBoxes(variant==Multiplayer::VesperaHull,[&](glm::dvec3 c,glm::dvec3 h){
                Require(h.x>0 && h.y>0 && h.z>0 && c.y-h.y>CargoDeck::ground && c.y+h.y<=8.15 &&
                        (c.z-h.z>=CargoDeck::front-.001 || std::abs(c.x)-h.x>CargoDeck::halfWidth),
                        "Forebody collision enters the deck, hangar or ground");
                if(c.y-h.y<=.65)Require(std::abs(c.x)-h.x>=4.,"Collision closes the docking channel");
                if(c.z+h.z>CapitalYacht::bow-.1){
                    left|=c.x<0;right|=c.x>0;
                }
            });
            Require(left && right,"Missing port or starboard prow collision");
            // Check both meshes for an unbroken sightline at eye height
            // through the former lounge glass, all the way to the bow.
            for(float x:{-1.21f,1.21f}){
                const glm::vec3 eye(x,9.81f,6.f);
                for(int i=0;i<doors;i+=3){
                    glm::vec2 uv;
                    float distance;
                    if(glm::intersectRayTriangle(eye,glm::vec3(0,0,1),hull[i].position,
                        hull[i+1].position,hull[i+2].position,uv,distance))
                        Require(distance<0 || eye.z+distance>Wayfarer::Promenade::bow-.75f,
                                "Yacht hull or glazing blocks the promenade");
                }
            }
            const int count=(fridgeEnd-chairEnd)/4;
            Require(chairEnd>0 && count>0 && count%3==0 && chairEnd+count*4==fridgeEnd && fridgeEnd<doors,
                    "Invalid fridge shutter ranges");
            for(int i=0;i<4;++i)for(int k=0;k<count;++k){
                const auto p=hull[chairEnd+i*count+k].position;
                const float h=p.y-GrandDeck::floor,z=p.z-GrandDeck::origin;
                const float rise=GrandDeck::fridgePanel*(2-i%2);
                Require(std::abs(p.x-GrandDeck::fridgeX[i/2])<.442f && h>1.056f && h+rise<2.65f &&
                        (i%2?z> -7.32f && z< -7.255f:z> -7.40f && z< -7.321f),
                        "Sliding fridge door leaves its track");
            }
        }
        // The aft dorsal fairing formerly passed through both second-deck
        // bedrooms. Probe the actual triangles over the beds and corridor
        // in both levels of detail, including the seams between loft rings.
        for(float x:{-8.93f,-5.35f,-4.37f,.42f,4.37f,5.35f,8.93f}){
            if(std::abs(x)>8 && !Multiplayer::GrandYacht(variant))continue;
            const glm::vec3 start(x,ExplorerCabin::upperDeck+1.19f,-14.02f);
            const glm::vec3 ray(0,0,-1);
            const auto& head=Wayfarer::Rooms::head;
            const float clearance=start.z-(head.z+.5f*head.length)-.02f;
            for(int i=0;i<doors;i+=3){
                glm::vec2 uv;
                float distance;
                if(glm::intersectRayTriangle(start,ray,hull[i].position,hull[i+1].position,hull[i+2].position,uv,distance))
                    Require(distance<0 || distance>clearance,"Hull spine protrudes through the residence");
            }
        }
        validateHatch(hull,doors,ramp);
        checkNormals(hull);
        // Match a nozzle by its lip at the exit plane, in either LOD.
        const auto hasRim=[&](const ExplorerNozzles::Jet& jet){
            return std::any_of(hull.begin(),hull.begin()+doors,[&](const Vertex& v){
                const auto d=v.position-jet.outlet;
                return std::abs(glm::dot(d,jet.direction))<.0001f &&
                       std::abs(glm::dot(d,d)-jet.radius*jet.radius)<.0001f;
            });
        };
        const auto absent=[&](const auto& bank){return std::none_of(bank.begin(),bank.end(),hasRim);};
        Require(absent(ExplorerNozzles::mainJets) && absent(ExplorerNozzles::liftJets) &&
                absent(ExplorerNozzles::brakeJets) && absent(ExplorerNozzles::topJets) &&
                absent(ExplorerNozzles::sideJets),"Explorer nozzle on fixed carrier flight deck");
        for(const auto& jet:ExplorerNozzles::carrierJets){
            if(variant!=Multiplayer::MeridianHull || jet.direction!=ExplorerNozzles::direction){
                Require(hasRim(jet),"Carrier exhaust missing its outboard nozzle");
                continue;
            }
            // Meridian has two flat slots, rather than the circular flange.
            // Check the actual powered surfaces and all six exhaust seeds.
            for(float side:{-1.f,1.f}){
                const auto row=jet.outlet+glm::vec3(0,side*ExplorerNozzles::slotOffset*jet.radius,0);
                const auto throat=row+glm::vec3(0,0,.07f*jet.radius);
                Require(std::any_of(hull.begin(),hull.begin()+doors,[&](const Vertex& v){
                    return v.material==float(ExplorerNozzles::mainGlow) && glm::distance(v.position,throat)<.001f;
                }),"Meridian is missing a powered exhaust throat");
                for(int column=-1;column<=1;++column){
                    const auto exit=row+jet.radius*glm::vec3(.56f*column,0,-.15f);
                    Require(std::count_if(ExplorerNozzles::meridianJets.begin(),ExplorerNozzles::meridianJets.end(),
                        [&](const auto& plume){return plume.direction==jet.direction &&
                            glm::distance(plume.outlet,exit)<.001f;})==1,"Split engine plume misaligned");
                }
            }
        }
        const auto lowered=glm::rotate(glm::mat4(1),CargoDeck::GateAngle(1,variant),glm::vec3(1,0,0));
        float toe=0;
        for(size_t i=gate;i<hull.size();++i){
            const auto p=lowered*glm::vec4(hull[i].position,1);
            Require(p.y+CargoDeck::floor>=CargoDeck::ground-.001,"Loading gate penetrates landing surface");
            toe=std::min(toe,p.z);
        }
        Require(std::abs(toe+CargoDeck::rampLength)<.001f,"Gate toe does not match walkable ramp");
        std::cout<<" carrier "<<variant<<"="<<hull.size()/3;
    }
    for(unsigned v=1;v<=4;++v){
        hull.clear();
        if(v<3)LuxuryMesh::Append(hull,doors,ramp,detailed,v==2);
        else MiningMesh::Append(hull,doors,ramp,detailed,v==4);
        Require(doors>0 && doors<ramp && size_t(ramp)<hull.size(),"Invalid moving hull ranges");
        validateHatch(hull,doors,ramp);
        checkNormals(hull);
        std::cout<<" variant "<<v<<"="<<hull.size()/3;
    }
    std::cout<<"\n";
    const auto station=EnduranceModel::Build(detailed);
    Require(!station.empty() && station.size()%3==0,"Incomplete station mesh");
    for(size_t i=0;i<station.size();i+=3)checkFace(station[i],station[i+1],station[i+2]);
    if(!detailed)Require(suit.indices.size()<30000 && ship.size()<12000 && station.size()<6000,
        "Distant meshes exceed their triangle budgets");
    std::cout<<(detailed?"Near":"Far")<<" model triangles: suit="<<suit.indices.size()/3<<" Explorer="<<ship.size()/3
             <<" Vesper="<<fighter.size()/3<<" Endurance="<<station.size()/3<<"\n";
}
void CheckEndurance(){
    EnduranceEva eva;
    eva.Begin();
    Require(!eva.AtHatch(),"Spawned inside the boarding trigger");
    eva.Move(EnduranceEva::Forward()*6.8f);
    Require(eva.AtHatch(),"Cannot reach exterior hatch");
    eva.Begin();
    const auto step=EnduranceEva::Forward()*.016f;
    for(int i=0;i<360 && !eva.AtHatch();++i)
        Require(eva.Move(step)==step,"EVA cancelled an unobstructed step");
    Require(eva.AtHatch(),"Short strides cannot reach the hatch");
    Require(glm::length(eva.Move(EnduranceEva::Forward()*15.f))<6.f,"EVA deck edge missed");
    auto p=EnduranceEva::Hatch();
    const auto axis=EnduranceEva::Up();
    Require(EnduranceEva::CanBoard(p+axis*2.f) && !EnduranceEva::CanBoard(p-axis),"Hatch approach");
    auto contact=EnduranceEva::Clip(p+axis*100.f,p-axis*100.f);
    Require(contact.z>p.z && contact.z<p.z+1,"Fast approach crossed the Endurance hull");
    eva.BeginAtHatch();
    eva.Fly({},false,.05f,eva.Height(),{},nullptr,axis,false);
    Require(eva.Drifting(),"Flight pack left Endurance boots locked");
    eva.Fly({},false,.05f,eva.Height(),{},nullptr,axis,true);
    Require(!eva.Drifting(),"Endurance boots did not replant with pack off");
    eva.Fly({},false,.05f,eva.Height(),{},nullptr,EnduranceEva::Forward(),false);
    eva.Fly({},false,.05f,eva.Height(),{},nullptr,EnduranceEva::Forward(),true);
    Require(!eva.Drifting(),"Turning the suit prevented magnetic contact on the Endurance deck");
    eva.Fly(axis,false,.05f,eva.Height(),{});
    Require(eva.Drifting() && eva.AtHatch(),"Cannot re-enter Endurance while hovering at the hatch");
    for(int i=0;i<20;++i)eva.Fly(axis,false,.05f,eva.Height(),{});
    Require(!eva.AtHatch(),"Endurance hatch reached through space");
    for(int i=0;i<50;++i)eva.Fly(-axis,false,.05f,eva.Height(),{});
    Require(eva.AtHatch() && eva.Height()>=eva.Floor({})+.87f,"EVA fell through the access deck");
    EnduranceCabin cabin;
    Require(!cabin.gravity && cabin.AtHatch(),"Endurance cabin must start at the hatch with artificial gravity off");
    cabin.Move({0,-10});
    Require(!cabin.AtControls(),"Walked through the pilot seat");
    cabin.Move({.82f,0});cabin.Move({0,-1});
    Require(cabin.AtControls(),"Helm inaccessible");
    cabin.gravity=false;
    cabin.Advance({},1,.1f,false);
    const float start=cabin.Eye().y;
    cabin.Advance({},0,.1f,false);
    Require(cabin.Eye().y>start,"Endurance cabin lost zero-g momentum");
    for(int i=0;i<30;++i)cabin.Advance({},1,.1f,false);
    Require(cabin.Eye().y<1.1f && cabin.velocity.y==0,"Floated through Endurance roof");
    cabin.gravity=true;
    for(int i=0;i<10;++i)cabin.Advance({},0,.1f,false);
    Require(cabin.lift==0 && cabin.velocity.y==0,"Endurance gravity failed to restore deck contact");
    cabin.Move({0,10});
    Require(cabin.AtHatch(),"Cannot return to hatch");
}
static void CheckWildlifeTissue(){
    using V=glm::vec3;
    for(unsigned i=0;i<Mammal::Count;++i){
        const auto species=Mammal::Species(i);
        const auto& breed=Mammal::Info(species);
        auto pose=Mammal::Rest(species);
        WildlifeTissue::Torso trunk;
        constexpr float dt=1.f/60.f;
        trunk.Advance(0,pose,species,1);
        trunk.Advance(dt,pose,species,1);
        for(auto& p:pose)p.x+=.073f;
        trunk.Advance(dt,pose,species,1);
        const auto displaced=trunk.spring.offset;
        Require(displaced.x<0 && glm::length(displaced)<.073f*breed.width,
                "Wildlife torso did not lag acceleration within the species limit");
        trunk.Advance(0,pose,species,1);
        Require(trunk.spring.offset==displaced,"Paused wildlife tissue moved");
        for(int step=0;step<90;++step)trunk.Advance(dt,pose,species,1);
        Require(glm::length(trunk.spring.offset)<1.e-5f,"Wildlife tissue did not settle");
        unsigned flexible=0;
        for(const auto& v:Mammal::Build(species,true))if(v.flex.weight){
            Require(v.bone==Mammal::Chest || (v.bone>=Mammal::Leg0 && v.bone<Mammal::Withers &&
                    (v.bone-Mammal::Leg0)%4==0),"Tissue moved a rigid wildlife extremity");
            if(v.flex.weight>128)++flexible;
        }
        Require(flexible>0,"Wildlife body has no flexible flank");
    }
    WildlifeTissue::Motion fish,dolphin,goose;
    const V cruise(3,0,0),turn(3,1,0);
    fish.Swim(0,cruise,Wildlife::Fish,1);
    dolphin.Swim(0,cruise,Wildlife::Dolphin,2.5f);
    goose.Fly(0,cruise,Wildlife::Goose,1.86f);
    const auto lean=fish.Swim(.025,turn,Wildlife::Fish,1);
    const auto soft=dolphin.Swim(.025,turn,Wildlife::Dolphin,2.5f);
    const auto bird=goose.Fly(.025,turn,Wildlife::Goose,1.86f);
    Require(soft.y<lean.y && lean.y<0 && bird.y<0,"Bird or marine species lost inertial response");
    Require(dolphin.Swim(5,cruise,Wildlife::Dolphin,2.5f)==V(0),"Culled wildlife reused stale motion");
    Hybrid::Cushion pet,still;
    const auto padding=[](Hybrid::Cushion& animal,float gait,double t){
        const auto pose=HybridMesh::Pose(Mammal::BrownBear,true,gait,float(t));
        return animal.Advance(Mammal::BrownBear,true,glm::mat3(1),pose[HybridMesh::Body],gait,t);
    };
    padding(pet,.8f,1.);
    const auto bend=padding(pet,1.3f,1.+1./60.);
    Require(bend.z<0 && glm::length(V(bend))<.006f && padding(pet,1.3f,1.+1./60.)==bend &&
            V(padding(still,1.3f,1.+1./60.))==V(0) && V(padding(pet,0,3.))==V(0),
            "Companion tissue lost bounded, independent motion across pause or culling");
}
void CheckMarineModels(){
    using namespace MarineAnimalGeometry;
    const auto check=[](const auto& build,const char* label){
        size_t distant=0;
        for(bool close:{false,true}){
            const auto mesh=build(close);
            Require(!mesh.empty() && mesh.size()%3==0,"Incomplete marine mesh");
            if(!close)distant=mesh.size();
            else Require(mesh.size()>2*distant,"Marine detail tiers are indistinguishable");
            for(size_t i=0;i<mesh.size();i+=3){
                for(size_t j=i;j<i+3;++j){
                    const auto& v=mesh[j];
                    Require(glm::length(v.position)<1 && std::abs(glm::length(v.normal)-1)<.001f,
                        "Invalid marine vertex or normal");
                    Require(v.part==mesh[i].part && v.part>=0 && v.part<=static_cast<float>(Pectoral),
                        "Marine triangle crosses a material boundary");
                }
                auto n=glm::cross(mesh[i+1].position-mesh[i].position,mesh[i+2].position-mesh[i].position);
                Require(glm::dot(n,n)>0,"Degenerate marine triangle");
            }
            if(close)std::cout<<label<<" triangles: "<<mesh.size()/3<<" near, "<<distant/3<<" far\n";
        }
    };
    check(SeaTurtle,"Turtle");
    check([](bool close){return Build(true,close);},"Dolphin");
    check([](bool close){return Build(false,close);},"Shark");
    for(bool dolphin:{false,true})for(bool close:{false,true}){
        // The only open edges on the dorsal foils are their roots. Each
        // endpoint must be inside the body, even at the trailing edge.
        std::vector<Vertex> fins;
        MarineAnimalGeometry::Detail::Fins(fins,dolphin,close);
        std::vector<std::pair<glm::vec3,glm::vec3>> edges;
        for(size_t i=0;i<fins.size();i+=3){
            if(fins[i].part!=float(FinSkin) || fins[i].position.y<=0)continue;
            for(int j=0;j<3;++j){
                auto a=fins[i+j].position,b=fins[i+(j+1)%3].position;
                // The collapsed tip can differ by an ulp across angles.
                auto same=[](auto x,auto y){return glm::distance(x,y)<1.e-7f;};
                if(same(a,b))continue;
                auto it=std::find_if(edges.begin(),edges.end(),[&](const auto& e){
                    return (same(a,e.first) && same(b,e.second)) || (same(a,e.second) && same(b,e.first));
                });
                if(it==edges.end())edges.emplace_back(a,b);
                else edges.erase(it);
            }
        }
        Require(edges.size()==(close?16u:6u)*(dolphin?1u:2u),"Unexpected dorsal fin seam");
        for(const auto& edge:edges)for(auto point:{edge.first,edge.second}){
            auto s=MarineAnimalGeometry::Detail::Shape(dolphin,point.x);
            auto offset=glm::vec2((point.y-s.x)/s.y,point.z/s.z);
            Require(glm::length(offset)<.97f,"Exposed dorsal fin root");
        }
    }
    const auto fish=[&](FishType kind,const char* name){
        check([kind](bool close){return FishMesh(kind,close);},name);
    };
    fish(FishType::Silver,"Silver fish");
    fish(FishType::BlueTang,"Blue tang");
    fish(FishType::Clownfish,"Clownfish");
    fish(FishType::Pennant,"Pennant bannerfish");
}
void CheckSuitPhysics();
void CheckBodyPhysics();
void CheckExplorerDrop();
void CheckExplorerOrbit();
void CheckHelmOrbit();
void CheckWormholeTransit();
void CheckVehiclePhysics();
void CheckWheelTerrain();
void CheckPickups();
void CheckSharedProps();
void CheckPropArchive();
void CheckSuitRagdoll();
void CheckModelPhysics();
void CheckSurfaceCollision();
void CheckCityCollision();
static void CheckSoftTissue(){
    using namespace AstronautMesh;
    const auto landing=[](int hz,int fat){
        SuitPhysics::Pose bones;
        bones.fill(glm::mat4(1));
        Appearance::Look look;
        look[Appearance::Fat]=std::uint8_t(fat);
        SoftTissue::Rig actor;
        actor.Advance(bones,look,1,0.,{0,-3.f,0});
        float peak=0;
        const Vertex flank{{.12f,1.16f,.05f},{1,0,0},{},float(Body),float(Fabric)};
        const auto fit=SoftTissue::Bind(flank);
        for(int i=1;i<=hz*2;++i){
            actor.Advance(bones,look,1,double(i)/hz);
            auto p=flank.position,n=flank.normal;
            actor.Apply(fit,p,n);
            Require(std::abs(glm::length(n)-1.f)<1e-4f && glm::distance(p,flank.position)<.019f,
                    "Tissue displacement bound or normal failed");
            peak=std::max(peak,flank.position.y-p.y);
        }
        Require(glm::length(actor.nodes[0].bend)<1.e-5f,"Soft tissue did not settle");
        actor.Advance(bones,look,1,4.,{12,0,0});
        Require(actor.nodes[0].bend==glm::vec3(0),"Animation cut retained momentum");
        return peak;
    };
    const auto firm=landing(60,10),soft=landing(60,95);
    Require(soft>firm && soft>.004f && std::abs(landing(30,95)-landing(144,95))<.004f,
            "Soft tissue response lost mass or frame-rate stability");
    for(auto joint:{Head,ForearmX,BootNegX})
        Require(!SoftTissue::Bind({{0,1.21f,0},{},{},float(joint),27.f}).weight,"Rigid anchor moved");
    Require(!SoftTissue::Bind({{0,1.21f,0},{},{},float(Body),float(Metal)}).weight,
            "Equipment responded like soft tissue");
    std::cout<<"Tissue landing, recovery, rig cuts and anchors passed. Peak travel "
             <<firm*1000<<" to "<<soft*1000<<" mm\n";
}

static void CheckClothingWeather(){
    CrewWeather::Exposure garment;
    garment.Advance(.1f,0,1,0,0,.9f,{15,-5});
    Require(garment.wind.x>0 && garment.wind.y<0 && garment.mud.x>garment.mud.y &&
            garment.mud.w==0 && garment.blood.w>.9f,"Footfall and splatter exposure bands");
    for(int i=0;i<300;++i)garment.Advance(.05f,0,0,0,1,0,{14,0});
    Require(garment.snow.w>.7f && garment.snow.w>garment.snow.y && garment.water.w==0,
            "Snow did not collect on the exposed head and shoulders");
    const auto indoors=garment.snow;
    garment.Advance(1,0,0,0,0,0,{});
    Require(garment.wind==glm::vec2(0) && garment.snow.w<indoors.w && garment.water.w>0,
            "Shelter should block wind and allow melting");
    for(int i=0;i<1000;++i)garment.Advance(.05f,0,0,1,0,0,{});
    Require(garment.mud==glm::vec4(0) && garment.blood==glm::vec4(0) &&
            garment.snow==glm::vec4(0) && garment.water.w>.9f,"Rain did not clean the wet garment");
    garment.Advance(185.f,0,0,0,0,0,{});
    Require(garment.water==glm::vec4(0),"Garment did not dry");
    garment.Advance(.1f,.25f,0,0,0,0,{});
    Require(garment.water.x==1 && garment.water.y==0 && garment.water.w==0,
            "Shallow water reached above the boots");
    std::cout<<"Clothing wind, mud, snow, melt, rain wash, immersion and drying passed\n";
}

int main()
{
#ifdef _MSC_VER
    // Automated checks must fail in their log instead of blocking on a CRT
    // dialog that the calling build cannot dismiss or report.
    _CrtSetReportMode(_CRT_ASSERT,_CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT,_CRTDBG_FILE_STDERR);
    _set_abort_behavior(0,_WRITE_ABORT_MSG|_CALL_REPORTFAULT);
#endif
    try {
    Require(FleetArt::Load("assets/fleet/finish.bin"),"Missing fleet bake");
    CheckAppearanceProfiles();
    CheckSoftTissue();
    CheckClothingWeather();
    CheckDocking();
    CheckDockingMotion();
    CheckBerthAndEva();
    CheckFleetCollision();
    CheckIbexTerrain();
    CheckSiroccoEntry();
    std::cout<<"Sirocco heat, pressure, entry attitude and coating wear passed\n";
    CheckCrewModels();
    CheckPilotHands();
    CheckCivilianGunHandling();
    CheckGroundRampStride();
    CheckExplorerFlight();
    CheckAtmosphericFlight();
    CheckExplorerDrop();
    CheckExplorerOrbit();
    CheckHelmOrbit();
    CheckWormholeTransit();
    CheckVehiclePhysics();
    CheckWheelTerrain();
    CheckPickups();
    CheckSharedProps();
    CheckPropArchive();
    CheckSuitRagdoll();
    CheckSystemFlight();
    CheckHullFinish();
    CheckFlightModels(true);
    CheckFlightModels(false);
    CheckEndurance();
    CheckBodyPhysics();
    CheckModelPhysics();
    CheckSurfaceCollision();
    CheckCityCollision();
    CheckWildlifeTissue();
    CheckMarineModels();
    CheckSuitPhysics();
    Require(Astronomy::gargantuaHorizonAu>1.97 && Astronomy::gargantuaHorizonAu<1.98,"Black hole mass-to-horizon scale incorrect");
    Require(Astronomy::millerOrbitAu>Astronomy::gargantuaHorizonAu*3,"Miller model orbit is inside Schwarzschild ISCO");
    Require(std::abs(Astronomy::millerRadiusAu*Astronomy::metresPerAu-6371000)<.001,"Miller radius is not Earth scale");
    Require(std::abs(Astronomy::observerClearanceAu*Astronomy::metresPerAu-6.6)<1e-10,"Telescope observer clearance incorrect");
    for(double eccentricity:{0.0,.1,.8,.96714,.999999})for(double phase:{0.0,1e-9,.1,1.5,3.141592653589793}) {
        OrbitalMechanics::Orbit orbit{1,eccentricity,.1,.3,phase};
        const auto p=OrbitalMechanics::PositionAtTimeDouble(orbit,1,0);
        Require(std::isfinite(glm::length(p)),"Fast Kepler solver produced nonfinite orbit");
        Require(glm::length(p)>=1-eccentricity-1e-12 && glm::length(p)<=1+eccentricity+1e-12,"Fast Kepler solver left orbital bounds");
    }
    using namespace QuantumStates;
    Require(std::abs(KerrSpacetime::Horizon(2,0)-2)<1e-12 && std::abs(KerrSpacetime::ProgradeIsco(2,0)-6)<1e-12,"Kerr zero-spin limit is wrong");
    for(double spin:{-.8,0.0,.8,.98}){
        auto ray=KerrSpacetime::PastRay({20,2,3},glm::normalize(glm::dvec3(-1,.24,-.04)),2,spin);
        Require(std::abs(KerrSpacetime::Hamiltonian(ray,2,spin))<1e-12,"Kerr observer tetrad is not null");
        const double angular=glm::cross(ray.position,ray.momentum).z;
        double error=0;
        for(int step=0;step<20000;++step){
            if(KerrSpacetime::Radius(ray.position,2,spin)<KerrSpacetime::Horizon(2,spin)*1.1)break;
            KerrSpacetime::AdvanceRay(ray,2,spin,.002);
            error=std::max(error,std::abs(KerrSpacetime::Hamiltonian(ray,2,spin)));
        }
        Require(error<1e-7 && std::abs(glm::cross(ray.position,ray.momentum).z-angular)<1e-7,"Kerr null-ray invariants drifted");
        std::cout<<"Kerr spin="<<spin<<" max |H|="<<error<<"\n";
    }
    for (const auto &example : Examples())
    {
        if (example.family == Family::Box || example.family == Family::Oscillator || example.family == Family::Packet)
        {
            for (double time : {0.0, .7, 4.0})
            {
                double norm = 0;
                constexpr double dx = .004;
                for (int i = 0; i < 40000; ++i)
                {
                    const double x = -80 + (i + .5) * dx;
                    norm += std::norm(Evaluate(example, x, 0, time)) * dx;
                }
                if (std::abs(norm - 1) > 1e-5)
                    std::cerr << example.name << " norm=" << norm << "\n";
                Require(std::abs(norm - 1) < 1e-5, "Analytic wavefunction normalization failed");
            }
        }
        if (example.family == Family::Spin || example.family == Family::Bell)
        {
            for (double time : {0.0, .7, 4.0})
            {
                double norm = 0;
                for (double p : Probabilities(example, time))
                {
                    Require(p >= 0 && p <= 1, "Invalid probability");
                    norm += p;
                }
                Require(std::abs(norm - 1) < 1e-12, "Qubit probabilities not normalized");
            }
        }
    }
    for (int potential = 0; potential < 3; ++potential)
    {
        Solver solver;
        solver.Reset(potential);
        Require(std::abs(solver.Norm() - 1) < 1e-12, "Initial numerical norm failed");
        solver.Advance(5);
        Require(std::abs(solver.Norm() - 1) < 1e-10, "Crank-Nicolson lost probability");
        if (potential == 0)
        {
            double left = 0, right = 0;
            for (int i = 0; i < Solver::size; ++i)
            {
                const double x = -Solver::extent + i * Solver::dx;
                if (x < -.5)
                    left += std::norm(solver.Wave()[i]) * Solver::dx;
                if (x > .5)
                    right += std::norm(solver.Wave()[i]) * Solver::dx;
            }
            Require(left > .1 && right > .01, "Barrier did not produce reflected and transmitted waves");
            std::cout << "Barrier R=" << left << " T=" << right << " norm=" << solver.Norm() << "\n";
        }
    }
    StarSystem solar;
    solar.LoadSolarSystem();
    CheckLiveApproach(solar);
    {
        constexpr int earth=2,mars=3,moon=13;
        for(int body:{earth,mars,moon}){
            const auto& planet=solar.Planets()[body];
            const double r=planet.radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu;
            ExplorerFlight ship;
            Require(ship.Spawn(body,planet.radiusEarth,planet.massEarth,planet.pressureBars,{0,r,0},r) &&
                    ship.grounded,"Boot check could not initialize a parked ship");
            for(double density:{ship.density,0.,1.225}){
                ship.density=density;
                Require(MagneticBoots::Allowed(ship,ship,ship.grounded)==(body!=earth),
                        "Parked ship boot eligibility must follow local gravity regardless of air density");
            }
        }
    }
    {
        const auto earth=solar.Position(2,0);
        const auto outward=glm::normalize(earth);
        solar.camera=earth+outward*Astronomy::earthRadiusAu*1.000001;
        const double surfaceClock=solar.ObserverClockRate(0);
        solar.camera=earth+outward*Astronomy::earthRadiusAu*1.2;
        const double orbitClock=solar.ObserverClockRate(0);
        Require(surfaceClock<orbitClock && orbitClock-surfaceClock<1e-8,"Nearby planetary gravity is missing from camera time");
        std::cout.precision(12);std::cout<<"Earth clock surface="<<surfaceClock<<"; elevated="<<orbitClock<<"\n";
        solar.camera={0,0,3};
    }
    for (int orbital = 0; orbital < 7; ++orbital)
    {
        double norm = 0, angular = 0;
        for (int i = 0; i < 20000; ++i)
            norm += std::pow(HydrogenRadial(orbital, (i + .5) * .01), 2) * .01;
        Require(std::abs(norm - 1) < 1e-7, "Hydrogen radial probability not normalized");
        const double radialAtOne = HydrogenRadial(orbital, 1);
        for (int i = 0; i < 4096; ++i)
        {
            const double z = 1 - 2 * (i + .5) / 4096, angle = i * 2.399963229728653;
            const double x = std::sqrt(1 - z * z) * std::cos(angle), y = std::sqrt(1 - z * z) * std::sin(angle);
            angular +=
                std::norm(Hydrogen3D(orbital, x, y, z, 0)) / (radialAtOne * radialAtOne) * 12.566370614359172 / 4096;
        }
        Require(std::abs(angular - 1) < 1e-4, "Hydrogen angular probability not normalized");
    }
    Require(solar.Planets().size() == 21 && solar.AsteroidCount() == 4096, "Solar system catalogue incomplete");
    const int mouth=static_cast<int>(solar.Planets().size())-1;
    const auto& wormhole=solar.Planets()[mouth];
    Require(wormhole.wormhole && wormhole.parent==5 && wormhole.massEarth==0 && !wormhole.atmosphere,"Wormhole is not a Saturn test object");
    const double wormholeMu=Astronomy::solarGravityAu*solar.Planets()[5].massEarth*5.97217e24/1.98847e30;
    const double wormholePeriod=glm::two_pi<double>()/OrbitalMechanics::MeanMotion(wormholeMu,wormhole.orbit.semiMajorAxis);
    const auto relativeMouth=[&](double time){return solar.Position(mouth,time)-solar.Position(5,time);};
    Require(glm::length(relativeMouth(0)-relativeMouth(wormholePeriod))<1e-12,"Wormhole Saturn-relative orbit did not close");
    Require(glm::length(relativeMouth(0)-relativeMouth(wormholePeriod*.25))>.01,"Wormhole did not move relative to Saturn");
    const double massLength=WormholePhysics::MassLength(),aLength=WormholePhysics::SpinLength();
    Require(massLength*(1+WormholePhysics::Deformation*WormholePhysics::Deformation)+std::sqrt(std::pow(massLength*(1+WormholePhysics::Deformation*WormholePhysics::Deformation),2)-aLength*aLength)>1-1e-12,"Incorrect throat normalization");
    Require(massLength+std::sqrt(massLength*massLength-aLength*aLength)<1,"Wormhole throat is behind the Kerr horizon");
    Require(1-2*massLength+aLength*aLength>0,"Throat metric has a horizon singularity");
    solar.SelectPlanet(mouth);glm::vec3 mouthFront(0,0,-1),mouthUp(0,1,0);
    solar.ToggleLanding(0,mouthFront,mouthUp);Require(!solar.IsLanded(),"Landed on a wormhole as if it were terrain");
    const auto &earth = solar.Planets()[2];
    const double year =
        6.283185307179586 / OrbitalMechanics::MeanMotion(Astronomy::solarGravityAu, earth.orbit.semiMajorAxis);
    Require(year / 86400 > 365 && year / 86400 < 366, "Earth year not physical");
    Require(std::abs(earth.radiusEarth * Astronomy::earthRadiusAu * Astronomy::metresPerAu - 6371008.4) < .01,
            "Earth radius scale incorrect");
    CheckEarthTerrain();
    Require(glm::length(solar.Position(2, 0) - solar.Position(2, year)) < 1e-9, "Earth orbit not closed");
    const double moonDistance = glm::length(solar.Position(13, 0) - solar.Position(2, 0));
    Require(moonDistance * Astronomy::metresPerAu > 350e6 && moonDistance * Astronomy::metresPerAu < 410e6,
            "Moon did not orbit Earth at physical distance");
    {
        CameraMotion::VerticalKeys keys;
        keys.PressSpace(0,true);
        Require(keys.Axis(.1)==0 && keys.ReleaseSpace(.1) && !keys.ReleaseSpace(.1),
                "A short Space tap should pause once without motion");
        keys.PressSpace(1,true);
        Require(keys.Axis(1.25)==1 && keys.Axis(2)==1 && !keys.ReleaseSpace(2) && !keys.Axis(2),
                "Holding Space should rise without pausing on release");
        keys.PressControl(3);
        Require(!keys.Axis(3.05) && keys.Axis(3.25)==-1,"Ctrl shortcut grace and sustained descent");
        keys.PressSpace(4,true);
        Require(!keys.Axis(4.05) && !keys.ReleaseSpace(4.1) && keys.Axis(4.1)==-1,
                "Opposite vertical keys must cancel without pausing");
        keys={};
        keys.PressSpace(5,false);
        Require(keys.Axis(5)==1 && !keys.ReleaseSpace(5.05),"Locked clocks should allow immediate lift");
        keys.PressSpace(6,true);
        keys={};
        Require(!keys.ReleaseSpace(6.1) && !keys.Axis(7),"Lost focus must clear queued Space taps");
    }
    glm::vec3 front(0, 0, -1), up(0, 1, 0);
    for (int i = 0; i < 10000; ++i)
    {
        CameraMotion::Roll(front, up, .013f);
        CameraMotion::Look(front, up, .007f, -.005f, false);
    }
    Require(std::abs(glm::dot(front, up)) < 1e-5f && std::abs(glm::length(up) - 1) < 1e-5f, "Camera basis drifted");
    solar.SelectPlanet(2);
    const glm::dvec3 offset(earth.radiusEarth * Astronomy::earthRadiusAu * 5, 0, 0);
    solar.camera = solar.Position(2, 0) + offset;
    solar.ToggleRotationFollow(0);
    const double quarterDay = earth.daySeconds * .25;
    solar.Update(quarterDay, front, up);
    const auto tilt = glm::rotate(glm::dmat4(1), static_cast<double>(earth.tilt), glm::dvec3(1, 0, 0));
    const glm::dmat3 delta(tilt * glm::rotate(glm::dmat4(1), 1.5707963267948966, glm::dvec3(0, 1, 0)) *
                           glm::transpose(tilt));
    Require(glm::length(solar.camera - solar.Position(2, quarterDay) - delta * offset) < 1e-12,
            "Camera did not follow object rotation");
    const auto pausedCamera = solar.camera;
    solar.Update(quarterDay, front, up);
    Require(glm::length(solar.camera - pausedCamera) < 1e-12, "Paused rotation-follow moved camera");
    StarSystem a, b, c;
    Require(StarSystem::DescribeStar(5,"Orbiting star 2").temperature==10000,"Orbiting star metadata diverged from rendered temperature");
    a.Generate(64, "A");
    b.Generate(64, "A");
    c.Generate(65, "B");
    Require(a.Planets().size() == b.Planets().size(), "Generation not deterministic");
    Require(a.Planets()[0].seed == b.Planets()[0].seed && a.Planets()[0].seed != c.Planets()[0].seed,
            "Planet seeds not deterministic and distinct");
    for (int i = 0; i < static_cast<int>(a.Planets().size()); ++i)
        Require(glm::length(a.Position(i, 12345) - b.Position(i, 12345)) < 1e-12,
                "Generated positions not deterministic");
    std::set<std::string> layouts;
    int leadingGiants=0,rockOnly=0,moons=0;
    for(int id=10;id<1034;++id){
        StarSystem generated,revisited;generated.Generate(id,"Survey");revisited.Generate(id,"Survey");
        const auto& worlds=generated.Planets();
        Require(!worlds.empty() && worlds.size()==revisited.Planets().size(),"System missing or not repeatable");
        std::string layout;bool onlyRock=true;
        for(size_t index=0;index<worlds.size();++index){
            const auto& planet=worlds[index];const auto& same=revisited.Planets()[index];
            Require(planet.seed==same.seed && planet.orbit.semiMajorAxis==same.orbit.semiMajorAxis
                && planet.radiusEarth==same.radiusEarth && planet.color==same.color,"Revisit changed planet identity");
            Require(planet.massEarth>0 && planet.radiusEarth>0 && std::isfinite(planet.temperature),"Invalid generated body");
            if(planet.parent>=0){
                ++moons;Require(planet.parent<static_cast<int>(index),"Moon parent must precede child");
                const auto& parent=worlds[planet.parent];
                const double hill=parent.orbit.semiMajorAxis*(1-parent.orbit.eccentricity)*
                    std::cbrt(parent.massEarth/(3*332946.0487*generated.Host().massSolar));
                Require(planet.orbit.semiMajorAxis*(1+planet.orbit.eccentricity)<hill*.23,"Moon outside stable Hill region");
                Require(planet.orbit.semiMajorAxis*(1-planet.orbit.eccentricity)>2.5*parent.radiusEarth*Astronomy::earthRadiusAu,"Moon inside Roche margin");
                continue;
            }
            layout+=planet.gas?'G':'R';onlyRock=onlyRock&&!planet.gas;
            if(index==0 && planet.gas)++leadingGiants;
            if(index>0){const auto& previous=worlds[index-1];
                Require(planet.orbit.semiMajorAxis*(1-planet.orbit.eccentricity)>
                    previous.orbit.semiMajorAxis*(1+previous.orbit.eccentricity),"Generated primary orbits cross");}
        }
        layouts.insert(layout);if(onlyRock)++rockOnly;
        Require(generated.Host().ageGyr>0 && generated.Host().ageGyr<13.8,"Invalid stellar age");
    }
    Require(layouts.size()>70 && leadingGiants>50 && rockOnly>20 && moons>100,"System architecture diversity collapsed");
    std::cout<<"Generation survey: "<<layouts.size()<<" primary layouts; "<<leadingGiants<<" leading giants; "<<moons<<" moons\n";
    Universe::Catalog catalogue;catalogue.Generate();
    Require(std::abs(glm::determinant(MilkyWayModel::Orientation())-1)<1e-12,"Galactic frame is not orthonormal/right-handed");
    Require(glm::length(MilkyWayModel::ToModelKpc(glm::dvec3(0))-glm::dvec3(8.277,0,0))<1e-12,"Sun is not at the measured Galactic radius");
    const auto sample=glm::dvec3(2,.3,-4);
    Require(glm::length(MilkyWayModel::ToModelKpc(MilkyWayModel::ToWorldAu(sample))-sample)<1e-12,"Galactic coordinate round trip failed");
    for(int i=0;i<32;++i){
        const auto point=catalogue.Positions()[i*461]+glm::dvec3(31,-11,13)*Astronomy::auPerLightYear;
        int closest=-2;double best=glm::dot(point,point);
        for(int j=0;j<Universe::StarCount;++j){const auto delta=catalogue.Positions()[j]-point;double distance=glm::dot(delta,delta);if(distance<best){best=distance;closest=Universe::StarId(j);}}
        Require(catalogue.Nearest(point)==closest,"Nearest-star tree disagrees with full catalogue");
    }
    {
        // The Sun and its closest neighbour must exchange ownership halfway
        // along their connecting segment, even after many short movements.
        const auto& stars=catalogue.Positions();
        const auto next=std::min_element(stars.begin(),stars.end(),[](const auto& a,const auto& b){
            return glm::dot(a,a)<glm::dot(b,b);
        });
        const int neighbour=Universe::StarId(int(next-stars.begin()));
        bool reused=false;
        for(int i=0;i<1000;++i){
            const auto camera=*next*((i+.5)/1000.);
            Require(catalogue.Nearest(camera)==(i<500?-2:neighbour),"Nearest cache crossed a stellar midpoint");
            reused|=catalogue.LastNearestTreeVisits()==0;
        }
        Require(reused,"Moving nearest search never reused a bounded result");
        // Probe both sides of a galaxy coverage threshold. Compare each
        // incremental update to a fresh stream with no prior camera history.
        const auto field=Universe::GalaxyAt(22);
        const double edge=Universe::StreamHalfSize(22).x+12000*Astronomy::auPerLightYear*std::pow(10.,.08*(-2-13));
        Universe::Catalog moving;
        for(double offsetAu:{-128.,-64.,-1.,1.,64.,128.,-1.}){
            const auto p=field.centerAu+field.rotation*glm::dvec3(edge+offsetAu,0.,0.);
            Universe::Catalog fresh;
            fresh.UpdateStream(p,-2);moving.UpdateStream(p,-2);
            Require(moving.ResidentCells()==fresh.ResidentCells() && moving.StreamStars().size()==fresh.StreamStars().size(),
                    "Stream cache crossed a galaxy coverage boundary");
            for(size_t i=0;i<fresh.StreamStars().size();++i)
                Require(moving.StreamStars()[i].index==fresh.StreamStars()[i].index,"Stream cache changed star identities");
        }
    }
    Require(FlightUnits::Label(1/Astronomy::metresPerAu).find("m/s")!=std::string::npos
        && FlightUnits::Label(Astronomy::lightSpeedAu).find("c")!=std::string::npos
        && FlightUnits::Label(1).find("AU/s")!=std::string::npos
        && FlightUnits::Label(Astronomy::auPerLightYear).find("ly/s")!=std::string::npos,"Flight units do not span physical scales");
    Require(std::abs(FlightUnits::Step(FlightUnits::Step(1,1),-1)-1)<1e-12,"Wheel steps are not reversible");
    const double pc=206264.80624709636;
    Require(std::abs(StellarPhotometry::ApparentMagnitude(1,10*pc)-4.74)<1e-12
        && std::abs(StellarPhotometry::ApparentMagnitude(1,100*pc)-9.74)<1e-12
        && std::abs(StellarPhotometry::ApparentMagnitude(100,10*pc)+.26)<1e-12,"Magnitude does not follow luminosity/distance scaling");
    for(double limit:{-2.,7.,30.})for(double luminosity:{1e-12,1.,4.,1e6}){
        const double edge=StellarPhotometry::SolarVisibilityDistanceAu(limit)*std::sqrt(luminosity);
        Require(StellarPhotometry::Visible(luminosity,edge*.999999,limit) &&
                !StellarPhotometry::Visible(luminosity,edge*1.000001,limit),"Batch culling changed the visibility threshold");
    }
    NavigationCatalog navigator;navigator.Initialize(catalogue);
    const auto earthSearch=navigator.Find("Earth",0),moonSearch=navigator.Find("Moon",0),tonSearch=navigator.Find("TON 618",0);
    Require(!earthSearch.empty() && earthSearch[0].name=="Earth","Object finder lost Earth");
    Require(!moonSearch.empty() && moonSearch[0].parent=="Earth","Moon hierarchy lost Earth parent");
    const auto jovian=navigator.Find("Jupiter",0);
    const auto satellites=navigator.Children(jovian[0],0);
    const auto wormholes=navigator.Find("Saturn Kerr Wormhole",0);
    Require(wormholes.size()==1 && wormholes[0].wormhole && wormholes[0].parent=="Saturn","Wormhole missing from Object Finder");
    Require(navigator.Parent(wormholes[0]).name=="Saturn","Wormhole hierarchy does not lead back to Saturn");
    const auto saturnChildren=navigator.Children(navigator.Object(-2,5,0),0);
    Require(std::any_of(saturnChildren.begin(),saturnChildren.end(),[](const auto& e){return e.wormhole;}),"Saturn overview omits its wormhole");
    Require(std::count_if(satellites.begin(),satellites.end(),[](const auto& e){return e.parent=="Jupiter";})==4,"Jupiter satellite overview is incomplete");
    Require(navigator.Parent(moonSearch[0]).name=="Earth" && navigator.Parent(jovian[0]).name=="Sun","Hierarchy Back did not reach the physical parent");
    Require(!tonSearch.empty() && tonSearch[0].system==GalacticCores::tonId && GalacticCores::Get(GalacticCores::tonId).massSolar>4e10,"TON 618 is absent or incorrectly scaled");
    const auto generatedName=Universe::StarName(37);StarSystem named;named.Generate(47,generatedName);
    Require(!navigator.Find(named.Planets().back().name,0).empty(),"Unvisited generated planet is not findable by name");
    Require(!navigator.Find("Solar asteroid 4096",0).empty(),"Small-body name lookup failed");
    Require(!navigator.Find("Earth satellite barycentre",0).empty(),"Computed barycentre cannot be found by its name");
    for(const auto& nebula:CelestialPhenomena::Nebulae()){
        Require(!navigator.Find(nebula.name,0).empty(),"Nebula is not findable by name");
        Require(Universe::GalaxyAt(0).Contains(nebula.positionAu) && nebula.radiusLy>0,"Nebula has invalid Galactic coordinates or size");
    }
    const auto nearby=navigator.Nearby(glm::dvec3(0),glm::dvec3(1,0,0),20,0);
    Require(!nearby.empty() && std::is_sorted(nearby.begin(),nearby.end(),[](const auto& a,const auto& b){return a.distanceAu<b.distanceAu;}),"Nearby search is not distance sorted");
    const glm::dvec3 distant(1e15,1e15,1e15);NavigationEntry precision;precision.anchorAu=distant;precision.localAu={.0000000001,0,0};
    Require(precision.Distance(distant,glm::dvec3(0))==1e-10,"Hierarchical distance flattened local precision");
    bool rejected=false;try{navigator.Nearby(glm::dvec3(0),glm::dvec3(0),-1,0);}catch(const std::invalid_argument&){rejected=true;}
    Require(rejected,"Nearby search accepted a negative radius");
    std::cout<<"Navigation checks: coordinate precision, nearest-star tree, global names, planetary satellites, TON 618 and flight units passed\n";
    Require(catalogue.Positions().size()==Universe::StarCount,"Stellar catalogue size changed");
    {
        const auto core=MilkyWayModel::ToWorldAu({4,0,0}),rim=MilkyWayModel::ToWorldAu({15.7,0,0});
        Require(Universe::StellarDensity(0,core)>Universe::StellarDensity(0,rim)*20,"Star density does not thin at the Galactic rim");
        Require(Universe::StellarDensity(0,core)>Universe::StellarDensity(0,MilkyWayModel::ToWorldAu({4,4,0}))*20,"Star density ignores height above disk");
        size_t mainResidents=0;
        for(int galaxy:{0,1,4,5,6,7,8,9,10,27,Universe::StreamGalaxyCount-1}){
            const auto group=Universe::GalaxyAt(galaxy);
            const auto position=galaxy==0?glm::dvec3(0):group.centerAu;
            catalogue.UpdateStream(position,7);
            Require(!catalogue.StreamStars().empty(),"Entered galaxy has no seeded stars");
            const auto saved=catalogue.StreamStars();const auto revision=catalogue.StreamRevision();
            Require(!catalogue.UpdateStream(position,7) && catalogue.StreamRevision()==revision,"Stationary camera regenerated its star cells");
            if(galaxy==0){
                const auto& sample=saved.front();
                const auto seedName=Universe::StarName(sample.index);
                const auto root=navigator.UniverseRoot();
                const auto all=navigator.Children(root,0);
                catalogue.SetGeneratedHidden(true);
                Require(catalogue.Nearest(sample.position)==-2 && catalogue.Nearby(sample.position).empty(),
                        "Hidden stars still participate in proximity queries");
                Require(!catalogue.UpdateStream(glm::dvec3(1e18),7) && catalogue.StreamRevision()==revision,
                        "Hidden catalogue changed resident cells");
                for(const auto& query:std::vector<std::string>{"Local star 1","Procedural star","Procedural star 1","Seed star",seedName,"Field galaxy","Galaxy 1"})
                    Require(navigator.Find(query,0).empty(),"Finder exposed a hidden destination");
                for(const auto& query:{"Sun","Gargantua","Panurge","Sagittarius A*","TON 618","Milky Way","Andromeda","M32"})
                    Require(!navigator.Find(query,0).empty(),"Visibility filter hid a named destination");
                const auto visible=navigator.Children(root,0);
                Require(visible.size()+3+Universe::DistantGalaxies==all.size(),"Universe overview filter mismatch");
                const auto named=navigator.Nearby(glm::dvec3(0),glm::dvec3(0),1e12,0);
                Require(named.size()==9,"Nearby list should retain the two presets, five companions and two named cores");
                catalogue.SetGeneratedHidden(false);
                Require(catalogue.Nearest(sample.position)==Universe::StarId(sample.index) && !navigator.Find(seedName,0).empty()
                        && navigator.Children(root,0).size()==all.size(),"Restoring generated destinations changed their identity");
            }
            for(size_t i=0;i<saved.size();i+=std::max<size_t>(1,saved.size()/12)){
                const auto& star=saved[i];const int id=Universe::StarId(star.index);
                Require(Universe::StarIndex(id)==star.index && Universe::StreamExists(star.index),"Streamed star identity is invalid");
                Require(Universe::StarPosition(star.index)==star.position,"Seeded cell position depends on camera");
                Require(Universe::StarPosition(star.index,619)!=star.position,"Changing seed did not change a streamed star");
                Require(catalogue.Nearest(star.position)==id,"Nearest lookup omitted streamed star");
                const auto found=navigator.Find(Universe::StarName(star.index),0);
                Require(!found.empty() && found.front().system==id,"Streamed star name is not globally searchable");
                StarSystem first,again;first.Generate(id,Universe::StarName(star.index));again.Generate(id,Universe::StarName(star.index));
                Require(first.Planets().size()==again.Planets().size() && first.Planets()[0].seed==again.Planets()[0].seed,"Streamed planetary system changed after revisit");
            }
            catalogue.UpdateStream(glm::dvec3(1e18),7);Require(catalogue.StreamStars().empty() && catalogue.ResidentCells()==0,"Distant travel retained obsolete cells");
            catalogue.UpdateStream(position,7);
            Require(catalogue.StreamStars().size()==saved.size(),"Revisit changed seeded star count");
            for(size_t i=0;i<saved.size();++i)Require(catalogue.StreamStars()[i].index==saved[i].index && catalogue.StreamStars()[i].position==saved[i].position,"Revisit changed seeded cell contents");
            catalogue.UpdateStream(position,13);
            Require(catalogue.StreamStars().size()>=saved.size(),"Higher camera magnitude removed resident stars");
            mainResidents=std::max(mainResidents,catalogue.StreamStars().size());
        }
        const auto m32=navigator.Find("NGC221",0);Require(!m32.empty() && m32.front().name=="M32 (NGC 221)","M32 alias missing");
        Require(navigator.Parent(m32.front()).name=="Andromeda (M31)","M32 hierarchy lost Andromeda");
        std::cout<<"Seeded streaming: "<<Universe::StreamGalaxyCount<<" galaxy domains, "<<Universe::StreamCount<<" virtual candidate identities; maximum sampled residents="<<mainResidents<<"; repeatability, density, magnitude, eviction and navigation passed\n";
        catalogue.UpdateStream(glm::dvec3(1e18),7);
    }
    {
        const auto m31=Universe::GalaxyAt(4);
        const auto sunDirection=glm::normalize(m31.centerAu);
        const glm::dvec3 queries[]={glm::dvec3(0),m31.centerAu-sunDirection*m31.axesAu.x*3.5,
            m31.centerAu+m31.rotation*glm::dvec3(m31.axesAu.x*.55,0,0),glm::dvec3(8e13,-2e13,3e13)};
        for(const auto& point:queries){
            catalogue.UpdateStream(point,13);
            const auto verify=[&](){
                int expected=-2;double best=glm::dot(point,point);
                const auto consider=[&](int id,const glm::dvec3& position){const auto d=position-point;const double r=glm::dot(d,d);if(r<best){best=r;expected=id;}};
                for(int i=0;i<Universe::StarCount;++i)consider(Universe::StarId(i),catalogue.Positions()[i]);
                for(const auto& star:catalogue.StreamStars())consider(Universe::StarId(star.index),star.position);
                Require(catalogue.Nearest(point)==expected,"Bounded nearest search disagrees with full population scan");
                const auto visits=catalogue.LastNearestTreeVisits();
                Require(visits<20000,"Remote galaxy nearest lookup traversed too much of the catalogue");
                Require(catalogue.Nearest(point)==expected && catalogue.LastNearestTreeVisits()==0,"Repeated nearest lookup was not cached");
            };
            verify();
            std::vector<std::pair<double,int>> reference;
            const double radius=1e6*Astronomy::auPerLightYear,radius2=radius*radius;
            const auto consider=[&](int id,const glm::dvec3& p){const auto d=p-point;const double r=glm::dot(d,d);if(r<=radius2)reference.emplace_back(r,id);};
            for(int i=0;i<Universe::StarCount;++i)consider(Universe::StarId(i),catalogue.Positions()[i]);
            for(const auto& star:catalogue.StreamStars())consider(Universe::StarId(star.index),star.position);
            const size_t count=std::min<size_t>(20,reference.size());
            std::partial_sort(reference.begin(),reference.begin()+count,reference.end());
            const auto closest=catalogue.Closest(point,radius,20);Require(closest.size()==count,"Bounded radius query lost entries");
            for(size_t i=0;i<count;++i)Require(closest[i]==reference[i].second,"Bounded radius query changed nearest ordering");
            catalogue.UpdateStream(glm::dvec3(1e18),13);verify(); // Resident eviction must invalidate nearest results.
        }
        std::cout<<"Spatial bounds: nearest and radius queries match exhaustive scans; repeated queries cached; remote traversal budget passed\n";
    }
    for(int index=0;index<4;++index){
        const auto first=Universe::GalaxyAt(index),again=Universe::GalaxyAt(index);
        Require(first.key==again.key && first.centerAu==again.centerAu && first.axesAu==again.axesAu
            && first.rotation==again.rotation,"Galaxy generation changed for the same seed");
        Require(first.key!=Universe::GalaxyAt(index,619).key,"World seed did not change galaxy key");
        if(index>0)Require(first.centerAu!=Universe::GalaxyAt(index,619).centerAu,"World seed did not change galaxy position");
    }
    const std::array<Universe::Galaxy,4> boundaries={Universe::GalaxyAt(0),Universe::GalaxyAt(1),Universe::GalaxyAt(2),Universe::GalaxyAt(3)};
    size_t formerSolarBall=0,solarNeighbourhood=0;
    const double localRadius=75*Astronomy::auPerLightYear;
    for(int index=0;index<Universe::StarCount;++index){
        const int galaxy=Universe::GalaxyForStar(index);
        const auto position=catalogue.Positions()[index];
        if(glm::dot(position,position)<localRadius*localRadius)++solarNeighbourhood;
        if(index>=Universe::LegacyStarCount && index<Universe::LegacyStarCount+262144 && glm::length(position)<2500*Astronomy::auPerLightYear)++formerSolarBall;
        Require(boundaries[galaxy].Contains(position),"Star generated outside galaxy boundary");
        if(index%1543==0){Require(position==Universe::StarPosition(index),"Camera-independent star key is not repeatable");
        Require(Universe::GalaxyAt(galaxy,619).Contains(Universe::StarPosition(index,619)),"Alternate-seed star outside galaxy boundary");}
        if(index%137==0){
            const auto nearby=catalogue.Nearby(position+glm::dvec3(.1,0,0));
            Require(std::find(nearby.begin(),nearby.end(),Universe::StarId(index))!=nearby.end(),"Proximity lookup lost a star");
        }
    }
    Require(formerSolarBall<5000,"A dense spherical procedural population remains around the Sun");
    std::cout<<"Former 262144-star Solar ball now contains "<<formerSolarBall<<" of those density-distributed entries within 2500 ly\n";
    Require(solarNeighbourhood<32,"The 75 ly Solar neighbourhood still contains a dense catalogue sphere");
    std::cout<<"Catalogue stars within 75 ly of the Sun: "<<solarNeighbourhood<<"\n";
    Require(Universe::StarPosition(37)!=Universe::StarPosition(37,619),"World seed did not change stars");
    Require(std::abs(CameraZoom::Magnification(45,CameraZoom::MinimumFieldOfView(45))-20)<1e-5,"Zoom did not reach 20x");
    Require(std::abs(CameraZoom::MagnitudeLimit(7,20)-13.50515f)<.001 && CameraZoom::MagnitudeLimit(7,1)==7 && CameraZoom::MagnitudeLimit(29,20)==30,"Zoom magnitude boost/clamp failed");
    const auto checkIndices=[](const auto& mesh){
        Require(!mesh.indices.empty() && mesh.indices.size()%3==0 &&
            *std::max_element(mesh.indices.begin(),mesh.indices.end())<mesh.vertices.size(),
            "Terrain triangle index outside vertex buffer");
        Require(mesh.vertices.size()*2<mesh.indices.size(),"Terrain mesh stopped sharing vertices");
    };
    for(int columns:{96,128}){
        const auto sphere=PlanetTerrain::SphereVertices(64,columns);
        checkIndices(sphere);
        Require(sphere.size()==64*columns*6,"Indexed sphere lost triangles");
        for(std::size_t i=0;i<sphere.size();i+=6){
            Require(sphere[i]==sphere[i+3] && sphere[i+2]==sphere[i+4],"Sphere diagonal changed");
            if((i/6+1)%columns)
                Require(sphere[i+1]==sphere[i+6] && sphere[i+2]==sphere[i+11],"Unstitched sphere edge");
        }
    }
    // Compare the actual triangles underfoot, including diagonal orientation,
    // as the patch follows the eye in both directions on the sphere.
    for(bool cliff:{false,true}){
        constexpr double radius=6371000.;
        PlanetTerrain::SurfaceGrid grid;
        grid.Track(glm::normalize(glm::dvec3(.01,.9999,.001)),radius);
        const auto start=grid.anchor,x=grid.right,y=glm::cross(start,x);
        const auto mesh=PlanetTerrain::SurfaceLodVertices(radius,cliff);
        checkIndices(mesh);
        const auto track=[&](double east,double north){
            grid.Track(start+(east*x+north*y)/radius,radius);
        };
        const auto triangles=[&](){
            std::set<std::array<float,6>> cells;
            for(size_t i=0;i<mesh.size();i+=3){
                const auto a=mesh[i]+glm::vec2(grid.offset);
                if(glm::length(a-glm::vec2(6,-6))>9)continue;
                const auto b=mesh[i+1]+glm::vec2(grid.offset);
                const auto c=mesh[i+2]+glm::vec2(grid.offset);
                cells.insert({a.x,a.y,b.x,b.y,c.x,c.y});
            }
            return cells;
        };
        const auto before=triangles();
        track(7,-7);
        Require(grid.offset==glm::dvec2(0),"Sub-cell camera motion shifted the terrain grid");
        track(8,-8);
        Require(grid.offset==glm::dvec2(12.5,-12.5) && !before.empty() && before==triangles(),
                "Nearby terrain changed geometry after translating the detail rings");
        track(6,-6);
        Require(grid.offset==glm::dvec2(12.5,-12.5),"Boundary jitter toggled the terrain LOD");
        track(0,0);
        Require(grid.offset==glm::dvec2(0) && grid.anchor==start && before==triangles(),"Terrain return path shifted");
        track(812.5,0);
        Require(glm::distance(grid.anchor,glm::normalize(start+812.5*x/radius))*radius<.001 &&
                glm::dot(x,grid.right)>.9999 && glm::length(grid.offset)==0,"Grid rebase drifted");
    }
    const auto lod=PlanetTerrain::SurfaceLodVertices(6371000);
    Require(lod.size()<200000 && lod.size()>30000,"Surface LOD memory budget incorrect");
    double nearMaxEdge=0,farMaxEdge=0;
    for(size_t i=0;i<lod.size();i+=3){
        const auto a=glm::dvec2(lod[i]),b=glm::dvec2(lod[i+1]),c=glm::dvec2(lod[i+2]);
        const auto ab=b-a,ac=c-a;
        Require(ab.x*ac.y-ab.y*ac.x>0,"Surface LOD has reversed or degenerate triangle");
        const double r=std::max({glm::length(a),glm::length(b),glm::length(c)});
        const double edge=std::max({glm::length(a-b),glm::length(a-c),glm::length(b-c)});
        if(r<=25.01)nearMaxEdge=std::max(nearMaxEdge,edge);
        if(r>1000)farMaxEdge=std::max(farMaxEdge,edge);
    }
    Require(nearMaxEdge<4 && farMaxEdge>100,"Terrain mesh does not lower detail with distance");
    {
        const auto profile=PlanetWeather::Miller();
        {
            // A pitched nose still gives a horizontal heading. Reject vertical
            // flow and keep the speed alone when no bearing can be resolved.
            const glm::dvec3 radial(0,2,0),nose(0,.6,-.8),wind(3,12,4);
            const auto head=CirrusWeather::Resolve(radial,nose,wind);
            const auto tail=CirrusWeather::Resolve(radial,-nose,wind);
            const auto vertical=CirrusWeather::Resolve(radial,{0,1,0},wind);
            Require(head.oriented && std::abs(head.head-4)<.001 && std::abs(head.right-3)<.001 &&
                    tail.oriented && std::abs(tail.head+4)<.001 && std::abs(tail.right+3)<.001 &&
                    std::abs(head.speed-5)<.001 && std::abs(tail.speed-5)<.001,
                    "Cirrus projected the wind on a tilted or reversed bearing");
            Require(!vertical.oriented && std::abs(vertical.speed-5)<.001 && !vertical.head && !vertical.right,
                    "Cirrus invented a heading during vertical flight");
        }
        {
            using Command=Multiplayer::WeatherOverride;
            auto weather=PlanetWeather::Make(profile,12345);
            auto probe=[&](double altitude){
                return CirrusWeather::Sample(weather,{0,1,0},{0,0,-1},altitude,12345);
            };
            auto sample=[&](double metres){
                const double angle=metres/profile.radiusMetres;
                return PlanetWeather::Conditions(weather,{float(std::sin(angle)),float(std::cos(angle)),0},2,12345);
            };
            const auto normal=sample(20005);
            weather.forecast={Command::Rain,0,0,{0,profile.radiusMetres,0}};
            Require(sample(19995).rain>.7f && sample(0).snow==0,"Admin rain did not reach the edge of the weather area");
            weather.forecast.mode=Command::Blizzard;
            Require(sample(0).snow>.9f && glm::length(sample(0).wind)>23,"Blizzard lacked snow or wind");
            Require(sample(20005).snow==normal.snow && sample(20005).rain==normal.rain,"Forecast leaked beyond 20 km");
            weather.forecast.mode=Command::Thunderstorm;
            Require(sample(0).rain>.9f && sample(0).thunderTime>0,"Forced thunderstorm did not generate thunder");
            const auto storm=probe(2);
            Require(storm.severe && std::string(storm.conditions)=="THUNDER" && storm.wind.oriented &&
                    std::abs(storm.wind.speed-glm::length(sample(0).wind))<.001,
                    "Cirrus missed the storm warning or its wind at the pole");
            const auto above=probe(CirrusWeather::ceiling);
            Require(!above.wind.speed && !above.severe && !*above.conditions,"Cirrus retained weather in orbit");
            weather.forecast.mode=Command::Clear;
            Require(sample(0).rain==0 && sample(0).snow==0 && sample(0).flash==0,"Clear forecast retained precipitation");
            const auto clear=probe(2);
            Require(!clear.severe && !*clear.conditions,"Cirrus retained a storm warning after the sky cleared");
            weather.climate.atmosphere=false;
            Require(!probe(2).wind.speed,"Cirrus reported wind on an airless body");
        }
        const auto calm=PlanetWeather::Make(profile,12345,0,0),breeze=PlanetWeather::Make(profile,12345,1,0),gale=PlanetWeather::Make(profile,12345,3,0);
        const auto repeated=PlanetWeather::Make(profile,12345,1,0);
        Require(breeze.phases==repeated.phases && breeze.spectrum==repeated.spectrum,"Paused weather is not deterministic");
        double breezeEnergy=0,galeEnergy=0;
        for(int i=0;i<512;++i){
            const glm::dvec3 point(i*2.71,10,i*.31);const auto n=glm::normalize(glm::vec3(.3,.4,.7));
            const double b=PlanetWeather::WaveHeight(breeze,point,n),g=PlanetWeather::WaveHeight(gale,point,n);
            Require(PlanetWeather::WaveHeight(calm,point,n)==0,"Calm wind retained wind-driven waves");
            Require(std::abs(b-PlanetWeather::WaveHeight(breeze,point+glm::dvec3(4096,0,0),n))<.0001,"Ocean coordinates wrap with a visible seam");
            breezeEnergy+=b*b;galeEnergy+=g*g;
        }
        Require(galeEnergy>breezeEnergy*3,"Wind speed did not increase ocean energy");
        StarSystem earth;earth.LoadSolarSystem();const auto& body=earth.Planets()[2];
        PlanetWeather::Profile earthProfile{body.seed,6371000,body.seaLevel,288,8,false,true};
        const auto storms=PlanetWeather::Make(earthProfile,0);
        int active=0;
        for(int i=0;i<3;++i)if(storms.storms[i].w>0){
            ++active;const auto n=glm::vec3(storms.storms[i]);
            Require(std::abs(n.y)>.087 && std::abs(n.y)<.6 && PlanetWeather::Ocean(earthProfile,n),"Tropical cyclone formed at a pole/equator or over land");
            const auto east=glm::normalize(glm::cross(glm::vec3(0,1,0),n));const float a=storms.shapes[i].x*.23f;
            const auto wall=n*std::cos(a)+east*std::sin(a);
            Require(PlanetWeather::WindSpeed(storms,wall)>PlanetWeather::WindSpeed(storms,n)+10,"Cyclone eye is not calmer than the eyewall");
            Require(storms.shapes[i].y*n.y>0,"Cyclone rotation has the wrong hemisphere");
        }
        Require(active>0,"Seeded Earth weather has no ocean storms");
        auto hot=earthProfile;hot.temperature=700;
        for(const auto& storm:PlanetWeather::Make(hot,0).storms)Require(storm.w==0,"Water cyclone formed on an overheated planet");
        const auto later=PlanetWeather::Make(profile,12345+1800);
        Require(later.phases!=breeze.phases,"Ocean waves do not advance with simulation time");
        for(double t:{-1e9,1e12})Require(std::isfinite(PlanetWeather::WaveHeight(PlanetWeather::Make(profile,t),{12,34,56},{0,1,0})),"Accelerated weather produced invalid waves");
        CheckAuroraLive();
        CheckAuroraDeposition();
        {
            using Forecast=Multiplayer::WeatherOverride;
            const glm::vec3 site(1,0,0);
            const float altitude=std::max(0.f,PlanetTerrain::EarthGeography(site).x)+12.f;
            const auto sample=[&](){return PlanetWeather::Conditions(earth.WeatherState(2,0),site,altitude,0);};
            earth.SetEarthWeather(EarthObservation{10,.91f,1,8,90,3,63},site);
            const auto rain=sample();
            Require(rain.rain>.5f && rain.snow==0 && std::abs(rain.humidity-.91f)<.001f &&
                glm::length(rain.wind-glm::vec3(0,0,8))<.01f,"Live rain, humidity or east wind was lost");
            const auto reading=CirrusWeather::Sample(earth.WeatherState(2,0),site,{0,0,-1},altitude,0);
            Require(std::string(reading.conditions)=="RAIN" && !reading.severe && reading.wind.oriented &&
                    std::abs(reading.wind.head-8)<.01 && std::abs(reading.wind.right)<.01,
                    "Cirrus missed live rain or the eight metre per second headwind");
            Require(!earth.WeatherState(2,0).ObservationAt(-site) && !earth.WeatherState(4,0).observation,
                "A local weather reading leaked to a distant site or planet");
            earth.SetEarthWeather(EarthObservation{-4,.96f,1,4,0,2,75},site);
            Require(sample().snow>.5f && sample().rain==0,"Live snowfall not applied at paused time");
            earth.SetForecast({Forecast::Clear,-2,2,glm::dvec3(site)*6371000.});
            Require(sample().snow==0 && sample().rain==0,"A live reading overrode a host's local clear command");
            earth.SetForecast({});
            earth.SetEarthWeather(EarthObservation{16,.95f,1,7,35,5,95},site);
            Require(sample().thunderTime>0,"A live thunderstorm did not produce a thunder event");
            earth.SetEarthWeather(EarthObservation{15,.40f,0,2,0,0,0},site);
            Require(sample().rain==0 && sample().snow==0,"A clear observation retained simulated precipitation");
            earth.SetEarthWeather({},{});
            Require(!earth.WeatherState(2,0).observation,"Disabling live weather retained a stale observation");
            std::cout<<"Live Earth weather: precipitation, wind, thunder, host priority and expiry passed\n";
        }
        earth.SetAuroraMode(AuroraMode::Full);
        Require(earth.WeatherState(2,0).auroraAxis.w==1 && earth.WeatherState(0,0).auroraAxis.w==0 && earth.WeatherState(1,0).auroraAxis.w==0,"Aurora eligibility ignored magnetic activity or atmosphere");
        auto auroraProfile=profile;auroraProfile.metalCore=false;
        Require(PlanetWeather::Make(auroraProfile,0,1,1,{AuroraMode::Full}).auroraAxis.w==0,"Aurora ignored metal core eligibility");
        auroraProfile=profile;auroraProfile.enabled=false;auroraProfile.waterCycle=false;
        const auto dry=PlanetWeather::Make(auroraProfile,12345,0,0);
        Require(dry.auroraAxis==breeze.auroraAxis && dry.auroraMotion==breeze.auroraMotion &&
            glm::length(glm::vec3(dry.auroraAxis))>.99f,"Auroral precipitation incorrectly depends on lower-atmosphere weather");
        Require(breeze.auroraMotion==repeated.auroraMotion && breeze.auroraAxis==repeated.auroraAxis &&
            breeze.auroraMotion!=later.auroraMotion,
            "Auroral activity must follow simulation time and freeze on pause");
        for(double t:{-1e9,0.,1e12}){
            const auto a=PlanetWeather::Make(auroraProfile,t);
            Require(a.auroraAxis.w>=0 && a.auroraAxis.w<=1 && glm::length(glm::vec3(a.auroraMotion))<5.45f,
                "Auroral activity or wrapped phases out of range");
        }
        const auto geomagnetic=earth.WeatherState(2,0).auroraAxis;
        Require(std::abs(geomagnetic.y-std::sin(glm::radians(80.79f)))<1e-5f &&
            std::abs(std::atan2(-geomagnetic.z,geomagnetic.x)-glm::radians(-72.76f))<1e-5f,
            "Geocentric magnetic pole misplaced on Earth");
        constexpr float magneticTilts[]{9.4f,0.f,58.6f,46.9f};
        for(int i=0;i<4;++i){
            const auto axis=earth.WeatherState(i+4,0).auroraAxis;
            Require(axis.w>0 && std::abs(glm::length(glm::vec3(axis))-1.f)<1e-5f &&
                std::abs(axis.y-std::cos(glm::radians(magneticTilts[i])))<1e-5f,
                "Incorrect magnetic axis for a Solar System giant");
        }
        earth.SetAuroraMode(AuroraMode::Half);
        const auto half=earth.WeatherState(2,0);
        Require(half.auroraAxis==geomagnetic && half.auroraScale.x==.5f,"Half changed the oval or missed the reduced budget");
        earth.SetAuroraMode(AuroraMode::Off);
        Require(earth.WeatherState(2,0).auroraAxis.w==0 && earth.WeatherState(4,0).auroraAxis.w==0,
            "Switching off auroras did not invalidate the cached dipole");
        earth.SetAuroraMode(AuroraMode::Full);
        Require(earth.WeatherState(2,0).auroraAxis==geomagnetic,"Toggling auroras changed the paused field");
        earth.SetAuroraMode(AuroraMode::Randomized);
        int quiet=0,strong=0;
        for(int step=0;step<288;++step){
            const auto activity=earth.WeatherState(2,step*300.).auroraAxis.w;
            quiet+=activity==0;
            strong+=activity>.5f;
        }
        Require(quiet>0 && strong>0,"Randomized auroras need quiet and active periods");
        const auto initial=earth.WeatherState(2,0).auroraAxis;
        const double travel=glm::length(earth.Position(2,0))*Astronomy::metresPerAu/800000.;
        const auto jupiter=earth.WeatherState(4,0).auroraAxis;
        earth.TriggerStellarFlare(-travel+3600);
        Require(earth.WeatherState(2,0).auroraAxis==initial,"Eruption changed the oval before arrival");
        earth.TriggerStellarFlare(-travel-3600);
        Require(earth.WeatherState(2,0).auroraAxis.w>initial.w+.20f &&
            earth.WeatherState(4,0).auroraAxis==jupiter,"Eruption did not travel from the Sun to each planet");
        earth.SetAuroraMode(AuroraMode::Live);
        Require(earth.WeatherState(2,0).auroraAxis.w==0,"Offline live mode showed a simulated eruption");
        earth.SetAuroraMode(AuroraMode::Live,2);
        const auto low=earth.WeatherState(2,0);
        earth.SetAuroraMode(AuroraMode::Live,8);
        const auto high=earth.WeatherState(2,0);
        Require(low.auroraAxis.w>0 && high.auroraAxis.w>low.auroraAxis.w && high.auroraScale.y>low.auroraScale.y &&
            earth.WeatherState(4,0).auroraAxis==jupiter,"Live Kp did not update Earth independently while paused");
        earth.SetAuroraMode(AuroraMode::Randomized);
        earth.LoadSolarSystem(false);
        Require(earth.WeatherState(2,0).auroraAxis==initial,"A previous system's plasma pulse leaked into a new system");
        std::cout<<"Auroras: modes, live Kp, quiet periods, pause, Earth and giant dipoles, plasma arrival passed\n";
        const auto panurge=InterstellarWorlds::CompanionOrbit(InterstellarWorlds::neutronStarId-4),miller=InterstellarWorlds::Get(0).orbit;
        Require(miller.semiMajorAxis*(1+miller.eccentricity)<panurge.semiMajorAxis*(1-panurge.eccentricity),"Miller's orbit crossed outside Panurge's periapsis");
        const auto neutron=StarSystem::DescribeStar(InterstellarWorlds::neutronStarId,"Panurge");
        Require(neutron.classification.find("Neutron")!=std::string::npos && std::abs(neutron.radiusSolar*Astronomy::solarRadiusAu*Astronomy::metresPerAu-12000)<.01,"Panurge is not a compact neutron-star companion");
        std::cout<<"Weather: deterministic circulation/storms, ocean-only cyclones, calm eyes, wind-driven wave energy and periodic coordinates passed\n";
    }
    {
        BlackHoleJourney journey;
        const double horizon=KerrSpacetime::Horizon(Astronomy::gargantuaHorizonAu,.8);
        const double kmToAu=1000/Astronomy::metresPerAu;
        for(int frame=0;frame<480;++frame)journey.Advance(0,true,.25,horizon-999*kmToAu,horizon);
        Require(!journey.tesseract,"A stationary camera reached the interior through a timer");
        journey.Advance(0,true,.016,horizon-1001*kmToAu,horizon);
        Require(journey.gridBlend>0 && journey.gridBlend<1 && journey.interiorBlend==0,"Grid did not start just beyond 1,000 km");
        journey.Advance(0,true,.016,horizon-999*kmToAu,horizon);
        Require(!journey.tesseract && journey.interiorBlend==0,"Outward flight retained the grid inside the cutoff");
        double lastBlend=0;
        for(int i=0;i<=500;++i){journey.Advance(0,true,.016,horizon*(1-i*.001),horizon);
            Require(journey.interiorBlend>=lastBlend && journey.interiorBlend-lastBlend<.010,"Interior reveal is discontinuous with depth");lastBlend=journey.interiorBlend;}
        Require(journey.tesseract && journey.interiorBlend==1,"Gargantua spatial interior did not appear");
        journey.Advance(0,true,.016,horizon-999*kmToAu,horizon);
        Require(journey.tesseract && journey.interiorBlend==1,"Exploring the furnished interior reverted to the grid");
        journey.Advance(0,false,.25,horizon,horizon);Require(!journey.inside && !journey.tesseract && journey.insideSeconds==0,"Leaving the horizon retained the interior scene");
        for(int id=GalacticCores::firstId;id<GalacticCores::firstId+GalacticCores::count;++id){
            for(int frame=0;frame<80;++frame)journey.Advance(id,true,.25,.1,horizon);
            Require(journey.inside && !journey.tesseract,"A non-Gargantua black hole acquired a tesseract");
        }
        const double r=WormholePhysics::ThroatRadiusAu();const auto rotation=WormholePhysics::SaturnToGargantuaRotation();
        const glm::dvec3 a(12,3,-2),b(300,40,-8),direction(0,0,1);
        const auto crossing=WormholeTransit::Sweep(a+direction*r*3.,a-direction*r*3.,a,a,b,rotation,r);
        Require(crossing.entered && glm::length(crossing.position-b)>r*1.5,"Fast transit failed to exit the paired throat");
        Require(glm::length(glm::transpose(rotation)*(rotation*direction)-direction)<1e-12,"Wormhole orientations are not reciprocal");
        Require(!WormholeTransit::Sweep(a+direction*r*3.,a+direction*r*2.,a,a,b,rotation,r).entered,"A near approach triggered premature transit");
        Require(!WormholeTransit::Sweep(a,a-direction*r*3.,a,a,b,rotation,r).entered,"An arrival inside the mouth immediately bounced back");
        const auto miss=glm::dvec3(r*1.1,0,0);
        Require(!WormholeTransit::Sweep(a+miss+direction*r*3.,a+miss-direction*r*3.,a,a,b,rotation,r).entered,"A grazing miss triggered wormhole transit");
        const auto reverse=WormholeTransit::Sweep(b+direction*r*3.,b-direction*r*3.,b,b,a,glm::transpose(rotation),r);
        Require(reverse.entered && glm::length(reverse.position-a)<r*6,"Return wormhole transit failed");
        glm::dvec3 landing(0,-6,0);Require(TesseractSpace::Land({0,2,0},landing)
            && std::abs(landing.y-(TesseractSpace::deckTop+TesseractSpace::eyeHeight))<1e-12,"Interior landing tunneled through the deck");
        glm::dvec3 gap(TesseractSpace::roomPitch.x*.5,-6,0);Require(!TesseractSpace::Land({gap.x,2,0},gap),"Interior landing hit an empty corridor gap");
        glm::dvec3 upper(0,4,0);Require(!TesseractSpace::Land({0,1,0},upper),"Ascending interior camera snapped to a deck");
        std::cout<<"Journey checks: spatial continuous reveal, stationary camera, deck collisions; reciprocal wormhole crossings passed\n";
    }
    std::cout<<"Galaxy bounds/repeatability: "<<Universe::StarCount<<" stars; terrain vertices="<<lod.size()<<"\n";
    auto ship=InterstellarWorlds::DepartureState(0);
    {
        const double mu=Astronomy::gargantuaGravityAu,c=Astronomy::lightSpeedAu,rs=Astronomy::gargantuaHorizonAu;
        const double r=8*rs,omega=std::sqrt(mu/(r*r*r));
        OrbitalMechanics::ParticleState circular{{r,0,0},{0,r*omega,0}};
        for(double direction:{-1.,1.}){
            auto controlled=circular;
            double fuel=10,elapsed=0;
            bool burn=true;
            InterstellarWorlds::AdvanceMission(controlled,fuel,burn,true,1.,&elapsed,{0,0,direction});
            Require(controlled.velocity.z*direction>0 && elapsed>0 && std::abs(10-fuel-elapsed)<1.e-10,
                "Helm thrust lost direction or consumed the wrong amount of fuel");
        }
        const double rate=OrbitalMechanics::SchwarzschildClockRate(circular,rs,c);
        {
            auto burnAt=[&](double power,bool manual){
                auto state=circular;
                double fuel=10,elapsed=0;
                bool firing=true;
                const double dt=InterstellarWorlds::AdvanceMission(state,fuel,firing,manual,1.,&elapsed,{0,0,1},power);
                Require(dt==1. && std::abs(elapsed-rate)<1.e-10 &&
                        std::abs(10-fuel-elapsed*(manual?power:1.))<1.e-10,
                        "Endurance power changed elapsed time or mischarged fuel");
                return state.velocity.z;
            };
            const double full=burnAt(1.,true);
            Require(burnAt(0.,true)==0. && std::abs(burnAt(.25,true)/full-.25)<1.e-8 &&
                    burnAt(0.,false)==full,"Endurance manual power altered automatic thrust");
            auto reserve=circular;
            double fuel=.125,elapsed=0;
            bool firing=true;
            const double dt=InterstellarWorlds::AdvanceMission(reserve,fuel,firing,true,1.,&elapsed,{0,0,1},.25);
            Require(std::abs(dt*rate-.5)<1.e-10 && fuel==0 && !firing,
                    "Reduced Endurance power cut off at full-power burnout time");
        }
        Require(std::abs(rate-std::sqrt(1-1.5*rs/r))<1e-12,"Schwarzschild circular-orbit clock is wrong");
        const double energy=OrbitalMechanics::SchwarzschildEnergy(circular,rs,c);
        const double period=glm::two_pi<double>()/omega;
        double proper=0;
        for(int step=0;step<4000;++step)proper+=OrbitalMechanics::AdvanceSchwarzschild(circular,mu,c,0,period/4000);
        Require(std::abs(glm::length(circular.position)/r-1)<1e-8,"Relativistic circular orbit drifted");
        Require(std::abs(OrbitalMechanics::SchwarzschildEnergy(circular,rs,c)-energy)<1e-10,"Relativistic geodesic lost energy");
        Require(std::abs(proper/period-rate)<1e-9,"Proper-time integration disagrees with circular solution");
        const auto delay=[&](double radius){return OrbitalMechanics::LightTravelDelay({radius,0,0},{100*rs,0,0},mu,rs);};
        Require(delay(1.000001*rs)>delay(1.001*rs),"Near-horizon received-light delay did not increase");
        const auto separated=InterstellarWorlds::SeparateRangers(ship);
        Require(glm::length((separated[0].velocity+separated[1].velocity)*.5-ship.velocity)<1e-16,"Symmetric Ranger release changed assembly momentum");
        std::cout<<"Schwarzschild circular clock="<<rate<<"; conserved energy="<<energy<<"\n";
    }
    const auto mann=InterstellarWorlds::Orientation()*OrbitalMechanics::PositionAtTimeDouble(InterstellarWorlds::Get(1).orbit,Astronomy::gargantuaGravityAu,0);
    Require(glm::length(ship.position-mann)*Astronomy::metresPerAu<7e6,"Craft did not depart near Mann");
    const double initialSpeed=glm::length(ship.velocity);
    double fuel=InterstellarWorlds::FuelSeconds,time=0,minRadius=1e9,maxSpeed=initialSpeed,properTotal=0;
    bool firing=false,burned=false;
    while(time<180*Astronomy::secondsPerDay){
        const double before=fuel;
        double proper=0;
        time+=InterstellarWorlds::AdvanceMission(ship,fuel,firing,false,180*Astronomy::secondsPerDay-time,&proper);
        properTotal+=proper;
        burned=burned || fuel<before;
        minRadius=std::min(minRadius,glm::length(ship.position));maxSpeed=std::max(maxSpeed,glm::length(ship.velocity));
    }
    Require(burned && fuel>=0,"Autonomous periapsis burn did not occur");
    Require(fuel==0 && properTotal<time && properTotal>time*.8,"Fuel or proper-time clock was not integrated correctly");
    Require(minRadius>3*Astronomy::gargantuaHorizonAu && maxSpeed>initialSpeed*4,"Gravity-assisted inbound acceleration failed");
    Require(InterstellarWorlds::SpecificEnergy(ship)>0 && glm::dot(ship.position,ship.velocity)>0,"Craft did not escape on an unbound outbound trajectory");
    std::cout<<"Mann flyby: periapsis="<<minRadius<<" AU; fuel remaining="<<fuel<<" s; escape energy="<<InterstellarWorlds::SpecificEnergy(ship)<<"\n";
    std::cout << Examples().size()
              << " quantum presets checked; solar scale, hierarchy and generation checks passed.\n";
    }catch(const std::exception& error){std::cerr<<"Simulation checks FAILED: "<<error.what()<<"\n";return 1;}
    return 0;
}
