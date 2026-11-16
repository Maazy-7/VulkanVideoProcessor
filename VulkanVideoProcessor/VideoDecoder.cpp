#include "VideoDecoder.h"

VideoDecoder::VideoDecoder(VulkanDevice& device)
	:m_vulkanDevice(device)
{
	//might make these class members if their infos need to be queried later
	VkVideoProfileInfoKHR videoProfile{};
	VkVideoDecodeH264ProfileInfoKHR h264Profile{};
	VkVideoDecodeCapabilitiesKHR decodeCapabilities{};
	VkVideoCapabilitiesKHR videoCapabilities{};
	m_vulkanDevice.queryH264DecodeCapabilities(h264Profile, videoProfile, decodeCapabilities, videoCapabilities);

	VkVideoSessionCreateInfoKHR sessionCreateInfo{};
	sessionCreateInfo.sType = VK_STRUCTURE_TYPE_VIDEO_SESSION_CREATE_INFO_KHR;
	sessionCreateInfo.queueFamilyIndex = m_vulkanDevice.getQueueFamilyIndices().m_videoDecodeQueue.value();
	sessionCreateInfo.flags = 0;
	sessionCreateInfo.pVideoProfile = &videoProfile;
	sessionCreateInfo.pictureFormat = VK_FORMAT_G8_B8R8_2PLANE_420_UNORM;
	sessionCreateInfo.maxCodedExtent = { 1920, 1080 };
	sessionCreateInfo.referencePictureFormat = VK_FORMAT_G8_B8R8_2PLANE_420_UNORM;
	sessionCreateInfo.maxDpbSlots = 17;
	sessionCreateInfo.maxActiveReferencePictures = 16;
	sessionCreateInfo.pStdHeaderVersion = &videoCapabilities.stdHeaderVersion;
	sessionCreateInfo.pNext = nullptr;

	VkResult result = VulkanVideoFunctions::m_vkCreateVideoSessionKHR(m_vulkanDevice.getDevice(), &sessionCreateInfo, nullptr, &m_videoSession);

	if (result != VK_SUCCESS)
	{
		throw std::runtime_error("Failed to create Vulkan Video session");
	}
}

VideoDecoder::~VideoDecoder()
{
	if (m_videoSession != VK_NULL_HANDLE)
	{
		VulkanVideoFunctions::m_vkDestroyVideoSessionKHR(m_vulkanDevice.getDevice(), m_videoSession, nullptr);
		m_videoSession = VK_NULL_HANDLE;
	}

	for (auto& allocation : m_videoSessionMemory)
	{
		if (allocation.memory != VK_NULL_HANDLE)
			vkFreeMemory(m_vulkanDevice.getDevice(), allocation.memory, nullptr);
	}

	m_videoSessionMemory.clear();
}

void VideoDecoder::allocateSessionMemory()
{
	uint32_t requirementCount = 0;
	VkResult result = VulkanVideoFunctions::m_vkGetVideoSessionMemoryRequirementsKHR(m_vulkanDevice.getDevice(), m_videoSession, &requirementCount, nullptr);

	if (result != VK_SUCCESS || requirementCount == 0)
	{
		throw std::runtime_error("Failed to query video session memory requirements");
	}
	std::vector<VkVideoSessionMemoryRequirementsKHR> requirements(requirementCount);

	for (auto& requirement : requirements)
	{
		requirement.sType = VK_STRUCTURE_TYPE_VIDEO_SESSION_MEMORY_REQUIREMENTS_KHR;
	}
	result = VulkanVideoFunctions::m_vkGetVideoSessionMemoryRequirementsKHR(m_vulkanDevice.getDevice(), m_videoSession, &requirementCount, requirements.data());

	if (result != VK_SUCCESS)
	{
		throw std::runtime_error("Failed to retrieve video session memory requirements");
	}

	for (const auto& requirement : requirements)
	{
		VkMemoryAllocateInfo allocInfo{};
		allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
		allocInfo.allocationSize = requirement.memoryRequirements.size;
		allocInfo.memoryTypeIndex = m_vulkanDevice.findMemoryType(requirement.memoryRequirements.memoryTypeBits, 
			VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

		VkDeviceMemory memory = VK_NULL_HANDLE;
		result = vkAllocateMemory(m_vulkanDevice.getDevice(), &allocInfo, nullptr, &memory);

		if (result != VK_SUCCESS)
		{
			throw std::runtime_error("Failed to allocate video session memory");
		}
		m_videoSessionMemory.push_back({ requirement.memoryBindIndex, memory, requirement.memoryRequirements.size });
	}

	std::vector<VkBindVideoSessionMemoryInfoKHR> bindInfos(m_videoSessionMemory.size());

	for (size_t i = 0; i < m_videoSessionMemory.size(); i++)
	{
		bindInfos[i].sType = VK_STRUCTURE_TYPE_BIND_VIDEO_SESSION_MEMORY_INFO_KHR;
		bindInfos[i].memoryBindIndex = m_videoSessionMemory[i].memoryBindIndex;
		bindInfos[i].memory = m_videoSessionMemory[i].memory;
		bindInfos[i].memoryOffset = 0;
		bindInfos[i].memorySize = m_videoSessionMemory[i].size;
	}

	result = VulkanVideoFunctions::m_vkBindVideoSessionMemoryKHR(m_vulkanDevice.getDevice(), m_videoSession, static_cast<uint32_t>(bindInfos.size()), bindInfos.data());

	if (result != VK_SUCCESS)
	{
		throw std::runtime_error("Failed to bind video session memory");
	}
}
