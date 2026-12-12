#pragma once
#include <array>
#include <cmath>
#include <glm/glm.hpp>

namespace CoastalRelief {
// Local coordinates are metres along the coast and inland. These are
// procedural cross sections for shorelines below the relief atlas resolution.
struct Site {
    const char *key,*name,*aliases;
    double latitude,longitude;
    float height,rise;
    bool northFacing;
    glm::dvec3 up,along,inland;

    Site(const char* id,const char* title,const char* tags,double lat,double lon,float top,float width,bool northShore=false)
        :key(id),name(title),aliases(tags),latitude(lat),longitude(lon),height(top),rise(width),northFacing(northShore){
        lat=glm::radians(lat); lon=glm::radians(lon);
        up={cos(lat)*cos(lon),sin(lat),-cos(lat)*sin(lon)};
        const glm::dvec3 east(-sin(lon),0,-cos(lon)),north=glm::cross(up,east);
        along=east;
        inland=northShore?-north:north;
    }
    glm::vec2 Project(glm::dvec3 delta)const {return {glm::dot(delta,along),glm::dot(delta,inland)};}
};
inline const std::array<Site,4> sites{{
    {"dover-coast","White Cliffs of Dover","England English cliffs Kent",51.13333,1.326,104,26},
    {"seven-sisters","Seven Sisters Cliffs","England English cliffs Sussex",50.73333,.17,79,24},
    {"faroe-coast","Faroe Islands Cliffs","Faroes sea cliffs Vagar",62.06667,-7.105,225,48},
    {"sf-coast","San Francisco Coast","California Pacific cliffs Sea Cliff Lands End",37.78732,-122.49653,46,38,true}
}};

inline const Site* Nearby(glm::dvec3 direction,double range){
    if(direction.y<.59 || direction.y>.90)return nullptr;
    for(const auto& site:sites){
        const auto delta=direction-site.up;
        if(glm::dot(delta,delta)<range*range/(6371008.4*6371008.4))return &site;
    }
    return nullptr;
}

// Keep in step with coastalProfile in the planet shader. The water mask
// crosses 0.5 at the foot of the cliff, then opens onto a submerged shelf.
inline glm::vec3 Sample(const Site& site,glm::vec2 p,glm::vec3 map){
    using std::sin;
    const float x=p.x*(.8f+.002f*site.height);
    const float d=p.y+32.f*sin(.012f*x)+11.f*sin((.022f+.00013f*site.height)*x)+3.f*sin(.119f*x);
    const float weight=(1.f-glm::smoothstep(1400.f,2650.f,std::abs(p.x)))*
        (1.f-glm::smoothstep(550.f,1450.f,d))*
        (1.f-glm::smoothstep(600.f,1750.f,-d));
    if(weight<=0)return map;
    const float crown=site.height*(1.f+.19f*sin(.009f*x)+.08f*sin(.027f*x)+.11f*sin(.015f*d));
    const float cut=2.5f*sin(.104f*x+.18f*d)+1.4f*sin(.25f*x-.34f*d);
    const float offset=d+23.f+6.f*sin(.032f*x);
    const float joint=sin(.111f*x+.013f*d);
    const float reef=6.f+5.f*sin(.057f*x)+2.f*sin(.217f*x+.17f*d)
        -std::sqrt(offset*offset+1.f)-10.f*joint*joint;
    const float shore=glm::max(d,reef);
    const float level=glm::max(crown*glm::smoothstep(0.f,site.rise+cut,d),1.35f*reef)
        -glm::clamp(-shore*.43f,0.f,70.f);
    const float sea=glm::clamp(.5f-shore/(shore<0.f?175.f:20.f),0.f,1.f);
    return glm::mix(map,glm::vec3(level,sea,0),weight);
}
}
