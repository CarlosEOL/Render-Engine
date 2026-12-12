#include "EarthWonders.h"
#include "NewYorkCity.h"
#include <cmath>

void Require(bool,const char*);

// No renderer, GPU context or previous visibility update: all geometry has
// to come from the suit's contact preparation pass.
void CheckCityCollision(){
    using City=NewYorkCity::City;
    using Shape=SurfaceCollision::Shape;
    constexpr double radius=6371000.;
    const auto position=[](City city,double x,double z,double elevation){
        return NewYorkCity::Frame(city)*glm::dvec3(x,std::sqrt(radius*radius-x*x-z*z)+elevation,z);
    };
    NewYorkCity::Renderer sf(City::SanFrancisco),nyc;
    const auto gate=position(City::SanFrancisco,-5191.21,-4986.51,75.88);
    sf.PrepareContacts(glm::normalize(gate),radius);
    SurfaceCollision deck(gate,{},Shape::Standing);
    sf.WallContacts(deck,radius);
    Require(std::abs(deck.Floor({},-100.)+.88)<.05,"Golden Gate deck supports boots at midspan");
    const auto side=NewYorkCity::Frame(City::SanFrancisco)*glm::normalize(glm::dvec3(1,0,-.109));
    SurfaceCollision rail(gate+8.*side,3.*side,Shape::Standing);
    sf.WallContacts(rail,radius);
    const auto travel=glm::dot(rail.SlideMetres(),side);
    Require(travel>1. && travel<1.2,"Golden Gate railing stops a moving suit");
    SurfaceCollision below(gate-10.*deck.up,3.*side,Shape::Standing);
    sf.WallContacts(below,radius);
    Require(below.Floor({},-100.)==-100. && glm::length(below.SlideMetres())>2.99,
            "Golden Gate midspan remains open below the deck");

    const auto roof=[](NewYorkCity::Renderer& renderer,glm::dvec3 waist){
        renderer.PrepareContacts(glm::normalize(waist),radius);
        SurfaceCollision contacts(waist,{},Shape::Standing);
        renderer.WallContacts(contacts,radius);
        return contacts.Floor({},-100.);
    };
    // Centres of four-sided survey polygons from the two shipped archives.
    Require(std::abs(roof(sf,position(City::SanFrancisco,-2924.59375,2195.46875,553.+.88))+.88)<.02,
            "SF rooftop after moving between contact tiles");
    Require(std::abs(roof(nyc,position(City::NewYork,2312.21875,-4467.4375,445.32+.88))+.88)<.02,
            "NYC rooftop before first frame");

    EarthWonders::Renderer wonders;
    const auto& temple=EarthWonders::sites[1]; // El Castillo, between the central stairs and the corner.
    const auto frame=temple.Frame();
    wonders.PrepareContacts(frame[1],radius);
    SurfaceCollision wall(frame*glm::dvec3(29,radius+temple.Elevation()+.88,10),-3.*frame[0],Shape::Standing);
    wonders.WallContacts(wall,radius,false);
    const double distance=glm::length(wall.SlideMetres());
    Require(distance>1. && distance<1.8,"El Castillo lower terrace blocks an approaching suit");
}
