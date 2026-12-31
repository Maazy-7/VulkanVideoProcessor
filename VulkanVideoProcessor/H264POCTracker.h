#pragma once

#include <cstdint>
#include "H264Parser.h"

struct H264POC 
{
    int32_t topFieldOrderCnt = 0;
    int32_t bottomFieldOrderCnt = 0;
};

class H264POCTracker 
{
public:
    H264POC calculate(const H264SPS& sps, const H264SliceHeader& slice);
    void reset();

private:
    uint32_t m_prevFrameNum = 0;
    int64_t m_prevFrameNumOffset = 0;
    uint32_t m_maxFrameNum = 0;
    bool m_initialized = false;
};