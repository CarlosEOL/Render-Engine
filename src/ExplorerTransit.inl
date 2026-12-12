#include "WormholeTransit.h"

// Included by WindowManager.cpp. Unlike a planetary launch, an Explorer
// spawned here is initially at rest with respect to the orbiting mouth.
bool WindowManager::SpawnAtMouth(){
    if(inStarSystem ? !starSystem.IsSolarSystem() : !showBlackHole)return false;
    constexpr int mouth=WormholeTransit::MouthBody;
    const auto centre=ShipCenter(mouth,simulationTime);
    const auto offset=(inStarSystem?starSystem.camera:cameraPos)-centre;
    const double distance=glm::length(offset)/WormholePhysics::ThroatRadiusAu();
    if(distance>100)return false;
    if(distance<=1){
        ShowStatusToast("Move outside the throat to spawn the Explorer");
        return true;
    }
    const auto front=glm::normalize(glm::dvec3(cameraFront));
    auto left=glm::cross(glm::dvec3(cameraUp),front);
    if(glm::length(left)<1.e-6)
        left=glm::cross(std::abs(front.y)<.95?glm::dvec3(0,1,0):glm::dvec3(1,0,0),front);
    left=glm::normalize(left);
    LeaveAstronaut();
    starSystem.ReleaseCamera();
    landed=followSelected=followPlanet=followSpacecraft=observerGravity=false;
    priorLens=visionProfile;
    priorField=fieldOfView;
    ApplyVisionProfile(0);
    pilot={};
    pilot.body=mouth;
    pilot.position=offset*Astronomy::metresPerAu;
    pilot.inertial=true;
    heading={left,glm::cross(front,left),front};
    shipFrame=glm::dmat3(1);
    shipAxes=glm::mat3(heading);
    cameraFront=shipAxes[2];
    cameraUp=shipAxes[1];
    cabin={};
    shipPowered=true;
    fieldOfView=cockpitView?73.f:54.f;
    UpdatePlaybackControls();
    SyncCameraAngles();
    sceneCacheValid=false;
    nextFlightStatus=0;
    FlyShip(0);
    return true;
}

void WindowManager::TransitShip(glm::dvec3 before,double previousTime,float realSeconds){
    if(!pilot.Active() || pilot.grounded || realSeconds<=0)return;
    const bool solar=inStarSystem && starSystem.IsSolarSystem();
    if(!solar && (inStarSystem || !showBlackHole))return;
    constexpr int mouth=WormholeTransit::MouthBody;
    constexpr double metres=Astronomy::metresPerAu;
    const auto rotation=WormholeTransit::Rotation(solar);
    // Stay in local metres all the way through a slow crossing. Converting
    // the start to absolute AU and back would quantize it by millimetres.
    auto relative=[&](glm::dvec3 offset,double time){
        if(pilot.body==mouth)return offset;
        return (ShipCenter(pilot.body,time)-ShipCenter(mouth,time))*metres+ShipFrame(pilot.body,time)*offset;
    };
    const auto end=relative(pilot.position,simulationTime);
    // Avoid invalidating the live planet-position cache for a distant
    // ship. Bound the motion of both orbital centres by light speed, plus
    // the two local offsets to allow any turn of the planet-fixed frame.
    constexpr double throat=WormholePhysics::ThroatRadiusKm*1000.;
    if(pilot.body!=mouth && glm::length(end)>throat+glm::length(before)+glm::length(pilot.position)+
       2*std::abs(simulationTime-previousTime)*Astronomy::lightSpeedAu*metres)return;
    const auto start=relative(before,previousTime);
    auto crossing=WormholeTransit::Sweep(start,end,{},{},{},rotation,
        throat,shipFrame*pilot.velocity);
    if(!crossing.entered)return;

    // A craft arriving directly from a planet carries its parent's motion
    // and surface rotation. Differentiate the *relative* frame in physical
    // seconds so that clock acceleration cannot multiply the exit velocity.
    if(pilot.body!=mouth){
        crossing.velocity+=rotation*(relative(pilot.position,simulationTime+.5)-
                                     relative(pilot.position,simulationTime-.5));
    }
    const auto transform=rotation*shipFrame;
    const auto front=rotation*glm::dvec3(cameraFront);
    const auto up=rotation*glm::dvec3(cameraUp);
    SelectShipSystem(solar?0:-2);
    WormholeTransit::Transfer(pilot,crossing,transform);
    heading=transform*heading;
    shipFrame=glm::dmat3(1);
    shipAxes=glm::mat3(heading);
    cameraFront=glm::vec3(front);
    cameraUp=glm::vec3(up);
    auto& eye=inStarSystem?starSystem.camera:cameraPos;
    eye=ShipCenter(mouth,simulationTime)+(pilot.position+
        (cabin.walking?heading*glm::dvec3(cabin.Eye()):glm::dvec3(0)))/metres;
    sceneCacheValid=false;
    navigationSelectionValid=false;
    SyncCameraAngles();
    ShowStatusToast(solar?"Through the wormhole to Gargantua":"Through the wormhole to Saturn");
    nextFlightStatus=glfwGetTime()+1.5;
}
