#pragma once
#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

// Local keyboard overlay. Nonnegative IDs index the surface fleet.
struct SpawnCatalog {
    static constexpr int Carrier=-5, Practice=-4, Fighter=-3, Ship=-2, None=-1;
    static constexpr int Aurelia=Carrier-1, Nocturne=Carrier-2, Prospector=Carrier-3, Borealis=Carrier-4;
    static constexpr unsigned Variant(int id){
        return id<=Aurelia && id>=Borealis?unsigned(Carrier-id):0u;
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
        case Practice:return "Practice ship";
        default:return "Spacecraft";
        }
    }
    struct Entry {int id; std::string name,maker,role,info,search;};
    std::vector<Entry> entries;
    std::vector<int> hits;
    bool open=false;
    int cursor=0;
    std::string query,maker,role;

    void Add(int id,std::string name,std::string tags,std::string brand={},
             std::string category={},std::string info={}){
        std::string search=name+" "+tags+" "+brand+" "+category+" "+info;
        for(auto& ch:search)ch=char(std::tolower(static_cast<unsigned char>(ch)));
        entries.push_back({id,name,brand,category,info,search});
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
        if(practice)Add(Practice,ShipName(Practice),"target solo laser dummy explorer",{},"Training");
    }
    // The class list follows the maker. Keep text in place while browsing
    // so the same search can be compared across manufacturers.
    void Cycle(bool byMaker,int delta){
        std::vector<std::string> options{""};
        for(const auto& entry:entries){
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
        maker.clear();role.clear();query.clear();
        Filter();
    }
    void Filter(){
        hits.clear();
        cursor=0;
        for(int i=0;i<int(entries.size());++i){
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
        if(!hits.empty())cursor=(cursor+delta+int(hits.size()))%int(hits.size());
    }
    int Selected()const{return hits.empty()?None:entries[hits[cursor]].id;}
    std::string Panel()const{
        const int n=int(hits.size()),first=std::clamp(cursor-3,0,std::max(0,n-7));
        std::string text="SPAWN   "+std::to_string(n?cursor+1:0)+" / "+std::to_string(n)+"\n";
        text+="Maker   < "+(maker.empty()?"All makers":maker)+" >      Class   "+
              (role.empty()?"All classes":role)+"\n";
        text+="Find   "+(query.empty()?"Type a maker, model, role or #tag":query+"|")+"\n";
        for(int i=first;i<std::min(n,first+7);++i){
            const auto& entry=entries[hits[i]];
            text+=(i==cursor?">  ":"    ")+entry.name;
            if(!entry.role.empty())text+="   "+entry.role;
            if(maker.empty() && !entry.maker.empty())text+="   /   "+entry.maker;
            text+="\n";
        }
        if(!n)text+="No matching objects\n";
        else if(!entries[hits[cursor]].info.empty())text+="Details   "+entries[hits[cursor]].info+"\n";
        text+="Left / Right   Maker     PgUp / PgDn   Class     Del   Reset\n";
        return text+"Up / Down   Choose     Enter   Spawn     Esc   Close";
    }
};
