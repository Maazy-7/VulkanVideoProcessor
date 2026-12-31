#include "H264Parser.h"

H264BitstreamReader::H264BitstreamReader(const std::vector<uint8_t>& data)
    : m_data(data)
{

}

uint32_t H264BitstreamReader::readBit()
{
    if (m_bitPosition >= m_data.size() * 8) { throw std::runtime_error("H264 bitstream exhausted"); }

    uint32_t byteIndex = m_bitPosition / 8;
    uint32_t bitIndex = 7 - (m_bitPosition % 8);

    uint32_t bit = (m_data[byteIndex] >> bitIndex) & 1;
    m_bitPosition++;

    return bit;
}

uint32_t H264BitstreamReader::readBitAt(uint32_t position) const
{
    if (position >= m_data.size() * 8) { throw std::runtime_error("Bitstream exhausted"); }

    uint32_t byteIndex = position / 8;
    uint32_t bitIndex = 7 - (position % 8);

    return (m_data[byteIndex] >> bitIndex) & 1;
}

uint32_t H264BitstreamReader::readBits(uint32_t count)
{
    if (count > 32) { throw std::runtime_error("Cannot read more than 32 bits"); }

    uint32_t value = 0;

    for (uint32_t i = 0; i < count; i++)
    {
        value = (value << 1) | readBit();
    }

    return value;
}

uint32_t H264BitstreamReader::readUE()
{
    uint32_t leadingZeroBits = 0;

    while (readBit() == 0)
    {
        leadingZeroBits++;
        if (leadingZeroBits > 31) { throw std::runtime_error("Invalid Exp-Golomb value"); }
    }

    uint32_t suffix = leadingZeroBits > 0 ? readBits(leadingZeroBits) : 0;

    return ((1u << leadingZeroBits) - 1) + suffix;
}

int32_t H264BitstreamReader::readSE()
{
    uint32_t codeNum = readUE();

    int32_t value = static_cast<int32_t>((codeNum + 1) / 2);

    return (codeNum % 2 == 0) ? -value : value;
}

uint32_t H264BitstreamReader::getBitPosition() const
{
    return m_bitPosition;
}

bool H264BitstreamReader::moreData() const
{
    return m_bitPosition < m_data.size() * 8;
}

bool H264BitstreamReader::moreRBSPData() const
{
    if (m_bitPosition >= m_data.size() * 8) { return false; }

    //if the remaining bits are exactly rbsp_trailing_bits, no syntax data remains.
    if (readBitAt(m_bitPosition) != 1) { return true; }

    for (uint32_t i = m_bitPosition + 1; i < m_data.size() * 8; i++) 
    {
        if (readBitAt(i) != 0) return true;
    }

    return false;
}

bool H264BitstreamReader::isByteAligned() const
{
    return (m_bitPosition % 8) == 0;
}

H264Parser::H264Parser()
{
}

H264Parser::~H264Parser()
{
}

uint32_t H264Parser::findStartCode(const uint8_t* data, uint32_t size, uint32_t offset)
{
    for (uint32_t i = offset; i + 2 < size; i++) 
    {
        if (data[i] == 0 && data[i + 1] == 0) 
        {
            if (data[i + 2] == 1) { return i; }
            if (i + 3 < size && data[i + 2] == 0 && data[i + 3] == 1) { return i; }
        }
    }
    return size;
}

std::vector<uint8_t> H264Parser::extractRBSP(const uint8_t* data, uint32_t size)
{
    std::vector<uint8_t> rbsp;
    rbsp.reserve(size);

    for (uint32_t i = 0; i < size; i++) 
    {
        if (i >= 2 && i + 1 < size && data[i] == 0x03 && data[i - 1] == 0x00 && data[i - 2] == 0x00 && data[i + 1] <= 0x03) continue;

        rbsp.push_back(data[i]);
    }

    return rbsp;
}

std::vector<H264NALUnit> H264Parser::parseNALUnits(const uint8_t* data, uint32_t size) 
{
    std::vector<H264NALUnit> nalUnits;

    uint32_t startCodeOffset = findStartCode(data, size, 0);

    while (startCodeOffset < size) 
    {
        uint32_t startCodeSize = (data[startCodeOffset + 2] == 1) ? 3 : 4;
        uint32_t nalHeaderOffset = startCodeOffset + startCodeSize;

        if (nalHeaderOffset >= size) { break; }

        uint32_t nextStartCodeOffset = findStartCode(data, size, nalHeaderOffset + 1);
        uint32_t nalEndOffset = nextStartCodeOffset;

        H264NALUnit nalUnit{};
        nalUnit.offset = startCodeOffset;
        nalUnit.size = nalEndOffset - startCodeOffset;

        uint8_t nalHeader = data[nalHeaderOffset];
        nalUnit.type = nalHeader & 0x1F;
        nalUnit.nalRefIdc = (nalHeader >> 5) & 0x03;

        nalUnits.push_back(nalUnit);

        startCodeOffset = nextStartCodeOffset;
    }
    return nalUnits;
}

void H264Parser::skipScalingList(H264BitstreamReader& reader, uint32_t size) 
{
    int32_t lastScale = 8;
    int32_t nextScale = 8;

    for (uint32_t j = 0; j < size; j++) 
    {
        if (nextScale != 0) 
        {
            int32_t deltaScale = reader.readSE();
            nextScale = (lastScale + deltaScale + 256) % 256;
        }

        lastScale = nextScale == 0 ? lastScale : nextScale;
    }
}

H264SPS H264Parser::parseSPS(const std::vector<uint8_t>& rbsp)
{
    H264BitstreamReader reader(rbsp);
    H264SPS sps{};

    sps.profileIdc = static_cast<uint8_t>(reader.readBits(8));
    sps.constraintFlags = static_cast<uint8_t>(reader.readBits(8));
    sps.levelIdc = static_cast<uint8_t>(reader.readBits(8));
    sps.spsId = reader.readUE();

    // High-profile-specific syntax.
    switch (sps.profileIdc) 
    {
    case 100: case 110: case 122: case 244:
    case 44: case 83: case 86: case 118:
    case 128: case 138: case 139: case 134:
    case 135: case 144:
        sps.chromaFormatIdc = reader.readUE();

        if (sps.chromaFormatIdc > 3) { throw std::runtime_error("Invalid chroma_format_idc"); }

        if (sps.chromaFormatIdc == 3) { sps.separateColourPlaneFlag = reader.readBit(); }

        sps.bitDepthLumaMinus8 = reader.readUE();
        sps.bitDepthChromaMinus8 = reader.readUE();
        sps.qpprimeYZeroTransformBypassFlag = reader.readBit();

        if (reader.readBit()) 
        {
            uint32_t scalingListCount = sps.chromaFormatIdc == 3 ? 12 : 8;

            for (uint32_t i = 0; i < scalingListCount; i++) 
            {
                if (reader.readBit()) skipScalingList(reader, i < 6 ? 16 : 64);
            }
        }
        break;
    }

    sps.log2MaxFrameNumMinus4 = reader.readUE();

    if (sps.log2MaxFrameNumMinus4 > 12) { throw std::runtime_error("Invalid log2_max_frame_num_minus4"); }

    sps.picOrderCntType = reader.readUE();

    if (sps.picOrderCntType == 0) 
    {
        sps.log2MaxPicOrderCntLsbMinus4 = reader.readUE();

        if (sps.log2MaxPicOrderCntLsbMinus4 > 12) { throw std::runtime_error("Invalid log2_max_pic_order_cnt_lsb_minus4"); }
    }
    else if (sps.picOrderCntType == 1) 
    {
        sps.deltaPicOrderAlwaysZeroFlag = reader.readBit();
        sps.offsetForNonRefPic = reader.readSE();
        sps.offsetForTopToBottomField = reader.readSE();

        uint32_t cycleLength = reader.readUE();

        if (cycleLength > 255) { throw std::runtime_error("Invalid num_ref_frames_in_pic_order_cnt_cycle"); }

        sps.offsetForRefFrame.reserve(cycleLength);

        for (uint32_t i = 0; i < cycleLength; i++) sps.offsetForRefFrame.push_back(reader.readSE());
    }
    else if (sps.picOrderCntType != 2) 
    {
        throw std::runtime_error("Invalid pic_order_cnt_type");
    }

    sps.maxNumRefFrames = reader.readUE();
    sps.gapsInFrameNumValueAllowedFlag = reader.readBit();

    sps.picWidthInMbsMinus1 = reader.readUE();
    sps.picHeightInMapUnitsMinus1 = reader.readUE();

    sps.frameMbsOnlyFlag = reader.readBit();

    if (!sps.frameMbsOnlyFlag) { sps.mbAdaptiveFrameFieldFlag = reader.readBit(); }

    sps.direct8x8InferenceFlag = reader.readBit();

    sps.frameCroppingFlag = reader.readBit();

    if (sps.frameCroppingFlag) 
    {
        sps.frameCropLeftOffset = reader.readUE();
        sps.frameCropRightOffset = reader.readUE();
        sps.frameCropTopOffset = reader.readUE();
        sps.frameCropBottomOffset = reader.readUE();
    }

    sps.vuiParametersPresentFlag = reader.readBit();
    if (sps.vuiParametersPresentFlag) 
    {
        sps.vui = parseVUI(reader);
    }


    if (sps.vuiParametersPresentFlag) {
        const H264VUI& vui = sps.vui;

        std::cout << "\n===== H264 VUI =====\n";

        std::cout << "Aspect Ratio Present: " << vui.aspectRatioInfoPresentFlag << '\n';

        if (vui.aspectRatioInfoPresentFlag) {
            std::cout << "Aspect Ratio IDC: " << static_cast<int>(vui.aspectRatioIdc) << '\n';

            if (vui.aspectRatioIdc == 255) {
                std::cout << "SAR: " << vui.sarWidth << ":" << vui.sarHeight << '\n';
            }
        }

        std::cout << "Video Signal Present: " << vui.videoSignalTypePresentFlag << '\n';

        if (vui.videoSignalTypePresentFlag) {
            std::cout << "Video Format: " << static_cast<int>(vui.videoFormat) << '\n';
            std::cout << "Full Range: " << vui.videoFullRangeFlag << '\n';
            std::cout << "Colour Description Present: " << vui.colourDescriptionPresentFlag << '\n';

            if (vui.colourDescriptionPresentFlag) {
                std::cout << "Colour Primaries: " << static_cast<int>(vui.colourPrimaries) << '\n';
                std::cout << "Transfer Characteristics: " << static_cast<int>(vui.transferCharacteristics) << '\n';
                std::cout << "Matrix Coefficients: " << static_cast<int>(vui.matrixCoefficients) << '\n';
            }
        }

        std::cout << "Chroma Location Present: " << vui.chromaLocInfoPresentFlag << '\n';
        std::cout << "Timing Info Present: " << vui.timingInfoPresentFlag << '\n';

        if (vui.timingInfoPresentFlag) {
            std::cout << "Num Units In Tick: " << vui.numUnitsInTick << '\n';
            std::cout << "Time Scale: " << vui.timeScale << '\n';
            std::cout << "Fixed Frame Rate: " << vui.fixedFrameRateFlag << '\n';

            if (vui.numUnitsInTick != 0) {
                double fps = static_cast<double>(vui.timeScale) / (2.0 * vui.numUnitsInTick);
                std::cout << "Nominal Frame Rate: " << fps << '\n';
            }
        }

        std::cout << "NAL HRD Present: " << vui.nalHrdParametersPresentFlag << '\n';
        std::cout << "VCL HRD Present: " << vui.vclHrdParametersPresentFlag << '\n';
        std::cout << "Picture Structure Present: " << vui.picStructPresentFlag << '\n';
        std::cout << "Bitstream Restriction Present: " << vui.bitstreamRestrictionFlag << '\n';

        if (vui.bitstreamRestrictionFlag) {
            std::cout << "Max Num Reorder Frames: " << vui.maxNumReorderFrames << '\n';
            std::cout << "Max Dec Frame Buffering: " << vui.maxDecFrameBuffering << '\n';
        }

        std::cout << "====================\n";
    }


    // Calculate coded dimensions in pixels.
    sps.codedWidth = (sps.picWidthInMbsMinus1 + 1) * 16;
    sps.codedHeight = (sps.picHeightInMapUnitsMinus1 + 1) * 16 * (2 - static_cast<uint32_t>(sps.frameMbsOnlyFlag));

    // Calculate crop units based on chroma format and frame structure.
    uint32_t chromaArrayType = sps.separateColourPlaneFlag ? 0 : sps.chromaFormatIdc;
    uint32_t subWidthC = chromaArrayType == 1 || chromaArrayType == 2 ? 2 : 1;
    uint32_t subHeightC = chromaArrayType == 1 ? 2 : 1;

    uint32_t cropUnitX = chromaArrayType == 0 ? 1 : subWidthC;
    uint32_t cropUnitY = chromaArrayType == 0 ? (2 - static_cast<uint32_t>(sps.frameMbsOnlyFlag)) : subHeightC * (2 - static_cast<uint32_t>(sps.frameMbsOnlyFlag));

    uint32_t cropLeft = sps.frameCropLeftOffset * cropUnitX;
    uint32_t cropRight = sps.frameCropRightOffset * cropUnitX;
    uint32_t cropTop = sps.frameCropTopOffset * cropUnitY;
    uint32_t cropBottom = sps.frameCropBottomOffset * cropUnitY;

    if (cropLeft + cropRight >= sps.codedWidth || cropTop + cropBottom >= sps.codedHeight) { throw std::runtime_error("Invalid SPS cropping dimensions"); }

    sps.displayWidth = sps.codedWidth - cropLeft - cropRight;
    sps.displayHeight = sps.codedHeight - cropTop - cropBottom;

    return sps;
}

void H264Parser::skipHRDParameters(H264BitstreamReader& reader)
{
    uint32_t cpbCntMinus1 = reader.readUE();

    if (cpbCntMinus1 > 31) { throw std::runtime_error("Invalid cpb_cnt_minus1"); }

    reader.readBits(4);//bit_rate_scale
    reader.readBits(4);//cpb_size_scale

    for (uint32_t i = 0; i <= cpbCntMinus1; i++) 
    {
        reader.readUE();//bit_rate_value_minus1
        reader.readUE();//cpb_size_value_minus1
        reader.readBit();//cbr_flag
    }

    reader.readBits(5);//initial_cpb_removal_delay_length_minus1
    reader.readBits(5);//cpb_removal_delay_length_minus1
    reader.readBits(5);//dpb_output_delay_length_minus1
    reader.readBits(5);//time_offset_length
}

H264VUI H264Parser::parseVUI(H264BitstreamReader& reader)
{
    H264VUI vui{};

    //aspect ratio information
    vui.aspectRatioInfoPresentFlag = reader.readBit();

    if (vui.aspectRatioInfoPresentFlag) 
    {
        vui.aspectRatioIdc = static_cast<uint8_t>(reader.readBits(8));

        //extended_SAR
        if (vui.aspectRatioIdc == 255) 
        {
            vui.sarWidth = static_cast<uint16_t>(reader.readBits(16));
            vui.sarHeight = static_cast<uint16_t>(reader.readBits(16));
        }
    }

    //overscan information
    vui.overscanInfoPresentFlag = reader.readBit();

    if (vui.overscanInfoPresentFlag) 
    {
        vui.overscanAppropriateFlag = reader.readBit();
    }

    //video signal information
    vui.videoSignalTypePresentFlag = reader.readBit();

    if (vui.videoSignalTypePresentFlag) 
    {
        vui.videoFormat = static_cast<uint8_t>(reader.readBits(3));
        vui.videoFullRangeFlag = reader.readBit();
        vui.colourDescriptionPresentFlag = reader.readBit();

        if (vui.colourDescriptionPresentFlag) 
        {
            vui.colourPrimaries = static_cast<uint8_t>(reader.readBits(8));
            vui.transferCharacteristics = static_cast<uint8_t>(reader.readBits(8));
            vui.matrixCoefficients = static_cast<uint8_t>(reader.readBits(8));
        }
    }

    //chroma sample location
    vui.chromaLocInfoPresentFlag = reader.readBit();

    if (vui.chromaLocInfoPresentFlag) 
    {
        vui.chromaSampleLocTypeTopField = reader.readUE();
        vui.chromaSampleLocTypeBottomField = reader.readUE();

        if (vui.chromaSampleLocTypeTopField > 5 || vui.chromaSampleLocTypeBottomField > 5) { throw std::runtime_error("Invalid chroma_sample_loc_type"); }
    }

    //timing information
    vui.timingInfoPresentFlag = reader.readBit();

    if (vui.timingInfoPresentFlag) 
    {
        vui.numUnitsInTick = reader.readBits(32);
        vui.timeScale = reader.readBits(32);
        vui.fixedFrameRateFlag = reader.readBit();
    }

    //HRD parameters
    vui.nalHrdParametersPresentFlag = reader.readBit();

    if (vui.nalHrdParametersPresentFlag) 
    {
        skipHRDParameters(reader);
    }

    vui.vclHrdParametersPresentFlag = reader.readBit();

    if (vui.vclHrdParametersPresentFlag) 
    {
        skipHRDParameters(reader);
    }

    if (vui.nalHrdParametersPresentFlag || vui.vclHrdParametersPresentFlag) 
    {
        vui.lowDelayHrdFlag = reader.readBit();
    }

    //picture structure
    vui.picStructPresentFlag = reader.readBit();

    //bitstream restrictions
    vui.bitstreamRestrictionFlag = reader.readBit();

    if (vui.bitstreamRestrictionFlag) 
    {
        vui.motionVectorsOverPicBoundariesFlag = reader.readBit();
        vui.maxBytesPerPicDenom = reader.readUE();
        vui.maxBitsPerMbDenom = reader.readUE();
        vui.log2MaxMvLengthHorizontal = reader.readUE();
        vui.log2MaxMvLengthVertical = reader.readUE();
        vui.maxNumReorderFrames = reader.readUE();
        vui.maxDecFrameBuffering = reader.readUE();
    }

    return vui;
}

H264PPS H264Parser::parsePPS(const std::vector<uint8_t>& rbsp, const H264SPS& sps)
{
    H264BitstreamReader reader(rbsp);
    H264PPS pps{};

    pps.picParameterSetId = reader.readUE();
    pps.seqParameterSetId = reader.readUE();

    if (pps.picParameterSetId > 255) {throw std::runtime_error("Invalid PPS ID"); }
    if (pps.seqParameterSetId > 31) { throw std::runtime_error("Invalid SPS ID"); }

    pps.entropyCodingModeFlag = reader.readBit();
    pps.bottomFieldPicOrderInFramePresentFlag = reader.readBit();

    pps.numSliceGroupsMinus1 = reader.readUE();

    if (pps.numSliceGroupsMinus1 > 7) { throw std::runtime_error("Invalid num_slice_groups_minus1"); }

    if (pps.numSliceGroupsMinus1 > 0) 
    {
        pps.sliceGroupMapType = reader.readUE();

        if (pps.sliceGroupMapType > 6) { throw std::runtime_error("Invalid slice_group_map_type"); }

        switch (pps.sliceGroupMapType) 
        {
        case 0: {
            for (uint32_t i = 0; i <= pps.numSliceGroupsMinus1; i++) 
            {
                pps.runLengthMinus1.push_back(reader.readUE());
            }
            break;
        }

        case 1: {
            //dispersed slice groups: no additional syntax elements.
            break;
        }

        case 2: {
            for (uint32_t i = 0; i < pps.numSliceGroupsMinus1; i++) 
            {
                pps.topLeft.push_back(reader.readUE());
                pps.bottomRight.push_back(reader.readUE());
            }
            break;
        }

        case 3:
        case 4:
        case 5: {
            pps.sliceGroupChangeDirectionFlag = reader.readBit();
            pps.sliceGroupChangeRateMinus1 = reader.readUE();
            break;
        }

        case 6: {
            pps.picSizeInMapUnitsMinus1 = reader.readUE();

            if (pps.picSizeInMapUnitsMinus1 > 1000000) { throw std::runtime_error("Invalid pic_size_in_map_units_minus1"); }

            uint32_t numSliceGroups = pps.numSliceGroupsMinus1 + 1;
            uint32_t bitsPerSliceGroupId = 0;

            while ((1u << bitsPerSliceGroupId) < numSliceGroups) 
            {
                bitsPerSliceGroupId++;
            }

            for (uint32_t i = 0; i <= pps.picSizeInMapUnitsMinus1; i++) 
            {
                pps.sliceGroupId.push_back(reader.readBits(bitsPerSliceGroupId));
            }
            break;
        }
        }
    }

    pps.numRefIdxL0DefaultActiveMinus1 = reader.readUE();
    pps.numRefIdxL1DefaultActiveMinus1 = reader.readUE();

    pps.weightedPredFlag = reader.readBit();
    pps.weightedBipredIdc = static_cast<uint8_t>(reader.readBits(2));

    pps.picInitQpMinus26 = reader.readSE();
    pps.picInitQsMinus26 = reader.readSE();
    pps.chromaQpIndexOffset = reader.readSE();

    pps.deblockingFilterControlPresentFlag = reader.readBit();
    pps.constrainedIntraPredFlag = reader.readBit();
    pps.redundantPicCntPresentFlag = reader.readBit();

    //optional PPS extension
    if (reader.moreRBSPData()) 
    {
        pps.transform8x8ModeFlag = reader.readBit();
        pps.picScalingMatrixPresentFlag = reader.readBit();

        if (pps.picScalingMatrixPresentFlag) 
        {
            uint32_t scalingListCount = 6;

            if (pps.transform8x8ModeFlag) 
            {
                scalingListCount += (sps.chromaFormatIdc != 3) ? 2 : 6;
            }

            for (uint32_t i = 0; i < scalingListCount; i++) 
            {
                bool scalingListPresent = reader.readBit();
                pps.picScalingListPresentFlag.push_back(scalingListPresent);

                if (scalingListPresent) 
                {
                    uint32_t scalingListSize = (i < 6) ? 16 : 64;
                    skipScalingList(reader, scalingListSize);
                }
            }
        }

        pps.secondChromaQpIndexOffset = reader.readSE();
    }
    else 
    {
        pps.secondChromaQpIndexOffset = pps.chromaQpIndexOffset;
    }

    return pps;
}

H264SliceHeader H264Parser::parseSliceHeader(const std::vector<uint8_t>& rbsp, const H264SPS& sps, const H264PPS& pps, uint8_t nalUnitType, uint8_t nalRefIdc)
{
    H264BitstreamReader reader(rbsp);
    H264SliceHeader slice{};

    slice.nalUnitType = nalUnitType;
    slice.nalRefIdc = nalRefIdc;
    slice.isIdr = (nalUnitType == 5);

    //first macroblock in slice
    slice.firstMbInSlice = reader.readUE();

    //slice type
    slice.sliceType = reader.readUE();

    if (slice.sliceType > 9) { throw std::runtime_error("Invalid slice_type"); }

    //PPS reference
    slice.picParameterSetId = reader.readUE();

    if (slice.picParameterSetId != pps.picParameterSetId) { throw std::runtime_error("Slice references unexpected PPS"); }

    //separate colour plane
    if (sps.separateColourPlaneFlag) 
    {
        slice.colourPlaneId = reader.readBits(2);
    }

    //frame number
    uint32_t frameNumBits = sps.log2MaxFrameNumMinus4 + 4;
    slice.frameNum = reader.readBits(frameNumBits);

    //field picture flags
    if (!sps.frameMbsOnlyFlag) 
    {
        slice.fieldPicFlag = reader.readBit();

        if (slice.fieldPicFlag) 
        {
            slice.bottomFieldFlag = reader.readBit();
        }
    }

    //IDR picture identifier
    if (slice.isIdr) 
    {
        slice.idrPicId = reader.readUE();
    }

    // Picture order count
    if (sps.picOrderCntType == 0) 
    {
        uint32_t pocBits = sps.log2MaxPicOrderCntLsbMinus4 + 4;
        slice.picOrderCntLsb = reader.readBits(pocBits);

        if (pps.bottomFieldPicOrderInFramePresentFlag && !slice.fieldPicFlag) 
        {
            slice.deltaPicOrderCntBottom = reader.readSE();
        }
    }
    else if (sps.picOrderCntType == 1 && !sps.deltaPicOrderAlwaysZeroFlag) 
    {
        slice.deltaPicOrderCnt0 = reader.readSE();

        if (pps.bottomFieldPicOrderInFramePresentFlag && !slice.fieldPicFlag) 
        {
            slice.deltaPicOrderCnt1 = reader.readSE();
        }
    }

    //redundant picture count
    if (pps.redundantPicCntPresentFlag) 
    {
        slice.redundantPicCnt = reader.readUE();
    }

    uint32_t normalizedSliceType = slice.sliceType % 5;

    //direct spatial motion vector prediction (B slices only)
    if (normalizedSliceType == 1) 
    {
        slice.directSpatialMvPredFlag = reader.readBit();
    }

    //reference index overrides
    if (normalizedSliceType == 0 || normalizedSliceType == 1 || normalizedSliceType == 3) 
    {
        slice.numRefIdxActiveOverrideFlag = reader.readBit();

        if (slice.numRefIdxActiveOverrideFlag) 
        {
            slice.numRefIdxL0ActiveMinus1 = reader.readUE();

            if (normalizedSliceType == 1) 
            {
                slice.numRefIdxL1ActiveMinus1 = reader.readUE();
            }
        }
        else 
        {
            slice.numRefIdxL0ActiveMinus1 = pps.numRefIdxL0DefaultActiveMinus1;

            if (normalizedSliceType == 1) 
            {
                slice.numRefIdxL1ActiveMinus1 = pps.numRefIdxL1DefaultActiveMinus1;
            }
        }
    }
    else 
    {
        slice.numRefIdxL0ActiveMinus1 = pps.numRefIdxL0DefaultActiveMinus1;
        slice.numRefIdxL1ActiveMinus1 = pps.numRefIdxL1DefaultActiveMinus1;
    }

    if (slice.numRefIdxL0ActiveMinus1 > 31 || slice.numRefIdxL1ActiveMinus1 > 31) { throw std::runtime_error("Invalid active reference count"); }

    //reference picture list modifications
    if (normalizedSliceType != 2 && normalizedSliceType != 4) 
    {
        slice.refPicListModificationFlagL0 = reader.readBit();

        if (slice.refPicListModificationFlagL0) 
        {
            skipRefPicListModification(reader);
        }

        if (normalizedSliceType == 1) 
        {
            slice.refPicListModificationFlagL1 = reader.readBit();

            if (slice.refPicListModificationFlagL1) 
            {
                skipRefPicListModification(reader);
            }
        }
    }

    //prediction weight table
    bool weightedPred = pps.weightedPredFlag && (normalizedSliceType == 0 || normalizedSliceType == 3);
    bool weightedBipred = pps.weightedBipredIdc == 1 && normalizedSliceType == 1;

    if (weightedPred || weightedBipred) 
    {
        skipPredWeightTable(reader, sps, normalizedSliceType, slice.numRefIdxL0ActiveMinus1, slice.numRefIdxL1ActiveMinus1);
    }

    //decoded reference picture marking
    if (nalRefIdc != 0) 
    {
        slice.decRefPicMarking = parseDecRefPicMarking(reader, slice.isIdr);
    }

    //CABAC initialization
    if (pps.entropyCodingModeFlag && normalizedSliceType != 2 && normalizedSliceType != 4) 
    {
        slice.cabacInitIdc = reader.readUE();

        if (slice.cabacInitIdc > 2) { throw std::runtime_error("Invalid cabac_init_idc"); }
    }

    //slice quantization parameter
    slice.sliceQpDelta = reader.readSE();

    //SP/SI slice-specific syntax
    if (normalizedSliceType == 3 || normalizedSliceType == 4) 
    {
        if (normalizedSliceType == 3) 
        {
            reader.readBit();//sp_for_switch_flag
        }

        reader.readSE();//slice_qs_delta
    }

    //deblocking filter configuration
    if (pps.deblockingFilterControlPresentFlag)
    {
        slice.disableDeblockingFilterIdc = reader.readUE();

        if (slice.disableDeblockingFilterIdc > 2) { throw std::runtime_error("Invalid disable_deblocking_filter_idc"); }

        if (slice.disableDeblockingFilterIdc != 1)
        {
            slice.sliceAlphaC0OffsetDiv2 = reader.readSE();
            slice.sliceBetaOffsetDiv2 = reader.readSE();
        }
    }

    //record the end of the ordinary slice-header syntax.
    slice.headerBitSize = reader.getBitPosition();
    
    std::cout << "CABAC Enabled: " << pps.entropyCodingModeFlag << '\n';
    std::cout << "Before Alignment: " << reader.getBitPosition() << '\n';
    std::cout << "Is Byte Aligned: " << reader.isByteAligned() << '\n';

    //CABAC alignment
    if (pps.entropyCodingModeFlag) 
    {
        std::cout << "Entering CABAC Alignment\n";
        parseCabacAlignment(reader);
    }

    //record the beginning of slice data.
    slice.sliceDataBitOffset = reader.getBitPosition();
    std::cout << "After Alignment: " << reader.getBitPosition() << '\n';

    return slice;
}

void H264Parser::skipRefPicListModification(H264BitstreamReader& reader)
{
    for (uint32_t i = 0; i < 64; i++) 
    {
        uint32_t modificationOfPicNumsIdc = reader.readUE();

        if (modificationOfPicNumsIdc == 3) { return; }

        if (modificationOfPicNumsIdc == 0 || modificationOfPicNumsIdc == 1)
        {
            reader.readUE(); //abs_diff_pic_num_minus1
        }
        else if (modificationOfPicNumsIdc == 2) 
        {
            reader.readUE(); //long_term_pic_num
        }
        else 
        {
            throw std::runtime_error("Invalid modification_of_pic_nums_idc");
        }
    }

    throw std::runtime_error("Reference list modification loop exceeded limit");
}

H264DecRefPicMarking H264Parser::parseDecRefPicMarking(H264BitstreamReader& reader, bool idr)
{
    H264DecRefPicMarking marking{};

    if (idr) 
    {
        marking.noOutputOfPriorPicsFlag = reader.readBit();
        marking.longTermReferenceFlag = reader.readBit();
    }
    else 
    {
        marking.adaptiveRefPicMarkingModeFlag = reader.readBit();

        if (marking.adaptiveRefPicMarkingModeFlag) 
        {
            while (true) 
            {
                H264MemoryManagementOperation operation{};
                operation.operation = reader.readUE();

                if (operation.operation == 0) { break; }

                switch (operation.operation) 
                {
                case 1:
                    operation.differenceOfPicNumsMinus1 = reader.readUE();
                    break;
                case 2:
                    operation.longTermPicNum = reader.readUE();
                    break;
                case 3:
                    operation.differenceOfPicNumsMinus1 = reader.readUE();
                    operation.longTermFrameIdx = reader.readUE();
                    break;
                case 4:
                    operation.maxLongTermFrameIdxPlus1 = reader.readUE();
                    break;
                case 5:
                    break;
                case 6:
                    operation.longTermFrameIdx = reader.readUE();
                    break;
                default:
                    throw std::runtime_error("Invalid memory management control operation");
                }
                marking.operations.push_back(operation);
            }
        }
    }
    return marking;
}

void H264Parser::skipPredWeightTable(H264BitstreamReader& reader, const H264SPS& sps, uint32_t sliceType, uint32_t numRefIdxL0ActiveMinus1, uint32_t numRefIdxL1ActiveMinus1)
{
    uint32_t lumaLog2WeightDenom = reader.readUE();

    if (lumaLog2WeightDenom > 7) { throw std::runtime_error("Invalid luma_log2_weight_denom"); }

    uint32_t chromaArrayType = sps.separateColourPlaneFlag ? 0 : sps.chromaFormatIdc;

    if (chromaArrayType != 0) 
    {
        uint32_t chromaLog2WeightDenom = reader.readUE();

        if (chromaLog2WeightDenom > 7) { throw std::runtime_error("Invalid chroma_log2_weight_denom"); }
    }

    auto skipWeight = [&]() {
        bool lumaWeightFlag = reader.readBit();

        if (lumaWeightFlag) 
        {
            reader.readSE();//luma_weight
            reader.readSE();//luma_offset
        }

        if (chromaArrayType != 0) 
        {
            bool chromaWeightFlag = reader.readBit();

            if (chromaWeightFlag) 
            {
                for (uint32_t i = 0; i < 2; i++) 
                {
                    reader.readSE();//chroma_weight
                    reader.readSE();//chroma_offset
                }
            }
        }
        };

    if (numRefIdxL0ActiveMinus1 > 31 || numRefIdxL1ActiveMinus1 > 31) { throw std::runtime_error("Invalid active reference count"); }

    for (uint32_t i = 0; i <= numRefIdxL0ActiveMinus1; i++) 
    {
        skipWeight();
    }

    if (sliceType == 1) 
    { //B slice
        for (uint32_t i = 0; i <= numRefIdxL1ActiveMinus1; i++) 
        {
            skipWeight();
        }
    }
}

void H264Parser::parseCabacAlignment(H264BitstreamReader& reader)
{
    while (!reader.isByteAligned()) 
    {
        if (reader.readBit() != 1) 
        {
            throw std::runtime_error("Invalid CABAC alignment bit");
        }
    }
}

std::optional<H264Picture> H264Parser::parsePicture(const AVPacket* packet) 
{
    H264Picture picture{};

    picture.pts = packet->pts;
    picture.dts = packet->dts;
    picture.duration = packet->duration;

    std::vector<H264NALUnit> nalUnits = parseNALUnits(packet->data, packet->size);

    for (const H264NALUnit& nal : nalUnits) 
    {
        uint32_t startCodeSize = packet->data[nal.offset + 2] == 1 ? 3 : 4;
        uint32_t payloadOffset = nal.offset + startCodeSize + 1;
        uint32_t payloadSize = nal.size - startCodeSize - 1;

        std::vector<uint8_t> rbsp = extractRBSP(packet->data + payloadOffset, payloadSize);

        if (nal.type == 7) 
        {
            H264SPS sps = parseSPS(rbsp);
            m_spsMap[sps.spsId] = sps;
        }
        else if (nal.type == 8) 
        {
            H264BitstreamReader reader(rbsp);

            reader.readUE();
            uint32_t spsId = reader.readUE();

            const H264SPS& sps = m_spsMap.at(spsId);

            H264PPS pps = parsePPS(rbsp, sps);
            m_ppsMap[pps.picParameterSetId] = pps;
        }
        else if (nal.type == 1 || nal.type == 5) 
        {
            H264BitstreamReader reader(rbsp);

            reader.readUE();
            reader.readUE();

            uint32_t ppsId = reader.readUE();

            const H264PPS& pps = m_ppsMap.at(ppsId);
            const H264SPS& sps = m_spsMap.at(pps.seqParameterSetId);

            H264Slice slice{};

            slice.header = parseSliceHeader(rbsp, sps, pps, nal.type, nal.nalRefIdc);
            slice.offset = static_cast<uint32_t>(picture.bitstream.size());
            slice.size = nal.size;

            picture.spsId = pps.seqParameterSetId;
            picture.ppsId = ppsId;

            picture.bitstream.insert(picture.bitstream.end(), packet->data + nal.offset, packet->data + nal.offset + nal.size);

            picture.slices.push_back(std::move(slice));
        }
    }

    if (picture.slices.empty()) { return std::nullopt; }

    return picture;
}

const H264SPS& H264Parser::getSPS(uint32_t id) const 
{
    return m_spsMap.at(id);
}
