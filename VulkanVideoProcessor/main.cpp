#include <iostream>
#include <iomanip>

#include "Window.h"
#include "VulkanDevice.h"
#include "VideoDecoder.h"
#include "VideoFileReader.h"
#include "H264Parser.h"

int main() 
{
	Window window(800, 600, "window");

	VulkanDevice device(window, 0);
	VideoDecoder decoder(device);
	decoder.allocateSessionMemory();
	LOG("done");
	while (!window.windowShouldClose())
	{
		if (glfwGetKey(window.getWindow(), GLFW_KEY_ESCAPE)) { window.setWindowClose(true); }
		window.pollEvents();
	}

    VideoFileReader reader("Assets/video.mp4");
    AVPacket* packet = av_packet_alloc();

    H264Parser parser;

    uint32_t pictureCount = 0;

    while (reader.readPacket(packet)) 
    {
        std::optional<H264Picture> picture = parser.parsePicture(packet);

        if (!picture.has_value()) { continue; }

        pictureCount++;

        const H264SliceHeader& header = picture->slices.front().header;

        std::cout << "\n===== H264 PICTURE " << pictureCount << " =====\n";
        std::cout << "SPS ID: " << picture->spsId << '\n';
        std::cout << "PPS ID: " << picture->ppsId << '\n';
        std::cout << "Frame Number: " << header.frameNum << '\n';
        std::cout << "IDR: " << header.idrPicId << '\n';
        std::cout << "Slice Count: " << picture->slices.size() << '\n';
        std::cout << "Bitstream Size: " << picture->bitstream.size() << '\n';
        std::cout << "PTS: " << picture->pts << '\n';
        std::cout << "DTS: " << picture->dts << '\n';

        for (const H264Slice& slice : picture->slices) 
        {
            std::cout << "Slice Offset: " << slice.offset << '\n';
            std::cout << "Slice Size: " << slice.size << '\n';
        }
    }

    std::cout << "Total Pictures: " << pictureCount << '\n';

    av_packet_free(&packet);

	return 0;
}