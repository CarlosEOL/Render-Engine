glm::mat4 WindowManager::EquipmentGrip(Multiplayer::Pose* crew){
    auto& item=surfaceVehicles[cargoSlot];
    item.propMotion=0;
    if(item.model!=propActionModel)propActionModel=-1;
    if(SharedProp::IsId(item.model))return astronaut.HoldShared(item.model,crew);

    item.model=PickupMesh::ForSize(item.model,AstronautMesh::Scale(astronaut.style)<1.f);
    float phase=0;
    if(item.model==propActionModel){
        const auto kind=PickupMesh::Kind(item.model-PickupMesh::first);
        phase=float(glfwGetTime()-propActionStart)/PickupMesh::Handling::Duration(kind);
        if(phase>=1.f)propActionModel=-1;
    }
    if(PickupMesh::Wardrobe::Supports(item.model))
        item.propMotion=PickupMesh::Handling::ShellMotion(phase);
    const bool weight=pilot.Active()?cabin.gravity:concourse.Inside();
    return astronaut.HoldPickup(item.model,cameraFront,cameraUp,item.modMask,phase,crew,weight?9.81f:0.f);
}

void WindowManager::UpdateEquipmentGrip(){
    auto& item=surfaceVehicles[cargoSlot];
    const auto grip=EquipmentGrip(&localPlayer);
    const bool aboard=pilot.Active();
    item.system=inStarSystem?activeSystemTarget:0;
    item.body=aboard?pilot.body:fallingSuit.body;
    item.seed=inStarSystem && item.body>=0 && item.body<int(starSystem.Planets().size())?
        starSystem.Planets()[item.body].seed:0;

    // A ship tracks the hull origin, whereas an exterior suit already tracks
    // the pelvis. Keep both transforms in metres without a round trip via AU.
    const auto inverse=glm::transpose(ShipFrame(item.body,simulationTime));
    glm::dvec3 offset(grip[3]);
    if(aboard)offset+=glm::dvec3(localPlayer.axes*localPlayer.crew);
    item.position=(aboard?pilot.position:fallingSuit.position)+inverse*offset;
    item.axes=inverse*glm::dmat3(grip);

    // The offline crew renderer needs a valid wearer for gloves and pairs.
    localPlayer.prop=item.Snapshot();
    localPlayer.prop.driver=session.Active()?session.Self():0;
    localPlayer.prop.wornMods=astronaut.wornMods;
    localPlayer.propMotion=std::uint8_t(255.f*item.propMotion+.5f);
}
