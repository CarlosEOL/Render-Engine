#pragma once
#include <array>
#include <vector>

class PerformanceGraph {
public:
    bool visible=false;
    void Sample(double elapsedSeconds,int pingMs);
    void Draw(unsigned program);
    void Release();

private:
    // Eight samples per second, plus the current partial interval.
    static constexpr int seconds=10,capacity=8*seconds+1;
    struct Reading {
        double time;
        float fps,frameMs;
        int pingMs;
    };
    std::array<Reading,capacity> history{};
    int newest=0,count=0,frames=0;
    double elapsed=0,interval=0,nextUpload=0;
    unsigned texture=0;
    int width=0,height=0;
    std::vector<unsigned char> pixels;
};
