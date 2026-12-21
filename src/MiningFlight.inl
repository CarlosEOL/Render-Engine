// Included by WindowManager.cpp. Surveys, targeting and extraction stay in
// rotating body-frame metres. Only the final draw calls use the camera frame.
void WindowManager::SurveyRocks(){
    const auto report=[&](const std::string& message){
        ShowStatusToast(message);
        nextFlightStatus=glfwGetTime()+1.4;
    };
    if(!MineField::Capacity(shipVariant) || !pilot.Active() || replica || pilotPending || flight.Piloted() ||
       cabin.walking || !shipPowered || hullCondition.Broken()){
        report("Take flight control and power up a mining ship");
        return;
    }
    if(pilot.grounded || (pilot.body!=WormholeTransit::MouthBody && pilot.Altitude()<ExplorerFlight::terrainBand)){
        report("Climb to 30 km altitude to survey asteroids");
        return;
    }
    deposits.Survey(inStarSystem?activeSystemTarget:0,pilot.body,pilot.position,heading);
    unsigned nearby=0;
    for(const auto& rock:deposits.rocks)
        if(rock.remaining && glm::distance(pilot.position,rock.position)<=MineField::range+rock.radius)
            ++nearby;
    if(nearby)report(std::to_string(nearby)+" asteroids in reach   |   Aim and hold J or left mouse to extract");
    else report("No ore in reach   |   Fly clear of this cluster and survey again");
}

void WindowManager::Mine(float dt){
    mining=false;
    miningAim=-1;
    miningDepth=MineField::range;
    if(riding==Multiplayer::MaxShips && MarketLocked(activeShipSlot))return;
    if(!MineField::Capacity(shipVariant) || !pilot.Active() || replica || pilotPending || flight.Piloted() ||
       cabin.walking || !shipPowered || hullCondition.Broken() || pilot.grounded ||
       deposits.body!=pilot.body || deposits.system!=(inStarSystem?activeSystemTarget:0))return;
    if(session.Active())session.SyncSurvey(deposits);
    miningAim=deposits.Aim(pilot.position,heading[2],&miningDepth);
    if(miningAim<0 || !isFocused || shipFocus || EditingText() || mainMenu.Visible() ||
       engineMenu.Open() || leaveSeatStart>=0)return;
    const bool key=engineMenu.bindings.Get(window,GLFW_KEY_J)==GLFW_PRESS &&
        glfwGetKey(window,GLFW_KEY_LEFT_CONTROL)!=GLFW_PRESS &&
        glfwGetKey(window,GLFW_KEY_RIGHT_CONTROL)!=GLFW_PRESS;
    const bool click=mouseCaptured && glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_LEFT)==GLFW_PRESS;
    if(!key && !click)return;
    // Predict only beam contact. Both hold and rock balances come from the host.
    if(session.Active()){
        mining=dt>0 && minerals[0]+minerals[1]+minerals[2]<MineField::Capacity(shipVariant);
        return;
    }
    mining=deposits.Extract(miningAim,shipVariant,dt,minerals);
    if(!mining)return;
    const auto& rock=deposits.rocks[miningAim];
    if(!rock.remaining){
        ShowStatusToast(std::string(MineField::names[rock.material])+" depleted   |   Aim at another asteroid");
        nextFlightStatus=glfwGetTime()+1.2;
        miningAim=-1;
        mining=false;
    }else if(minerals[0]+minerals[1]+minerals[2]>=MineField::Capacity(shipVariant)){
        nextFlightStatus=0;
    }
}

void WindowManager::ShowRocks(glm::dvec3 eye){
    if((!inStarSystem && !showBlackHole) || blackHoleJourney.inside || interiorVehicle)return;
    const int here=inStarSystem?activeSystemTarget:0;
    const bool cluster=deposits.system==here && !deposits.rocks.empty() && ValidShipBody(deposits.body);
    if(cluster){
        const auto frame=ShipFrame(deposits.body,simulationTime);
        const auto camera=glm::transpose(frame)*(eye-ShipCenter(deposits.body,simulationTime))*Astronomy::metresPerAu;
        for(const auto& rock:deposits.rocks){
            const auto offset=rock.position-camera;
            if(!rock.remaining || glm::dot(offset,offset)>2500.*2500.)continue;
            astronaut.AddRock(rock.material,glm::vec3(frame*offset),glm::mat3(frame)*rock.axes,rock.radius);
        }
    }
    if(!MineField::Capacity(shipVariant) || !pilot.Active() || replica || pilotPending ||
       flight.Piloted() || PassengerWarping() ||
       cabin.walking || !shipPowered || hullCondition.Broken() || pilot.grounded ||
       !isFocused || shipFocus || EditingText() || mainMenu.Visible() || engineMenu.Open() ||
       leaveSeatStart>=0)return;
    const bool aimed=cluster && deposits.body==pilot.body &&
                     miningAim>=0 && miningAim<int(deposits.rocks.size());
    const auto origin=(ShipCenter(pilot.body,simulationTime)-eye)*Astronomy::metresPerAu+shipFrame*pilot.position;
    // Match the projected sight to the displaced rock surface. Parallax
    // between the bridge and the chase camera is significant at this scale.
    const auto end=origin+shipFrame*heading[2]*(aimed?miningDepth:MineField::range);
    const auto now=glfwGetTime();
    if(aimed && mining){
        // Keep the paired extraction streams lit while material flows.
        const float age=.02f+.012f*float(std::sin(now*27.));
        astronaut.ExtractBeam(glm::vec3(origin),shipAxes,glm::vec3(end),shipVariant,age);
    }
    const double along=glm::dot(end,glm::dvec3(cameraFront));
    if(along<.1)return;
    const auto right=glm::normalize(glm::cross(cameraFront,cameraUp));
    auto& ui=fighterView;
    ui.aim=glm::vec2(glm::dot(end,glm::dvec3(right)),glm::dot(end,glm::dvec3(glm::cross(right,cameraFront))))/
           (float(along)*std::tan(glm::radians(fieldOfView)*.5f));
    ui.targetHealth=aimed?1.f:-1.f;
    ui.confirmedUntil=aimed && mining?now+.05:0.;
    ui.visible=true;
}
