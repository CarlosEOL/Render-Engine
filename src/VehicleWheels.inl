// Included inside namespace VehiclePhysics. Axes are +Z forward, +Y up.
inline void State::ConfigureWheels(int model){
    // Peak geared output per driven hub in N m, and ride frequency in Hz.
    // Motor and rotor ratings stay fixed if the vehicle gains payload.
    constexpr double torque[]={2350,1190,1170,0,1610,44};
    constexpr double rideHz[]={2.25,2.35,2.05,0,2.55,2.6};
    formula=Formula::Car(model);
    stallTorque=formula?Formula::Get(model).torque:torque[model];
    frequency=glm::two_pi<double>()*(formula?4.8:rideHz[model]);
    tracked=model==4;
    bike=model==2;
    centerFraction=formula?.46:bike?.68:model==5?.36:.50;
    // Distribute spring preload so the static moments cancel even on
    // asymmetric bogies. The mesh origin is the loaded ride height.
    double mean=0,variance=0;
    for(int i=0;i<rig.count;++i)mean+=rig.hubs[i].z/rig.count;
    for(int i=0;i<rig.count;++i){
        const double dz=rig.hubs[i].z-mean;
        variance+=dz*dz/rig.count;
    }
    for(int i=0;i<rig.count;++i){
        const auto& hub=rig.hubs[i];
        fraction[i]=(1.-mean*(hub.z-mean)/variance)/rig.count;
        inverseRotor[i]=rig.count/(.105*mass*hub.radius*hub.radius);
    }
}

template<class Surface>
void State::StepWheels(double dt,double gravity,glm::dvec2 input,bool brake,Surface& surface){
    struct Contact {
        V arm{},forward{},side{};
        double grip=0,rotor=0;
        glm::dvec2 impulse{};
    };
    std::array<Contact,8> contacts{};
    // The battery and drivetrain sit low in the chassis. Roof racks,
    // cameras and antennae set the collision bounds but carry little mass.
    const double rideHeight=half.y*centerFraction;
    const V center=position+axes[1]*rideHeight,up=glm::normalize(center);
    const V squared=half*half;
    const V inverseMoment=3./(mass*V(squared.y+squared.z,squared.x+squared.z,squared.x+squared.y));
    const auto inverseInertia=[&](V torque){return axes*(inverseMoment*(glm::transpose(axes)*torque));};
    const auto inverseMassAt=[&](V arm,V direction){
        const auto lever=glm::cross(arm,direction);
        return 1./mass+glm::dot(lever,inverseInertia(lever));
    };
    const double speed=glm::dot(velocity,axes[2]);
    const bool broken=condition.Broken();
    const double throttle=brake || broken?0.:input.y;
    const double steering=broken?0.:input.x;
    const double turn=-steering*.52/(1.+(formula?.0042:.006)*speed*speed);
    // Aerodynamic load follows the chassis and vanishes in vacuum.
    const double aero=formula && gravity>0?std::clamp(airDensity,0.,2.)*std::max(0.,glm::dot(up,axes[1]))*speed*speed:0.;
    V forces=-mass*gravity*up-mass*aero*(.0031*axes[1]+.00048*std::copysign(1.,speed)*axes[2]),moments{};
    double penetration=0,impact=0;
    int loaded=0;
    bool powered=false;

    for(int i=0;i<rig.count;++i){
        const auto& hub=rig.hubs[i];
        auto& pose=wheels[i];
        auto& c=contacts[i];
        const double radius=hub.radius;
        const V foot=position+axes[0]*hub.x+axes[2]*hub.z;
        const V radial=glm::normalize(foot);
        const double height=surface(radial)-glm::length(foot);
        const double travel=height/std::max(.5,glm::dot(radial,axes[1]));
        const double limit=radius*(formula?.18:tracked?.30:.40);
        pose.travel=float(glm::clamp(travel,-limit,limit));
        pose.steer=float(glm::mix(double(pose.steer),hub.steers?turn:0.,1.-std::exp(-10.*dt)));
        const bool touching=travel>=-limit;
        double load=0;
        if(touching){
            // Estimate the contact normal at this tyre, independently of the
            // other wheels. Radius differences avoid subtracting AU positions.
            const V right=glm::normalize(glm::cross(radial,axes[2]));
            const V front=glm::cross(right,radial);
            const double span=.55*radius;
            const auto slope=[&](V axis){
                const double high=surface(glm::normalize(foot+axis*span));
                const double low=surface(glm::normalize(foot-axis*span));
                return glm::clamp((high-low)/(2.*span),-1.5,1.5);
            };
            const double lateralSlope=slope(right),forwardSlope=slope(front);
            const V n=glm::normalize(radial-right*lateralSlope-front*forwardSlope);
            c.arm=foot-center+axes[1]*double(pose.travel);
            const double closing=-glm::dot(velocity+glm::cross(angularVelocity,c.arm),n);
            const double sprung=mass*fraction[i];
            // k=m*w^2 and c=2*zeta*m*w. No tensile force across a gap.
            const double spring=gravity*glm::dot(up,n)+frequency*frequency*pose.travel;
            const double damper=2.*.78*frequency*closing;
            const double stop=4.*frequency*frequency*std::max(0.,travel-.8*limit);
            if(spring>0 || travel>=0)
                load=sprung*glm::clamp(spring+damper+stop,0.,std::max(100.,gravity*8.));
            penetration=std::max(penetration,travel-limit);
            if(load>0){
                if(wheelLoad[i]<=0)impact=std::max(impact,closing);
                ++loaded;
                forces+=n*load;
                moments+=glm::cross(c.arm,n*load);
                const V heading=axes[2]*std::cos(double(pose.steer))+axes[0]*std::sin(double(pose.steer));
                c.side=glm::normalize(glm::cross(n,heading));
                c.forward=glm::cross(c.side,n);
                c.grip=load*dt*(formula?1.64:bike?1.12:tracked?1.03:.95);
            }
        }
        wheelLoad[i]=load;

        // Electric hub drives have constant low-speed torque, then taper
        // near the motor's unloaded speed. Free wheels can spin in the air.
        const double demand=tracked && !brake?
            glm::clamp(throttle+(hub.x>0?steering:-steering)*.86,-1.,1.):throttle;
        const double rpmFraction=wheelSpeed[i]*radius*(demand<0?-1.:1.)/maxSpeed;
        wheelTorque[i]=hub.driven?stallTorque*demand*glm::clamp((1.-rpmFraction)/.45,0.,1.):0.;
        // Trim motor current when a driven wheel starts to spin. A wheel
        // hanging clear of the ground still turns but transmits no force.
        if(load>0 && wheelTorque[i]!=0){
            const double slip=wheelSpeed[i]*radius-glm::dot(velocity+glm::cross(angularVelocity,c.arm),c.forward);
            const double excess=slip*(demand<0?-1.:1.);
            wheelTorque[i]*=glm::clamp(1.2-excess*2.,0.,1.);
        }
        powered|=std::abs(wheelTorque[i])>.01;
        wheelSpeed[i]+=wheelTorque[i]*inverseRotor[i]*dt;
        // Rolling resistance and service brakes oppose rotation without
        // reversing the wheel. A locked brake supplies a static constraint.
        const double resistance=radius*(.022*load+(brake?mass*14./rig.count:0.));
        const double reduction=resistance*inverseRotor[i]*dt;
        wheelSpeed[i]-=glm::clamp(wheelSpeed[i],-reduction,reduction);
        c.rotor=brake && wheelSpeed[i]==0?0.:inverseRotor[i];
    }

    velocity+=forces*(dt/mass);
    angularVelocity+=inverseInertia(moments)*dt;
    if(bike && loaded){
        // The rider (or parked kickstand) balances roll about the wheel line.
        const double roll=glm::dot(glm::cross(axes[1],up),axes[2]);
        angularVelocity+=axes[2]*((210.*roll-24.*glm::dot(angularVelocity,axes[2]))*dt);
    }
    if(penetration>0){
        const double closing=std::max(0.,-glm::dot(velocity,up));
        impact=std::max(impact,closing);
        velocity+=up*closing;
    }
    condition.Impact(impact);
    // Solve longitudinal rolling and lateral slip together. Limit the sum
    // of all passes to one friction ellipse per contact per physics tick.
    for(int pass=0;pass<5;++pass)for(int j=0;j<rig.count;++j){
        const int i=pass%2?rig.count-1-j:j;
        auto& c=contacts[i];
        if(c.grip<=0)continue;
        const double r=rig.hubs[i].radius;
        const V v=velocity+glm::cross(angularVelocity,c.arm);
        const double slip=wheelSpeed[i]*r-glm::dot(v,c.forward);
        const double lateral=glm::dot(v,c.side);
        const double compliance=std::abs(speed)*(tracked?.36:.075)/c.grip;
        auto trial=c.impulse+glm::dvec2(
            slip/(inverseMassAt(c.arm,c.forward)+r*r*c.rotor),
            -(lateral+compliance*c.impulse.y)/(inverseMassAt(c.arm,c.side)+compliance));
        const double used=glm::length(glm::dvec2(trial.x,trial.y*(tracked?2.4:1.)));
        if(used>c.grip)trial*=c.grip/used;
        const auto change=trial-c.impulse;
        c.impulse=trial;
        const V impulse=c.forward*change.x+c.side*change.y;
        velocity+=impulse/mass;
        angularVelocity+=inverseInertia(glm::cross(c.arm,impulse));
        wheelSpeed[i]-=r*change.x*c.rotor;
    }
    grounded=loaded>0;
    if(grounded && brake && glm::length(velocity)<.002 && glm::length(angularVelocity)<.002){
        velocity=angularVelocity=V(0);
    }
    for(int i=0;i<rig.count;++i)
        wheels[i].angle=float(glm::mod(double(wheels[i].angle)+wheelSpeed[i]*dt,glm::two_pi<double>()));
    const double spin=glm::length(angularVelocity);
    if(spin>1.e-9)
        axes=glm::mat3_cast(glm::normalize(glm::angleAxis(spin*dt,angularVelocity/spin)*glm::quat_cast(axes)));
    position=center+velocity*dt+up*penetration-rideHeight*axes[1];
    condition.Travel(grounded?glm::length(velocity)*dt:0.,powered?dt:0.);
}
