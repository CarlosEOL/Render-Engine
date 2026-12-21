// Included by WindowManager.cpp. Project after the seat, chase boom and free look
// have been applied, using the final output viewport rather than the DLSS input.
void WindowManager::ToggleShipMarkers(){
    if(pilot.Active() && !cabin.walking)cabin.ConsoleSwitch(1);
    else if(AtStationHelm())stationGesture.Wrist();
    showShipMarkers=!showShipMarkers;
    engineMenu.Check(ShipMarkersCommand,showShipMarkers);
    ShowStatusToast(showShipMarkers?"Spacecraft markers on":"Spacecraft markers off");
    nextFlightStatus=glfwGetTime()+1.3;
}

bool WindowManager::InChaseView()const{
    return !shipFocus && (stationMode==StationMode::Chase ||
        (pilot.Active() && !cabin.walking && !cockpitView));
}

namespace {
std::string ShipRange(double metres){
    std::ostringstream value;
    if(metres<999.5)value<<std::lround(metres)<<" m";
    else if(metres<1.e9)
        value<<std::fixed<<std::setprecision(metres<10000?2:metres<100000?1:0)<<metres*.001<<" km";
    else value<<std::fixed<<std::setprecision(3)<<metres/Astronomy::metresPerAu<<" AU";
    return value.str();
}
}

void WindowManager::DrawShipMarkers(int width,int height){
#ifdef _WIN32
    const bool station=stationMode==StationMode::Chase;
    if(!inStarSystem && showBlackHole && blackHoleReady && blackHoleJourney.gridBlend<1){
        static constexpr const char* names[]={"Endurance","Ranger 1","Ranger 2"};
        for(unsigned i=station?1:0;i<missionOffsets.size();++i){
            if(missionOffsets[i]==glm::dvec3(0))continue;
            shipContacts.push_back({Multiplayer::MaxShips+i,names[i],
                missionOffsets[i]*Astronomy::metresPerAu,i?5.f:RingDrive::outerRadius});
        }
    }
    if(shipContacts.empty())return;
    const auto eye=inStarSystem?starSystem.camera:cameraPos;
    const auto own=station?blackHole.SpacecraftPosition():
        ShipCenter(pilot.body,simulationTime)+shipFrame*pilot.position/Astronomy::metresPerAu;
    const auto fromEye=(own-eye)*Astronomy::metresPerAu;
    const auto view=glm::lookAt(glm::dvec3(0),glm::dvec3(cameraFront),glm::dvec3(cameraUp));
    const double focal=.5*height/std::tan(.5*glm::radians(double(fieldOfView)));
    const int dpi=GetDpiForWindow(glfwGetWin32Window(window));
    const float scale=glm::clamp(dpi/96.f,1.f,2.f);
    const auto now=glfwGetTime();
    const auto bounds=glGetUniformLocation(overlayProgram,"bounds");
    glUniform1f(glGetUniformLocation(overlayProgram,"opacity"),1.f);
    const auto upload=[](unsigned& texture,int w,int h,const unsigned char* pixels){
        if(!texture)glGenTextures(1,&texture);
        glBindTexture(GL_TEXTURE_2D,texture);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    };
    const auto sprite=[&](unsigned texture,float x,float y,float w,float h){
        glUniform4f(bounds,2*x/width-1,1-2*y/height,w/width,h/height);
        glBindTexture(GL_TEXTURE_2D,texture);
        glDrawArrays(GL_TRIANGLES,0,6);
    };
    if(!markerDiamond){
        // A hollow diamond keeps small hulls visible against sky or terrain.
        std::array<unsigned char,32*32*4> pixels{};
        for(int y=0;y<32;++y)for(int x=0;x<32;++x){
            const float edge=std::abs(std::abs(x-15.5f)+std::abs(y-15.5f)-11);
            if(edge>4)continue;
            const bool ink=edge<=2;
            auto p=&pixels[(y*32+x)*4];
            p[0]=ink?102:4;p[1]=ink?249:14;p[2]=ink?234:23;p[3]=ink?255:196;
        }
        upload(markerDiamond,32,32,pixels.data());
        const unsigned char line[]={5,15,24,135,103,243,231,229,5,15,24,135};
        upload(markerStem,3,1,line);
    }
    // Reserve the approach cue first, then prioritize the nearer craft.
    auto range=[&](const ShipContact& c){
        const double centre=glm::distance(c.fromEye,fromEye);
        return c.slot==saturnTag?std::max(0.,centre-WormholePhysics::ThroatRadiusKm*1000.):centre;
    };
    std::sort(shipContacts.begin(),shipContacts.end(),[&](const auto& a,const auto& b){
        if((a.slot==saturnTag)!=(b.slot==saturnTag))return a.slot==saturnTag;
        return range(a)<range(b);
    });
    std::vector<glm::vec4> occupied;
    const float top=speedToastUntil>now?.10f*height:4.f;
    for(const auto& contact:shipContacts){
        if(HasPulseBank() && fighterView.visible && contact.slot==fighterView.track.id &&
           contact.slot<Multiplayer::MaxShips)continue;
        const auto point=view*glm::dvec4(contact.fromEye,0);
        const bool portal=contact.slot==saturnTag;
        const double magnification=focal/std::max(.01,-point.z);
        float x=float(.5*width+point.x*magnification),y=float(.5*height-point.y*magnification);
        const char* cue="";
        if(portal){
            // Pin offscreen bearings to the safe edge. Keep horizontal and
            // vertical signs in view space even when looking away from it.
            const auto halfX=std::max(1.,.5*width-22*scale);
            const auto halfY=std::max(1.,.5*height-top-22*scale);
            if(point.z>=0 || std::abs(x-.5*width)>halfX || std::abs(y-.5*height)>halfY){
                glm::dvec2 direction(point.x,-point.y);
                if(glm::length(direction)<glm::length(contact.fromEye)*1e-5)direction={0,1};
                direction/=std::max(std::abs(direction.x)/halfX,std::abs(direction.y)/halfY);
                x=float(.5*width+direction.x);
                y=float(.5*height+direction.y);
                cue=point.z>=0?"   Behind":std::abs(direction.x)>std::abs(direction.y)?
                    (direction.x>0?"   Right":"   Left"):(direction.y>0?"   Below":"   Above");
            }
        }else if(!(-point.z>.01 && x>=0 && x<width && y>=0 && y<height))continue;
        auto& tag=shipTags[contact.slot];
        if(tag.model!=contact.name || tag.dpi!=dpi || now>=tag.nextUpdate){
            const auto custom=session.ShipNickname(contact.slot);
            const auto label=(custom.empty()?contact.name:custom)+"   "+ShipRange(range(contact))+
                (portal?" to entry":"")+cue;
            if(tag.label!=label || tag.dpi!=dpi){
                std::vector<unsigned char> pixels;
                if(!BuildToastTexture(label,dpi,tag.width,tag.height,pixels,15))continue;
                upload(tag.texture,tag.width,tag.height,pixels.data());
                tag.label=label;tag.dpi=dpi;tag.model=contact.name;
            }
            tag.nextUpdate=now+.1;
        }
        const float size=18*scale;
        sprite(markerDiamond,x,y,size,size);
        const float w=float(tag.width),h=float(tag.height);
        if(width<w+8)continue;
        const float centre=glm::clamp(x,w*.5f+4,width-w*.5f-4);
        const float gap=glm::clamp(float(contact.radius*magnification),22*scale,.2f*height+22*scale);
        for(int attempt=0;attempt<6;++attempt){
            const float side=attempt%2?1.f:-1.f;
            const float cy=y+side*(gap+.5f*h+(attempt/2)*(h+4));
            if(cy-.5f*h<top || cy+.5f*h>height-4)continue;
            const glm::vec4 box(centre,cy,w*.5f,h*.5f);
            if(std::any_of(occupied.begin(),occupied.end(),[&](const auto& other){
                return std::abs(centre-other.x)<box.z+other.z+4 && std::abs(cy-other.y)<box.w+other.w+4;
            }))continue;
            occupied.push_back(box);
            const float a=y+side*size*.4f,b=cy-side*.5f*h;
            sprite(markerStem,glm::clamp(x,centre-w*.5f+6,centre+w*.5f-6),(a+b)*.5f,3*scale,std::abs(a-b));
            sprite(tag.texture,centre,cy,w,h);
            break;
        }
    }
#endif
}
