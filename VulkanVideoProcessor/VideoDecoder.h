#pragma once

#include "VulkanDevice.h"
#include "VulkanImage.h"

struct VideoSessionMemory
{
	uint32_t memoryBindIndex;
	VkDeviceMemory memory = VK_NULL_HANDLE;
	VkDeviceSize size = 0;
};


class VideoDecoder
{
public:
	
	VideoDecoder(const VideoDecoder&) = delete;
	VideoDecoder& operator=(const VideoDecoder&) = delete;

	VideoDecoder(VulkanDevice& device);
	~VideoDecoder();

	void allocateSessionMemory();


private:
	VulkanDevice& m_vulkanDevice;
	VkVideoSessionKHR m_videoSession = VK_NULL_HANDLE;
	std::vector<VideoSessionMemory> m_videoSessionMemory;
	std::optional<VulkanImage> m_outputImage;
	std::vector<VulkanImage> m_dpbImages;
};

