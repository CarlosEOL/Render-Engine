#pragma once
#include "MammalRagdoll.h"
#include "CrewHair.h"
#include "WildlifeContacts.h"
#include "WildlifeTissue.h"
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

class PlanetMammals {
#ifdef RENDER_SANDBOX
    friend struct SandboxWildlife;
#endif
    using V=glm::vec3;
    using D=glm::dvec3;
    struct Animal {
        glm::ivec3 cell{};
        unsigned member=0,seed=0;
        Mammal::Species species{};
        D origin{};
        glm::dmat3 frame{1};
        V centre{},motion{};
        float heading=0,phase=0,age=0,health=0,alert=0,flee=0,cooldown=0;
        float deadTime=0,avoid=0;
        float maturity=1;
        double born=0;
        bool held=false;
        Mammal::Pose live{};
        Mammal::Ragdoll body{};
        WildlifeTissue::Torso tissue{};
        const Mammal::Pose& Joints()const{return health>0?live:body.pose;}
        V Local(D world)const{return V(glm::transpose(frame)*(world-origin));}
        D World(V point)const{return origin+frame*D(point);}
        void Hurt(float amount,float scale);
    };
    struct Particle { D p; V velocity; float radius,life; };
    struct DrawVertex { V position,normal,color; float shade; V coat{}; };
    CrewHair::Animator fur;
    unsigned tuftBudget=0;
    struct Habitat {
        unsigned seed;
        double radius,temperature;
        float sea,gravity;
        bool earth,layered;
    } habitat{};
    std::vector<Animal> animals;
    std::vector<Particle> drops;
    std::vector<DrawVertex> batch;
    WildlifeContacts contacts;
    unsigned program=0,vao=0,vbo=0;
    int gore=1;
    bool streamed=false,hasObserver=false,visible=false;
    D observer{},grip{};
    glm::ivec3 cameraCell{};
    float splatter=0;
    double lastTime=-1;
    double epoch=0;
    float Height(D up)const;
    bool Dry(D up)const;
    float Ground(const Animal&,float x,float z)const;
    void Populate(D camera);
    void Move(Animal&,float dt);
    struct Hit {std::size_t index;unsigned joint;V ray;};
    Hit Pick(D origin,D direction,float reach,bool carry)const;
    std::size_t NearestMeal(D from,bool hunt,double reach)const;
    void Apply(Animal&,unsigned joint,float damage,V direction,bool close);
    void Draw(const Animal&,V relative,const glm::mat3&,bool nearby,float coverage,V wind);
public:
    bool Initialize();
    void Release();
    void Reset();
    void ClearContacts(){contacts.Clear();visible=false;}
    void SuitContacts(SurfaceCollision& target)const{contacts.Collect(target);}
    void PressPlants(GrassPressure& pressure,int planet)const{contacts.PressPlants(pressure,planet);}
    void SetGore(int value);
    float ConsumeSplatter(){const float amount=splatter;splatter=0;return amount;}
    void Observer(D p){observer=p;hasObserver=true;}
    void Grip(D p){grip=p;}
    void Drop();
    bool Holding()const;
    // No hit lets the scanner try a different habitat. Zero means blocked.
    std::optional<unsigned> Sample(D origin,D direction,float reach)const;
    std::optional<D> CompanionTarget(D from,bool hunt,double reach)const;
    bool CompanionFeed(D from,bool hunt);
    std::string Action(D origin,D direction,float damage,float reach);
    void Impact(D centre,D velocity,float radius);
    void Render(unsigned seed,double radius,double temperature,float sea,float gravity,bool earth,bool layered,
        const glm::dmat3& rotation,D cameraAu,const glm::mat4& vp,V light,double seconds,V wind={});
};
