// Included from the Explorer render checks after starting the Solar System.
{
    const bool focused=isFocused,captured=mouseCaptured,packed=suitFlight;
    isFocused=false;
    const auto toggle=[&]{KeyCallback(window,GLFW_KEY_V,0,GLFW_PRESS,GLFW_MOD_CONTROL|GLFW_MOD_ALT);};
    starSystem.ClearSelection();
    const glm::dvec3 origin(0,0,-16777216.);
    starSystem.camera=origin;
    cameraFront={0,0,-1};cameraUp={0,1,0};
    HandleInterfaceCommand(AstronautCommand,0);
    if(!fallingSuit.FreeFlight() || fallingSuit.body!=Multiplayer::StellarBody ||
       !cabin.thirdPerson || starSystem.IsLanded() || !WorldClockLocked() ||
       glm::distance(starSystem.camera,origin)>1.e-8)fail();
    capture("deep-space-eva",false,[&]{RenderFrame(.016f);},true);
    if(!astronaut.HasModels() || glm::length(suitChase.lastRay)<4.f)fail();
    KeyCallback(window,GLFW_KEY_H,0,GLFW_PRESS,0);
    if(!vitalHud.open)fail();
    HandleInterfaceCommand(LeaveAstronautCommand,0);
    if(InPlayerMode() || inventoryOpen || vitalHud.open || mouseCaptured || suitFlight!=packed)fail();
    toggle();
    if(!fallingSuit.FreeFlight())fail();
    HandleInterfaceCommand(AstronautCommand,0);
    if(InPlayerMode())fail();
    starSystem.SelectPlanet(3);
    starSystem.camera=starSystem.Position(2,simulationTime)+glm::dvec3(0,0,Astronomy::earthRadiusAu);
    toggle();
    if(!astronaut.active || starSystem.LandingBody()!=2)fail();
    KeyCallback(window,GLFW_KEY_I,0,GLFW_PRESS,0);
    toggle();
    if(InPlayerMode() || inventoryOpen)fail();
    StartSolarSystem();
    isFocused=focused;
    if(captured!=mouseCaptured)SetMouseCaptured(captured);
}
