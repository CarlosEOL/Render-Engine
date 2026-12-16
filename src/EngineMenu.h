#pragma once
#include <deque>
#include <functional>
#include <string>
#include <vector>
#include "Keybinds.h"

// The menu is part of the scene overlay. Input never opens a modal popup.
class EngineMenu {
public:
    struct Page;
    struct Item {
        int id;
        std::wstring text;
        Page* sub=nullptr;
        bool checked=false,enabled=true;
        int slider=-1;
        int binding=-1;
    };
    struct Page {
        std::vector<Item> items;
        // Rebuild a live list on entry, then keep the rows stable under the cursor.
        std::function<void(Page&)> onOpen;
        void Add(int id,std::wstring text,bool checked=false,bool enabled=true){
            items.push_back({id,std::move(text),nullptr,checked,enabled});
        }
        void Slider(int id,std::wstring label,int value);
        void Group(Page* child,std::wstring text){items.push_back({0,std::move(text),child});}
        void Separator(){items.push_back({0,L"",nullptr,false,false});}
    };
    Page root;
    Keybinds bindings;
    void AddSettings(std::wstring file,Page* performance=nullptr);
    bool Capturing()const{return capture>=0;}
    bool CaptureKey(int key,int mods);
    Page* NewPage(){return &pages.emplace_back();}
    void Check(int id,bool on);
    void SetSlider(int id,int value);
    int SliderValue(int id)const;
    void Radio(int first,int last,int selected);
    void Enable(int id,bool on);
    bool Checked(int id)const;
    bool Enabled(int id)const;
    void Reset();
    void Resize(int width,int height,int dpi);
    void Move(int x,int y);
    void Advance(float seconds);
    bool Click(int& command);
    bool Key(int key,int& command);
    bool Scroll(double amount);
    bool Open()const{return tab>=0;}
    bool Visible()const{return slide>0;}
    float Reveal()const{return slide;}
    void Create(void* parent);
    void Update(float seconds,bool allowed);
    void Composite(void* dc);
    void* Layer()const{return layer;}
    void Release();
private:
    std::deque<Page> pages;
    std::vector<const Item*> path;
    int width=0,height=0,dpi=0,bar=0,row=0,panel=0,span=0;
    int tab=-1,hot=-1,hover=-1,first=0,px=-1,py=-1;
    int dragValue=-1,grabOffset=0;
    int capture=-1,swapWith=-1;
    std::wstring settingsFile,bindingMessage;
    void EndCapture();
    bool SaveBindings(const Keybinds::Layout& layout);
    float slide=0,linger=0;
    bool dirty=true,show=false,keyboard=false;
    void *owner=nullptr,*layer=nullptr;
    int lastTop=-1,lastLeft=-1;
    bool shown=false;
    int Top()const;
    int TabX(int i)const;
    int PanelX()const;
    int TrackLeft()const;
    int TrackRight()const;
    void DragSlider(int x);
    int FinishSlider(bool commit);
    int Capacity()const;
    int Count()const;
    const Item* Entry(int i)const;
    void Select(int index);
    void Activate(int& command);

};
