#pragma once

#include <cstdint>
#include <vector>
#include <stdexcept>
#include <iostream>
#include <unordered_map>
#include <optional>

#include "VideoFileReader.h"

class H264BitstreamReader
{
public:
    explicit H264BitstreamReader(const std::vector<uint8_t>& data);

    uint32_t readBit();
    uint32_t readBitAt(uint32_t position) const;
    uint32_t readBits(uint32_t count);
    uint32_t readUE();
    int32_t readSE();
    uint32_t getBitPosition() const;

    bool moreData() const;
    bool moreRBSPData() const;
    bool isByteAligned() const;

private:
    std::vector<uint8_t> m_data;
    uint32_t m_bitPosition = 0;
};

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

struct H264PPS 
{
    uint32_t picParameterSetId = 0;
    uint32_t seqParameterSetId = 0;

    bool entropyCodingModeFlag = false;
    bool bottomFieldPicOrderInFramePresentFlag = false;

    uint32_t numSliceGroupsMinus1 = 0;
    uint32_t sliceGroupMapType = 0;

    std::vector<uint32_t> runLengthMinus1;
    std::vector<uint32_t> topLeft;
    std::vector<uint32_t> bottomRight;

    bool sliceGroupChangeDirectionFlag = false;
    uint32_t sliceGroupChangeRateMinus1 = 0;
    uint32_t picSizeInMapUnitsMinus1 = 0;
    std::vector<uint32_t> sliceGroupId;

    uint32_t numRefIdxL0DefaultActiveMinus1 = 0;
    uint32_t numRefIdxL1DefaultActiveMinus1 = 0;

    bool weightedPredFlag = false;
    uint8_t weightedBipredIdc = 0;

    int32_t picInitQpMinus26 = 0;
    int32_t picInitQsMinus26 = 0;
    int32_t chromaQpIndexOffset = 0;

    bool deblockingFilterControlPresentFlag = false;
    bool constrainedIntraPredFlag = false;
    bool redundantPicCntPresentFlag = false;

    //PPS extension
    bool transform8x8ModeFlag = false;
    bool picScalingMatrixPresentFlag = false;
    std::vector<bool> picScalingListPresentFlag;
    int32_t secondChromaQpIndexOffset = 0;
};

struct H264MemoryManagementOperation 
{
    uint32_t operation = 0;
    uint32_t differenceOfPicNumsMinus1 = 0;
    uint32_t longTermPicNum = 0;
    uint32_t longTermFrameIdx = 0;
    uint32_t maxLongTermFrameIdxPlus1 = 0;
};

struct H264DecRefPicMarking 
{
    bool noOutputOfPriorPicsFlag = false;
    bool longTermReferenceFlag = false;
    bool adaptiveRefPicMarkingModeFlag = false;
    std::vector<H264MemoryManagementOperation> operations;
};

struct H264SliceHeader 
{
    uint32_t firstMbInSlice = 0;
    uint32_t sliceType = 0;
    uint32_t picParameterSetId = 0;

    uint32_t colourPlaneId = 0;
    uint32_t frameNum = 0;

    bool fieldPicFlag = false;
    bool bottomFieldFlag = false;

    uint32_t idrPicId = 0;

    uint32_t picOrderCntLsb = 0;
    int32_t deltaPicOrderCntBottom = 0;
    int32_t deltaPicOrderCnt0 = 0;
    int32_t deltaPicOrderCnt1 = 0;

    //reference index configuration
    bool numRefIdxActiveOverrideFlag = false;
    uint32_t numRefIdxL0ActiveMinus1 = 0;
    uint32_t numRefIdxL1ActiveMinus1 = 0;

    //reference list modifications
    bool refPicListModificationFlagL0 = false;
    bool refPicListModificationFlagL1 = false;

    //reference picture marking
    bool noOutputOfPriorPicsFlag = false;
    bool longTermReferenceFlag = false;
    bool adaptiveRefPicMarkingModeFlag = false;

    //CABAC and quantization
    uint32_t cabacInitIdc = 0;
    int32_t sliceQpDelta = 0;

    //deblocking
    uint32_t disableDeblockingFilterIdc = 0;
    int32_t sliceAlphaC0OffsetDiv2 = 0;
    int32_t sliceBetaOffsetDiv2 = 0;

    //other flags
    bool directSpatialMvPredFlag = false;
    uint32_t redundantPicCnt = 0;

    uint32_t headerBitSize = 0;
    uint32_t sliceDataBitOffset = 0;

    bool isIdr = false;
    uint8_t nalRefIdc = 0;
    uint8_t nalUnitType = 0;

    H264DecRefPicMarking decRefPicMarking;
};

struct H264Slice 
{
    H264SliceHeader header;
    uint32_t offset = 0;
    uint32_t size = 0;
};

struct H264Picture 
{
    uint32_t spsId = 0;
    uint32_t ppsId = 0;

    int64_t pts = 0;
    int64_t dts = 0;
    int64_t duration = 0;

    int32_t topFieldOrderCnt = 0;
    int32_t bottomFieldOrderCnt = 0;

    std::vector<H264Slice> slices;
    std::vector<uint8_t> bitstream;
};

class H264Parser 
{
public:

    H264Parser();
    ~H264Parser();

    uint32_t findStartCode(const uint8_t* data, uint32_t size, uint32_t offset);
    std::vector<uint8_t> extractRBSP(const uint8_t* data, uint32_t size);
    std::vector<H264NALUnit> parseNALUnits(const uint8_t* data, uint32_t size);
    void skipScalingList(H264BitstreamReader& reader, uint32_t size);
    H264SPS parseSPS(const std::vector<uint8_t>& rbsp);
    void skipHRDParameters(H264BitstreamReader& reader);
    H264VUI parseVUI(H264BitstreamReader& reader);
    H264PPS parsePPS(const std::vector<uint8_t>& rbsp, const H264SPS& sps);
    H264SliceHeader parseSliceHeader(const std::vector<uint8_t>& rbsp, const H264SPS& sps, const H264PPS& pps, uint8_t nalUnitType, uint8_t nalRefIdc);
    void skipRefPicListModification(H264BitstreamReader& reader);
    H264DecRefPicMarking parseDecRefPicMarking(H264BitstreamReader& reader, bool idr);
    void skipPredWeightTable(H264BitstreamReader& reader, const H264SPS& sps, uint32_t sliceType, uint32_t numRefIdxL0ActiveMinus1, uint32_t numRefIdxL1ActiveMinus1);
    void parseCabacAlignment(H264BitstreamReader& reader);
    std::optional<H264Picture> parsePicture(const AVPacket* packet);
    const H264SPS& getSPS(uint32_t id) const;

private:
    std::unordered_map<uint32_t, H264SPS> m_spsMap;
    std::unordered_map<uint32_t, H264PPS> m_ppsMap;
};