#pragma once
#include <array>
#include <functional>
#include <optional>
#include <span>
#include <glm/glm.hpp>
#include "SuitPhysics.h"
#include "CabinMotion.h"
#include "CrewHair.h"
#include "CrewWeather.h"
#include "CrewTissue.h"
#include "HybridCompanion.h"
#include "CrewStyles.h"
#include "Appearance.h"
#include "HelmTelemetry.h"
#include "ShadowQuality.h"
#include "SuitRagdoll.h"
#include "Multiplayer.h"
#include "CameraOptics.h"
#include "ExplorerExhaust.h"
#include "Precipitation.h"
#include "SpaWater.h"
#include "ShipGlazing.h"
#include "ShipLandingGear.h"
#include "FighterEffects.h"
#include "VehicleBuilder.h"
#include "PickupView.h"
#include "HeldMotion.h"
#include "GearMods.h"
#include "SharedProp.h"

namespace VehicleRider { struct Frame; }
struct ExplorerCabin;
struct MagneticBoots;

// Work in the unscaled suit rig. The resulting joints are shared by the
// local renderer, helmet-mounted lights and multiplayer snapshots.
class EvaMotion {
public:
    using Pose=SuitPhysics::Pose;
    void Advance(float seconds,glm::vec3 input,float thrust,float rollRate);
    Pose Flight()const;
    Pose Exterior(const MagneticBoots& boots,glm::mat3 axes);
    Pose Cabin(const ExplorerCabin& cabin,bool floating,glm::mat3 axes,glm::vec3 look);
    void Transition(Pose& target,bool floating,glm::mat3 axes);
    bool Landing()const{return source==Source::Exterior || remaining>0;}
    float DeckWeight()const{return weight;}
    float FrameTime()const{return dt;}
private:
    enum class Source { None, Deck, Flight, Exterior };
    Source source=Source::None;
    glm::vec3 drive{};
    float phase=0,bank=0,dt=0;
    float remaining=0,weight=1;
    bool sampled=false;
    glm::mat3 previousAxes{1};
    Pose previous{};
};

struct ShipLifts {
    glm::vec2 helmYaw{}; // Lower cabin and upper wheelhouse in radians.
    float floorCycle=0;
    bool arriving=false,stationFloor=false;
    glm::vec3 cradle{};
    float crewOffset=0,skyOffset=0,tramZ=0;
    float passengerHeight=0,passengerDoors=0;
    bool ringActive=false;
    glm::mat4 car{1};
    void Sample(glm::vec3 pelvis,glm::vec2 signal);
};
class Astronaut {
public:
    bool skinScattering=true;
    AstronautMesh::Style style=AstronautMesh::Style::Man;
    Appearance::Look look{};
    std::array<std::uint8_t,2> haircuts{};
    std::uint8_t Haircut(unsigned body)const{return body<haircuts.size()?haircuts[body]:0;}
    std::uint8_t outfit=0;
    bool visorRaised=false;
    bool Prepare();
    bool Begin(glm::vec3 localFront,glm::vec3 localUp,double water,double initialDepth,double radiusAu);
    void Jump(){if(swim<.5f && !limp && !recovering)physics.Jump();}
    bool Airborne() const {return Carried() || ((limp || recovering)?ragdoll.Airborne():physics.Airborne());}
    float Height() const {return Carried()?carryHeight:(limp || recovering)?ragdoll.Height():physics.Height();}
    const SuitPhysics& Gait() const {return physics;}
    glm::vec2 RelativeWind(glm::vec3 planetWind)const{
        const auto local=glm::transpose(Carried()?carryAxes:basis)*(planetWind-EvaVelocity());
        return {local.x,local.z};
    }
    void BoardOnFoot(ExplorerCabin& cabin,glm::mat3 deck,float localHeight)const;
    void DisembarkOnFoot(const ExplorerCabin& cabin,glm::mat3 deck,double radius);
    glm::vec3 WalkBoom(glm::vec3 front,glm::vec3 up,float run,float minRise)const;
    static float RecoverBoom(float previous,float limit,float seconds);
    void KeepHeadingForStep(){physics.KeepHeadingForStep();}
    void SetStrideScale(float scale){physics.strideScale=scale;}
    void SetStance(bool low,bool quiet){crouching=low;sneaking=quiet;}
    void SetDescent(float density,bool enabled){physics.SetDescent(density,enabled && Helmeted());}
    glm::vec3 EvaVelocity() const {
        auto v=physics.Velocity();
        return basis*glm::vec3(v.x,physics.VerticalSpeed(),v.y);
    }
    void FloatEva(float height,glm::vec3 velocity,glm::vec3 front,float seconds);
    void PlantEvaBoots(){physics=SuitPhysics{};}
    bool Ragdoll() const {return limp;}
    const SuitImpact::Contact& RagdollContact()const{return ragdoll.Impact();}
    bool Recovering() const {return recovering;}
    bool Carried() const {return carried!=0;}
    void SetRagdoll(bool enabled);
    // Incoming velocity in the same rotating frame as EvaVelocity().
    void RagdollImpact(glm::vec3 velocity){BeginRagdoll(glm::transpose(basis)*velocity,false);}
    // 0 = no passenger, 1 = back, 2 = shoulder. Attach uses planet-fixed axes
    // and velocity, with height in metres above the same datum as Step.
    void SetCarrying(unsigned style){carrying=limp?0:style;}
    void SupportCarry(SuitPhysics::Pose& bones) const;
    // Offset is partner minus self in the rotating surface frame, or in hull metres on deck.
    void PoseSocial(const Multiplayer::SocialState& state,unsigned self,glm::vec3 offset,
                    AstronautMesh::Style partnerStyle,SuitPhysics::Pose* deckBones=nullptr);
    static constexpr float handJoinSeconds=.34f;
    void LinkHands(const Multiplayer::Session& session){FitHandPairs(&session,{});}
#ifdef RENDER_SANDBOX
    void LinkHands(const Multiplayer::SocialState& pair){FitHandPairs(nullptr,pair);}
#endif
    void Attach(unsigned style,glm::mat3 axes,float height,glm::vec3 velocity={},glm::vec3 up={});
    void Detach();
    static void CarryPose(Multiplayer::Pose& passenger,const Multiplayer::Pose& carrier,unsigned style);
    bool SwimmingFully() const {return swim>=.99f;}
    bool HelmetView() const {return helmetView;}
    glm::vec3 RootOffset() const {return glm::vec3(root[3]);}
    void ShiftChaseEye(glm::vec3 delta,bool visor){
        root[3]-=glm::vec4(delta,0);
        helmetView=visor;
    }
    void ConstrainVertical(double rejected,bool swimming){
        if(Carried() || std::abs(rejected)<1e-6)return;
        if(swimming){
            depth=std::max(0.,depth+rejected);
            if(vertical*rejected<0)vertical=0;
        }else{
            const float height=Height()-float(rejected);
            if(limp)ragdoll.ConstrainHeight(height);
            else physics.ConstrainHeight(height);
            if(rejected>0)cameraHeight=std::min(cameraHeight,height);
        }
    }
    void ConstrainMotion(glm::vec3 attempted,glm::vec3 accepted){
        auto local=[&](glm::vec3 v){return glm::vec2(glm::dot(v,basis[0]),glm::dot(v,basis[2]));};
        if(Carried())return;
        if(limp)ragdoll.ConstrainMotion(local(attempted),local(accepted));
        else physics.ConstrainMotion(local(attempted),local(accepted));
    }
    void Release();
    // Local tangent motion is integrated in metres and real seconds.
    glm::vec3 Step(glm::vec3 input,bool hurry,float seconds,glm::vec3 localFront,
                   glm::vec3 localUp,double water,float gravity,const std::function<float(glm::vec3)>& floor);
    using CameraSweep=std::function<double(glm::dvec3,glm::dvec3)>;
    glm::dvec3 Follow(glm::vec3& front,glm::vec3 up,const glm::mat3& frame,
                     double water,double descent,double anchorRadiusAu,float dt,const CameraSweep& sweep,
                     bool placementView=false,bool drifting=false,bool interactionView=false);
    bool Helmeted()const{return AstronautMesh::Helmeted(style,look);}
    bool CanEat()const{return AstronautMesh::CanEat(style,look,visorRaised);}
    void TrackHead(glm::vec3 gaze){
        if(!limp && !recovering && !Carried())
            SuitPhysics::TrackHead(pose,glm::transpose(glm::mat3(root))*gaze,Helmeted());
        else if(Helmeted())SuitPhysics::SeatHelmet(pose);
    }
#ifdef RENDER_SANDBOX
    void StagePickup(Multiplayer::Pose& actor,glm::vec3 relative,int model,float seconds);
    // World renderers call Draw without a clock. Keep their nested draws on
    // the preview timeline without changing the normal renderer's interface.
    struct PreviewFrame {
        inline static thread_local const PreviewFrame* current=nullptr;
        const PreviewFrame* previous=current;
        double seconds;
        glm::vec3 light;
        bool wire=false;
        std::function<void(const glm::mat4&,glm::vec3)> wildlife;
        static glm::vec3 Key(glm::vec3 fallback){
            return current && glm::dot(current->light,current->light)>0 ? current->light : fallback;
        }
        explicit PreviewFrame(double time,glm::vec3 key=glm::vec3(0)):seconds(time),light(key){current=this;}
        ~PreviewFrame(){current=previous;}
        PreviewFrame(const PreviewFrame&)=delete;
        PreviewFrame& operator=(const PreviewFrame&)=delete;
    };
#endif
    void Draw(const glm::mat4& viewProjection,glm::vec3 light,double animationTime=-1.,
              ExplorerExhaust::View* foregroundExhaust=nullptr,glm::vec4 waterPlane={}) const;
    void DrawForegroundExhaust(const ExplorerExhaust::View& view) const{
        exhaust.Draw(ships,view,ExplorerExhaust::Pass::AfterAir);
    }
    CrewWeather::Exposure weather{};
    std::uint8_t vitality=0;
    bool showBlood=true;
    void LightVisors(const glm::mat3& view,std::span<const CameraOptics::Flashlight> lights);
    bool HasModels()const{return active || !visitors.empty() || !ships.empty() || !rocks.empty() || parkedCount!=0 || preview.count || !pulses.Empty();}
    double stationSeconds=0;
    void SetPortGuide(unsigned occupied,int destination){
        // One bit per port, with zero reserving the inactive route.
        portGuide=int(occupied&0xfff) | ((destination+1)<<12);
    }
    glm::mat4 pressureCar{0};
    glm::vec2 pressureDoors{};
    void ClearVisitors(){
        pressureCar=glm::mat4(0);
        portGuide=0;
        visitors.clear();ships.clear();rocks.clear();pulses.Clear();
        handSockets.fill(std::nullopt);
        for(auto& mesh:vehicleMeshes)mesh.count=0;
        parkedCount=0;wheelPoses.clear();
        gameCount=0;
        preview.count=0;
    }
    void AddVehicle(int index,const glm::mat4& cameraRelativeMetres,float wear=0,float health=1,
                    AstronautMesh::Style rider=AstronautMesh::Style::Man,
                    const VehicleRider::Frame* riding=nullptr,const WheelRig::Poses* wheels=nullptr);
    void AddGear(int model,const glm::mat4& transform,GearMods::Set mask,float wear=0,float health=1,
                 glm::vec3 up={0,1,0},float propMotion=0);
    void BindPickup(unsigned wearer,int model,const glm::mat4& socket){
        if(wearer<handSockets.size())handSockets[wearer]=HandSocket{model,socket};
    }
    bool AddGamePieces(const glm::mat4& transform,Lounge::View view,unsigned viewer,unsigned discard,float frame);
    void SetSharedProps(const SharedProp::Catalog& catalog);
    // A crew pose uses its pelvis as origin. The walking suit uses the camera.
    glm::mat4 HoldShared(int model,Multiplayer::Pose* crew=nullptr);
    void AddSpawnPreview(int catalogId,glm::vec3 relativeMetres,glm::mat3 axes,bool valid);
    // Hybrid form or human infant, zero for an empty mount. Centre in camera-relative metres.
    void AddCompanion(unsigned companion,const glm::mat4& mount);
    void ShowCompanion(unsigned companion);
    // +Z forward. Gait is a walking phase in radians, or zero at rest.
    void ShowGroundCompanion(unsigned form,glm::vec3 feetRelative,glm::mat3 axes,float gait);
    PickupView pickupView;
    glm::mat4 HoldPickup(int model,glm::vec3 front,glm::vec3 up,GearMods::Set mask,float action=0,
                         Multiplayer::Pose* crew=nullptr,float gravity=9.81f);
    glm::vec3 HoldAnimal();
    void ScanPose(float phase,SuitPhysics::Pose* staged=nullptr);
    void StrikePose(float phase,bool heavy);
    SuitInventory inventory;
    std::array<GearMods::Set,2> wornMods{};
    void ShowInventory(int held=-1){
        if(active){
            AddWorn(inventory,wornMods,root,pose,unsigned(style),look,helmetView);
            if(PickupMesh::Pair(held))AddPair(held,root,pose);
        }
    }
    void AddRock(int material,glm::vec3 relative,glm::mat3 axes,float radius);
    void ExtractBeam(glm::vec3 origin,glm::mat3 axes,glm::vec3 end,unsigned variant,float age);
    void AddPulse(glm::vec3 origin,glm::mat3 axes,glm::vec3 endpoint,float age,bool hit,bool turret=false);
    void AddExplosion(glm::vec3 relativeMetres,float ageSeconds,float hullRadius=7.f);
    CabinMotion::ArmRig PilotRig()const{
        return CabinMotion::RigFor(style,look);
    }
    static SuitPhysics::Pose PilotPose(glm::vec4 sticks,glm::vec3 look,float seated=1.f,
                                       CabinMotion::ArmRig rig=CabinMotion::ArmRig::Suit,float stature=1.f);
    void AddFittingModel(glm::mat4 transform,AstronautMesh::Style body,unsigned haircut);
    void AddCrew(const Multiplayer::Pose& visitor,glm::vec3 relative,unsigned player,float gravity,bool hideHead=false);
    void AddVisitor(const Multiplayer::Pose& visitor,glm::vec3 relative,bool self=false,
                    glm::vec3 thrust={0,0,1},float density=0,float groundDistance=1.e6f,float cargoRamp=0,
                    glm::vec4 sticks={},bool holographic=false,ShipLifts lifts={},bool access=true,float spin=0,bool tunnel=false,
                    glm::vec4 swivel={},unsigned video=0,float gearUp=0.f,bool dockRequest=false,bool shower=false,
                    glm::vec3 hubTarget={},glm::vec2 shutters={},glm::vec3 airVelocity={},float moisture=0,
                    unsigned wakeId=Multiplayer::MaxShips,unsigned generation=0,AtmosphericFlight::Coating coating={},
                    HelmTelemetry::State instruments={});
    bool ShipFootprint(glm::vec3 delta,float radius)const;
    void Export(Multiplayer::Pose& target)const;
    float Speed() const;
    std::array<glm::vec3,2> Soles() const;
    static void BindShadows(const SuitShadowUniforms& locations,const Astronaut* player,ShadowQuality quality);
    const char* Activity() const;
    CabinMotion::Gesture panelGesture;
    EvaMotion evaMotion;
    bool active=false,firstPerson=false,headlamp=false;
    float range=4.1f;
    double depth=0;
    int TriangleCount() const {
        const auto& range=closeModel.suits[unsigned(style)].joints;
        return (range.back()-range.front())/3;
    }
private:
    void BeginRagdoll(glm::vec3 localVelocity,bool impulse);
    struct Guest {
        glm::mat4 transform;
        SuitPhysics::Pose joints;
        bool headlamp=false;
        glm::vec4 visorLight{};
        bool hideHelmet=false;
        unsigned style=0;
        unsigned wearer=Multiplayer::MaxPlayers;
        std::uint8_t outfit=0;
        bool underlayer=false;
        unsigned player=Multiplayer::MaxPlayers;
        float gravity=9.81f;
        unsigned haircut=0;
        bool visorRaised=false;
        bool sleeping=false;
        Appearance::Look look{};
        struct Helm {glm::vec4 sticks;glm::vec3 crew;};
        std::optional<Helm> helm;
        CrewWeather::Exposure weather{};
        std::uint8_t vitality=0;
    };
    struct FittingRange {int start=0,baseCount=0,totalCount=0;};
    std::array<FittingRange,2> underlayers{};
    int portGuide=0;
    // The final slot is reserved for the local suit, even in solo play.
    struct HandSocket {int model;glm::mat4 frame;};
    std::array<std::optional<HandSocket>,Multiplayer::MaxPlayers+1> handSockets;
    glm::vec4 visorLight{};
    std::vector<Guest> visitors;
    struct HandPair {
        unsigned serial=0;
        int hands[2]{};
        double joinTime=0;
    };
    std::array<HandPair,Multiplayer::MaxPlayers> handPairs{};
    void FitHandPairs(const Multiplayer::Session* session,const Multiplayer::SocialState& staged);
    struct Ship {
        glm::mat4 transform;
        glm::vec3 radial;
        float throttle,hatch,rampTravel,rampFoot;
        glm::vec3 thrust;
        float density,groundDistance;
        bool fighter,carrier;
        float cargoRamp;
        unsigned variant;
        glm::vec4 sticks;
        bool holographic;
        ShipLifts lifts;
        float spin;
        bool tunnel;
        glm::vec4 swivel;
        unsigned video;
        float gearUp;
        bool shower=false;
        glm::vec3 hubTarget{};
        glm::vec2 shutters{};
        glm::vec3 airflow{};
        float heat=0,trail=0,airSpeed=0;
        unsigned wakeId=Multiplayer::MaxShips,generation=0;
        AtmosphericFlight::Coating coating{};
        HelmTelemetry::State instruments{};
    };
    struct Rock {glm::mat4 transform;int material;float radius;};
    std::vector<Rock> rocks;
    std::vector<Ship> ships;
    void AddPair(int model,const glm::mat4& transform,const SuitPhysics::Pose& bones);
    void AddWorn(const SuitInventory& items,const std::array<GearMods::Set,2>& mods,
                 const glm::mat4& transform,const SuitPhysics::Pose& bones,unsigned form,
                 const Appearance::Look& wardrobe,bool helmet=false);
    void WearCompanion(unsigned companion,const glm::mat4& torso);
    void AddInfant(unsigned form,const glm::mat4& transform,bool seated,float gait);
    void AddHybrid(unsigned form,const glm::mat4& feet,float gait=0);
    void QueueMesh(unsigned index,const glm::mat4& transform,float wear,float health,
                   const WheelRig::Poses* wheels=nullptr,glm::vec3 up={},float propMotion=0,float companionGait=0,
                   float door=0);
    // A nearby carrier can contribute four crew displays, three readers and
    // a cargo display. Allocate instance storage only for meshes in use.
    struct VehicleInstance {
        glm::mat4 transform;
        float wear,damage;
        int wheels=-1;
        float propMotion=0;
        float companionGait=0;
        float door=0;
        glm::vec3 up{};
    };
    struct Bounds {
        glm::vec3 center,extent;
        static Bounds Fit(std::span<const AstronautMesh::Vertex> vertices);
    };
    struct VehicleMesh {
        unsigned vao=0,vbo=0;
        int nearCount=0,farCount=0;
        glm::vec3 halfSize{};
        Bounds bounds{};
        std::array<std::vector<Fleet::WheelPart>,2> sections;
        std::vector<AstronautMesh::Vertex> companionFur;
        mutable std::vector<Hybrid::Cushion> companionMotion;
        std::array<int,2> shellStart{}; // Absolute start in the shared VBO, per LOD.
        float shellTravel=0;
        std::vector<VehicleInstance> instances;
        unsigned count=0;
        void Release();
    };
    struct SharedSlot {SharedProp::Asset asset;glm::vec3 half{};};
    std::array<SharedSlot,SharedProp::limit> sharedProps{};
    int MeshIndex(int model)const;
    struct PropLook {int model;GearMods::Set mask;};
    std::vector<PropLook> propLooks;
    std::vector<VehicleMesh> vehicleMeshes;
    struct GameMesh {
        glm::mat4 transform{1};
        Lounge::View view{};
        unsigned viewer=0,discard=0;
        float frame=0;
        unsigned vao=0,vbo=0;
        int vertices=0;
    };
    std::vector<GameMesh> gameMeshes;
    unsigned gameCount=0;
    std::vector<WheelRig::Poses> wheelPoses;
    VehicleMesh& EnsureMesh(unsigned index);
    struct SpawnPreview {
        glm::mat4 transform{1};
        unsigned vao=0;
        int first=0,count=0;
        bool valid=false;
    } preview;
    unsigned previewProgram=0;
    void DrawPreview(const glm::mat4& vp) const;
    unsigned parkedCount=0;
    ExplorerExhaust exhaust;
    mutable Precipitation::Renderer shower;
    mutable SpaWater spaWater;
    mutable ShipGlazing glazingPass;
    mutable ShipProbe reflection;
    ShipProbe::Receiver hullProbe;
    FighterEffects pulses;
    struct SuitRanges {
        std::array<int,AstronautMesh::JointCount+1> joints{};
        std::array<Bounds,AstronautMesh::JointCount> bounds{};
        std::array<int,2> sleeveEnd{};
        std::array<int,3> signGloves{};
        std::array<int,unsigned(AstronautMesh::Part::Count)+1> parts{};
    };
    struct DressedSuit {
        Appearance::Look look{};
        unsigned style=0,cut=0;
        bool detailed=false;
        unsigned vao=0,vbo=0,ebo=0;
        unsigned long long lastUse=0;
        SuitRanges ranges{};
        std::vector<AstronautMesh::Vertex> seams;
        std::vector<SoftTissue::Fit> tissueFit;
        std::vector<AstronautMesh::Digits::Part> digits;
        unsigned seamVao=0,seamBase=0,seamElements=0;
        int seamCount=0,bodyCount=0;
        size_t bodyVertices=0;
        void Release();
    };
    mutable std::vector<DressedSuit> dressed;
    mutable std::array<SoftTissue::Rig,Multiplayer::MaxPlayers+1> softBodies{};
    mutable unsigned long long suitUse=0;
    struct SeamMotion {glm::vec3 position,normal;};
    mutable std::vector<SeamMotion> animatedSeams;
    mutable unsigned seamMotion=0;
    static bool PackSuit(SuitRanges& range,AstronautMesh::Mesh mesh,unsigned type,bool detailed,
                         const Appearance::Look& look,std::vector<AstronautMesh::Vertex>& batch,
                         std::vector<unsigned>& indices);
    const DressedSuit* Outfit(unsigned form,unsigned cut,bool detailed,const Appearance::Look& choice)const;
    struct ModelRanges {
        std::array<SuitRanges,unsigned(AstronautMesh::Style::Count)> suits{};
        struct Hull {
            int chairs=0,chairEnd=0,fridgeEnd=0;
            int glassStart=0,shipStart=0,rotorEnd=0,doors=0,ramp=0,shipEnd=0,cargoEnd=0;
            std::array<int,ShipLandingGear::Count+1> gear{};
            Bounds fixedBounds{},gearBounds{},glassBounds{};
            struct Section {int start,end; Bounds bounds;};
            std::vector<Section> sections;
            std::array<Bounds,4> chairBounds{};
            Bounds gateBounds{};
            int firstIndex=-1;
            void PrepareIndexed(std::vector<AstronautMesh::Vertex>& batch,std::vector<unsigned>& indices);
        } explorer,fighter,carrier;
        std::array<Hull,Multiplayer::LastHull> variants{};
        struct Deposit {int start,count; Bounds bounds;};
        std::array<Deposit,3> deposits{};
        Deposit compactGloves{};
        int platform=0,console=0,leftGrip=0,rightGrip=0,gripEnd=0,seatTurn=0,seatEnd=0,hall=0,hallEnd=0,carEnd=0;
        int collar=0,shutter=0,sleeve=0,cradle=0,cradleEnd=0,pressureDoor=0,pressureEnd=0;
        int cannon=0,cannonEnd=0;
        struct Platform { int start=0,gate=0,end=0; } atrium[2];
    } closeModel,farModel;
    unsigned vao=0,vbo=0,ebo=0,program=0,weaveMap=0,hullMap=0;
    mutable CrewHair::Animator hair;
    mutable std::vector<AstronautMesh::Vertex> animatedFur;
    mutable std::vector<AstronautMesh::Vertex> displayVertices;
    mutable unsigned streamVao=0,streamVbo=0;
    struct DrawUniforms {
        int wovenNormal,viewProjection,light,radial,bone,solenne,spaTime,wayfarer,projectionSide;
        int headlamp,visorLight,shipModel,pressureFrame,vehicleSize,fixtureType,fixtureFrame,fixtureThrust,fixtureGain;
        int suitBlood,suitWater,suitMud,suitSnow,exposedHair,decayWear,vehicleWearDamage,enginePower,liftPower;
        int spaVideo,spaScreen,suitPaint,fittingFrame,portGuide,eyeMotion;
        int hairTurn,hairOffset,pelvisTurn,companionBend,reentryFlow,burnPositive,burnNegative,skinScattering,hullGrain,fleetHull;
    } drawUniform{};
    struct PreviewUniforms {int viewProjection,bone,projectionColor,sweep;} previewUniform{};
    SuitPhysics physics;
    bool crouching=false,sneaking=false;
    HeldMotion heldMotion;
    float localGravity=9.81f;
    SuitRagdoll ragdoll;
    bool limp=false,recovering=false,priorFirstPerson=false;
    unsigned carried=0,carrying=0;
    glm::mat3 carryAxes{1};
    glm::vec3 carryVelocity{};
    float carryHeight=0;
    SuitPhysics::Pose pose{};
    glm::mat3 basis{1};
    glm::vec3 upAxis{0,1,0};
    double datumAu=0;
    glm::mat4 root{1};
    float boomFraction=1;
    bool helmetView=false;
    float phase=0,effort=0,sprint=0,swim=0,vertical=0,cameraHeight=0;
};
