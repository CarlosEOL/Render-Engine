#pragma once
#include "CrewPortrait.h"
#include "SuitInventoryPanel.h"
#include "Economy.h"

namespace AppearancePanel {
using namespace Gdiplus;
using namespace Appearance;
using SuitPanel::Box;
using SuitPanel::Text;
using SuitPanel::cyan;
using SuitPanel::white;
using SuitPanel::sub;
constexpr int width=1000,height=712,bagX=20,bagY=76;
constexpr int off=-1,rotate=10,zoom=11,prevSlot=12,nextSlot=13,save=14,load=15,
              reset=16,apply=17,close=18,activity=22,pauseMotion=29,ensemble=30,previous=100,next=200,slider=300;
inline std::wstring Wide(const char* text){return {text,text+std::char_traits<char>::length(text)};}
struct Layout {
    int x,y,w,h;
    Layout(int screenW,int screenH,int dpi){
        const float scale=std::min({std::max(1.f,dpi/96.f),.963f*screenH/height,.975f*screenW/width});
        w=std::max(1,int(std::round(width*scale)));h=std::max(1,int(std::round(height*scale)));
        x=(screenW-w)/2;y=(screenH-h)/2;
    }
    PointF Local(double px,double py)const{return {float((px-x)*width/w),float((py-y)*height/h)};}
    SuitPanel::Layout Bag()const{
        SuitPanel::Layout result(1,1,96);
        result.x=x+bagX*w/width;result.y=y+bagY*h/height;
        result.w=std::max(1,SuitPanel::width*w/width);result.h=std::max(1,SuitPanel::height*h/height);
        return result;
    }
};
constexpr int rows[7][15]={
    {-1},
    {bodyChoice,Species,presetChoice,Muscle,Fat,Chest,Breast,Shoulders,Hips,Thighs,Calves,Abdomen,Height,-1},
    {faceChoice,Face,Cheekbones,Jaw,Brows,EyeHeight,EyeSpacing,EyeShape,Bridge,NoseShape,NoseHeight,MouthShape,MouthHeight,Lashes,-1},
    {Species,bodyChoice,Skin,Undertone,hairChoice,HairColor,EyeColor,Makeup,FacialHair,Blemishes,Scars,-1},
    {Mode,Top,Bottom,Hosiery,Footwear,Hat,Accessory,FabricColor,-1},
    {Mode,Suit,Armor,FabricColor,-1},
    {Personality,-1}
};
inline int Maximum(int id){
    if(id==faceChoice)return FacePresets::count-1;
    if(id==presetChoice)return BodyPresets::count-1;
    return id==bodyChoice?1:id==hairChoice?CrewStyles::Count-1:options[id].Max();
}
inline std::wstring Choice(const Profile& p,int id){
    if(id==faceChoice){
        const int i=FacePresets::Find(p.look);
        return i>=0?Wide(FacePresets::shapes[i].name):L"Custom";
    }
    if(id==presetChoice){
        const int i=BodyPresets::Find(p.look,p.body==1);
        return i>=0?BodyPresets::names[i]:L"Custom";
    }
    if(id==Top && Dress(p.look[Bottom]))return L"One-piece";
    if(id==Bottom && !p.look[Bottom] && p.look[Top]==Leotard)return L"One-piece";
    if(id==bodyChoice)return p.body?L"Female":L"Male";
    if(id==hairChoice)return Wide(CrewStyles::names[p.body][p.hair]);
    return Wide(options[id].choices[p.look.values[id]]);
}
inline constexpr float trackX=213,trackW=192;
inline int Slide(float x){return std::clamp(int(std::round(100.f*(x-trackX)/trackW)),0,100);}
inline bool Range(int id){return id<int(Count) && options[id].Slider();}
inline float RowY(Page page,int n){
    if(page==Features)return 191.f+32.f*n;
    if(page==Beauty)return 191.f+37.f*n;
    if(page==Clothes)return 204.f+44.f*n;
    return page==Body?191.f+34.f*n:page>=Clothes?208.f+53.f*n:202.f+45.f*n;
}
inline RectF EnsembleButton(int i){
    // Workwear fits alongside the heading, with swimwear in its own row.
    if(i>=5)return {270.f+(i-5)*97.f,84,91,33};
    return {38.f+i*85.f,144,80,35};
}
struct Control {int code;RectF rect;const wchar_t* label;};
inline const Control tabs[]={
    {Inventory,{19,14,148,46},L"Inventory"},{Body,{170,14,166,46},L"Appearance"},
    {Clothes,{339,14,248,46},L"Clothes & Accessories"},{ArmorPage,{590,14,129,46},L"Armor"},
    {close,{928,17,50,39},L"\u00d7"}
};
inline const Control sections[]={
    {Body,{38,121,80,39},L"Body"},{Features,{122,121,79,39},L"Face"},
    {Beauty,{205,121,149,39},L"Hair & makeup"},{Movement,{358,121,100,39},L"Motion"}
};
inline const Control footer[]={
    {prevSlot,{21,650,35,41},L"\u2039"},{nextSlot,{152,650,35,41},L"\u203a"},
    {save,{198,650,88,41},L"Save"},{load,{293,650,88,41},L"Load"},
    {reset,{741,650,94,41},L"Revert"},{apply,{844,650,134,41},L"Apply"}
};
inline bool Styling(Page p){return p==Body || p==Features || p==Beauty || p==Movement;}
inline int Hit(const Editor& e,PointF p){
    for(const auto& tab:tabs)if(tab.rect.Contains(p))return tab.code;
    for(const auto& button:footer)if(button.rect.Contains(p) && (e.page!=Inventory || button.code<reset))return button.code;
    if((e.page!=Inventory || e.equippedBody<2) && RectF(813,89,151,36).Contains(p))
        return e.page==Movement?pauseMotion:zoom;
    if(RectF(499,76,480,546).Contains(p))return rotate;
    if(Styling(e.page))for(const auto& b:sections)if(b.rect.Contains(p))return b.code;
    if(e.page==Movement)for(int i=0;i<5;++i)
        if(RectF(38.f+85.f*i,297,80,38).Contains(p))return activity+i;
    if(e.page==Clothes)for(int i=0;i<int(std::size(collection));++i)
        if(EnsembleButton(i).Contains(p))return ensemble+i;
    for(int n=0;rows[e.page][n]>=0;++n){
        const int id=rows[e.page][n];
        if(id==Top && Dress(e.draft.look[Bottom]))continue;
        const float y=RowY(e.page,n);
        if(std::abs(p.Y-y)>(e.page==Features?15.5f:e.page==Body?16.5f:18.5f))continue;
        if(Range(id)){
            if(p.X>=trackX-10 && p.X<=trackX+trackW+10)return slider+id;
        }else{
            if(RectF(201,y-18,37,36).Contains(p))return previous+id;
            if(RectF(239,y-18,218,36).Contains(p))return next+id;
        }
    }
    return off;
}
inline void Button(Graphics& g,RectF rect,const wchar_t* text,bool over,bool selected=false,float size=16){
    const Color ink(7,32,41);
    Box(g,rect,8,selected?cyan:over?Color(39,74,87):Color(22,39,55),
        over?cyan:Color(47,70,87));
    Text(g,text,rect.X+5,rect.Y+rect.Height*.5f-1,rect.Width-10,size,
         selected?ink:over?cyan:white,StringAlignmentCenter);
}
inline std::wstring Amount(Economy::Money value){
    auto digits=std::to_wstring(value);
    for(int i=int(digits.size())-3;i>0;i-=3)digits.insert(i,1,L',');
    return digits;
}
inline void Balances(Graphics& g,const Economy::Wallet& wallet){
    // Keep both balances outside the slot and appearance button hit areas.
    Box(g,{602,643,376,54},11,Color(14,31,47),Color(47,69,90));
    Pen divider(Color(54,79,98),1);
    g.DrawLine(&divider,790,653,790,687);
    const Color gold(255,201,112);
    Pen coin(gold,1.8f),token(cyan,1.8f);
    g.DrawEllipse(&coin,616,658,24,24);
    g.DrawArc(&coin,622,664,12,12,43,274);
    const Point hex[]={{816,657},{827,663},{827,677},{816,683},{805,677},{805,663}};
    g.DrawPolygon(&token,hex,6);
    const Point gem[]={{816,663},{821,670},{816,677},{811,670}};
    SolidBrush fill(cyan);
    g.FillPolygon(&fill,gem,4);
    Text(g,L"CREDITS",650,659,130,12,gold);
    Text(g,Amount(wallet.credits),650,679,130,19,white);
    Text(g,L"TOKENS",838,659,130,12,cyan);
    Text(g,Amount(wallet.tokens),838,679,130,19,white);
}
inline void Paint(Graphics& g,Editor& e,const SuitPanel::Items& items,int bagHot,int bagDrag,
                  const Economy::Wallet& wallet){
    LinearGradientBrush shell(Point(0,0),Point(width,height),Color(252,10,20,32),Color(251,5,14,26));
    SuitPanel::Round(g,{1,1,width-2,height-2},20,shell,Color(79,111,131));
    const int active=Styling(e.page)?Body:e.page;
    for(const auto& tab:tabs)Button(g,tab.rect,tab.label,e.hot==tab.code,active==tab.code,tab.code==close?24.f:17.f);
    Text(g,L"CREW  /  OUTFITTING",740,36,170,13,sub,StringAlignmentCenter);
    if(e.page==Inventory){
        const auto state=g.Save();g.TranslateTransform(bagX,bagY);
        SuitPanel::Paint(g,items,bagHot,bagDrag);
        g.Restore(state);
    }else{
        Box(g,{20,76,456,558},15,Color(14,29,44),Color(47,69,90));
        Text(g,e.page==Clothes?L"Crew wardrobe":e.page==ArmorPage?L"Suit & armor":L"Character",39,99,380,22,white);
        if(Styling(e.page)){
            for(const auto& b:sections)Button(g,b.rect,b.label,e.hot==b.code,e.page==b.code);
        }else if(e.page==Clothes){
            Text(g,L"Lingerie and swimwear inspired by Victoria's Secret",39,129,420,14,sub);
            for(int i=0;i<int(std::size(collection));++i)
                Button(g,EnsembleButton(i),Wide(collection[i].name).c_str(),e.hot==ensemble+i,collection[i].Matches(e.draft.look),15);
        }else{
            Text(g,L"Pick a suit or armor to preview your EVA gear.",
                 39,136,410,15,sub,StringAlignmentNear,false);
        }
        for(int n=0;rows[e.page][n]>=0;++n){
            const int id=rows[e.page][n];
            if(id==Top && Dress(e.draft.look[Bottom])){
                Text(g,L"Dress replaces shirt",40,RowY(e.page,n),380,16,sub);
                continue;
            }
            const auto& option=options[id<int(Count)?id:0];
            const float y=RowY(e.page,n);
            const bool hot=e.hot==slider+id || e.drag==slider+id;
            if(n>0)Box(g,{39,(y+RowY(e.page,n-1))*.5f,418,1},.5f,Color(28,47,63));
            Text(g,id==faceChoice?L"Face preset":id==bodyChoice?L"Body type":id==presetChoice?L"Body preset":id==hairChoice?L"Hair style":Wide(option.label),
                 40,y,155,16,hot?cyan:white);
            if(Range(id)){
                const float x=trackX+trackW*e.Value(id)/100.f;
                Box(g,{trackX,y-2,trackW,4},2,Color(52,73,92));
                if(id==Skin){
                    auto sample=e.draft.look;
                    for(int i=0;i<48;++i){
                        sample[Skin]=std::uint8_t((100*i+23)/47);
                        const auto c=glm::sqrt(AstronautMesh::CrewSkin(e.draft.body==1,sample))*255.f;
                        SolidBrush brush(Color(BYTE(c.r),BYTE(c.g),BYTE(c.b)));
                        g.FillRectangle(&brush,trackX+4.f*i,y-5.f,4.2f,10.f);
                    }
                }else if(x-trackX>4)Box(g,{trackX,y-2,x-trackX,4},2,cyan);
                Box(g,{trackX+trackW*.5f-1,y-4,2,8},1,Color(163,192,202));
                Box(g,{x-7,y-7,14,14},7,hot?white:cyan);
                if(id==Height){
                    const int inches=HeightInches(e.draft.look);
                    Text(g,std::to_wstring(inches/12)+L"\u2032"+std::to_wstring(inches%12)+L"\u2033",411,y,52,16,cyan,StringAlignmentFar);
                }else Text(g,std::to_wstring(e.Value(id)),417,y,38,16,cyan,StringAlignmentFar);
            }else{
                Button(g,{201,y-17,36,34},L"\u2039",e.hot==previous+id,false,24);
                Button(g,{421,y-17,36,34},L"\u203a",e.hot==next+id,false,24);
                Text(g,Choice(e.draft,id),243,y,171,16,e.hot==next+id?cyan:white,StringAlignmentCenter);
            }
        }
        if(e.page==Movement){
            Text(g,descriptions[e.Value(Personality)],40,249,414,15,sub);
            for(int i=0;i<5;++i)Button(g,{38.f+i*85,297,80,38},activities[i],e.hot==activity+i,e.activity==i,15);
            Box(g,{38,365,420,246},12,Color(19,42,55));
            Text(g,L"ACTIVE CHARACTER",55,391,350,13,cyan);
            auto metric=[&](const wchar_t* name,int n,int value,const wchar_t* unit){
                const float y=425.f+n*31;
                Text(g,name,55,y,220,16,sub);
                Text(g,std::to_wstring(value)+unit,279,y,159,16,white,StringAlignmentFar);
            };
            metric(L"Energy reserve",0,e.calories,L" kcal");
            metric(L"Calories burned",1,e.burned,L" kcal");
            metric(L"Conditioning",2,e.fitness,L"%");
            metric(L"Fatigue",3,e.fatigue,L"%");
            metric(L"Fullness",4,e.fullness,L"%");
            metric(L"Cold exposure",5,e.cold,L"%");
        }
        if(e.page==Beauty){
            Text(g,L"Natural eye color follows your species.",40,606,415,15,sub);
        }
        if(e.page==Clothes || e.page==ArmorPage){
            const auto& look=e.draft.look;
            const std::wstring summary=look[Mode]?Choice(e.draft,Top)+L"   /   "+Choice(e.draft,Bottom):
                                                Choice(e.draft,Suit)+L"   /   "+Choice(e.draft,Armor);
            Box(g,{38,535,420,76},10,Color(19,42,55));
            Text(g,look[Mode]?L"ACTIVE   /   CLOTHES":L"ACTIVE   /   SPACE SUIT",54,556,390,12,cyan);
            Text(g,summary,54,583,386,18,white);
        }
    }
    Bitmap picture(CrewPortrait::width,CrewPortrait::height,4*CrewPortrait::width,PixelFormat32bppARGB,
                   reinterpret_cast<BYTE*>(e.preview.pixels.data()));
    g.DrawImage(&picture,Rect(499,76,480,546));
    if(e.page==Movement)Button(g,{813,89,151,36},e.playing?L"Pause":L"Play",e.hot==pauseMotion);
    else if(e.preview.form<2)Button(g,{813,89,151,36},e.face?L"Full body":L"Face close-up",e.hot==zoom);
    Text(g,L"Drag to rotate",515,106,170,14,white,StringAlignmentNear,false);
    const auto& p=e.preview.profile;
    const auto equipped=e.preview.form>=2?Wide(AstronautMesh::styles[e.preview.form]):
        p.look[Mode]?Choice(p,Top)+L"   /   "+Choice(p,Bottom):Choice(p,Suit)+L"   /   "+Choice(p,Armor);
    Box(g,{510,577,458,36},8,Color(218,6,18,31));
    Text(g,e.page==Movement?Choice(p,Personality)+L"   /   "+activities[e.activity]:
        e.face?Choice(p,Species)+L"   /   "+Choice(p,hairChoice)+L"   /   "+Choice(p,HairColor):equipped,519,594,440,15,white,StringAlignmentCenter);
    for(const auto& b:footer)if(e.page!=Inventory || b.code<reset)
        Button(g,b.rect,b.label,e.hot==b.code,b.code==apply,b.code<save?24.f:16.f);
    Text(g,L"Look "+std::to_wstring(e.slot),56,669,96,16,white,StringAlignmentCenter);
    if(e.page==Inventory){
        Balances(g,wallet);
        if(e.notice.empty() && e.saved==e.draft){
            Text(g,L"XML presets in",394,660,194,13,sub,StringAlignmentCenter,false);
            Text(g,L"Smoonthy / Appearances",394,678,194,14,sub,StringAlignmentCenter,false);
            return;
        }
    }
    Text(g,!e.notice.empty()?e.notice:e.saved==e.draft?L"XML presets in Smoonthy / Appearances":L"Preview only    Apply to wear",
        394,669,e.page==Inventory?194.f:332.f,14,e.notice.empty()?sub:cyan,StringAlignmentCenter,false);
}
}
