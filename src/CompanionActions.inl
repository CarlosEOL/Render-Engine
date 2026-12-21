// A companion belongs to the player who adopted it. A walking companion
// uses planet-fixed metres or the local deck, just like a visiting suit.
void WindowManager::AdoptBaby(unsigned form){
    if(!Hybrid::Human(form))return;
    if(companion.species){
        ShowStatusToast("One companion at a time   Shift+N on the surface to release");
        return;
    }
    if(!CompanionInReach()){
        ShowStatusToast("Stand on dry ground or a ship deck with empty hands");
        return;
    }
    companionMotion={};
    companion.Adopt(form);
    sceneCacheValid=false;
    ShowStatusToast(std::string(Hybrid::Name(form))+"   Hold F for commands");
}

bool WindowManager::CompanionInReach(){
    const bool deck=RescueDeck();
    if(RescueBusy() || (!deck && (!RescueSurface() || astronaut.Airborne() || astronaut.Recovering() ||
       LandingWater()>.08 || starSystem.HoldingAnimal() || surfaceVehicles[cargoSlot].held)))return false;
    if(!companionMotion.loose)return true;
    const auto& p=companionMotion.pose;
    if(deck){
        if(p.walking!=ShipOwner()+1 || cabin.upper!=(p.position.y>=ExplorerCabin::upperDeck-.1f))return false;
    }else if(p.walking || p.system!=(inStarSystem?activeSystemTarget:0) ||
             p.body!=(inStarSystem?starSystem.LandingBody():landedPlanet))return false;
    const auto here=deck?glm::dvec3(cabin.Pelvis()):SuitInteractionPoint();
    const auto up=deck?glm::dvec3(0,1,0):glm::normalize(here);
    const auto delta=p.position+up*.36-here;
    if(glm::length(delta)>3.)return false;
    auto gaze=glm::dvec3(glm::transpose(deck?shipAxes:LandingFrame())*cameraFront);
    gaze-=up*glm::dot(gaze,up);
    const auto flat=delta-up*glm::dot(delta,up);
    if(glm::length(flat)>.6 && glm::dot(gaze,flat)<.4*glm::length(gaze)*glm::length(flat))return false;
    if(!deck)return SuitCameraFraction(p.body,here,delta,false)>.98;
    const glm::vec2 feet(p.position.x,p.position.z);
    for(int i=1;i<=8;++i)if(!cabin.CanStand(glm::mix(cabin.feet,feet,i/8.f)))return false;
    return true;
}

bool WindowManager::BeginCompanionFocus(bool prefer){
    if(!companion.Riding() || zoomDragging || shipFocus || !CompanionInReach())return false;
    // Keep ordinary ship controls available while the carrier is worn.
    if(!prefer && RescueDeck() && !companionMotion.loose && glm::dot(cameraFront,shipAxes[1])>-.35f)return false;
    BeginShipFocus();
    companionPanel={};
    companionPanel.open=true;
    speedToastUntil=0;
    return true;
}

bool WindowManager::MoveCompanion(glm::dvec3 from,glm::dvec3 step){
    auto& p=companionMotion.pose;
    auto next=from+step;
    glm::dvec3 up(0,1,0);
    if(p.walking){
        const glm::vec2 feet(next.x,next.z);
        if(!cabin.CanStand(feet) || (!cabin.Inside(feet) && !cabin.CargoFloor(feet)))return false;
        if(!cabin.CanStand(glm::vec2(from.x,from.z)+glm::vec2(step.x,step.z)*.5f))return false;
        next.y=cabin.Floor(feet,cabin.rampFoot);
    }else{
        if(OrbitalBody(p.body) || p.body==WormholeTransit::MouthBody || !ValidShipBody(p.body))return false;
        up=glm::normalize(next);
        const double ground=inStarSystem?starSystem.Planets()[p.body].radiusEarth*Astronomy::earthRadiusAu*
            Astronomy::metresPerAu+starSystem.TerrainFloor(p.body,up):FlightSurface(p.body,ShipFrame(p.body,simulationTime)*up);
        const auto& field=EarthExcavation::Local({p.system,p.body});
        next=up*field.Floor(up,ground,glm::length(from)+.36);
        if(std::abs(glm::length(next)-glm::length(from))>.55+glm::length(step)*.55 ||
           SuitCameraFraction(p.body,from+up*.36,next-from,false)<.99)return false;
    }
    const auto right=glm::normalize(glm::cross(up,step));
    p.axes=glm::mat3(right,up,glm::cross(right,up));
    p.position=next;
    sceneCacheValid=false;
    return true;
}

void WindowManager::UseCompanion(int row){
    if(row<0 || row>4 || !companion.Riding())return;
    if(!CompanionInReach()){ShowStatusToast("Move closer to your companion");return;}
    const bool deck=RescueDeck();
    if(deck && row>=3){ShowStatusToast("Food and hunting require a planet surface");return;}
    auto& motion=companionMotion;
    if(motion.loose && row==0){
        motion={};
        sceneCacheValid=false;
        ShowStatusToast(std::string("Picked up   ")+Hybrid::Name(companion.species));
        return;
    }
    if(!motion.loose){
        auto& p=motion.pose;
        p.system=inStarSystem?activeSystemTarget:0;
        p.body=deck?pilot.body:inStarSystem?starSystem.LandingBody():landedPlanet;
        p.walking=deck?ShipOwner()+1:0;
        p.form=companion.Riding();
        motion.generation=deck?session.ShipGeneration(ShipOwner()):0;
        if(!deck && inStarSystem)starSystem.PrepareFooting();
        const auto here=deck?glm::dvec3(cabin.Pelvis()):SuitInteractionPoint();
        const auto up=deck?glm::dvec3(0,1,0):glm::normalize(here);
        auto gaze=glm::dvec3(glm::transpose(deck?shipAxes:LandingFrame())*cameraFront);
        gaze-=up*glm::dot(gaze,up);
        if(glm::length(gaze)<1.e-4)
            gaze=glm::cross(up,std::abs(up.y)<.95?glm::dvec3(0,1,0):glm::dvec3(1,0,0));
        gaze=glm::normalize(gaze);
        const auto side=glm::cross(up,gaze);
        for(double angle:{0.,.65,-.65,1.,-1.}){
            const auto step=(gaze*std::cos(angle)+side*std::sin(angle))*(deck?.85:1.3);
            if(MoveCompanion(here-up*.88,step)){motion.loose=true;break;}
        }
        if(!motion.loose){
            motion={};
            ShowStatusToast("Find clear ground to set down your companion");
            return;
        }
    }
    motion.order=row==0?CompanionOrder::Stay:static_cast<CompanionOrder>(row);
    motion.target.reset();
    motion.repath=motion.stalled=motion.pose.gait=0;
    static constexpr const char* messages[]={"Set down","Following","Staying here","Finding food","Hunting"};
    ShowStatusToast(std::string(Hybrid::Name(companion.species))+"   "+messages[row]);
}

void WindowManager::StepCompanion(float seconds){
    auto& motion=companionMotion;
    if(!motion.loose)return;
    auto& p=motion.pose;
    p.form=companion.Riding();
    if(!p.form){motion={};return;}
    const bool aboard=p.walking!=0;
    if(aboard){
        const auto generation=session.ShipGeneration(p.walking-1);
        if(motion.generation && generation!=motion.generation){
            motion={};
            ShowStatusToast("Ship removed   Companion returned to carrier");
            return;
        }
        motion.generation=generation;
        if(!pilot.Active() || p.walking!=ShipOwner()+1){p.gait=0;return;}
        p.system=inStarSystem?activeSystemTarget:0;
        p.body=pilot.body;
        if(!RescueDeck() || cabin.upper!=(p.position.y>=ExplorerCabin::upperDeck-.1f)){p.gait=0;return;}
    }else if(!RescueSurface() || p.system!=(inStarSystem?activeSystemTarget:0) ||
             p.body!=(inStarSystem?starSystem.LandingBody():landedPlanet)){p.gait=0;return;}
    if(motion.order==CompanionOrder::Stay || seconds<=0)return;
    p.gait=0;
    if(companionPanel.open)return;
    const auto here=aboard?glm::dvec3(cabin.Pelvis()):SuitInteractionPoint();
    const auto up=aboard?glm::dvec3(0,1,0):glm::normalize(p.position);
    const bool hunt=motion.order==CompanionOrder::Hunt;
    const bool seeking=hunt || motion.order==CompanionOrder::Food;
    if(seeking){
        motion.repath-=seconds;
        if(motion.repath<=0){
            motion.target=inStarSystem?starSystem.CompanionTarget(p.body,p.position,hunt,80.):std::nullopt;
            motion.repath=.20;
        }
        // Check the current animal again at contact. A moving target, a wall
        // or another player's pickup can invalidate a previously clear path.
        if(!motion.target || glm::distance(here,p.position)>90. || motion.stalled>2.){
            ShowStatusToast(hunt?"No reachable prey nearby":"No reachable food nearby");
            motion.order=glm::distance(here,p.position)>3.?CompanionOrder::Follow:CompanionOrder::Stay;
            motion.target.reset();
            return;
        }
        if(glm::distance(*motion.target,p.position)<2.5){
            const auto meal=starSystem.CompanionTarget(p.body,p.position,hunt,1.5);
            if(meal && SuitCameraFraction(p.body,p.position+up*.36,*meal-p.position,false)>.98 &&
               starSystem.CompanionFeed(p.body,p.position,hunt)){
                motion.order=CompanionOrder::Follow;
                motion.target.reset();
                sceneCacheValid=false;
                ShowStatusToast(hunt?"Hunt complete   Returning":"Companion fed   Returning");
                return;
            }
        }
    }
    auto delta=(seeking?*motion.target:here)-p.position;
    delta-=up*glm::dot(up,delta);
    const double distance=glm::length(delta);
    const double remaining=distance-(seeking?.20:aboard?.78:1.18);
    if(remaining<=.001){
        motion.stalled=seeking?motion.stalled+seconds:0.;
        return;
    }
    const double speed=aboard?2.8:hunt?9.:glm::clamp(2.*remaining,1.2,7.);
    const auto step=delta*(std::min(speed*seconds,remaining)/distance);
    // Try a shallow turn if the direct path clips a rock or a chair.
    for(double angle:{0.,.72,-.72}){
        const auto move=step*std::cos(angle)+glm::cross(up,step)*std::sin(angle);
        if(!MoveCompanion(p.position,move))continue;
        motion.stalled=0;
        motion.stride=std::fmod(motion.stride+glm::length(move)*9.,glm::two_pi<double>());
        p.gait=float(motion.stride);
        return;
    }
    motion.stalled+=seconds;
}

void WindowManager::ShowGroundCompanions(glm::dvec3 eye,glm::vec3 seatOffset){
    if((!inStarSystem && !showBlackHole) || blackHoleJourney.inside)return;
    std::optional<std::vector<Multiplayer::ShipState>> ships;
    const auto show=[&](Multiplayer::CompanionPose p,bool focused){
        if(!p.form)return;
        const auto draw=[&](glm::vec3 offset,glm::mat3 axes){
            if(focused)interactionOffset=offset+axes[1]*.36f;
            astronaut.ShowGroundCompanion(p.form,offset,axes,p.gait);
        };
        if(p.walking){
            if(pilot.Active() && p.walking==ShipOwner()+1){
                draw(shipAxes*glm::vec3(p.position)-seatOffset,shipAxes*p.axes);
                return;
            }
            if(!ships)ships=WorldShips();
            const auto hull=std::find_if(ships->begin(),ships->end(),[&](const auto& s){return s.owner+1==p.walking;});
            if(hull==ships->end() || hull->health<=0)return;
            p.system=hull->system;p.body=hull->body;
            p.position=hull->position+glm::dmat3(hull->axes)*p.position;
            p.axes=hull->axes*p.axes;
        }
        if(p.system!=(inStarSystem?activeSystemTarget:0) || !ValidShipBody(p.body))return;
        const auto frame=ShipFrame(p.body,simulationTime);
        const auto offset=frame*p.position-(eye-ShipCenter(p.body,simulationTime))*Astronomy::metresPerAu;
        if(glm::length(offset)<200.)draw(glm::vec3(offset),glm::mat3(frame)*p.axes);
    };
    if(companionMotion.loose)show(companionMotion.pose,companionPanel.open);
    if(session.Connected())for(unsigned i=0;i<Multiplayer::MaxPlayers;++i)
        if(i!=session.Self())show(session.CompanionOf(i),false);
}
