// Player-specific simulation. Never integrate orbital displacement, camera
// speed, the accelerated planetary clock or time spent outside the game.
void WindowManager::FitAppearance(){
    const bool adult=unsigned(astronaut.style)<2;
    auto& e=appearance;
    // Quantize gradual changes before the fitted-mesh cache, not in the simulation.
    e.gain=adult?int(std::lround(100*metabolism.FatGain())):0;
    e.fullness=adult?int(std::lround(20*metabolism.Bloat()))*5:0;
    e.calories=int(std::lround(metabolism.Energy()));
    e.burned=int(std::lround(metabolism.Burned()));
    e.fitness=int(std::lround(100*metabolism.Fitness()));
    e.fatigue=int(std::lround(100*metabolism.Fatigue()));
    e.cold=int(std::lround(100*metabolism.Cold()));
    e.bruises=adult?condition.Bruising():std::array<std::uint8_t,4>{};
    const auto fitted=baseLook.Worn(e.gain,e.fullness,e.bruises);
    if(astronaut.look!=fitted){
        const bool outfitChanged=astronaut.look[Appearance::Mode]!=fitted[Appearance::Mode];
        astronaut.look=fitted;
        if(outfitChanged)SyncSuitEquipment();
        e.dirty=true;
        sceneCacheValid=false;
    }
}

void WindowManager::SaveCondition(){
    if(!saveAppearance || !activity.dirty)return;
    const auto path=PlayerSettingsPath(true);
    if(metabolism.Save(path) && condition.Save(path))activity.dirty=false;
}

bool WindowManager::CheckMouthAccess(){
    if(astronaut.CanEat())return true;
    ShowStatusToast("Raise your visor with Alt+V or take off your suit first");
    return false;
}

void WindowManager::Consume(double calories,bool alcohol){
    if(!astronaut.CanEat() || unsigned(astronaut.style)>=2)return;
    if(!metabolism.Feed(calories))return;
    if(alcohol)condition.Drink();
    activity.dirty=true;
    FitAppearance();
}

bool WindowManager::Serve(float dt,bool allowed,glm::vec2 input){
    // Count one portion at the end of the animation. Dropping the serving,
    // losing access or cancelling the action early never credits a meal.
    const auto& service=cabin.amenities;
    if(allowed && service.Busy() && !service.Sleeping() && !CheckMouthAccess())allowed=false;
    if(allowed && service.Busy() && !service.Sleeping() && service.age+dt>=service.Duration()){
        if(unsigned(service.active)<LuxuryMesh::ServingCount)
            Consume(PickupMesh::calories[service.active],service.active==LuxuryMesh::Flute);
    }
    return cabin.amenities.Advance(dt,allowed,input);
}

float WindowManager::AthleticScale()const{
    if(unsigned(astronaut.style)>=2)return 1;
    const double load=std::max(0.f,astronaut.look.Unit(Appearance::Fat));
    return float(condition.SpeedScale()*metabolism.SpeedScale(load));
}

void WindowManager::RecordImpact(double speed,bool landing,bool alreadyDown){
    if(!SuitImpact::Hard(speed) || unsigned(astronaut.style)>=2 || condition.Dead())return;
    // A new ragdoll inherits the incoming velocity. Do not charge the
    // initial collision again as the torso and limbs settle on that surface.
    if(alreadyDown && activity.impactDelay>0)return;
    activity.impactDelay=.22f;
    using namespace CrewHealth;
    const auto severity=std::clamp(.12+(speed-SuitImpact::threshold)/18.,.12,1.);
    if(landing){
        const auto leading=astronaut.Gait().Boot(0).height<=astronaut.Gait().Boot(1).height?LeftLeg:RightLeg;
        condition.Hit(leading,Injury::Blunt,severity);
        condition.Hit(leading==LeftLeg?RightLeg:LeftLeg,Injury::Blunt,.54*severity);
        if(speed>34)condition.Hit(leading==LeftLeg?LeftFoot:RightFoot,Injury::Missing);
    }else{
        condition.Hit(Chest,Injury::Blunt,severity);
        condition.Hit(Abdomen,Injury::Blunt,severity*.65);
        if(severity>.6)condition.Hit(Head,Injury::Blunt,severity*.7);
    }
    activity.dirty=true;
}

void WindowManager::UpdateCondition(float dt){
    if(!(dt>0) || unsigned(astronaut.style)>=2)return;
    if(condition.Dead()){UpdateCollapse();return;}
    activity.impactDelay=std::max(0.f,activity.impactDelay-dt);
    const bool outside=astronaut.active && !eva.active && (inStarSystem?starSystem.IsLanded():landed);
    const bool swimming=outside && astronaut.SwimmingFully();
    const bool deck=pilot.Active() && cabin.walking && !cabin.downed && cabin.passenger<0 &&
        !cabin.amenities.Sleeping() && !cabin.Climbing() && !CabinEva();
    const bool boots=fallingSuit.Active() && !fallingSuit.downed && concourse.fixture<0 &&
        (concourse.Inside() || fallingSuit.boots.owner>=0);
    const auto* gait=deck?&cabin.suit:boots?&fallingSuit.boots.suit:
        astronaut.active && !astronaut.Carried() && !astronaut.Ragdoll()?&astronaut.Gait():nullptr;
    const double pace=gait && (!gait->Airborne() || swimming)?glm::length(gait->Velocity()):0;
    // A squat counts on the return from a full crouch, not for holding a key.
    if(!gait || gait->Airborne() || swimming)activity.low=false;
    else if(gait->StanceDrop()>.21f)activity.low=true;
    else if(activity.low && gait->StanceDrop()<.04f){
        activity.low=false;activity.workout=.85f;
    }
    const bool training=activity.workout>0;
    activity.workout=std::max(0.f,activity.workout-dt);
    const double exertion=training?1.:std::clamp(pace/(swimming?2.:4.3),0.,1.);
    const double load=std::max(0.f,astronaut.look.Unit(Appearance::Fat));
    metabolism.Advance(dt,pace*dt,pace>2.15,swimming,training,load);
    if(!outside)activity.ambientAge=0;
    else if((activity.ambientAge-=dt)<=0){
        activity.ambientAge=.5f;
        if(inStarSystem){
            const auto weather=starSystem.WeatherState(starSystem.LandingBody(),simulationTime);
            const glm::vec3 local(starSystem.LandingAnchor().direction);
            const auto conditions=PlanetWeather::Conditions(weather,local,astronaut.Height(),simulationTime);
            const auto* reading=weather.ObservationAt(local);
            activity.temperature=reading?reading->temperatureC:
                PlanetWeather::LocalTemperature(weather.climate,local,astronaut.Height(),simulationTime)-273.15f;
            activity.wind=weatherEnabled?glm::length(PlanetWeather::SurfaceWind(weather,local)):0.f;
            activity.wet=weatherEnabled && conditions.rain>.12f;
        }else{
            activity.temperature=(landedPlanet==0?PlanetWeather::Miller().temperature:landedPlanet==1?145.f:322.f)-273.15f;
            activity.wind=weatherEnabled?(landedPlanet==1?18.f:12.f):0.f;
            activity.wet=false;
        }
    }
    const bool space=fallingSuit.Active() && !concourse.Inside();
    const bool zeroG=space || (pilot.Active() && !pilot.grounded && !cabin.gravity && !cabin.ring.aboard);
    const bool medbay=concourse.Inside() && concourse.fixture>=0 &&
        HubRooms::fixtures[concourse.fixture].action==HubRooms::Action::Medical;
    const double oldCold=metabolism.Cold();
    metabolism.Exposure(dt,space?-80.:activity.temperature,space?0.:activity.wind,swimming || activity.wet,
        !(outside || space),!astronaut.look[Appearance::Mode],astronaut.look[Appearance::Fat]*.01,exertion);
    if(oldCold<.65 && metabolism.Cold()>=.65)ShowStatusToast("Cold exposure   Equip a space suit or find shelter");
    if(oldCold<.90 && metabolism.Cold()>=.90 && outside && !astronaut.Ragdoll() && !swimming && !RescueBusy()){
        astronaut.SetRagdoll(true);
        ShowStatusToast("Cold exhaustion   I to equip a suit   X to get up");
    }
    const bool exposed=OutsidePressure() && (!astronaut.Helmeted() || astronaut.visorRaised);
    if(exposed && condition.Hypoxia()==0)
        ShowStatusToast(astronaut.Helmeted()?"Pressure loss    Alt+V   Seal visor":"Pressure loss    I   Equip a sealed suit");
    condition.Exposure(dt,exposed);
    condition.Advance(dt,zeroG,medbay,exertion,metabolism.Fatigue());
    activity.dirty=true;
    UpdateCollapse();
    FitAppearance();
    if((activity.saveTime+=dt)>=45.f){SaveCondition();activity.saveTime=0;}
}
