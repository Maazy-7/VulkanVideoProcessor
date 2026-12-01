#include "CodecParser.h"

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

bool H264BitstreamReader::moreData() const
{
    return m_bitPosition < m_data.size() * 8;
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

std::vector<H264Parser::H264NALUnit> H264Parser::parseNALUnits(const uint8_t* data, uint32_t size) 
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

H264Parser::H264SPS H264Parser::parseSPS(const std::vector<uint8_t>& rbsp)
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

H264Parser::H264VUI H264Parser::parseVUI(H264BitstreamReader& reader)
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