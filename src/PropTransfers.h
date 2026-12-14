#pragma once
#include "SharedProp.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

namespace Multiplayer {
// One catalog per authenticated game session. Connections retain only a
// cursor into the shared catalog and at most one partially received model.
class PropTransfers {
    static constexpr size_t CatalogBudget=32*1024*1024;
    static constexpr size_t LegacyVertices=60000*3;
    static constexpr size_t Chunk=16384,Header=5;
    static constexpr unsigned Upload=255;
    static constexpr double BytesPerSecond=1024.*1024.;
    static_assert(SharedProp::limit<Upload && SharedProp::maxBytes<=UINT32_MAX);
    SharedProp::Catalog catalog;
    // The host checks drifting cargo on each pose update. Immutable models
    // only need their collision dimensions calculated once per transfer.
    std::array<glm::vec3,SharedProp::limit> halfSizes{};
    std::vector<std::string> encoded;
    std::deque<std::string> uploads;
    size_t total=0;
    bool Store(std::string bytes){
        if(encoded.size()>=SharedProp::limit || bytes.size()>CatalogBudget-total)return false;
        auto model=SharedProp::Decode(bytes);
        if(!model)return false;
        halfSizes[catalog.size()]=SharedProp::Half(*model);
        total+=bytes.size();
        catalog.push_back(std::move(model));
        encoded.push_back(std::move(bytes));
        return true;
    }
    bool Known(const std::string& bytes)const{
        return std::find(encoded.begin(),encoded.end(),bytes)!=encoded.end();
    }
public:
    static constexpr size_t MaxFrame=Header+Chunk;
    struct Pipe {
        unsigned index=0,receiving=0;
        size_t offset=0,expected=0;
        std::string partial;
        double sendAfter=0,lastPart=0;
        bool awaitingReply=false,largeProps=false;
        bool Expired(double now)const{return !partial.empty() && now-lastPart>30.;}
    };
    // Retained across TCP reconnects for the same session ticket. Charge a
    // minimum per model too, so tiny submissions cannot monopolize decoding.
    struct Allowance {
        double last=0,credit=BytesPerSecond;
        bool Spend(size_t bytes,bool first,double now){
            credit=std::min(BytesPerSecond,credit+std::max(0.,now-last)*BytesPerSecond*2.);
            last=now;
            credit-=first?128.*1024.:double(bytes);
            return credit>=0;
        }
    };
    const SharedProp::Catalog& Models()const{return catalog;}
    glm::vec3 HalfSize(size_t index)const{return halfSizes[index];}
    bool Submit(const SharedProp::Asset& model,bool hosting,bool largeProps){
        if(!model || (!hosting && !largeProps && model->vertices.size()>LegacyVertices))return false;
        auto bytes=SharedProp::Encode(*model);
        if(bytes.empty() || bytes.size()>SharedProp::maxBytes)return false;
        if(Known(bytes) || std::find(uploads.begin(),uploads.end(),bytes)!=uploads.end())return true;
        if(hosting)return Store(std::move(bytes));
        if(uploads.size()>=2 || encoded.size()>=SharedProp::limit || bytes.size()>CatalogBudget-total)return false;
        uploads.push_back(std::move(bytes));
        return true;
    }
    bool Pending(const Pipe& pipe,bool hosting)const{
        if(!hosting)return !uploads.empty() && !pipe.awaitingReply;
        // Slot IDs form a contiguous prefix. Skipping a large model would
        // assign the wrong ID to everything following it on an older peer.
        return pipe.index<catalog.size() && (pipe.largeProps || catalog[pipe.index]->vertices.size()<=LegacyVertices);
    }
    // Outer framing is TCP chat's length and tag. The inner header is an
    // index (clients may only submit 255) and a little-endian total length.
    bool Next(Pipe& pipe,bool hosting,double now,std::string& frame)const{
        if(!Pending(pipe,hosting) || now<pipe.sendAfter)return false;
        const auto& bytes=hosting?encoded[pipe.index]:uploads.front();
        const auto length=std::uint32_t(bytes.size());
        const auto n=std::min(Chunk,bytes.size()-pipe.offset);
        frame.assign(1,char(hosting?pipe.index:Upload));
        frame.append(reinterpret_cast<const char*>(&length),sizeof(length));
        frame.append(bytes,pipe.offset,n);
        pipe.sendAfter=now+double(n)/BytesPerSecond;
        pipe.offset+=n;
        if(pipe.offset==bytes.size()){
            pipe.offset=0;
            if(hosting)++pipe.index;
            else pipe.awaitingReply=true;
        }
        return true;
    }
    enum class Result { Invalid, Continue, Accepted, Rejected };
    Result Receive(Pipe& pipe,Allowance* sender,std::string_view frame,double now){
        if(frame.size()<=Header || frame.size()>MaxFrame)return Result::Invalid;
        const unsigned id=std::uint8_t(frame[0]);
        std::uint32_t length;
        std::memcpy(&length,frame.data()+1,sizeof(length));
        frame.remove_prefix(Header);
        if(!length || length>SharedProp::maxBytes ||
           (sender?id!=Upload:id>encoded.size() || id>=SharedProp::limit))return Result::Invalid;
        const bool first=pipe.partial.empty();
        if(!first && (pipe.receiving!=id || pipe.expected!=length))return Result::Invalid;
        if(frame.size()!=std::min(Chunk,length-pipe.partial.size()))return Result::Invalid;
        if(sender && !sender->Spend(frame.size(),first,now))return Result::Invalid;
        if(first){
            pipe.receiving=id;pipe.expected=length;
            pipe.partial.reserve(length);
        }
        pipe.partial.append(frame);
        pipe.lastPart=now;
        if(pipe.partial.size()<pipe.expected)return Result::Continue;
        std::string bytes;
        bytes.swap(pipe.partial);
        if(sender){
            if(Known(bytes) || Store(std::move(bytes)))return Result::Accepted;
            return Result::Rejected;
        }
        // On a TCP reconnect the same server replays its immutable prefix.
        if(id<encoded.size())return encoded[id]==bytes?Result::Continue:Result::Invalid;
        return Store(std::move(bytes))?Result::Continue:Result::Invalid;
    }
    bool Acknowledge(Pipe& pipe){
        if(!pipe.awaitingReply || uploads.empty())return false;
        pipe.awaitingReply=false;
        uploads.pop_front();
        return true;
    }
};
}
