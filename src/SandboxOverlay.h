#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <glad/glad.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>
#include "SuitInventoryPanel.h"
#ifdef RENDER_ENGINE_DX12
#include "dx12/Dx12SceneBridge.h"
#endif

unsigned int compileShaderProgram(const char*,const char*);

// Paint at window resolution after the scene's exposure and reconstruction passes.
struct SandboxOverlay {
    void Draw(int w,int h,const std::string& subject,const std::string& info,
              double time,double duration,bool playing,float speed,bool help){
        if(w<200 || h<160)return;
        if(!program)Initialize();
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(program);
        glActiveTexture(GL_TEXTURE0);
        glBindVertexArray(vao);

        const auto draw=[&](const Panel& panel,int x,int y){
            glUniform4f(bounds,2.f*x/w-1,1-2.f*(y+panel.h)/h,2.f*panel.w/w,2.f*panel.h/h);
            glBindTexture(GL_TEXTURE_2D,panel.texture);
            glDrawArrays(GL_TRIANGLES,0,6);
        };
        const bool resized=w!=width || h!=height;
        width=w;
        height=h;
        const float scale=std::clamp(std::min(w/1440.f,h/900.f),1.f,1.65f);
        const int margin=int(18*scale);
        if(resized || subject!=lastSubject || info!=lastInfo){
            Caption(w-2*margin,scale,Wide(subject),Wide(info));
            lastSubject=subject;
            lastInfo=info;
        }
        if(help){
            const float fit=std::min({scale,(w-24)/800.f,(h-96)/480.f});
            if(guide.w!=int(800*fit) || guide.h!=int(480*fit))Controls(fit);
            const int top=std::min((h-guide.h)/2,h-84-guide.h);
            if(top>margin+caption.h+8)draw(caption,margin,margin);
            draw(guide,(w-guide.w)/2,top);
        }else draw(caption,margin,margin);

        // A paused view can orbit and relight without re-rasterizing any text.
        const Playback current{time,duration,speed,playing,help};
        if(resized || current!=previous){
            Timeline(w,current);
            previous=current;
        }
        draw(strip,(w-strip.w)/2,h-strip.h-12);
        glBindVertexArray(0);
        glBindTexture(GL_TEXTURE_2D,0);
        glUseProgram(0);
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        glEnable(GL_DEPTH_TEST);
    }

    void Release(){
        for(auto* panel:{&caption,&strip,&guide})
            if(panel->texture)glDeleteTextures(1,&panel->texture);
        if(vao)glDeleteVertexArrays(1,&vao);
        if(program)glDeleteProgram(program);
        *this={};
    }

private:
    struct Panel {unsigned texture=0;int w=0,h=0;} caption,strip,guide;
    struct Playback {
        double time,duration;
        float speed;
        bool playing,help;
        bool operator==(const Playback&)const=default;
    } previous{};
    int width=0,height=0,bounds=-1;
    unsigned program=0,vao=0;
    std::string lastSubject,lastInfo;
    std::vector<unsigned char> pixels;

    void Initialize(){
        program=compileShaderProgram(R"(#version 330 core
uniform vec4 bounds;
out vec2 uv;
void main(){
    const vec2 corners[6]=vec2[6](vec2(0,0),vec2(1,0),vec2(1,1),
                                  vec2(0,0),vec2(1,1),vec2(0,1));
    vec2 p=corners[gl_VertexID];
    uv=vec2(p.x,1.0-p.y);
    gl_Position=vec4(bounds.xy+p*bounds.zw,0.0,1.0);
})",R"(#version 330 core
in vec2 uv;
out vec4 fragColor;
uniform sampler2D overlay;
void main(){fragColor=texture(overlay,uv);})");
        int linked=0;
        if(program)glGetProgramiv(program,GL_LINK_STATUS,&linked);
        if(!linked || !SuitPanel::DrawingReady())throw std::runtime_error("Cannot initialize sandbox controls");
        glUseProgram(program);
        glUniform1i(glGetUniformLocation(program,"overlay"),0);
        bounds=glGetUniformLocation(program,"bounds");
        glGenVertexArrays(1,&vao);
        glBindVertexArray(vao);
#ifdef RENDER_ENGINE_DX12
        NativeDX12::PrepareOverlay(program);
#endif
    }

    template<class Paint>
    void Upload(Panel& panel,int w,int h,Paint paint){
        if(!SuitPanel::Render(w,h,pixels,paint))throw std::runtime_error("Cannot paint sandbox controls");
        if(!panel.texture){
            glGenTextures(1,&panel.texture);
            glBindTexture(GL_TEXTURE_2D,panel.texture);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        }else glBindTexture(GL_TEXTURE_2D,panel.texture);
#ifndef RENDER_ENGINE_DX12
        if(w==panel.w && h==panel.h)
            glTexSubImage2D(GL_TEXTURE_2D,0,0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
        else
#endif
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
        panel.w=w;
        panel.h=h;
    }

    static std::wstring Wide(const std::string& text){
        std::wstring result(text.size(),L'\0');
        if(!text.empty())result.resize(MultiByteToWideChar(CP_UTF8,0,text.data(),int(text.size()),
                                                            result.data(),int(result.size())));
        return result;
    }

    static void Backing(Gdiplus::Graphics& g,float w,float h){
        using namespace Gdiplus;
        LinearGradientBrush shade(PointF(0,0),PointF(0,h),Color(233,17,30,42),Color(226,6,14,24));
        SuitPanel::Round(g,{1,1,w-2,h-2},11,shade,Color(130,88,118,136));
    }

    void Caption(int available,float scale,const std::wstring& subject,const std::wstring& info){
        using namespace Gdiplus;
        Bitmap sample(1,1);
        Graphics measure(&sample);
        const auto span=[&](const std::wstring& text,const wchar_t* face,float size){
            Font font(face,size,FontStyleRegular,UnitPixel);
            RectF rect;
            measure.MeasureString(text.c_str(),-1,&font,PointF(0,0),StringFormat::GenericTypographic(),&rect);
            return rect.Width;
        };
        const float line=std::max(span(subject,L"Segoe UI Semibold",20),span(info,L"Segoe UI",14));
        const int w=std::min(available,int(std::ceil((line+48)*scale)));
        Upload(caption,w,int(70*scale),[&](Graphics& g){
            g.ScaleTransform(scale,scale);
            Backing(g,w/scale,70);
            SuitPanel::Box(g,{14,16,3,38},1.5f,SuitPanel::cyan);
            SuitPanel::Text(g,subject,29,24,w/scale-44,20,SuitPanel::white);
            SuitPanel::Text(g,info,29,48,w/scale-44,14,SuitPanel::sub,StringAlignmentNear,false);
        });
    }

    void Timeline(int w,const Playback& p){
        using namespace Gdiplus;
        using namespace SuitPanel;
        // Match the mouse scrub range even when the viewport has an odd width.
        const int inset=w/10-18;
        const float span=float(w-2*inset),left=.1f*w-inset,right=span-left;
        const float fraction=p.duration>0?float(std::clamp(p.time/p.duration,0.,1.)):0;
        Upload(strip,int(span),60,[&](Graphics& g){
            Backing(g,span,60);
            SolidBrush accent(cyan);
            if(p.playing){
                PointF triangle[]={{left,13},{left+10,19},{left,25}};
                g.FillPolygon(&accent,triangle,3);
            }else{
                g.FillRectangle(&accent,left,13.f,3.f,12.f);
                g.FillRectangle(&accent,left+6,13.f,3.f,12.f);
            }
            wchar_t clock[64],rate[24];
            swprintf_s(clock,L"%.2f  /  %.2f s",p.time,p.duration);
            swprintf_s(rate,L"%.3g\u00d7",p.speed);
            float cursor=left+18;
            if(span>330){
                Text(g,p.playing?L"Playing":L"Paused",cursor,19,60,14,cyan);
                cursor+=69;
            }
            Text(g,clock,cursor,19,std::min(130.f,right-cursor-48),14,white);
            Text(g,rate,std::min(cursor+134,right-42),19,45,14,cyan);
            if(span>=410){
                Key(g,L"F1",right-86,19,false,28);
                Text(g,p.help?L"Close":L"Controls",right-51,19,52,13,white);
            }
            if(span>=555){
                Key(g,L"F2",right-174,19,false,28);
                Text(g,L"Hide",right-139,19,44,13,sub);
            }
            if(span>=705){
                Key(g,L"\u2190  \u2192",right-296,19,false,46);
                Text(g,L"Frame",right-242,19,55,13,sub);
            }
            if(span>=860){
                Key(g,L"Space",right-425,19,false,53);
                Text(g,p.playing?L"Pause":L"Play",right-363,19,49,13,sub);
            }
            const float x=left+fraction*(right-left);
            Box(g,{left,41,right-left,4},2,Color(61,80,96));
            if(x>left)g.FillRectangle(&accent,left,41.f,x-left,4.f);
            SolidBrush halo(Color(60,105,241,224));
            g.FillEllipse(&halo,x-9,34.f,18.f,18.f);
            g.FillEllipse(&accent,x-5,38.f,10.f,10.f);
        });
    }

    void Controls(float scale){
        using namespace Gdiplus;
        using namespace SuitPanel;
        Upload(guide,int(800*scale),int(480*scale),[&](Graphics& g){
            g.ScaleTransform(scale,scale);
            Backing(g,800,480);
            Text(g,L"Sandbox controls",25,31,400,22,white);
            Key(g,L"F1",697,31,false,30);
            Text(g,L"Close",737,31,44,14,sub);
            const auto column=[&](float x,const wchar_t* title){
                Text(g,title,x,76,235,16,cyan);
            };
            const auto row=[&](float x,int i,const wchar_t* key,const wchar_t* label,float size=54){
                const float y=110.f+30*i;
                Key(g,key,x,y,false,size);
                Text(g,label,x+size+11,y,230-size,14,white,StringAlignmentNear,false);
            };
            column(25,L"Camera and playback");
            row(25,0,L"Left drag",L"Orbit",78);
            row(25,1,L"Right drag",L"Pan",78);
            row(25,2,L"Wheel",L"Zoom",78);
            row(25,3,L"R",L"Reset camera",78);
            row(25,4,L"Space",L"Play or pause",78);
            row(25,5,L"\u2190   \u2192",L"Step one frame",78);
            row(25,6,L"[    ]",L"Playback speed",78);
            row(25,7,L"Timeline",L"Drag to seek",78);
            row(25,8,L"J   K",L"Hands or face",78);
            row(25,9,L"N",L"Change lens",78);
            column(285,L"Models and animation");
            row(285,0,L"\u2191   \u2193",L"Change subject");
            row(285,1,L"Tab",L"Next category");
            row(285,2,L"M / Z",L"Body / face preset");
            row(285,3,L"C",L"Suit, civilian or mixed");
            row(285,4,L"H / X",L"Hair / clothing set");
            row(285,5,L"1  2  3",L"Idle, walk, run");
            row(285,6,L"4  5  6",L"Sneak, crouch, jump");
            row(285,7,L"7  8",L"Scan, hold hands");
            row(285,8,L"P",L"Personality");
            row(285,9,L"V",L"Raise or lower visor");
            column(550,L"Scene and lighting");
            row(550,0,L"B / Y",L"Scene / Earth clouds");
            row(550,1,L"L",L"Lighting");
            row(550,2,L"F",L"Flashlight");
            row(550,3,L"T",L"HDR and auto exposure");
            row(550,4,L"+   \u2212",L"Exposure (EV)");
            row(550,5,L"O",L"Ambient occlusion");
            row(550,6,L"G",L"Ray tracing (DX12)");
            row(550,7,L"D",L"DLSS (DX12)");
            row(550,8,L"W",L"Wireframe");
            row(550,9,L"XML",L"Drop appearance file");
            Pen rule(Color(64,119,155,175));
            g.DrawLine(&rule,25,56,775,56);
            g.DrawLine(&rule,25,428,775,428);
            Key(g,L"F2",25,453,false,34);
            Text(g,L"Hide overlay",69,453,160,14,sub);
            Key(g,L"F12",285,453,false,40);
            Text(g,L"Save PNG",335,453,160,14,sub);
            Key(g,L"Esc",550,453,false,40);
            Text(g,L"Quit",600,453,120,14,sub);
        });
    }
};
