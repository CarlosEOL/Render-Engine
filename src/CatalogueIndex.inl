#include "CatalogueStats.h"

namespace ShipCatalogue {
inline std::wstring Fold(std::wstring value){
    if(!value.empty())CharLowerBuffW(value.data(),DWORD(value.size()));
    return value;
}

inline std::wstring Value(int credits){
    auto amount=std::to_wstring(credits);
    for(int i=int(amount.size())-3;i>0;i-=3)amount.insert(i,L",");
    return amount+L" cr";
}

void Index::Open(int spread){
    if(rows.empty()){
        choices[Maker]={L"All makers"};
        choices[Size]={L"All sizes"};
        choices[Sort]={L"Name  A\u2013Z",L"Name  Z\u2013A",L"Value  high first",L"Value  low first"};
        for(const auto& page:Pages()){
            const auto stats=Specifications(page);
            auto& row=rows.emplace_back();
            row.name=ChatPanel::Wide(page.name);
            row.maker=ChatPanel::Wide(page.maker);
            row.role=ChatPanel::Wide(page.role);
            row.size=stats.size.empty()?L"Unrated":ChatPanel::Wide(stats.size);
            row.terms=Fold(row.name+L" "+row.maker+L" "+row.role+L" "+row.size);
            row.seats=stats.seats;
            row.credits=stats.credits;
            choices[Maker].push_back(row.maker);
        }
        auto& makers=choices[Maker];
        std::sort(makers.begin()+1,makers.end());
        makers.erase(std::unique(makers.begin()+1,makers.end()),makers.end());
        for(const auto size:{L"Snub",L"Small",L"Medium",L"Large",L"Capital",L"Unrated"})
            if(std::any_of(rows.begin(),rows.end(),[&](auto& r){return r.size==size;}))
                choices[Size].emplace_back(size);
        Refresh();
    }
    open=dirty=true;
    menu=hot=-1;
    const auto it=std::find(matches.begin(),matches.end(),spread);
    if(it!=matches.end())Move(int(it-matches.begin()));
}

void Index::Refresh(){
    std::wistringstream input(Fold(query));
    std::vector<std::wstring> words;
    for(std::wstring word;input>>word;)words.push_back(word);
    matches.clear();
    for(int i=0;i<int(rows.size());++i){
        const auto& row=rows[i];
        if(choice[Maker] && row.maker!=choices[Maker][choice[Maker]])continue;
        if(choice[Size] && row.size!=choices[Size][choice[Size]])continue;
        if(std::all_of(words.begin(),words.end(),[&](auto& word){return row.terms.find(word)!=std::wstring::npos;}))
            matches.push_back(i);
    }
    std::sort(matches.begin(),matches.end(),[&](int a,int b){
        const auto& p=rows[a];const auto& q=rows[b];
        if(choice[Sort]>=2 && p.credits!=q.credits){
            if(!p.credits || !q.credits)return p.credits>q.credits;
            return choice[Sort]==2?p.credits>q.credits:p.credits<q.credits;
        }
        return choice[Sort]==1?p.name>q.name:p.name<q.name;
    });
    first=selected=0;
    menu=hot=-1;
    dirty=true;
}

void Index::Reset(){
    query.clear();
    choice={};
    Refresh();
}

void Index::Type(unsigned c){
    if(c<32 || (c>=127 && c<160) || c>0x10ffff || (c>=0xd800 && c<=0xdfff) ||
       query.size()>=32 || (c==' ' && query.empty()))return;
    if(c>0xffff){
        c-=0x10000;
        query.push_back(wchar_t(0xd800+(c>>10)));
        c=0xdc00+(c&1023);
    }
    query.push_back(wchar_t(c));
    Refresh();
}

void Index::Choose(int filter,int item){
    choice[filter]=item%int(choices[filter].size());
    Refresh();
}

void Index::Move(int position){
    if(matches.empty())return;
    selected=std::clamp(position,0,int(matches.size())-1);
    const int row=selected/columns*columns;
    const int start=std::clamp(first,row-visible+columns,row);
    if(start!=first){first=start;dirty=true;}
    hot=-1;
}

void Index::Scroll(int step){
    if(menu>=0){
        option=std::clamp(option+step,0,int(choices[menu].size())-1);
        hot=-1;dirty=true;
        return;
    }
    const int start=std::clamp(first+step*columns,0,LastRow());
    if(start==first)return;
    Move(selected+start-first);
    first=start;
    dirty=true;
}

namespace Grid {
using namespace Gdiplus;
constexpr int width=1584,height=1012;
constexpr int back=3,reset=4,clear=5,previous=6,next=7,card=10,option=100;
inline const RectF search(36,109,459,61);
inline const RectF controls[]={{511,109,335,61},{862,109,232,61},{1110,109,288,61},
    {1294,27,254,58},{1414,109,134,61},{439,109,56,61},{1304,946,113,48},{1435,946,113,48}};
inline RectF Card(int i){return {36.f+510*(i%3),192.f+374*(i/3),492,356};}
inline RectF Option(const Index& ix,int i){
    const auto& button=controls[ix.menu];
    return {button.X,177.f+i*50,button.Width,50};
}
struct Frame {
    float scale,x,y;
    Frame(int w,int h){
        scale=.967f*std::min(float(w)/width,float(h)/height);
        x=(w-width*scale)*.5f;y=(h-height*scale)*.5f;
    }
    int Hit(const Index& ix,double px,double py)const{
        const PointF p(float((px-x)/scale),float((py-y)/scale));
        for(int i=0;i<int(std::size(controls));++i)
            if(controls[i].Contains(p) && (i!=clear || !ix.query.empty()))return i;
        if(ix.menu>=0){
            for(int i=0;i<int(ix.choices[ix.menu].size());++i)if(Option(ix,i).Contains(p))return option+i;
        }else{
            for(int i=0;i<Index::visible && ix.first+i<int(ix.matches.size());++i)
                if(Card(i).Contains(p))return card+i;
        }
        return -1;
    }
};
inline float LegendWidth(float aspect){return std::min(.94f,.79f/aspect);}
constexpr float legendBottom=-.974f,legendWidth=1600.f,legendHeight=70.f;
struct Tool { int key; const wchar_t* label; };
constexpr Tool tools[]={{GLFW_KEY_TAB,L"Tab   Fleet index"},{GLFW_KEY_1,L"1   Exterior"},
                        {GLFW_KEY_2,L"2   Interior"},{GLFW_KEY_B,L"B   Blueprint"},{GLFW_KEY_ESCAPE,L"Esc   Back"}};
constexpr float tabWidth=242.f;

inline const Color ink(7,17,29),panel(16,34,51),edge(47,76,97),cool(165,193,211),
                   accent(119,226,248),white(239,249,255),photo(13,20,30);
using SuitPanel::Text;
inline void Fill(Graphics& g,RectF rect,Color color){
    SolidBrush brush(color);
    g.FillRectangle(&brush,rect);
}
inline void Outline(Graphics& g,RectF rect,Color color){
    Pen pen(color,1.5f);
    g.DrawRectangle(&pen,rect);
}
inline void Arrow(Graphics& g,float x,float y,float side,Color color){
    Pen pen(color,2.5f);
    g.DrawLine(&pen,x-4.f*side,y-8.f,x+4.f*side,y);
    g.DrawLine(&pen,x-4.f*side,y+8.f,x+4.f*side,y);
}

// Decode and downsample each exterior only on its first visible row. Keep
// bytes, not file-backed bitmaps, so reference photos can still be replaced.
inline void Photograph(Graphics& g,int page,Index::Row& row){
    constexpr int w=400,h=225;
    auto& pixels=row.thumbnail;
    if(pixels.empty()){
        pixels.resize(w*h*4);
        Bitmap thumb(w,h,w*4,PixelFormat32bppPARGB,pixels.data());
        Graphics target(&thumb);
        target.Clear(photo);
        const auto path=Manifest().parent_path()/Pages()[page].exterior;
        Bitmap source(path.c_str());
        if(source.GetLastStatus()==Ok && source.GetWidth() && source.GetHeight()){
            target.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            target.DrawImage(&source,0,0,w,h);
        }else Text(target,L"Photo unavailable",0,110,w,22,cool,StringAlignmentCenter);
    }
    Bitmap thumb(w,h,w*4,PixelFormat32bppPARGB,pixels.data());
    g.DrawImage(&thumb,46,0,w,h);
}

inline void PaintCard(Graphics& g,Index& ix,int i){
    const auto page=ix.matches[ix.first+i];
    auto& row=ix.rows[page];
    const auto rect=Card(i);
    const auto state=g.Save();
    g.TranslateTransform(rect.X,rect.Y);
    Fill(g,{0,0,492,225},photo);
    Photograph(g,page,row);
    Fill(g,{0,225,492,131},panel);
    // A clipped maker plate leaves the nose and wing tips unobscured.
    auto font=UiFont::Face(19,true);
    RectF measured;
    g.MeasureString(row.maker.c_str(),-1,&font,PointF(),&measured);
    const float start=492-std::min(287.f,measured.Width+34);
    const PointF badge[]={{start,0},{492,0},{492,39},{start+16,39},{start,23}};
    SolidBrush plate(Color(239,24,48,66));
    g.FillPolygon(&plate,badge,5);
    Fill(g,{486,0,6,39},accent);
    Text(g,row.maker,start+15,19,459-start,19,white,StringAlignmentCenter);
    Text(g,row.name,20,253,418,34,white);
    Arrow(g,461,261,1,accent);
    Text(g,row.role,21,289,451,23,cool,StringAlignmentNear,false);
    Fill(g,{21,311,451,1},edge);
    Text(g,row.size,21,333,113,21,accent);
    if(row.seats){
        Fill(g,{136,324,1,18},edge);
        Text(g,std::to_wstring(row.seats)+(row.seats==1?L" seat":L" seats"),154,333,107,21,white);
    }
    if(row.credits>0)Text(g,Value(row.credits),268,333,203,23,white,StringAlignmentFar);
    Outline(g,{0,0,492,356},edge);
    g.Restore(state);
}

inline void Paint(Graphics& g,Index& ix){
    g.Clear(ink);
    Fill(g,{0,0,width,3},accent);
    // Navigation rose and orbital track on the title rail.
    Pen track(Color(78,146,175),2.f);
    g.DrawEllipse(&track,40,36,46,46);
    SolidBrush marker(accent);
    const PointF rose[]={{63,24},{69,53},{96,59},{69,65},{63,94},{57,65},{30,59},{57,53}};
    g.FillPolygon(&marker,rose,8);
    Text(g,L"Ship catalogue",112,55,429,51,white);
    Text(g,L"Full-health hull values in credits",567,59,690,22,cool,StringAlignmentFar,false);
    for(int i=0;i<=back;++i){
        const auto r=controls[i];
        Fill(g,r,ix.menu==i?Color(22,59,82):panel);
        Outline(g,r,ix.menu==i?accent:edge);
        if(i==back){
            Arrow(g,r.X+26,r.Y+29,-1,accent);
            Text(g,L"Book",r.X+51,r.Y+28,105,25,white);
            Text(g,L"TAB",r.X+155,r.Y+29,77,20,accent,StringAlignmentFar);
        }else{
            const wchar_t* labels[]={L"MAKER",L"SIZE",L"SORT BY"};
            Text(g,labels[i],r.X+16,r.Y+15,r.Width-52,16,accent);
            Text(g,ix.choices[i][ix.choice[i]],r.X+15,r.Y+41,r.Width-61,23,white);
            Pen pen(cool,2.f);
            const float x=r.GetRight()-27,y=r.Y+30;
            g.DrawLine(&pen,x-8,y-4,x,y+4);
            g.DrawLine(&pen,x+8,y-4,x,y+4);
        }
    }
    Fill(g,search,panel);
    Outline(g,search,ix.query.empty()?edge:accent);
    Pen lens(accent,3.f);
    g.DrawEllipse(&lens,55,127,20,20);
    g.DrawLine(&lens,72,144,82,154);
    Text(g,ix.query.empty()?L"Type a name or role":ix.query,100,139,335,24,
         ix.query.empty()?cool:white,StringAlignmentNear,false);
    if(!ix.query.empty())Text(g,L"\u00d7",439,138,56,31,accent,StringAlignmentCenter);
    Outline(g,controls[reset],edge);
    Text(g,L"Reset",1414,139,134,23,accent,StringAlignmentCenter);
    const int count=int(ix.matches.size()),end=std::min(count,ix.first+Index::visible);
    for(int i=0;i<end-ix.first;++i)PaintCard(g,ix,i);
    if(!count){
        Text(g,L"No matching ships",36,498,1512,42,white,StringAlignmentCenter);
        Text(g,L"Try another term or reset the filters.",36,559,1512,26,cool,StringAlignmentCenter,false);
    }
    Text(g,L"Arrows   Navigate       Enter   Open spread       Wheel   Scroll       Del   Reset",
         36,969,933,22,cool,StringAlignmentNear,false);
    const auto range=count?std::to_wstring(ix.first+1)+L"\u2013"+std::to_wstring(end)+
        L"  of  "+std::to_wstring(count)+(count==1?L" ship":L" ships"):L"0 ships";
    Text(g,range,975,970,301,23,white,StringAlignmentFar);
    for(int i:{previous,next}){
        const auto r=controls[i];
        const auto active=i==previous?ix.first>0:end<count;
        Outline(g,r,edge);
        Arrow(g,r.X+r.Width*.5f,r.Y+r.Height*.5f,i==previous?-1.f:1.f,active?accent:edge);
    }
    if(ix.menu>=0){
        const auto& items=ix.choices[ix.menu];
        for(int i=0;i<int(items.size());++i){
            const auto r=Option(ix,i);
            const bool selected=ix.choice[ix.menu]==i;
            Fill(g,r,i==ix.option?Color(37,84,108):Color(11,31,48));
            if(selected)Fill(g,{r.X,r.Y,5,r.Height},accent);
            Text(g,items[i],r.X+17,r.Y+25,r.Width-31,22,selected?accent:white);
        }
        auto bounds=Option(ix,0);
        bounds.Height*=int(items.size());
        Outline(g,bounds,accent);
    }
}
}
}

void WindowManager::CatalogueKey(int key,int action,int mods){
    using namespace ShipCatalogue;
    auto& ix=book.index;
    if(key==GLFW_KEY_TAB){
        if(action==GLFW_PRESS && !catalogue.turn){
            if(ix.open)ix.open=false;
            else{
                catalogue.Toggle(Reader::Book);
                ix.Open(catalogue.spread);
            }
        }
        return;
    }
    if(!ix.open){
        if(key==GLFW_KEY_ESCAPE && catalogue.view!=Reader::Book){
            if(action==GLFW_PRESS)catalogue.Toggle(Reader::Book);
        }else if(key==GLFW_KEY_ESCAPE || key==GLFW_KEY_E || key==GLFW_KEY_I)ReadCatalogue(false);
        else if(key==GLFW_KEY_B || key==GLFW_KEY_1 || key==GLFW_KEY_2){
            if(action==GLFW_PRESS)
                catalogue.Toggle(key==GLFW_KEY_B?Reader::Blueprint:key==GLFW_KEY_1?Reader::Exterior:Reader::Interior);
        }
        else if(key==GLFW_KEY_RIGHT || key==GLFW_KEY_PAGE_DOWN || key==GLFW_KEY_LEFT || key==GLFW_KEY_PAGE_UP)
            catalogue.Flip(key==GLFW_KEY_RIGHT || key==GLFW_KEY_PAGE_DOWN?1:-1,int(Pages().size()));
        return;
    }
    if(key==GLFW_KEY_ESCAPE){
        if(action==GLFW_PRESS){
            if(ix.menu>=0){ix.menu=ix.hot=-1;ix.dirty=true;}
            else ix.open=false;
        }
    }else if(key==GLFW_KEY_ENTER || key==GLFW_KEY_KP_ENTER){
        if(action!=GLFW_PRESS)return;
        if(ix.menu>=0)ix.Choose(ix.menu,ix.option);
        else if(!ix.matches.empty()){
            catalogue.spread=ix.matches[ix.selected];
            ix.open=false;
        }
    }else if(mods&GLFW_MOD_CONTROL && (key==GLFW_KEY_M || key==GLFW_KEY_S || key==GLFW_KEY_V)){
        const int filter=key==GLFW_KEY_M?Index::Maker:key==GLFW_KEY_S?Index::Size:Index::Sort;
        if(action==GLFW_PRESS)ix.Choose(filter,ix.choice[filter]+1);
    }else if(key==GLFW_KEY_BACKSPACE && !ix.query.empty()){
        if(mods&GLFW_MOD_CONTROL)ix.query.clear();
        else{
            ix.query.pop_back();
            if(!ix.query.empty() && (ix.query.back()&0xfc00)==0xd800)ix.query.pop_back();
        }
        ix.Refresh();
    }else if(key==GLFW_KEY_DELETE)ix.Reset();
    else if(ix.menu>=0){
        if(key==GLFW_KEY_UP || key==GLFW_KEY_DOWN)ix.Scroll(key==GLFW_KEY_UP?-1:1);
    }else if(key==GLFW_KEY_LEFT || key==GLFW_KEY_RIGHT)ix.Move(ix.selected+(key==GLFW_KEY_LEFT?-1:1));
    else if(key==GLFW_KEY_UP || key==GLFW_KEY_DOWN)ix.Move(ix.selected+(key==GLFW_KEY_UP?-1:1)*Index::columns);
    else if(key==GLFW_KEY_PAGE_UP || key==GLFW_KEY_PAGE_DOWN)ix.Scroll(key==GLFW_KEY_PAGE_UP?-2:2);
    else if(key==GLFW_KEY_HOME || key==GLFW_KEY_END)ix.Move(key==GLFW_KEY_HOME?0:int(ix.matches.size())-1);
}

void WindowManager::CatalogueMouse(double x,double y,bool click){
    namespace G=ShipCatalogue::Grid;
    auto& ix=book.index;
    if(!click && !ix.open)return;
    int w,h;
    glfwGetWindowSize(window,&w,&h);
    w-=scenePanel.Width();
    if(w<=0 || h<=0)return;
    if(!ix.open){
        if(x<0 || x>=w)return;
        const float extent=G::LegendWidth(float(w)/h)*w;
        const float bottom=(1-G::legendBottom)*h*.5f,left=(w-extent)*.5f;
        if(x>=left && x<left+extent && y>=bottom-extent*G::legendHeight/G::legendWidth && y<=bottom){
            const auto tool=size_t((x-left)*G::legendWidth/(extent*G::tabWidth));
            if(tool<std::size(G::tools))CatalogueKey(G::tools[tool].key,GLFW_PRESS,0);
        }else catalogue.Flip(x<w*.5?-1:1,int(ShipCatalogue::Pages().size()));
        return;
    }
    const int hit=G::Frame(w,h).Hit(ix,x,y);
    ix.hot=hit;
    if(hit>=G::option){
        if(click)ix.Choose(ix.menu,hit-G::option);
        else if(ix.option!=hit-G::option){ix.option=hit-G::option;ix.dirty=true;}
        return;
    }
    if(hit>=G::card)ix.selected=ix.first+hit-G::card;
    if(!click)return;
    if(hit>=0 && hit<G::back){
        ix.menu=ix.menu==hit?-1:hit;
        ix.option=ix.choice[hit];ix.dirty=true;
    }else if(hit==G::back)ix.open=false;
    else if(hit==G::reset)ix.Reset();
    else if(hit==G::clear){ix.query.clear();ix.Refresh();}
    else if(ix.menu>=0){ix.menu=-1;ix.dirty=true;}
    else if(hit==G::previous || hit==G::next)ix.Scroll(hit==G::previous?-2:2);
    else if(hit>=G::card)CatalogueKey(GLFW_KEY_ENTER,GLFW_PRESS,0);
}
