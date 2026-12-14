#pragma once
#include "Multiplayer.h"
#include <algorithm>
#include <iostream>
#include <string>
#include <vector>
#include <windows.h>

namespace Multiplayer {
// A console can also be a redirected log. Reserve rows only on a real
// screen buffer and leave the normal log cursor below the live display.
class SessionConsole {
    int first=-1, reserved=0;
public:
    static void AppendPlayers(std::vector<std::string>& rows,const Session& session,double seconds){
        if(session.Active()){
            const auto self=session.Self();
            const auto append=[&](unsigned id){
                if(id>=MaxPlayers || !session.PlayerConnected(id))return;
                const int ms=session.PingMs(id);
                auto line=std::string("Ping  ")+(ms<0?"--":std::to_string(ms))+" ms  ["+
                    std::to_string(id+1)+"] "+session.PlayerName(id);
                if(!id)line+=" (host)";
                else if(id==self)line+=" (you)";
                if(auto where=session.PlayerLocation(id,seconds);!where.empty())line+="  |  "+where;
                rows.push_back(std::move(line));
            };
            append(self);
            for(unsigned id=0;id<MaxPlayers;++id)if(id!=self)append(id);
            if(session.Client() && self>=MaxPlayers)rows.emplace_back("Ping  -- ms  Connecting...");
        }
    }
    void Refresh(HANDLE output,const Session& session,double seconds,std::vector<std::string> rows={}){
        CONSOLE_SCREEN_BUFFER_INFO info{};
        if(!GetConsoleScreenBufferInfo(output,&info) || info.dwSize.Y<2)return;
        AppendPlayers(rows,session,seconds);

        const int needed=std::min(int(rows.size()),int(info.dwSize.Y)-1);
        if(first+reserved>=info.dwSize.Y || (needed>reserved && info.dwCursorPosition.Y!=first+reserved)){
            // A normal log entry may have followed this block. Grow below
            // it instead of overwriting the entry with a new player.
            if(first>=0 && first+reserved<info.dwSize.Y){
                DWORD cleared;
                for(int i=0;i<reserved;++i)
                    FillConsoleOutputCharacterW(output,L' ',info.dwSize.X,{0,SHORT(first+i)},&cleared);
            }
            first=-1;reserved=0;
        }
        DWORD written=0;
        if(needed>reserved){
            std::cout.flush();
            std::wstring space;
            for(int i=reserved;i<needed;++i)space+=L"\r\n";
            if(!WriteConsoleW(output,space.data(),DWORD(space.size()),&written,nullptr) ||
               !GetConsoleScreenBufferInfo(output,&info) || info.dwCursorPosition.Y<needed)return;
            first=info.dwCursorPosition.Y-needed;
            reserved=needed;
        }
        for(int i=0;i<reserved;++i){
            std::wstring text(info.dwSize.X,L' ');
            if(i<needed && !rows[i].empty()){
                // Chat names are UTF-8, independent of the CMD code page.
                const auto& line=rows[i];
                text.resize(std::max(text.size(),line.size()));
                MultiByteToWideChar(CP_UTF8,0,line.data(),int(line.size()),text.data(),int(text.size()));
            }
            WriteConsoleOutputCharacterW(output,text.data(),info.dwSize.X,{0,SHORT(first+i)},&written);
        }
    }
};
}
