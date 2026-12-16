#pragma once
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
    // Ship variants on the wire skip the two companion IDs in the catalog.
    static constexpr std::array variants{Ship,Aurelia,Nocturne,Prospector,Borealis,Ranger,Endurance,Meridian,Vespera};
    // The non-piloted parts follow the flyable variants on the wire.
    static constexpr std::array stationVariants{StationHub,StationHabitat,StationSolar,StationLab};
    static constexpr bool IsCarrier(int id){return id==Carrier || id==Meridian || id==Vespera;}
    static constexpr bool IsBaby(int id){return id==BabyBoy || id==BabyGirl;}
    static constexpr bool IsStation(int id){return id<=StationHub && id>=StationLab;}
    static constexpr unsigned Variant(int id){
        if(IsStation(id))return unsigned(variants.size())+unsigned(StationHub-id);
        for(unsigned i=1;i<variants.size();++i)if(variants[i]==id)return i;
        return 0;
    }
    static constexpr int VariantId(unsigned variant){
        if(variant<variants.size())return variants[variant];
        const auto index=variant-variants.size();
        return index<stationVariants.size()?stationVariants[index]:Ship;
    }
    static constexpr bool IsShip(int id){
        return id==Ship || id==Fighter || id==Carrier || id==Practice || Variant(id)!=0;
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
        const auto yacht=ship+"superyacht luxury jacuzzi spa bath shower bar meeting boardroom bedroom suite bridge";
        Add(Meridian,ShipName(Meridian),yacht,"Solenne","Luxury","Ivory three-deck yacht with hangar, spa and sky lounge");
        Add(Vespera,ShipName(Vespera),yacht,"Solenne","Luxury","Copper three-deck flagship with private suite, boardroom and twin flight panels");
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
