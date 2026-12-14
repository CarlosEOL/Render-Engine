#include "PerformanceGraph.h"
#include <algorithm>
#include <cmath>

void PerformanceGraph::Sample(double elapsedSeconds,int pingMs){
    if(!visible){
        // Don't connect two unrelated sessions with a trace across the gap.
        if(count){
            count=newest=frames=width=height=0;
            elapsed=interval=nextUpload=0;
        }
        return;
    }
    if(!std::isfinite(elapsedSeconds) || elapsedSeconds<=0)return;
    if(interval>=.125){
        newest=(newest+1)%capacity;
        interval=0;
        frames=0;
    }
    if(!frames)count=std::min(count+1,capacity);
    elapsed+=elapsedSeconds;
    interval+=elapsedSeconds;
    ++frames;
    // Count real frames over wall time. Averaging instantaneous FPS would
    // give short frames too much weight when the frame rate fluctuates.
    history[newest]={elapsed,float(frames/interval),float(1000.*interval/frames),pingMs};
}

// RenderSpeedToast supplies the shared textured quad, blend state and sampler.
void PerformanceGraph::Draw(unsigned program){
#ifdef _WIN32
    if(!visible || !count)return;
    int viewport[4]{};
    glGetIntegerv(GL_VIEWPORT,viewport);
    const int w=viewport[2],h=viewport[3];
    if(w<=0 || h<=0)return;
    const double now=glfwGetTime();
    if(now>=nextUpload){
        nextUpload=now+.25;
        using namespace Gdiplus;
        using SuitPanel::Text;
        const auto& current=history[newest];
        constexpr float panelW=344,step=56,left=132,right=326;
        const float panelH=(current.pingMs<0?2:3)*step+30;
        const float dpi=std::clamp(GetDpiForWindow(GetActiveWindow())/96.f,1.f,2.f);
        const float scale=std::min({dpi,.94f*w/panelW,.84f*h/panelH});
        const int tw=std::max(1,int(std::round(panelW*scale)));
        const int th=std::max(1,int(std::round(panelH*scale)));
        const bool painted=SuitPanel::Render(tw,th,pixels,[&](Graphics& g){
            g.ScaleTransform(tw/panelW,th/panelH);
            LinearGradientBrush bg(PointF(0,0),PointF(panelW,panelH),
                                   Color(224,14,29,44),Color(211,4,12,23));
            SuitPanel::Round(g,{1,1,panelW-2,panelH-2},12,bg,Color(148,90,133,162));
            Pen grid(Color(76,109,143,169)),divider(Color(106,90,124,152));
            const float mid=(left+right)*.5f;
            auto row=[&](int index,const wchar_t* label,Color ink,auto read){
                const float top=16+index*step,bottom=top+35;
                const float value=read(current);
                wchar_t number[40];
                swprintf_s(number,index==0?L"%.0f":index==1?L"%.1f ms":L"%.0f ms",value);
                Text(g,label,16,top+5,80,13,ink);
                Text(g,number,16,bottom-6,83,20,SuitPanel::white);
                if(index)g.DrawLine(&divider,16.f,top-10,right,top-10);
                for(float x:{left,mid,right})g.DrawLine(&grid,x,top,x,bottom);
                for(float y:{top,(top+bottom)*.5f,bottom})g.DrawLine(&grid,left,y,right,y);

                // A missing ping breaks the network trace. Keep the time
                // spacing of slow frames and never fill gaps with zeroes.
                std::array<PointF,capacity> points;
                int n=0;
                float peak=0;
                for(int age=0;age<count;++age){
                    const auto& sample=history[(newest+capacity-age)%capacity];
                    const double ago=elapsed-sample.time;
                    const float v=read(sample);
                    if(ago>seconds || v<0)break;
                    points[n++]={right-float(ago/seconds)*(right-left),v};
                    peak=std::max(peak,v);
                }
                const float unit=index==0?30.f:10.f;
                const float ceiling=unit*std::max(1.f,std::ceil(peak/unit));
                swprintf_s(number,L"%.0f",ceiling);
                Text(g,number,99,top,26,11,SuitPanel::sub,StringAlignmentFar,false);
                Text(g,L"0",99,bottom,26,11,SuitPanel::sub,StringAlignmentFar,false);
                if(!n)return;
                for(int i=0;i<n;++i)points[i].Y=bottom-(bottom-top)*points[i].Y/ceiling;
                Pen trace(ink,1.8f);
                trace.SetLineJoin(LineJoinRound);
                if(n>1)g.DrawLines(&trace,points.data(),n);
                SolidBrush dot(ink);
                g.FillEllipse(&dot,right-2.6f,points[0].Y-2.6f,5.2f,5.2f);
            };
            row(0,L"FPS",SuitPanel::cyan,[](const Reading& r){return r.fps;});
            row(1,L"Frame time",Color(255,199,117),[](const Reading& r){return r.frameMs;});
            if(current.pingMs>=0)
                row(2,L"Ping",Color(195,174,255),[](const Reading& r){return float(r.pingMs);});
            Text(g,L"-10 s",left-8,panelH-16,45,12,SuitPanel::sub);
            Text(g,L"-5 s",mid-22,panelH-16,44,12,SuitPanel::sub,StringAlignmentCenter);
            Text(g,L"Now",right-43,panelH-16,45,12,SuitPanel::sub,StringAlignmentFar);
        });
        if(painted){
#ifndef RENDER_ENGINE_DX12
            if(texture && width==tw && height==th){
                glBindTexture(GL_TEXTURE_2D,texture);
                glTexSubImage2D(GL_TEXTURE_2D,0,0,0,tw,th,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            }else
#endif
                UploadPanel(texture,tw,th,pixels);
            width=tw;
            height=th;
        }
    }
    if(!texture || !width || !height)return;
    const float scale=std::min({1.f,.94f*w/width,.84f*h/height});
    const float sx=width*scale/w,sy=height*scale/h;
    glUniform4f(glGetUniformLocation(program,"bounds"),.96f-sx,.94f-sy,sx,sy);
    glUniform1f(glGetUniformLocation(program,"opacity"),1.f);
    glBindTexture(GL_TEXTURE_2D,texture);
    glDrawArrays(GL_TRIANGLES,0,6);
#endif
}

void PerformanceGraph::Release(){
    if(texture)glDeleteTextures(1,&texture);
    *this={};
}
