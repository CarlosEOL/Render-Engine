#pragma once
#include "FleetVariants.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <vector>

// IDs remain stable when the optional training ship is absent or the list is filtered.
struct SpawnCatalog {
    static constexpr int Carrier=-5, Practice=-4, Fighter=-3, Ship=-2, None=-1;
    static constexpr int Aurelia=Carrier-1, Nocturne=Carrier-2, Prospector=Carrier-3, Borealis=Carrier-4;
    static constexpr int BabyBoy=Borealis-1, BabyGirl=Borealis-2;
    static constexpr int Ranger=BabyGirl-1, Endurance=BabyGirl-2;
    static constexpr int Meridian=Endurance-1, Vespera=Endurance-2;
    static constexpr int StationHub=Vespera-1, StationHabitat=Vespera-2, StationSolar=Vespera-3, StationLab=Vespera-4;
    static constexpr int Wren=StationLab-1, Petrel=Wren-1, Manta=Petrel-1, Breakwater=Manta-1, Zenith=Breakwater-1;
    static constexpr int ZenithOnyx=Zenith-1, Kestrel=ZenithOnyx-1, Solstice=Kestrel-1;
    static constexpr int Halcyon=Solstice-1, Albatross=Halcyon-1, Peregrine=Albatross-1;
    static constexpr int Sundiver=Peregrine-1, Vigil=Sundiver-1, Nacre=Vigil-1, Shrike=Nacre-1;
    static constexpr int Longwave=Shrike-1, Kingfisher=Longwave-1, Lyra=Kingfisher-1, Kite=Lyra-1;
    static constexpr int Cirrus=Kite-1, Ibex=Cirrus-1, Sirocco=Ibex-1, firstId=Sirocco;
    // The four station slots separate the two generations of flyable IDs
    // on the wire. Keep both existing station and ship references stable.
    static constexpr std::array variants{Ship,Aurelia,Nocturne,Prospector,Borealis,Ranger,Endurance,Meridian,Vespera,
                                         Wren,Petrel,Manta,Breakwater,Zenith,ZenithOnyx,Kestrel,Solstice,Halcyon,Albatross,Peregrine,
                                         Sundiver,Vigil,Nacre,Shrike,Longwave,Kingfisher,Lyra,Kite,Cirrus,Ibex,Sirocco};
    static constexpr std::array stationVariants{StationHub,StationHabitat,StationSolar,StationLab};
    static_assert(variants.size()+stationVariants.size()==Multiplayer::LastHull+1);
    static constexpr bool IsCarrier(int id){return id==Carrier || Multiplayer::CarrierVariant(Variant(id));}
    static constexpr bool IsBaby(int id){return id==BabyBoy || id==BabyGirl;}
    static constexpr bool IsStation(int id){return id<=StationHub && id>=StationLab;}
    static constexpr unsigned Variant(int id){
        if(IsStation(id))return Multiplayer::StationHub+unsigned(StationHub-id);
        for(unsigned i=1;i<variants.size();++i)if(variants[i]==id)
            return i<Multiplayer::StationHub?i:i+unsigned(stationVariants.size());
        return 0;
    }
    static constexpr int VariantId(unsigned variant){
        if(Multiplayer::Station(variant))return stationVariants[variant-Multiplayer::StationHub];
        const auto index=variant<Multiplayer::StationHub?variant:variant-stationVariants.size();
        return index<variants.size()?variants[index]:Ship;
    }
    static constexpr bool IsShip(int id){
        return id==Ship || id==Fighter || id==Carrier || id==Practice || Variant(id)!=0;
    }
    static constexpr int HullId(unsigned variant,bool fighter,bool carrier){
        return variant?VariantId(variant):fighter?Fighter:carrier?Carrier:Ship;
    }
    static constexpr const char* ShipName(int id){
        switch(id){
        case Ship:return "Explorer";
        case Fighter:return "Vesper";
        case Carrier:return "Wayfarer";
        case Aurelia:return "Aurelia";
        case Nocturne:return "Nocturne";
        case Prospector:return "Prospector";
        case Borealis:return "Borealis";
        case Ranger:return "Ranger";
        case Endurance:return "Endurance";
        case Meridian:return "Meridian";
        case Vespera:return "Vespera";
        case Wren:return "Wren";
        case Petrel:return "Petrel";
        case Manta:return "Manta";
        case Breakwater:return "Breakwater";
        case Zenith:return "Zenith";
        case ZenithOnyx:return "Zenith Onyx";
        case Kestrel:return "Kestrel";
        case Solstice:return "Solstice";
        case Halcyon:return "Halcyon";
        case Albatross:return "Albatross";
        case Peregrine:return "Peregrine";
        case Sundiver:return "Sundiver";
        case Vigil:return "Vigil";
        case Nacre:return "Nacre";
        case Shrike:return "Shrike";
        case Longwave:return "Longwave";
        case Kingfisher:return "Kingfisher";
        case Lyra:return "Lyra";
        case Kite:return "Kite";
        case Cirrus:return "Cirrus";
        case Ibex:return "Ibex";
        case Sirocco:return "Sirocco";
        case StationHub:return "Space station hub";
        case StationHabitat:return "Habitat module";
        case StationSolar:return "Solar array";
        case StationLab:return "Research lab";
        case Practice:return "Practice ship";
        default:return "Spacecraft";
        }
    }
    enum Group { All, Ships, Stations, Vehicles, Props, Gear, Companions, Favorites, GroupCount };
    struct Entry {int id; std::string name,maker,role,info,search; Group group; bool favorite=false;};
    std::vector<Entry> entries;
    std::vector<int> hits;
    bool open=false,practiceEnabled=true;
    Group group=All;
    int cursor=0,topRow=0;
    std::string query,maker,role;

    void Add(int id,std::string name,std::string tags,std::string brand={},
             std::string category={},std::string info={},Group section=Vehicles){
        if(IsStation(id))section=Stations;
        else if(IsShip(id))section=Ships;
        if(section==Ships && id!=Practice){
            tags+=" dock docking";
            if(!info.empty())info+=". ";
            info+="Match speed and press Alt+D to dock.";
        }
        std::string search=name+" "+tags+" "+brand+" "+category+" "+info;
        for(auto& ch:search)ch=char(std::tolower(static_cast<unsigned char>(ch)));
        entries.push_back({id,name,brand,category,info,search,section});
    }
    void AddShips(bool practice){
        const std::string ship="vehicle ship spacecraft spaceship space flight ";
        Add(Ship,ShipName(Ship),ship+"survey transport crew","Halcyon Dynamics","Exploration",
            "FTL drive, four passenger seats and a walkable cabin");
        Add(Fighter,ShipName(Fighter),ship+"combat lasers","Halcyon Dynamics","Fighter");
        Add(Carrier,ShipName(Carrier),ship+"carrier freight hauler transport flatbed lounge double deck quarters","Keelworks","Cargo",
            "FTL drive, drive-on hangar, lounge and two cabins");
        Add(Aurelia,ShipName(Aurelia),ship+"yacht cruiser","Solenne","Luxury",
            "Ivory and gold FTL yacht with a galley and berth");
        Add(Nocturne,ShipName(Nocturne),ship+"yacht cruiser","Solenne","Luxury",
            "Midnight and copper FTL yacht with a galley and berth");
        Add(Prospector,ShipName(Prospector),ship+"miner asteroid ore iron nickel ice","Strata Works","Mining",
            "2,000 kg mineral capacity");
        Add(Borealis,ShipName(Borealis),ship+"miner industrial heavy asteroid ore iron nickel ice","Strata Works","Mining",
            "12,000 kg mineral capacity");
        Add(Ranger,ShipName(Ranger),ship+"FTL interstellar mission lander shuttle",{},"Shuttle");
        Add(Endurance,ShipName(Endurance),ship+"FTL interstellar mission ring station",{},"Ring ship",
            "Allow 64 m of clear ground");
        const auto passenger=ship+"capital FTL interstellar hangar ramp bridge promenade pool spa casino workshop disco DJ bar dining suite bedroom reception ";
        const auto yacht=passenger+"yacht superyacht luxury jacuzzi bath shower meeting boardroom";
        Add(Meridian,ShipName(Meridian),yacht,"Solenne","Luxury","Ivory capital yacht with a panoramic bridge, promenade and spa");
        Add(Vespera,ShipName(Vespera),yacht,"Solenne","Luxury","Copper capital yacht with a private suite, boardroom and promenade");
        Add(Wren,ShipName(Wren),ship+"snub tender pod utility shuttle","Halcyon Dynamics","Snub",
            "13 m single-seat tender for short trips and carrier operations");
        Add(Petrel,ShipName(Petrel),ship+"small scout survey passenger exploration FTL","Halcyon Dynamics","Small",
            "21 m scout with FTL and four passenger seats");
        Add(Manta,ShipName(Manta),ship+"medium mining miner asteroid ore iron nickel ice","Strata Works","Medium",
            "38 m mining ship with a 24,000 kg hold and paired collectors");
        Add(Breakwater,ShipName(Breakwater),ship+"large carrier transport cargo freight hangar FTL","Keelworks","Large",
            "90 m vehicle carrier with a drive-on hangar and crew cabins");
        const auto command=passenger+"command carrier";
        Add(Zenith,ShipName(Zenith),command,"Keelworks","Capital",
            "214 m command carrier with seven decks, a panoramic bridge and a stern hangar");
        Add(ZenithOnyx,ShipName(ZenithOnyx),command+" livery finish","Keelworks","Capital",
            "214 m Zenith with satin black armour, graphite contours and cyan running lights");
        Add(Kestrel,ShipName(Kestrel),ship+"interceptor fighter combat pulse lasers small FTL interstellar","Halcyon Dynamics","Small",
            "23 m single-seat interceptor with FTL. Press T to pin a target and hold J to fire");
        Add(Solstice,ShipName(Solstice),passenger+"cruise liner passenger transport gallery","Solenne","Capital",
            "240 m FTL passenger liner with 24 promenade seats and a panoramic bridge");
        Add(Halcyon,ShipName(Halcyon),command+" flagship opal","Keelworks","Capital",
            "Long-range flagship with a panoramic bridge, seven decks and a stern hangar");
        Add(Albatross,ShipName(Albatross),ship+"medium exploration research solar survey telescope FTL interstellar","Helios","Medium",
            "30 m survey vessel with a 52 m solar wing, twin telescopes and a glazed cabin roof");
        Add(Peregrine,ShipName(Peregrine),ship+"small rescue response medical evacuation FTL interstellar","Northstar","Small",
            "25 m rescue shuttle with four jump seats, emergency lockers and an aft ramp");
        Add(Sundiver,ShipName(Sundiver),ship+"medium prospecting mining miner asteroid ore iron nickel ice FTL interstellar","Strata Works","Medium",
            "28 m FTL mining ship with four passenger seats and an 8,000 kg hold");
        Add(Vigil,ShipName(Vigil),ship+"medium escort patrol fighter combat pulse lasers gunner turret FTL interstellar","Halcyon Dynamics","Medium",
            "27 m FTL escort with pilot guns, a remote dorsal turret and four jump seats");
        Add(Nacre,ShipName(Nacre),ship+"medium botanical greenhouse research garden solar science submarine submersible dive hover seabed FTL interstellar","Northstar","Medium",
            "32 m research submarine with plant bays and four jump seats. Ctrl dives and Space rises");
        Add(Shrike,ShipName(Shrike),ship+"small racer racing slalom sprint time trial sport orbital","Vector","Small",
            "21 m single-seat racer. In solo orbit, press I to start a five-gate time trial");
        Add(Longwave,ShipName(Longwave),ship+"large radio observatory astronomy science telescope carrier cargo hangar FTL interstellar","Helios","Large",
            "101 m radio observatory with twin dishes, a vehicle hangar and an FTL drive");
        Add(Kingfisher,ShipName(Kingfisher),ship+"medium ocean survey hydrography coast bathymetry water depth submarine submersible dive hover seabed FTL interstellar","Northstar","Medium",
            "28 m survey submarine with a 2 km depth chart. Ctrl dives and L lands on the seabed");
        Add(Lyra,ShipName(Lyra),ship+"small solo single seater touring tourer personal FTL interstellar folding hatch ramp","Solenne","Small",
            "22 m single-seat FTL tourer. The aft door folds down into a boarding ramp");
        Add(Kite,ShipName(Kite),ship+"snub rescue EVA recovery shuttle lifeboat two seat passenger","Northstar","Snub",
            "14 m rescue shuttle with twin lift ducts, an EVA locator and one passenger seat");
        Add(Cirrus,ShipName(Cirrus),ship+"small weather wind storm meteorology atmospheric research solo FTL interstellar","Helios","Small",
            "20 m solo weather ship. The helm reads headwind and crosswind above the planet");
        Add(Ibex,ShipName(Ibex),ship+"small terrain survey lander lidar geology landing feet VTOL two seat FTL interstellar","Strata Works","Small",
            "19 m two-seat FTL lander. Compare ground heights at all four feet before touchdown");
        Add(Sirocco,ShipName(Sirocco),ship+"small reentry re-entry thermal heat shield spaceplane atmospheric research laboratory solo FTL interstellar","Helios","Small",
            "22 m solo spaceplane with a thermal lab. Track heating and airflow during atmospheric entry");
        if(practice)Add(Practice,ShipName(Practice),"target solo laser dummy explorer",{},"Training");
    }
    void AddStations(){
        const std::string tags="space station orbital modular module dock docking undock ";
        const auto info="Space only. Aim at a free port to attach, or into open space to deploy separately.";
        Add(StationHub,ShipName(StationHub),tags+"ring core",{},"12-port hub",
            "12 ports and a walkable concourse. Alt+E by the tower or a docking arm.");
        Add(StationHabitat,ShipName(StationHabitat),tags+"living quarters",{},"Habitat",info);
        Add(StationSolar,ShipName(StationSolar),tags+"power panels",{},"Solar power",info);
        Add(StationLab,ShipName(StationLab),tags+"science laboratory",{},"Research",info);
    }
    void AddCompanions(){
        const auto tags="adopt adoption infant child npc";
        const auto info="Adopt a baby companion. Your astronaut keeps the same appearance.";
        Add(BabyBoy,"Human baby boy",tags,{},"Companion",info,Companions);
        Add(BabyGirl,"Human baby girl",tags,{},"Companion",info,Companions);
    }
    bool Includes(const Entry& entry,Group section)const{
        if(entry.id==Practice && !practiceEnabled)return false;
        return section==All || entry.group==section || (section==Favorites && entry.favorite);
    }
    void Choose(Group section){
        group=section;
        maker.clear();role.clear();
        Filter();
    }
    void ToggleFavorite(int index){
        auto& entry=entries[hits[index]];
        entry.favorite=!entry.favorite;
        if(group!=Favorites)return;
        hits.erase(hits.begin()+index);
        cursor=std::min(index,std::max(0,int(hits.size())-1));
    }
    // The class list follows the maker. Keep text in place while browsing
    // so the same search can be compared across manufacturers.
    void Cycle(bool byMaker,int delta){
        std::vector<std::string> options{""};
        for(const auto& entry:entries){
            if(!Includes(entry,group))continue;
            if(!byMaker && !maker.empty() && maker!=entry.maker)continue;
            const auto& option=byMaker?entry.maker:entry.role;
            if(std::find(options.begin(),options.end(),option)==options.end())options.push_back(option);
        }
        auto& selected=byMaker?maker:role;
        const int index=int(std::find(options.begin(),options.end(),selected)-options.begin());
        const int count=int(options.size());
        selected=options[(index+count+delta)%count];
        if(byMaker)role.clear();
        Filter();
    }
    void ResetFilters(){
        query.clear();
        Choose(All);
    }
    void Filter(){
        hits.clear();
        cursor=topRow=0;
        for(int i=0;i<int(entries.size());++i){
            if(!Includes(entries[i],group))continue;
            if(!maker.empty() && maker!=entries[i].maker)continue;
            if(!role.empty() && role!=entries[i].role)continue;
            bool match=true;
            for(size_t pos=0;pos<query.size();){
                const auto next=query.find_first_of(" #,",pos);
                if(next!=pos && entries[i].search.find(query.substr(pos,next-pos))==std::string::npos){
                    match=false;break;
                }
                if(next==std::string::npos)break;
                pos=next+1;
            }
            if(match)hits.push_back(i);
        }
    }
    void Type(unsigned code){
        if(code==8){if(!query.empty())query.pop_back();}
        else if(code>=32 && code<127 && query.size()<48)query+=char(std::tolower(int(code)));
        else return;
        Filter();
    }
    void Move(int delta){
        const int n=int(hits.size());
        if(n)cursor=(cursor+delta%n+n)%n;
    }
    void Reveal(int columns,int rows){
        const int last=std::max(0,(int(hits.size())+columns-1)/columns-rows);
        topRow=std::clamp(std::clamp(topRow,cursor/columns-rows+1,cursor/columns),0,last);
    }
    void Scroll(int delta,int columns,int rows){
        const int n=int(hits.size());
        if(!n)return;
        topRow=std::clamp(topRow+delta,0,std::max(0,(n+columns-1)/columns-rows));
        const int row=std::clamp(cursor/columns,topRow,topRow+rows-1);
        cursor=std::min(n-1,row*columns+cursor%columns);
    }
    int Selected()const{return hits.empty()?None:entries[hits[cursor]].id;}
};
