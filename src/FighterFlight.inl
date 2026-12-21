// Included by WindowManager.cpp. In a session the host decides which hull
// lost health. The local trace only positions the sight and previews a target.
bool WindowManager::GunnerSeat()const{
    return pilot.Active() && cabin.walking && !cabin.helmSeated && !cabin.downed &&
           CombatDeck::Battery(shipVariant,cabin.passenger)>=0;
}

bool WindowManager::GunnerView()const{
    return GunnerSeat() && remoteSight && cabin.seatTime<=0 && shipPowered && !hullCondition.Broken() &&
           !flight.active && !PassengerWarping() && !pilot.passage.Active() && !Incapacitated() &&
           !shipFocus && !inventoryOpen && !catalogue.open && !spawnMenu.open;
}

glm::vec3 WindowManager::GunnerAim()const{
    const float c=std::cos(turretAngles.y);
    return {std::sin(turretAngles.x)*c,std::sin(turretAngles.y),std::cos(turretAngles.x)*c};
}

bool WindowManager::CanFire()const{
    return pilot.Active() && HasPulseBank() && !flight.active && !pilot.passage.Active() &&
           ((!cabin.walking && !replica) || (GunnerView() && Multiplayer::TurretAim(GunnerAim(),shipVariant,cabin.passenger))) && !pilotPending &&
           shipPowered && !hullCondition.Broken() && !shipFocus && !EditingText() &&
           isFocused && !mainMenu.Visible() && !engineMenu.Open() && leaveSeatStart<0;
}

void WindowManager::PracticeShip(){
    if(!CanFire() || cabin.walking || session.Active()){
        ShowStatusToast("Take the helm of a powered ship with pulse weapons in solo flight first");
        return;
    }
    auto target=ShipSnapshot();
    target.owner=Multiplayer::MaxShips-1;target.pilot=Multiplayer::MaxPlayers;target.fighter=0;
    target.variant=0; // Grounded drills always use an Explorer.
    target.health=1;target.wear=0;target.coating={};target.throttle=0;target.thrust={};
    target.velocity={};target.angularVelocity={};target.open=0;target.hatch=0;
    target.rampEnabled=0;target.ramp=0;
    const bool moving=!pilot.grounded;
    target.position+=moving?heading[2]*240.+heading[1]*15.:heading[2]*95.;
    if(target.body!=WormholeTransit::MouthBody){
        const auto normal=glm::normalize(target.position);
        const double ground=FlightSurface(target.body,shipFrame*normal);
        if(glm::length(target.position)<ground+(moving?25.:2.1)){
            ShowStatusToast("Aim above the terrain to place the practice ship");
            nextFlightStatus=glfwGetTime()+2;
            return;
        }
    }
    fighterView.drill.Reset();
    fighterView.track={};
    fighterView.replyAt=-1;
    fighterView.incomingUntil=0;
    if(moving)fighterView.drill.Begin(target,ShipSnapshot());
    fighterView.practice=target;
    ShowStatusToast(moving?"Training   /   T pin   Aim at the lead circle   J or LMB to fire":
                           "Practice Explorer   /   J or captured left mouse to fire");
    nextFlightStatus=glfwGetTime()+1.5;
}

void WindowManager::UpdateFighter(double dt){
    auto& ui=fighterView;
    if(session.Active() || !HasPulseBank() || flight.active || pilot.passage.Active() || ui.practice.body!=pilot.body ||
       ui.practice.system!=(inStarSystem?activeSystemTarget:0)){
        ui.practice={};ui.drill.Reset();ui.replyAt=-1;
    }
    if(ui.drill.active){
        const auto ground=[&](glm::dvec3 up){
            return pilot.body==WormholeTransit::MouthBody?0.:FlightSurface(pilot.body,shipFrame*up);
        };
        if(auto pulse=ui.drill.Advance(ui.practice,ShipSnapshot(),dt,ground)){
            ui.reply=*pulse;ui.replyAt=glfwGetTime();ui.incomingUntil=ui.replyAt+.42;
            LocalEffect(PlanetAudio::Effect::Pulse,pulse->system,pulse->body,pulse->start);
        }
    }
    const bool tap=ui.queued;
    ui.queued=false;
    if(!CanFire())return;
    const auto now=glfwGetTime();
    const bool key=engineMenu.bindings.Get(window,GLFW_KEY_J)==GLFW_PRESS &&
                   glfwGetKey(window,GLFW_KEY_LEFT_CONTROL)!=GLFW_PRESS &&
                   glfwGetKey(window,GLFW_KEY_RIGHT_CONTROL)!=GLFW_PRESS;
    if(now<ui.nextFire || !(tap || key ||
       (mouseCaptured && glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_LEFT)==GLFW_PRESS)))return;
    ui.nextFire=now+Multiplayer::PulseInterval;
    if(session.Active()){
        if(GunnerView())session.FireTurret(ShipOwner(),GunnerAim());
        else session.FirePulse(ShipOwner());
        return;
    }
    auto targets=WorldShips();
    if(ui.practice.body>=0)targets.push_back(ui.practice);
    ui.shot=GunnerView()?Multiplayer::TraceTurret(ShipSnapshot(),GunnerAim(),targets,cabin.passenger):
                         Multiplayer::TracePulse(ShipSnapshot(),targets);
    ui.firedAt=now;
    LocalEffect(PlanetAudio::Effect::Pulse,ui.shot.system,ui.shot.body,ui.shot.start);
    if(ui.shot.target==Multiplayer::MaxShips)return;
    LocalEffect(PlanetAudio::Effect::Impact,ui.shot.system,ui.shot.body,ui.shot.end);
    ui.confirmedUntil=now+.16;
    if(ui.shot.target!=ui.practice.owner){
        const auto slot=Multiplayer::ShipSlot(ui.shot.target);
        if(slot<unattended.size() && fleetSlots.IsShip(slot)){
            auto& hull=unattended[slot];
            hull.health=std::max(0.f,hull.health-Multiplayer::PulseDamage);
            if(hull.health<=.25f)hull.powered=0;
            if(hull.health<=0){ShipDestroyed(hull);ForgetShip(slot);}
        }
        nextFlightStatus=0;
        return;
    }
    ui.practice.health=std::max(0.f,ui.practice.health-Multiplayer::PulseDamage);
    if(ui.practice.health==0){
        ShipDestroyed(ui.practice);
        ui.practice={};
        ui.drill.Reset();ui.track={};
        ShowStatusToast("Practice ship destroyed   /   Tab to reset");
        nextFlightStatus=now+1.4;
    }else nextFlightStatus=0;
}

// Hold a manually pinned contact through a break turn. In scan mode use
// angular distance to the bore with a small hysteresis at crossings.
void WindowManager::TrackFighter(glm::dvec3 eye,const std::vector<Multiplayer::ShipState>& targets){
    auto& track=fighterView.track;
    auto source=ShipSnapshot();
    if(GunnerView())source=Multiplayer::TurretSource(source,GunnerAim(),cabin.passenger);
    const Multiplayer::ShipState* best=nullptr;
    double score=.88;
    bool pinned=false;
    for(const auto& s:targets){
        if(s.owner==source.owner || s.owner>=Multiplayer::MaxShips || s.body!=source.body ||
           s.system!=source.system || s.health<=0 || s.InTransit() || Multiplayer::Station(s.variant))continue;
        const auto r=s.position-source.position;
        const double distance=glm::length(r);
        if(!(distance>1 && distance<6000))continue;
        const bool same=s.owner==track.id && track.generation==session.ShipGeneration(s.owner);
        if(same && track.pinned){pinned=true;best=&s;break;}
        const double priority=glm::dot(r/distance,glm::dvec3(source.axes[2]))+(same?.014:0.);
        if(priority>score){score=priority;best=&s;}
    }
    if(!best){track={};return;}
    track.id=best->owner;track.generation=session.ShipGeneration(track.id);track.pinned=pinned;
    track.model=SpawnCatalog::HullId(best->variant,best->fighter,best->carrier);
    const auto delta=best->position-source.position;
    const auto drift=best->velocity-source.velocity;
    const auto lead=source.grounded || best->grounded?glm::dvec3(0):drift;
    track.distance=glm::length(delta);
    track.hull=best->health;
    track.closing=-glm::dot(delta/track.distance,drift);
    track.seconds=Multiplayer::PulseLead(delta,lead);
    track.sight=(ShipCenter(source.body,simulationTime)-eye)*Astronomy::metresPerAu+shipFrame*best->position;
    track.lead=track.sight+shipFrame*(lead*track.seconds);
}

void WindowManager::ShowPulses(glm::dvec3 eye){
    auto& ui=fighterView;
    ui.visible=false;ui.targetHealth=-1;
    if((!inStarSystem && !showBlackHole) || interiorVehicle || blackHoleJourney.inside)return;
    const auto now=glfwGetTime();
    const auto here=inStarSystem?activeSystemTarget:0;
    std::erase_if(shipBursts,[&](const auto& b){return now-b.started>=FighterEffects::explosionLifetime;});
    for(const auto& b:shipBursts){
        if(b.system!=here || !ValidShipBody(b.body))continue;
        const auto offset=ShipFrame(b.body,simulationTime)*b.position-
                          (eye-ShipCenter(b.body,simulationTime))*Astronomy::metresPerAu;
        if(glm::length(offset)>=10000.)continue;
        float age=float(now-b.started);
        if(b.effect==PickupMesh::Id(PickupMesh::Kind::Flash)){
            if(age>=.28f)continue;
            age*=3.8f;
        }else if(b.effect==PickupMesh::Id(PickupMesh::Kind::Cling) && age<.48f){
            // A small pulse remains on the contact point before the bloom.
            astronaut.AddExplosion(glm::vec3(offset),.025f,.055f+.02f*std::sin(age*27.f));
            continue;
        }else if(b.effect==PickupMesh::Id(PickupMesh::Kind::Cling))age-=.48f;
        astronaut.AddExplosion(glm::vec3(offset),age,b.radius);
    }
    auto render=[&](const Multiplayer::Pulse& p){
        if(p.system!=here || !ValidShipBody(p.body) || p.age>=Multiplayer::PulseLifetime)return;
        const auto frame=ShipFrame(p.body,simulationTime);
        const auto camera=glm::transpose(frame)*(eye-ShipCenter(p.body,simulationTime))*Astronomy::metresPerAu;
        if(glm::length(p.start-camera)>10000.)return;
        const bool hit=p.target<Multiplayer::MaxShips;
        astronaut.AddPulse(glm::vec3(frame*(p.start-camera)),glm::mat3(frame)*p.axes,
                           glm::vec3(frame*(p.end-camera)),p.age,hit,p.turret);
        if(hit && p.owner==ShipOwner() && p.turret==GunnerView() &&
           (!p.turret || p.battery==CombatDeck::Battery(shipVariant,cabin.passenger)))
            ui.confirmedUntil=now+Multiplayer::PulseLifetime-p.age;
    };
    if(session.Active()){
        for(auto& p:session.Pulses()){
            if(p.owner>=heardPulse.size())continue;
            // The host reports the endpoints at firing time. Move only
            // this display copy with the shooter over the tracer's lifetime.
            if(const auto source=session.ShipById(p.owner);source && !source->grounded &&
               !source->InTransit() && source->system==p.system && source->body==p.body){
                const auto drift=source->velocity*double(p.age);
                p.start+=drift;p.end+=drift;
            }
            auto& heard=p.turret?(p.battery?heardStarboard:heardTurret):heardPulse;
            const auto serial=session.PulseSerial(p.owner,p.turret,p.battery);
            if(heard[p.owner]!=serial){
                heard[p.owner]=serial;
                if(p.target==ShipOwner() && pilot.Active())ui.incomingUntil=now+.55;
                LocalEffect(PlanetAudio::Effect::Pulse,p.system,p.body,p.start);
                if(p.target<Multiplayer::MaxShips)LocalEffect(PlanetAudio::Effect::Impact,p.system,p.body,p.end);
            }
            render(p);
        }
    }else{
        // The two training ships share orbital motion. Keep their short
        // tracers in that moving frame through the visible pulse lifetime.
        auto local=[&](Multiplayer::Pulse p,double fired){
            if(fired<0 || now-fired>=Multiplayer::PulseLifetime)return;
            p.age=float(now-fired);
            if(pilot.Active() && pilot.body==p.body && !pilot.grounded){
                const auto drift=pilot.velocity*(now-fired);
                p.start+=drift;p.end+=drift;
            }
            render(p);
        };
        local(ui.shot,ui.firedAt);
        local(ui.reply,ui.replyAt);
    }
    if(!session.Active())for(auto& battery:hubBatteries)
        if(battery.firedAt>=0 && now-battery.firedAt<Multiplayer::PulseLifetime){
            battery.shot.age=float(now-battery.firedAt);
            render(battery.shot);
        }
    const bool gunner=GunnerView();
    if(!HasPulseBank() || flight.active || !pilot.Active() || (!AtFlightControls() && !gunner) || !shipPowered || pilot.passage.Active()){
        ui.track={};return;
    }
    auto others=WorldShips();
    if(!session.Active() && ui.practice.body>=0)others.push_back(ui.practice);
    TrackFighter(eye,others);
    if(gunner && !Multiplayer::TurretAim(GunnerAim(),shipVariant,cabin.passenger)){
        ui.track.onTarget=false;
        return;
    }
    const auto ray=gunner?Multiplayer::TraceTurret(ShipSnapshot(),GunnerAim(),others,cabin.passenger):
                          Multiplayer::TracePulse(ShipSnapshot(),others);
    ui.track.onTarget=ray.target<Multiplayer::MaxShips && ray.target==ui.track.id;
    for(const auto& s:others)if(s.owner==ray.target && s.owner<Multiplayer::MaxShips)ui.targetHealth=s.health;
    // Project both cues at the intercept distance. Switching the bore
    // between the hull and full range on a miss causes chase-view parallax.
    const auto bore=ui.track.seconds>0 ?
        ray.start+glm::dvec3(ray.axes[2])*(ui.track.seconds*Multiplayer::PulseSpeed):ray.end;
    const glm::dvec3 to=(ShipCenter(pilot.body,simulationTime)-eye)*Astronomy::metresPerAu+shipFrame*bore;
    const auto right=glm::normalize(glm::cross(cameraFront,cameraUp));
    const auto along=glm::dot(to,glm::dvec3(cameraFront));
    if(along<.1)return;
    // Chase and cockpit views have different offsets from the hull axis.
    ui.aim=glm::vec2(glm::dot(to,glm::dvec3(right)),glm::dot(to,glm::dvec3(glm::cross(right,cameraFront))))/
           (float(along)*std::tan(glm::radians(fieldOfView)*.5f));
    ui.visible=true;
}

void WindowManager::DrawFighterSight(int width,int height){
    const auto& ui=fighterView;
    const int state=glfwGetTime()<ui.confirmedUntil?2:ui.targetHealth>=0?1:0;
    auto& id=fighterView.reticle[state];
    if(!id){
        std::array<unsigned char,64*64*4> pixels{};
        for(int y=0;y<64;++y)for(int x=0;x<64;++x){
            const auto a=glm::abs(glm::vec2(x-31.5f,y-31.5f));
            const float r=glm::length(a),edge=std::min(a.x,a.y);
            const bool rim=std::abs(r-19)<1.4f && edge>4;
            const bool tick=edge<1.3f && r>14 && r<27;
            const bool hit=state==2 && std::abs(a.x-a.y)<1.8f && r>6 && r<14;
            const bool ink=rim || tick || hit || r<2;
            if(!ink && std::abs(r-19)>3 && r>3)continue;
            const int i=4*(y*64+x);
            pixels[i]=ink?(state?255:96):5;
            pixels[i+1]=ink?(state==2?107:235):12;
            pixels[i+2]=ink?(state?73:255):20;
            pixels[i+3]=ink?248:123;
        }
        glGenTextures(1,&id);glBindTexture(GL_TEXTURE_2D,id);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,64,64,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    }
    const float size=glm::clamp(.052f*height,34.f,72.f);
    glUniform4f(glGetUniformLocation(overlayProgram,"bounds"),ui.aim.x*height/width,ui.aim.y,size/width,size/height);
    glUniform1f(glGetUniformLocation(overlayProgram,"opacity"),1.f);
    glBindTexture(GL_TEXTURE_2D,id);
    glDrawArrays(GL_TRIANGLES,0,6);
}
