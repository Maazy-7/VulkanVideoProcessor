#pragma once

#include <cstdint>
#include <vector>
#include <stdexcept>
#include <iostream>

class H264BitstreamReader
{
public:
    explicit H264BitstreamReader(const std::vector<uint8_t>& data);

    uint32_t readBit();
    uint32_t readBits(uint32_t count);
    uint32_t readUE();
    int32_t readSE();

    bool moreData() const;

private:
    std::vector<uint8_t> m_data;
    uint32_t m_bitPosition = 0;
};

namespace H264Parser
{
    struct H264NALUnit
    {
        uint32_t offset = 0;
        uint32_t size = 0;
        uint8_t type = 0;
        uint8_t nalRefIdc = 0;
    };


    struct H264VUI 
    {
        //aspect ratio
        bool aspectRatioInfoPresentFlag = false;
        uint8_t aspectRatioIdc = 0;
        uint16_t sarWidth = 0;
        uint16_t sarHeight = 0;

        //overscan
        bool overscanInfoPresentFlag = false;
        bool overscanAppropriateFlag = false;

        //video signal and colour information
        bool videoSignalTypePresentFlag = false;
        uint8_t videoFormat = 5;
        bool videoFullRangeFlag = false;
        bool colourDescriptionPresentFlag = false;
        uint8_t colourPrimaries = 2;
        uint8_t transferCharacteristics = 2;
        uint8_t matrixCoefficients = 2;

        //chroma sample location
        bool chromaLocInfoPresentFlag = false;
        uint32_t chromaSampleLocTypeTopField = 0;
        uint32_t chromaSampleLocTypeBottomField = 0;

        //timing information
        bool timingInfoPresentFlag = false;
        uint32_t numUnitsInTick = 0;
        uint32_t timeScale = 0;
        bool fixedFrameRateFlag = false;

        //HRD parameters
        bool nalHrdParametersPresentFlag = false;
        bool vclHrdParametersPresentFlag = false;
        bool lowDelayHrdFlag = false;

        //picture structure
        bool picStructPresentFlag = false;

        //bitstream restrictions
        bool bitstreamRestrictionFlag = false;
        bool motionVectorsOverPicBoundariesFlag = false;
        uint32_t maxBytesPerPicDenom = 0;
        uint32_t maxBitsPerMbDenom = 0;
        uint32_t log2MaxMvLengthHorizontal = 0;
        uint32_t log2MaxMvLengthVertical = 0;
        uint32_t maxNumReorderFrames = 0;
        uint32_t maxDecFrameBuffering = 0;
    };


    struct H264SPS 
    {
        uint8_t profileIdc = 0;
        uint8_t constraintFlags = 0;
        uint8_t levelIdc = 0;
        uint32_t spsId = 0;

        uint32_t chromaFormatIdc = 1;
        bool separateColourPlaneFlag = false;
        uint32_t bitDepthLumaMinus8 = 0;
        uint32_t bitDepthChromaMinus8 = 0;
        bool qpprimeYZeroTransformBypassFlag = false;

        uint32_t log2MaxFrameNumMinus4 = 0;
        uint32_t picOrderCntType = 0;
        uint32_t log2MaxPicOrderCntLsbMinus4 = 0;
        bool deltaPicOrderAlwaysZeroFlag = false;

        int32_t offsetForNonRefPic = 0;
        int32_t offsetForTopToBottomField = 0;
        std::vector<int32_t> offsetForRefFrame;

        uint32_t maxNumRefFrames = 0;
        bool gapsInFrameNumValueAllowedFlag = false;

        uint32_t picWidthInMbsMinus1 = 0;
        uint32_t picHeightInMapUnitsMinus1 = 0;

        bool frameMbsOnlyFlag = true;
        bool mbAdaptiveFrameFieldFlag = false;
        bool direct8x8InferenceFlag = false;

        bool frameCroppingFlag = false;
        uint32_t frameCropLeftOffset = 0;
        uint32_t frameCropRightOffset = 0;
        uint32_t frameCropTopOffset = 0;
        uint32_t frameCropBottomOffset = 0;

        bool vuiParametersPresentFlag = false;

        uint32_t codedWidth = 0;
        uint32_t codedHeight = 0;
        uint32_t displayWidth = 0;
        uint32_t displayHeight = 0;

        H264VUI vui{};
    };

    uint32_t findStartCode(const uint8_t* data, uint32_t size, uint32_t offset);
    std::vector<uint8_t> extractRBSP(const uint8_t* data, uint32_t size);
    std::vector<H264NALUnit> parseNALUnits(const uint8_t* data, uint32_t size);
    void skipScalingList(H264BitstreamReader& reader, uint32_t size);
    H264SPS parseSPS(const std::vector<uint8_t>& rbsp);
    void skipHRDParameters(H264BitstreamReader& reader);
    H264VUI parseVUI(H264BitstreamReader& reader);
}