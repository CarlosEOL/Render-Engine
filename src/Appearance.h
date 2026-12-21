#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace Appearance {
// Order is the network representation. Use the stable keys for portable files.
// Body type and haircut already travel with the player's pose.
enum Field : unsigned {
    Muscle,Fat,Chest,Breast,Shoulders,Hips,Thighs,Calves,Abdomen,
    Face,Brows,EyeHeight,EyeSpacing,NoseShape,NoseHeight,MouthShape,MouthHeight,Lashes,
    EyeColor,Makeup,Skin,HairColor,Top,Bottom,Hat,Accessory,Suit,Armor,FabricColor,Mode,Personality,
    Hosiery,Footwear,Cheekbones,Bridge,EyeShape,Jaw,FacialHair,Blemishes,Scars,Height,
    Species,Undertone,Bruises,TorsoBruises,ArmBruises,LegBruises,Count
};
enum SpeciesKind : std::uint8_t { Human,Vampire,Fairy,Elf,Genie,Succubus,Orc,Merfolk,Sylvan };
inline constexpr int Brassiere=8,BikiniTop=9,Leotard=10;
inline constexpr int Briefs=10,BikiniBottom=11,GString=12;
inline constexpr int PilotGoggles=5,CatBand=6,BandGoggles=7,BlackIvory=9;
struct Option {
    const char* key;
    const char* label;
    std::array<const char*,13> choices{};
    int limit=100;
    constexpr bool Slider()const{return !choices[0];}
    constexpr int Max()const{
        if(Slider())return limit;
        int i=1;
        while(i<int(choices.size()) && choices[i])++i;
        return i-1;
    }
};
inline constexpr Option options[]={
    {"muscle","Muscle density"},{"fat","Body fat"},{"chest","Chest size"},{"breast","Breast size"},
    {"shoulders","Shoulder width"},{"hips","Hip width"},{"thighs","Thigh shape"},{"calves","Calf shape"},
    {"abdomen","Waist profile"},
    {"face","Face shape"},{"brows","Brow position"},{"eyeHeight","Eye height"},{"eyeSpacing","Eye spacing"},
    {"noseShape","Nose shape"},{"noseHeight","Nose position"},{"mouthShape","Lip shape"},
    {"mouthHeight","Mouth position"},{"lashes","Lash length"},
    {"eyes","Eye color",{"Natural","Espresso","Amber","Hazel","Emerald","Ice blue","Slate","Violet"}},
    {"makeup","Makeup",{"Natural","Rose","Copper","Garnet","Plum","Noir","Teal"}},
    {"skin","Skin tone"},
    {"hairColor","Hair color",{"Natural","Black","Chestnut","Auburn","Honey blonde","Platinum","Silver","Teal","Lilac","Black / pearl","Ginger","Peach rose"}},
    {"top","Top / swimwear",{"Base layer","Crew tee","V-neck","Sailor blouse","Flight jacket","Officer uniform","Mandarin tunic","Ribbed sweater","Brassiere","Bikini top","Leotard"}},
    {"bottom","Bottom / dress",{"Base layer","Slim pants","Cargo pants","Officer slacks","A-line skirt","Pleated skirt","Wrap skirt","Tiered skirt","Flared dress","Wrap dress","Briefs","Bikini bottom","G-string"}},
    {"hat","Headwear",{"None","Flight cap","Beret","Officer cap","Beanie","Pilot goggles","Cat ear band","Ears & goggles"}},
    {"accessory","Accessory",{"None","Gold chain","Onyx choker","Aviators","Comms headset","Pendant"}},
    {"suit","Space suit",{"Classic","Polar survey","Solar rescue","Deep orbit"}},
    {"armor","Armor",{"None","Recon","Vanguard","Bastion"}},
    {"fabric","Palette",{"Signature","Midnight","Ivory","Vermilion","Ocean","Forest","Amethyst","Sand","Rose","Black / ivory"}},
    {"mode","Active outfit",{"Space suit","Clothes"}},
    {"personality","Personality",{"Balanced","Relaxed","Confident","Energetic","Reserved","Feminine"}},
    {"hosiery","Hosiery",{"None","Stockings"}},
    {"footwear","Footwear",{"Automatic","Heels"}},
    {"cheekbones","Cheekbones"},{"bridge","Nose bridge"},{"eyeShape","Eye roundness"},{"jaw","Jaw projection"},
    {"facialHair","Facial hair",{"Clean-shaven","Stubble","Moustache","Goatee","Short beard","Full beard"}},
    {"blemishes","Skin details",{"None","Freckles","Beauty marks","Blemishes","Vitiligo"}},
    {"scars","Scars",{"None","Brow","Cheek","Chin","Multiple"}},
    {"height","Height"},
    {"species","Species",{"Human","Vampire","Fairy","Elf","Genie","Succubus","Orc","Merfolk","Sylvan"}},
    {"undertone","Undertone",{"Original","Rose","Golden","Olive","Cool","Copper","Neutral"}},
    {"bruises","Bruises"},
    {"torsoBruises","Torso bruising",{},63},{"armBruises","Arm bruising",{},63},{"legBruises","Leg bruising",{},63}
};
static_assert(std::size(options)==Count);
static_assert(options[Species].Max()==Sylvan);
inline constexpr std::uint8_t feminine=5;
static_assert(std::string_view(options[Personality].choices[feminine])=="Feminine");
struct Look {
    std::array<std::uint8_t,Count> values=[]{
        std::array<std::uint8_t,Count> a{};
        for(unsigned i=0;i<Bruises;++i)if(options[i].Slider())a[i]=50;
        return a;
    }();
    constexpr std::uint8_t& operator[](Field f){return values[f];}
    constexpr std::uint8_t operator[](Field f)const{return values[f];}
    constexpr float Unit(Field f)const{return (int(values[f])-50)*.02f;}
    constexpr bool Valid()const{
        for(unsigned i=0;i<Count;++i)if(values[i]>options[i].Max())return false;
        return true;
    }
    bool operator==(const Look&)const=default;
    // Save the player's design, never bake a temporary meal into an export.
    Look Worn(int gain,int fullness,std::array<std::uint8_t,4> injuries={})const{
        auto worn=*this;
        worn[Fat]+=std::uint8_t((gain*(100-worn[Fat])+50)/100);
        worn[Abdomen]+=std::uint8_t((fullness*(100-worn[Abdomen])+50)/100);
        for(unsigned i=0;i<injuries.size();++i)worn.values[Bruises+i]=injuries[i];
        return worn;
    }
};
static_assert(sizeof(Look)==Count);
inline constexpr bool FullHat(const Look& look){return look[Hat]>0 && look[Hat]<PilotGoggles;}
inline constexpr int HeightInches(const Look& look){return 59+(24*int(look[Height])+50)/100;}
inline constexpr float HeightScale(const Look& look){return HeightInches(look)/71.f;}
inline constexpr std::uint8_t HeightSetting(int inches){return std::uint8_t(((inches-59)*100+12)/24);}
inline constexpr bool Dress(int bottom){return bottom==8 || bottom==9;}

// A set changes only the garment controls. Hair, body, accessories and the
// stored space suit remain available when the player changes back.
struct Ensemble {
    const char* name;
    std::uint8_t top,bottom,palette,stockings,heels;
    constexpr void Wear(Look& look)const{
        look[Mode]=1;
        look[Top]=top;look[Bottom]=bottom;look[FabricColor]=palette;
        look[Hosiery]=stockings;look[Footwear]=heels;
    }
    constexpr bool Matches(const Look& look)const{
        return look[Mode] && look[Top]==top && look[Bottom]==bottom &&
            look[FabricColor]==palette && look[Hosiery]==stockings && look[Footwear]==heels;
    }
};
inline constexpr Ensemble collection[]={
    {"Rose",Brassiere,Briefs,8,1,1},
    {"Noir",Brassiere,GString,1,1,1},
    {"Bikini",BikiniTop,BikiniBottom,4,0,0},
    {"Leotard",Leotard,0,3,0,0},
    {"G-string",BikiniTop,GString,6,0,0},
    {"Utility",4,2,0,0,0},
    {"Pilot",4,2,BlackIvory,0,0}
};
}
