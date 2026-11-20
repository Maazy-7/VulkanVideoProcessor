#pragma once

#include <optional>
#include <stdexcept>
#include <vector>
#include <iostream>
#include <set>
#include <unordered_map>

#include "Window.h"
#include "util.h"


const std::vector<const char*> validationLayers = { "VK_LAYER_KHRONOS_validation" };

#if _DEBUG
constexpr bool enableValidationLayers = true;
#else
constexpr bool enableValidationLayers = false;
#endif


struct SwapChainSupportDetails 
{
	VkSurfaceCapabilitiesKHR m_surfaceCapabilites;
	std::vector<VkSurfaceFormatKHR> m_formats;
	std::vector<VkPresentModeKHR> m_presentModes;
};

struct QueueFamilyIndices 
{
	std::optional<uint32_t> m_graphicsQueue;
	std::optional<uint32_t> m_presentQueue;
	
	std::optional<uint32_t> m_videoDecodeQueue;
	std::optional<uint32_t> m_videoEncodeQueue;

	bool isComplete() const { return m_graphicsQueue.has_value() && m_presentQueue.has_value(); }

	bool hasVideoDecode() const { return m_videoDecodeQueue.has_value(); }

	bool hasVideoEncode() const { return m_videoEncodeQueue.has_value(); }
};

namespace VulkanVideoFunctions
{
	//physical device
	extern PFN_vkGetPhysicalDeviceVideoCapabilitiesKHR m_vkGetPhysicalDeviceVideoCapabilitiesKHR;
	extern PFN_vkGetPhysicalDeviceVideoFormatPropertiesKHR m_vkGetPhysicalDeviceVideoFormatPropertiesKHR;
	extern PFN_vkGetPhysicalDeviceVideoEncodeQualityLevelPropertiesKHR m_vkGetPhysicalDeviceVideoEncodeQualityLevelPropertiesKHR;

	//logical device
	extern PFN_vkCreateVideoSessionKHR m_vkCreateVideoSessionKHR;
	extern PFN_vkDestroyVideoSessionKHR m_vkDestroyVideoSessionKHR;
	extern PFN_vkGetVideoSessionMemoryRequirementsKHR m_vkGetVideoSessionMemoryRequirementsKHR;
	extern PFN_vkBindVideoSessionMemoryKHR m_vkBindVideoSessionMemoryKHR;
	extern PFN_vkCreateVideoSessionParametersKHR m_vkCreateVideoSessionParametersKHR;
	extern PFN_vkUpdateVideoSessionParametersKHR m_vkUpdateVideoSessionParametersKHR;
	extern PFN_vkDestroyVideoSessionParametersKHR m_vkDestroyVideoSessionParametersKHR;
	extern PFN_vkCmdBeginVideoCodingKHR m_vkCmdBeginVideoCodingKHR;
	extern PFN_vkCmdControlVideoCodingKHR m_vkCmdControlVideoCodingKHR;
	extern PFN_vkCmdEndVideoCodingKHR m_vkCmdEndVideoCodingKHR;
	extern PFN_vkCmdDecodeVideoKHR m_vkCmdDecodeVideoKHR;
	extern PFN_vkCmdEncodeVideoKHR m_vkCmdEncodeVideoKHR;
}

class VulkanDevice
{
public:
	VulkanDevice(const VulkanDevice& vkdevice) = delete;
	VulkanDevice(VulkanDevice& vkdevice) = delete;
	VulkanDevice& operator=(const VulkanDevice& vkDevice) = delete;
	VulkanDevice& operator=(VulkanDevice& vkDevice) = delete;

	VulkanDevice(Window& window);
	VulkanDevice(Window& window, bool useIgpu);
	~VulkanDevice();

	SwapChainSupportDetails querySwapChainSupportDetails() const;
	bool checkValidationLayerSupport() const;
	std::vector<const char*> getRequiredExtensions() const;
	QueueFamilyIndices findQueueIndices();
	VkFormat findSupportedFormat(const std::vector<VkFormat>& candidates, VkImageTiling imgTiling, VkFormatFeatureFlags2 formatFeatureFlags, 
		const std::string errorMsg = "failed to find supported format!") const;
	VkFormat findDepthFormat() const;
	

	VkInstance getVkInstance() const;
	VkDevice getDevice() const;
	VkSurfaceKHR getSurface() const;
	float getAspect() const;
	VkQueue getGraphicsQueue() const;
	VkQueue getPresentQueue() const;
	VkQueue getVideoDecodeQueue() const;
	QueueFamilyIndices getQueueFamilyIndices() const;
	VkCommandPool getCommandPool() const;
	VkPhysicalDeviceProperties getPhysicalDeviceProperties() const;
	void getWindowFrameBufferSize(int* width, int* height) const;
	uint32_t findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties, VkMemoryPropertyFlags alternativeProperties = VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
	[[nodiscard]] VkCommandBuffer beginSingleTimeCommands();
	void endSingleTimeCommands(VkCommandBuffer commandBuffer);
	bool getShader(const std::string& shaderPath, VkShaderModule& shaderOut);
	void addShader(const std::string& shaderPath, VkShaderModule shader);
	VkSampler getDefaultTextureSampler() const;
	VkSampler getShadowMapSampler() const;
	void queryH264DecodeCapabilities(VkVideoDecodeH264ProfileInfoKHR& h264Profile, VkVideoProfileInfoKHR& videoProfile,
		VkVideoDecodeCapabilitiesKHR& decodeCapabilities, VkVideoCapabilitiesKHR& videoCapabilities) const;
	void queryH264DecodeFormats(const VkVideoProfileInfoKHR& videoProfile, VkVideoProfileListInfoKHR& profileListInfo, 
		std::vector<VkVideoFormatPropertiesKHR>& videoFormats) const;

private:

	QueueFamilyIndices findQueueIndices(VkPhysicalDevice dev);
	bool checkDeviceExtensionSupport(VkPhysicalDevice device, const std::vector<const char*>& requiredExtensions) const;

	void createVkInstance();
	void setupDebugMessenger();
	void createSurface();
	void pickPhysicalDevice();
	void createDevice();
	void createCommandPool();
	void createSamplers();
	void loadVulkanVideoFunctions();

	static VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
		VkDebugUtilsMessageTypeFlagsEXT messageType,
		const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
		void* pUserData);

	VkInstance m_vkInstance;
	VkDebugUtilsMessengerEXT m_vkDebugMessenger;
	VkPhysicalDevice m_vkPhysicalDevice = VK_NULL_HANDLE;
	VkDevice m_vkDevice;
	VkPhysicalDeviceProperties m_vkPhysicalDeviceProperties;
	Window& m_window;
	VkSurfaceKHR m_vkSurfaceKHR;
	VkQueue m_graphicsQueue;
	VkQueue m_presentQueue;
	VkQueue m_videoDecodeQueue;
	QueueFamilyIndices m_queueFamilyIndices;
	VkCommandPool m_vkCommandPool;

	std::vector<const char*> m_deviceExtensions = { 
		VK_KHR_SWAPCHAIN_EXTENSION_NAME,
		
		//vulkan Video
		VK_KHR_VIDEO_QUEUE_EXTENSION_NAME,
		VK_KHR_VIDEO_DECODE_QUEUE_EXTENSION_NAME,
		VK_KHR_VIDEO_DECODE_H264_EXTENSION_NAME

	};
	std::unordered_map<std::string, VkShaderModule> m_shaderCache;
	std::vector<VkSampler> m_vkSamplers;

	//quick switch used to determine wether to use igpu or not
	bool m_useIgpu = false;
};


