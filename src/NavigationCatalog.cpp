#include "NavigationCatalog.h"
#include "GalacticCore.h"
#include "CelestialPhenomena.h"
#include "StellarPhotometry.h"
#include "InterstellarWorlds.h"
#include "Astronomy.h"
#include "NearbyGalaxies.h"
#include "WormholePhysics.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string_view>
namespace {
using Kind=NavigationEntry::Kind;
std::string Normalize(std::string_view text){
    std::string out;
    for(unsigned char c:text)if(std::isalnum(c))out+=static_cast<char>(std::tolower(c));
    return out;
}
std::string Key(int id){return "system:"+std::to_string(id);}
NavigationEntry Galaxy(int index){NavigationEntry e;e.kind=Kind::Galaxy;e.system=index>=Universe::MainStreamGalaxies?10000+index:index;e.key="galaxy:"+std::to_string(index);e.parentKey="universe";e.name=index==0?"Milky Way":index>=Universe::MainStreamGalaxies?"Field galaxy "+std::to_string(index-Universe::MainStreamGalaxies+1):"Galaxy "+std::to_string(index);e.parent="Universe";e.type=index==0?"Barred spiral galaxy":"Procedural galaxy";e.anchorAu=Universe::GalaxyAt(index).centerAu;e.color={.7,.56,.37};return e;}
NavigationEntry NearbyGalaxy(int index){const auto& g=NearbyGalaxies::Catalog.at(index);NavigationEntry e;e.kind=Kind::Galaxy;e.system=NearbyGalaxies::firstId+index;e.key="nearby-galaxy:"+std::to_string(index);e.parentKey=index==5?"nearby-galaxy:0":"universe";e.name=g.name;e.parent=index==5?"Andromeda (M31)":"Universe";e.type=g.morphology==4?"Ring galaxy / Hubble observed image":g.morphology==5?"Compact elliptical companion galaxy":"Catalogued nearby galaxy / illustrative morphology";e.anchorAu=g.Center();e.diameterKm=g.Radius()*2*Astronomy::metresPerAu/1000;e.color={.65,.74,.9};return e;}
const StarSystem& CatalogueModel(int id,const std::string& name){
    if(id==-2)return StarSystem::SolarCatalogue();
    // Reuse one CPU model for successive results in the same search.
    // Callers copy their entries before requesting the next system.
    static thread_local auto model=std::make_unique<StarSystem>();
    if(GalacticCores::IsCore(id))model->LoadCore(id);
    else model->Generate(id,name);
    return *model;
}

NavigationEntry PlanetEntry(const NavigationEntry& root,const StarSystem& model,int i,double seconds){
    const auto& body=model.Planets()[i];
    NavigationEntry e;
    e.kind=Kind::Planet;e.wormhole=body.wormhole;e.system=root.system;e.body=i;
    e.key=root.key+"/"+std::to_string(i);
    e.parentKey=body.parent<0?root.key:root.key+"/"+std::to_string(body.parent);
    e.name=body.name;e.parent=body.parent<0?root.name:model.Planets()[body.parent].name;
    e.type=body.classification;e.anchorAu=root.anchorAu;e.localAu=model.Position(i,seconds);
    e.diameterKm=body.radiusEarth*6371.0084*2;e.temperature=body.temperature;
    e.color=body.color;e.massEarth=body.massEarth;
    return e;
}
}
NavigationEntry NavigationCatalog::UniverseRoot() const{NavigationEntry e;e.kind=Kind::Universe;e.key="universe";e.name="Universe";e.type="Catalogue root";return e;}
void NavigationCatalog::Initialize(const Universe::Catalog& source){
    catalog=&source;systems.clear();systems.reserve(Universe::LegacyStarCount+12);
    const auto add=[&](int id,const std::string& name,const glm::dvec3& position){
        NavigationEntry e;e.system=id;e.key=Key(id);e.name=name;e.anchorAu=position;
        if(GalacticCores::IsCore(id)){
            const auto core=GalacticCores::Get(id);e.kind=Kind::Core;e.type=core.classification;e.diameterKm=core.RadiusAu()*2*Astronomy::metresPerAu/1000;e.color={1,.72,.36};
            e.parentKey=id==GalacticCores::tonId?"universe":"galaxy:"+std::to_string(id-GalacticCores::firstId);e.parent=id==GalacticCores::tonId?"TON 618 host galaxy":id==GalacticCores::firstId?"Milky Way":"Galaxy "+std::to_string(id-GalacticCores::firstId);
        }else if(id==0){e.kind=Kind::Core;e.type="Fictional supermassive black hole";e.parentKey="universe";e.parent="Authored Interstellar system";e.diameterKm=2*Astronomy::gargantuaHorizonAu*Astronomy::metresPerAu/1000;e.color={1,.65,.22};}
        else{
            const auto star=id==-2?StarSystem::SolarCatalogue().Host():StarSystem::DescribeStar(id,name);
            e.type=star.classification;e.temperature=star.temperature;e.luminosity=star.luminositySolar;e.diameterKm=2*star.radiusSolar*Astronomy::solarRadiusAu*Astronomy::metresPerAu/1000;e.color=star.temperature>7500?glm::vec3(.55,.72,1):star.temperature<4500?glm::vec3(1,.45,.18):glm::vec3(1,.85,.50);
            const int galaxy=Universe::IsStar(id)?Universe::GalaxyForStar(Universe::StarIndex(id)):0;e.parentKey=id>=4 && id<=8?Key(0):"galaxy:"+std::to_string(galaxy);e.parent=id>=4 && id<=8?"Gargantua":galaxy==0?"Milky Way":"Galaxy "+std::to_string(galaxy);
        }
        systems.push_back(std::move(e));
    };
    add(-2,"Sun",glm::dvec3(0));add(0,"Gargantua",glm::dvec3(0));
    for(int id=4;id<=8;++id)add(id,id==InterstellarWorlds::neutronStarId?"Panurge":"Orbiting star "+std::to_string(id-3),glm::dvec3(0));
    for(int i=0;i<Universe::LegacyStarCount;++i)add(Universe::StarId(i),Universe::StarName(i),source.Positions()[i]);
    for(int i=0;i<GalacticCores::count;++i){const auto core=GalacticCores::Get(GalacticCores::firstId+i);add(core.id,core.name,core.position);}
    for(const auto& nebula:CelestialPhenomena::Nebulae()){NavigationEntry e;e.kind=Kind::Nebula;e.system=nebula.id;e.key="nebula:"+std::to_string(nebula.id);e.parentKey="galaxy:0";e.name=nebula.name;e.parent="Milky Way";e.type=nebula.classification;e.anchorAu=nebula.positionAu;e.diameterKm=nebula.radiusLy*2*Astronomy::auPerLightYear*Astronomy::metresPerAu/1000;e.color=nebula.color;systems.push_back(e);}
    searchNames.clear();
    searchNames.reserve(systems.size());
    for(const auto& entry:systems)searchNames.push_back(Normalize(entry.name));
}
NavigationEntry NavigationCatalog::System(int id,double seconds) const{
    const int index=Universe::StarIndex(id);
    if(index>=Universe::LegacyStarCount){
        NavigationEntry e;e.system=id;e.key=Key(id);e.name=Universe::StarName(index);e.anchorAu=catalog->Position(index);
        const auto star=StarSystem::DescribeStar(id,e.name);e.type=star.classification;e.temperature=star.temperature;e.luminosity=star.luminositySolar;
        e.diameterKm=2*star.radiusSolar*Astronomy::solarRadiusAu*Astronomy::metresPerAu/1000;
        const int galaxy=Universe::GalaxyForStar(index);
        const bool observed=galaxy>=4 && galaxy<Universe::MainStreamGalaxies;
        e.parentKey=observed?"nearby-galaxy:"+std::to_string(galaxy-4):"galaxy:"+std::to_string(galaxy);
        e.parent=observed?NearbyGalaxies::Catalog[galaxy-4].name:Galaxy(galaxy).name;
        e.color=star.temperature>7500?glm::vec3(.55,.72,1):star.temperature<4500?glm::vec3(1,.45,.18):glm::vec3(1,.85,.50);return e;
    }
    if(index>=0)return systems.at(7+index);
    for(const auto& system:systems)if(system.system==id){
        auto entry=system;
        if(id>=4 && id<=8)entry.anchorAu=InterstellarWorlds::Orientation()*OrbitalMechanics::PositionAtTimeDouble(InterstellarWorlds::CompanionOrbit(id-4),Astronomy::gargantuaGravityAu,seconds);
        return entry;
    }
    throw std::invalid_argument("Unknown navigation system");
}
std::vector<NavigationEntry> NavigationCatalog::Bodies(int id,double seconds){
    const auto root=System(id,seconds);
    if(id==0){
        std::vector<NavigationEntry> out;
        for(int i=0;i<3;++i){const auto& body=InterstellarWorlds::Get(i);NavigationEntry e;e.kind=Kind::Planet;e.system=0;e.body=i+1;e.key=Key(0)+"/"+std::to_string(e.body);e.parentKey=Key(0);e.name=body.name;e.parent="Gargantua";e.type=body.classification;e.localAu=InterstellarWorlds::Orientation()*OrbitalMechanics::PositionAtTimeDouble(body.orbit,Astronomy::gargantuaGravityAu,seconds);e.diameterKm=body.radiusEarth*6371.0084*2;e.color=body.color;out.push_back(e);}
        NavigationEntry craft;craft.kind=Kind::Craft;craft.system=0;craft.body=9;craft.key="endurance";craft.parentKey=Key(0);craft.name="Endurance";craft.parent="Gargantua";craft.type="Spacecraft / finite-fuel gravity assist";craft.diameterKm=.05;craft.color={.65,.75,.8};out.push_back(craft);
        for(int i=0;i<2;++i){auto ranger=craft;ranger.body=10+i;ranger.key="ranger:"+std::to_string(i);ranger.parentKey=craft.key;ranger.parent="Endurance";ranger.name="Ranger "+std::to_string(i+1);ranger.type="Detachable spacecraft";ranger.diameterKm=.015;out.push_back(ranger);}
        NavigationEntry mouth;mouth.kind=Kind::Planet;mouth.system=0;mouth.body=12;mouth.wormhole=true;
        mouth.key=Key(0)+"/12";mouth.parentKey=Key(0);mouth.name="Gargantua Wormhole";mouth.parent="Gargantua";
        mouth.type="Traversable Kerr-like wormhole / connected to Saturn";mouth.localAu=WormholePhysics::GargantuaPosition(seconds);
        mouth.diameterKm=2*WormholePhysics::ThroatRadiusKm;mouth.color={.32f,.72f,.9f};out.push_back(mouth);
        return out;
    }
    if(GalacticCores::IsCore(id) || CelestialPhenomena::IsNebula(id))return {};
    // Only instantiate a queried system; inactive systems never integrate orbits.
    const auto& model=CatalogueModel(id,root.name);
    const auto& planets=model.Planets();
    std::vector<NavigationEntry> out;
    out.reserve(planets.size()+(id==-2?EarthWonders::destinationCount+16:0));
    std::vector<int> children(planets.size());
    for(const auto& body:planets)if(body.parent>=0)++children[body.parent];
    for(int i=0;i<static_cast<int>(planets.size());++i){
        const auto& body=planets[i];
        out.push_back(PlanetEntry(root,model,i,seconds));
        out.back().satelliteCount=children[i];
        if(body.earthPoles){
            const auto e=out.back();
            const auto frame=model.WeatherFrame(i,seconds);
            for(int pole:{-1,1}){
                NavigationEntry region;
                region.kind=Kind::SurfaceRegion;region.system=id;region.body=i;
                region.key=e.key+(pole<0?"/antarctica":"/arctic");
                region.parentKey=e.key;region.parent=body.name;
                region.name=pole<0?"Antarctica":"Arctic";
                region.type=pole<0?"Ice-covered continent / South Pole":"Seasonal sea ice / North Pole";
                region.surfaceNormal=glm::dvec3(0,pole,0);
                region.anchorAu=e.anchorAu;
                region.localAu=e.localAu+frame*region.surfaceNormal*(body.radiusEarth*Astronomy::earthRadiusAu);
                region.color={.69f,.84f,.96f};
                out.push_back(std::move(region));
            }
            struct Landmark {const char* key;const char* name;double latitude,longitude;NavigationEntry::SurfaceView view;};
            const Landmark landmarks[]={
                {"everest","Mount Everest",27.9881,86.9253,NavigationEntry::SurfaceView::Terrain},
                {"black-hills","Black Hills",43.866,-103.532,NavigationEntry::SurfaceView::Terrain},
                {"mariana-trench","Mariana Trench",11.3693,142.5889,NavigationEntry::SurfaceView::Seafloor},
                {"puerto-rico-trench","Puerto Rico Trench",19.70,-67.30,NavigationEntry::SurfaceView::Seafloor},
                {"tonga-trench","Tonga Trench",-23.255,-174.726,NavigationEntry::SurfaceView::Seafloor}
            };
            for(const auto& site:landmarks){
                NavigationEntry region;
                region.kind=Kind::SurfaceRegion;region.system=id;region.body=i;
                region.key=e.key+"/"+site.key;region.parentKey=e.key;region.parent=body.name;
                region.name=site.name;region.surfaceView=site.view;
                region.type=site.view==NavigationEntry::SurfaceView::Seafloor?"Ocean trench / seafloor":"Earth terrain";
                const double lat=glm::radians(site.latitude),lon=glm::radians(site.longitude);
                region.surfaceNormal={std::cos(lat)*std::cos(lon),std::sin(lat),-std::cos(lat)*std::sin(lon)};
                region.anchorAu=e.anchorAu;
                region.localAu=e.localAu+frame*region.surfaceNormal*(body.radiusEarth*Astronomy::earthRadiusAu);
                region.color=site.view==NavigationEntry::SurfaceView::Seafloor?glm::vec3(.18,.65,.82):glm::vec3(.85,.81,.66);
                out.push_back(std::move(region));
            }
            for(unsigned wonder=0;wonder<EarthWonders::destinationCount;++wonder){
                const auto& site=EarthWonders::Destination(wonder);
                NavigationEntry region;
                region.kind=Kind::SurfaceRegion;region.system=id;region.body=i;region.earthWonder=static_cast<int>(wonder);
                region.key=e.key+"/"+site.key;region.parentKey=e.key;region.parent=body.name;
                region.name=site.name;region.type=site.description;region.surfaceNormal=site.Direction();
                if(EarthWonders::IsLandmark(wonder))
                    region.type=std::string(site.aliases)+" / procedural landmark";
                region.surfaceView=site.submerged?NavigationEntry::SurfaceView::Seafloor:NavigationEntry::SurfaceView::Terrain;
                region.anchorAu=e.anchorAu;
                region.localAu=e.localAu+frame*region.surfaceNormal*(body.radiusEarth*Astronomy::earthRadiusAu);
                region.color=site.submerged?glm::vec3(.16f,.72f,.68f):glm::vec3(.86f,.73f,.46f);
                out.push_back(std::move(region));
            }
            const auto cityView=[&](const char* key,const char* name,double latitude,double longitude,
                                    glm::vec4 view,const char* type="Earth / City"){
                const double lat=glm::radians(latitude),lon=glm::radians(longitude);
                NavigationEntry region;
                region.kind=Kind::SurfaceRegion;region.system=id;region.body=i;region.city=true;
                region.key=e.key+"/"+key;region.parentKey=e.key;region.parent=body.name;
                region.name=name;region.type=type;region.cityView=view;
                region.surfaceNormal={std::cos(lat)*std::cos(lon),std::sin(lat),-std::cos(lat)*std::sin(lon)};
                region.anchorAu=e.anchorAu;
                region.localAu=e.localAu+frame*region.surfaceNormal*(body.radiusEarth*Astronomy::earthRadiusAu);
                region.color={.70f,.82f,.96f};
                out.push_back(std::move(region));
            };
            if(NewYorkCity::HasCity()){
                const glm::vec4 skyline(575,490,670,108),borough(350,255,380,32);
                cityView("nyc","New York City",40.7529,-73.9851,skyline);
                cityView("manhattan","Manhattan",40.7604,-73.9782,skyline);
                cityView("bronx","The Bronx",40.8448,-73.8648,borough);
                cityView("brooklyn","Brooklyn",40.6929,-73.9918,borough);
                cityView("queens","Queens",40.7447,-73.9572,borough);
                cityView("staten-island","Staten Island",40.6434,-74.0769,borough);
            }
            cityView("sf","San Francisco",37.7910,-122.3980,{1460,425,570,115});
            const char* sf="San Francisco / Landmark";
            cityView("golden-gate-bridge","Golden Gate Bridge",37.81973,-122.47850,{1470,320,780,91},sf);
            cityView("bay-bridge","Bay Bridge",37.7981875,-122.3778508,{680,355,1710,91},sf);
            cityView("ferry-building","Ferry Building",37.79543,-122.39356,{285,103,-145,28},sf);
            cityView("twin-peaks","Twin Peaks",37.75444,-122.44639,{-580,225,510,6},sf);
            cityView("coit-tower","Coit Tower",37.80262,-122.40581,{190,112,-177,32},sf);
            cityView("salesforce-tower","Salesforce Tower",37.7899,-122.3969,{425,355,303,155},sf);
            cityView("transamerica-pyramid","Transamerica Pyramid",37.7952,-122.4028,{230,239,-285,115},sf);
            cityView("sf-city-hall","San Francisco City Hall",37.77926,-122.41927,{255,109,58,44},sf);
        }
    }
    return out;
}
static bool VisibleSystem(int id,bool generatedHidden){
    if(!generatedHidden)return true;
    const bool generatedCore=id>GalacticCores::firstId && id<GalacticCores::tonId;
    return !Universe::IsStar(id) && !generatedCore;
}
bool NavigationCatalog::SystemVisible(int id) const{
    return VisibleSystem(id,catalog && catalog->GeneratedHidden());
}
bool NavigationCatalog::Visible(const NavigationEntry& entry) const{
    // Galaxy navigation IDs overlap legacy star IDs. Classify by kind first.
    if(entry.kind==Kind::Galaxy)
        return !catalog->GeneratedHidden() || entry.system==0 || NearbyGalaxies::IsCatalogued(entry.system);
    return SystemVisible(entry.system);
}
std::vector<NavigationEntry> NavigationCatalog::Find(const std::string& query,double seconds){
    auto q=Normalize(query);
    if(q=="artic")q="arctic";
    std::vector<NavigationEntry> result;
    const auto matches=[&](const NavigationEntry& entry,const std::string* normalizedName=nullptr){
        if(q=="sf")return entry.city && entry.name=="San Francisco";
        if(entry.city && q=="nyc")return entry.name=="New York City";
        if(entry.earthWonder>=0){
            const auto index=static_cast<unsigned>(entry.earthWonder);
            const auto& site=EarthWonders::Destination(index);
            const bool landmark=EarthWonders::IsLandmark(index);
            if(index>=EarthWonders::firstCircuit && (q=="f1" || q=="racing" || q=="race" || q=="grandprix" || q=="formula1" || q=="track" || q=="racetrack" || q=="racetracks" || q=="circuits" || q=="circuit"))return true;
            if(index>=EarthWonders::firstCoast && index<EarthWonders::firstCircuit && (q=="coast" || q=="coastlines" || q=="cliffs"))return true;
            if((landmark && (q=="landmarks" || q=="worldlandmarks" || q=="earthlandmarks")) ||
               (index<EarthWonders::sites.size() && (q=="wonders" || q=="wondersoftheworld")) ||
               Normalize(site.aliases).find(q)!=std::string::npos)return true;
        }
        return q.empty() || (normalizedName?normalizedName->find(q):Normalize(entry.name).find(q))!=std::string::npos ||
            (entry.system==-2 && entry.kind==Kind::Star && q=="solarsystem") ||
            (entry.kind==Kind::Core && q=="blackhole") || (entry.name=="Sagittarius A*" && q=="sgra");
    };
    const std::string prefix="proceduralstar";
    const std::string seedPrefix="seedstar";
    const bool generated=!catalog->GeneratedHidden();
    if(generated && q.rfind(seedPrefix,0)==0){
        try{size_t used=0;const auto serial=std::stoll(q.substr(seedPrefix.size()),&used);
            if(used>0 && serial>=Universe::StreamFirstId && serial<Universe::StreamFirstId+Universe::StreamCount){
                const int index=Universe::StarIndex(static_cast<int>(serial));
                if(Universe::StreamExists(index)){auto e=System(static_cast<int>(serial),seconds);if(matches(e))result.push_back(e);for(auto body:Bodies(e.system,seconds))if(matches(body))result.push_back(std::move(body));}
            }
        }catch(const std::exception&){}
    }
    if(generated && q.rfind(prefix,0)==0){
        const auto start=prefix.size();size_t end=start;while(end<q.size() && std::isdigit(static_cast<unsigned char>(q[end])))++end;
        if(end>start){
            try{const auto serial=std::stoll(q.substr(start,end-start));
                if(serial>0 && serial<=Universe::StarCount-Universe::LegacyStarCount){const int id=Universe::StarId(Universe::LegacyStarCount+static_cast<int>(serial)-1);auto e=System(id,seconds);if(matches(e))result.push_back(e);for(auto body:Bodies(id,seconds))if(matches(body))result.push_back(std::move(body));}
            }catch(const std::exception&){} // Invalid/overflowing names simply have no result.
        }else if(q==prefix){for(int i=0;i<1000;++i)result.push_back(System(Universe::StarId(Universe::LegacyStarCount+i),seconds));}
    }
    if(generated && (q.empty() || q==seedPrefix))for(const auto& star:catalog->StreamStars()){auto e=System(Universe::StarId(star.index),seconds);if(matches(e))result.push_back(std::move(e));if(result.size()>=1000)break;}
    for(int i=0;i<(generated?4:1);++i){auto galaxy=Galaxy(i);if(matches(galaxy))result.push_back(galaxy);}
    if(generated)for(int i=Universe::MainStreamGalaxies;i<Universe::StreamGalaxyCount;++i){auto galaxy=Galaxy(i);if(matches(galaxy))result.push_back(galaxy);}
    for(int i=0;i<static_cast<int>(NearbyGalaxies::Catalog.size());++i){auto galaxy=NearbyGalaxy(i);if(matches(galaxy) || Normalize(NearbyGalaxies::Catalog[i].aliases).find(q)!=std::string::npos)result.push_back(galaxy);}
    // Rank indices first. A broad search can match all 16,000 stars, but
    // only the first page can survive the final merge with body results.
    constexpr size_t limit=1000;
    const bool barycentres=q.find("barycentre")!=std::string::npos;
    std::vector<size_t> hits;
    for(size_t i=0;i<systems.size();++i){
        const auto& system=systems[i];
        if(!VisibleSystem(system.system,!generated))continue;
        const auto& name=searchNames[i];
        if(matches(system,&name))hits.push_back(i);
        if(system.system==0 || system.system==-2 || (!q.empty() && q.find(name)!=std::string::npos))
            for(const auto& entry:Bodies(system.system,seconds)){
                if(matches(entry))result.push_back(entry);
                if(barycentres && entry.satelliteCount>0)
                    for(const auto& centre:Children(entry,seconds))if(centre.kind==Kind::Barycentre && matches(centre))result.push_back(centre);
            }
    }
    if(hits.size()>limit){
        std::partial_sort(hits.begin(),hits.begin()+limit,hits.end(),[&](size_t a,size_t b){
            const bool exactA=!q.empty() && searchNames[a]==q,exactB=!q.empty() && searchNames[b]==q;
            if(exactA!=exactB)return exactA;
            if(systems[a].name!=systems[b].name)return systems[a].name<systems[b].name;
            return a<b;
        });
        hits.resize(limit);
    }
    result.reserve(result.size()+hits.size());
    for(const auto i:hits){
        const auto& system=systems[i];
        if(system.system>=4 && system.system<=8)result.push_back(System(system.system,seconds));
        else result.push_back(system);
    }
    // Every representative small body has a stable, searchable identity.
    if(q.find("asteroid")!=std::string::npos || q.find("kuiper")!=std::string::npos){
        NavigationEntry group;group.system=-2;group.kind=Kind::Group;group.key="small-bodies";group.name="Solar small bodies";
        for(auto& entry:Children(group,seconds))if(matches(entry))result.push_back(std::move(entry));
    }
    // Preserve alphabetical order within the exact and partial matches.
    std::stable_sort(result.begin(),result.end(),[](const auto& a,const auto& b){return a.name<b.name;});
    if(!q.empty())std::stable_partition(result.begin(),result.end(),[&](const auto& entry){return Normalize(entry.name)==q;});
    if(result.size()>limit)result.resize(limit);
    return result;
}
std::vector<NavigationEntry> NavigationCatalog::Nearby(const glm::dvec3& anchor,const glm::dvec3& local,double radiusLy,double seconds){
    return PrepareNearby(anchor,local,radiusLy,seconds)();
}
NavigationCatalog::NearbyTask NavigationCatalog::PrepareNearby(glm::dvec3 anchor,glm::dvec3 local,double radiusLy,double seconds)const{
    if(!std::isfinite(radiusLy) || radiusLy<=0 || radiusLy>1e12)throw std::invalid_argument("Enter a radius greater than zero, up to 1e12 light-years.");
    // Freeze camera, time and filter on the UI thread. The worker shares only
    // immutable positions, the spatial index and initialized system metadata.
    return [this,anchor,local,seconds,radius=radiusLy*Astronomy::auPerLightYear,hidden=catalog->GeneratedHidden()]{
        // Rank lightweight candidates before copying strings or generating star metadata.
        struct Candidate {double distance;int id;};
        constexpr size_t limit=1000;
        std::vector<Candidate> candidates;
        const double radiusSquared=radius*radius;
        for(const auto& system:systems){
            if(system.kind==Kind::Nebula || !VisibleSystem(system.system,hidden))continue;
            if(system.system>=4 && system.system<=8){
                const auto distance=System(system.system,seconds).Distance(anchor,local);
                if(distance<=radius)candidates.push_back({distance,system.system});
                continue;
            }
            const auto delta=(system.anchorAu-anchor)+(system.localAu-local);
            const double d2=glm::dot(delta,delta);
            if(d2<=radiusSquared)candidates.push_back({std::sqrt(d2),system.system});
        }
        if(!hidden){
            Universe::Catalog stream;
            stream.UpdateStream(anchor+local,7);
            for(int id:catalog->ClosestInStream(anchor+local,radius,limit,stream.StreamStars())){
                const auto index=Universe::StarIndex(id);
                if(index<Universe::LegacyStarCount)continue;
                candidates.push_back({glm::length((catalog->Position(index)-anchor)-local),id});
            }
        }
        const auto count=std::min(limit,candidates.size());
        std::partial_sort(candidates.begin(),candidates.begin()+count,candidates.end(),[](const Candidate& a,const Candidate& b){
            return a.distance!=b.distance?a.distance<b.distance:a.id<b.id;
        });
        std::vector<NavigationEntry> result;
        result.reserve(count);
        for(size_t i=0;i<count;++i){
            result.push_back(System(candidates[i].id,seconds));
            result.back().distanceAu=candidates[i].distance;
        }
        for(auto& entry:result)if(entry.kind==Kind::Star){
            const auto& model=CatalogueModel(entry.system,entry.name);
            entry.planetCount=static_cast<int>(model.Planets().size());
        }
        return result;
    };
}
std::vector<NavigationEntry> NavigationCatalog::Children(const NavigationEntry& parent,double seconds){
    std::vector<NavigationEntry> result;
    if(parent.kind==Kind::Universe){
        result.push_back(Galaxy(0));
        if(!catalog->GeneratedHidden())for(int i=1;i<4;++i)result.push_back(Galaxy(i));
        for(int i=0;i<static_cast<int>(NearbyGalaxies::Catalog.size());++i){auto e=NearbyGalaxy(i);if(e.parentKey=="universe")result.push_back(e);}
        if(!catalog->GeneratedHidden())for(int i=Universe::MainStreamGalaxies;i<Universe::StreamGalaxyCount;++i)result.push_back(Galaxy(i));
        result.push_back(System(0));result.push_back(System(GalacticCores::tonId));return result;
    }
    if(parent.kind==Kind::Galaxy){
        if(!Visible(parent))return result;
        for(const auto& e:systems)if(e.parentKey==parent.key && Visible(e))result.push_back(e);
        for(int i=0;i<static_cast<int>(NearbyGalaxies::Catalog.size());++i){auto e=NearbyGalaxy(i);if(e.parentKey==parent.key)result.push_back(e);}
        if(!catalog->GeneratedHidden())for(const auto& star:catalog->StreamStars()){auto e=System(Universe::StarId(star.index),seconds);if(e.parentKey==parent.key)result.push_back(std::move(e));if(result.size()>=500)break;}
        if(result.size()>500)result.resize(500);return result;
    }
    if(parent.kind==Kind::Group){
        StarSystem solar;solar.LoadSolarSystem();int i=0;for(const auto& orbit:solar.AsteroidOrbits()){
            NavigationEntry e;e.kind=Kind::Asteroid;e.system=-2;e.body=i++;e.key="asteroid:"+std::to_string(e.body);e.parentKey="small-bodies";std::ostringstream name;name<<"Solar asteroid "<<std::setfill('0')<<std::setw(4)<<e.body+1;e.name=name.str();e.parent="Sun";e.type="Representative belt / Kuiper object";const auto p=OrbitalMechanics::PositionAtTimeDouble(orbit,Astronomy::solarGravityAu,seconds);e.localAu={p.x,p.z,-p.y};e.color={.4,.35,.3};result.push_back(e);
        }return result;
    }
    if(parent.kind==Kind::Star || parent.kind==Kind::Core || parent.kind==Kind::Planet || parent.kind==Kind::Craft || parent.kind==Kind::Barycentre){
        const auto root=System(parent.system,seconds);const auto bodies=Bodies(parent.system,seconds);
        if(parent.kind==Kind::Star || parent.kind==Kind::Core){result.push_back(root);for(const auto& e:bodies)if(e.parentKey==root.key)result.push_back(e);if(parent.system==0)for(int i=4;i<=8;++i)result.push_back(System(i,seconds));}
        else {
            const std::string scope=parent.kind==Kind::Barycentre?parent.parentKey:parent.key;
            NavigationEntry body=parent;if(parent.kind==Kind::Barycentre){for(const auto& e:bodies)if(e.key==scope)body=e;}
            result.push_back(body);double mass=body.massEarth;glm::dvec3 weighted=body.localAu*mass;
            bool satellites=false;
            for(const auto& e:bodies)if(e.parentKey==scope){
                result.push_back(e);
                if(e.kind==Kind::Planet){satellites=true;mass+=e.massEarth;weighted+=e.localAu*e.massEarth;}
            }
            if(satellites && mass>0){NavigationEntry centre=body;centre.kind=Kind::Barycentre;centre.key="bary:"+scope;centre.parentKey=scope;centre.name=body.name+" satellite barycentre";centre.type="Mass-weighted system centre";centre.localAu=weighted/mass;centre.diameterKm=0;centre.temperature=0;centre.satelliteCount=0;result.insert(result.begin(),centre);}
        }
        if(parent.system==-2 && parent.kind==Kind::Star){NavigationEntry group;group.system=-2;group.kind=Kind::Group;group.key="small-bodies";group.parentKey=Key(-2);group.name="Asteroid / Kuiper belt";group.parent="Sun";group.type="4096 representative small bodies";result.push_back(group);}
    }
    return result;
}
NavigationEntry NavigationCatalog::Object(int system,int body,double seconds){
    if(body<0 || (system==0 && body==0))return System(system,seconds);
    // A cockpit selection only needs one orbit. Avoid enumerating every
    // surface site and calculating its world coordinates for a single body.
    if(system!=0 && !GalacticCores::IsCore(system) && !CelestialPhenomena::IsNebula(system)){
        const auto root=System(system,seconds);
        const auto& model=CatalogueModel(system,root.name);
        const auto& planets=model.Planets();
        if(body>=int(planets.size()))return root;
        auto entry=PlanetEntry(root,model,body,seconds);
        for(const auto& p:planets)if(p.parent==body)++entry.satelliteCount;
        return entry;
    }
    for(const auto& entry:Bodies(system,seconds))if(entry.body==body)return entry;
    return System(system,seconds);
}
NavigationEntry NavigationCatalog::Parent(const NavigationEntry& entry,double seconds){
    if(entry.parentKey=="universe" || entry.kind==Kind::Universe)return UniverseRoot();
    if(entry.parentKey.rfind("galaxy:",0)==0){
        auto galaxy=Galaxy(std::stoi(entry.parentKey.substr(7)));
        return Visible(galaxy)?galaxy:UniverseRoot();
    }
    if(entry.parentKey.rfind("nearby-galaxy:",0)==0)return NearbyGalaxy(std::stoi(entry.parentKey.substr(14)));
    if(entry.parentKey=="small-bodies"){NavigationEntry e;e.kind=Kind::Group;e.system=-2;e.key="small-bodies";e.parentKey=Key(-2);e.name="Asteroid / Kuiper belt";return e;}
    for(const auto& e:systems)if(e.key==entry.parentKey)return System(e.system,seconds);
    for(const auto& e:Bodies(entry.system,seconds))if(e.key==entry.parentKey)return e;
    return System(entry.system);
}
