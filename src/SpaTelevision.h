#pragma once
#include <memory>
#include <vector>

namespace Multiplayer {class Session;}

// The WebView and its COM objects live on a private STA. Only the local
// viewer's frame and explicit playback commands cross the thread boundary.
class SpaTelevision {
    struct Worker;
    std::shared_ptr<Worker> worker;
    std::vector<unsigned char> upload;
    unsigned texture=0,ship=~0u,generation=0;
    bool ready=false;
    double nextState=0;
public:
    SpaTelevision()=default;
    SpaTelevision(const SpaTelevision&)=delete;
    SpaTelevision& operator=(const SpaTelevision&)=delete;
    void Open(void* window,unsigned owner);
    bool Active()const{return bool(worker);}
    bool Tick(Multiplayer::Session& network,unsigned owner,bool screenVisible);
    unsigned Texture()const{return ready?texture:0;}
    void Release();
    ~SpaTelevision();
};
