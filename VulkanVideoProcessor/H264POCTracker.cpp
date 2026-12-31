#include "H264POCTracker.h"

#include <stdexcept>
#include <limits>

void H264POCTracker::reset() 
{
    m_prevFrameNum = 0;
    m_prevFrameNumOffset = 0;
    m_maxFrameNum = 0;
    m_initialized = false;
}

H264POC H264POCTracker::calculate(const H264SPS& sps, const H264SliceHeader& slice) 
{
    if (sps.picOrderCntType != 2) { throw std::runtime_error("Unsupported POC type"); }
    if (!sps.frameMbsOnlyFlag || slice.fieldPicFlag) { throw std::runtime_error("Interlaced video not supported"); }
    if (sps.log2MaxFrameNumMinus4 > 12) { throw std::runtime_error("Invalid frame number bit count"); }

    for (const auto& operation : slice.decRefPicMarking.operations) 
    {
        if (operation.operation == 5) { throw std::runtime_error("MMCO 5 not supported yet"); }
    }

    uint32_t maxFrameNum = 1u << (sps.log2MaxFrameNumMinus4 + 4);

    if (slice.frameNum >= maxFrameNum) { throw std::runtime_error("Invalid frame number"); }

    //IDR picture resets picture numbering.
    if (slice.isIdr) 
    {
        reset();

        m_maxFrameNum = maxFrameNum;
        m_initialized = true;

        return { 0, 0 };
    }

    if (!m_initialized) { throw std::runtime_error("Expected an IDR picture first"); }
    if (m_maxFrameNum != maxFrameNum) { throw std::runtime_error("Frame number configuration changed"); }

    int64_t frameNumOffset = m_prevFrameNumOffset;

    //detect frame number wraparound.
    if (slice.frameNum < m_prevFrameNum) 
    {
        frameNumOffset += maxFrameNum;
    }

    int64_t poc = 2 * (frameNumOffset + slice.frameNum);

    //non-reference pictures have an odd POC.
    if (slice.nalRefIdc == 0) { poc--; }

    if (poc < std::numeric_limits<int32_t>::min() ||
        poc > std::numeric_limits<int32_t>::max()) 
    {
        throw std::runtime_error("POC out of range");
    }

    //preserve state for the next picture in decode order.
    m_prevFrameNum = slice.frameNum;
    m_prevFrameNumOffset = frameNumOffset;

    return { static_cast<int32_t>(poc), static_cast<int32_t>(poc) };
}