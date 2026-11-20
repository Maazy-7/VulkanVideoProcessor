#include "VulkanDevice.h"

PFN_vkGetPhysicalDeviceVideoCapabilitiesKHR VulkanVideoFunctions::m_vkGetPhysicalDeviceVideoCapabilitiesKHR = nullptr;
PFN_vkGetPhysicalDeviceVideoFormatPropertiesKHR VulkanVideoFunctions::m_vkGetPhysicalDeviceVideoFormatPropertiesKHR = nullptr;
PFN_vkGetPhysicalDeviceVideoEncodeQualityLevelPropertiesKHR VulkanVideoFunctions::m_vkGetPhysicalDeviceVideoEncodeQualityLevelPropertiesKHR = nullptr;

PFN_vkCreateVideoSessionKHR VulkanVideoFunctions::m_vkCreateVideoSessionKHR = nullptr;
PFN_vkDestroyVideoSessionKHR VulkanVideoFunctions::m_vkDestroyVideoSessionKHR = nullptr;
PFN_vkGetVideoSessionMemoryRequirementsKHR VulkanVideoFunctions::m_vkGetVideoSessionMemoryRequirementsKHR = nullptr;
PFN_vkBindVideoSessionMemoryKHR VulkanVideoFunctions::m_vkBindVideoSessionMemoryKHR = nullptr;
PFN_vkCreateVideoSessionParametersKHR VulkanVideoFunctions::m_vkCreateVideoSessionParametersKHR = nullptr;
PFN_vkUpdateVideoSessionParametersKHR VulkanVideoFunctions::m_vkUpdateVideoSessionParametersKHR = nullptr;
PFN_vkDestroyVideoSessionParametersKHR VulkanVideoFunctions::m_vkDestroyVideoSessionParametersKHR = nullptr;
PFN_vkCmdBeginVideoCodingKHR VulkanVideoFunctions::m_vkCmdBeginVideoCodingKHR = nullptr;
PFN_vkCmdControlVideoCodingKHR VulkanVideoFunctions::m_vkCmdControlVideoCodingKHR = nullptr;
PFN_vkCmdEndVideoCodingKHR VulkanVideoFunctions::m_vkCmdEndVideoCodingKHR = nullptr;
PFN_vkCmdDecodeVideoKHR VulkanVideoFunctions::m_vkCmdDecodeVideoKHR = nullptr;
PFN_vkCmdEncodeVideoKHR VulkanVideoFunctions::m_vkCmdEncodeVideoKHR = nullptr;

VulkanDevice::VulkanDevice(Window& window) 
	:m_window(window)
{
	createVkInstance();
	setupDebugMessenger();
	createSurface();
	pickPhysicalDevice();
	createDevice();
	loadVulkanVideoFunctions();
	createCommandPool();
	createSamplers();
}

VulkanDevice::VulkanDevice(Window& window, bool useIgpu)
	:m_window(window), m_useIgpu(useIgpu)
{
	createVkInstance();
	setupDebugMessenger();
	createSurface();
	pickPhysicalDevice();
	createDevice();
	loadVulkanVideoFunctions();
	createCommandPool();
	createSamplers();
}

VulkanDevice::~VulkanDevice() 
{
	if (enableValidationLayers) 
	{
		auto func = (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(m_vkInstance, "vkDestroyDebugUtilsMessengerEXT");
		if (func != nullptr) 
		{
			func(m_vkInstance, m_vkDebugMessenger, nullptr);
		}
	}
	for (auto& pair : m_shaderCache) 
	{
		vkDestroyShaderModule(m_vkDevice, pair.second, nullptr);
	}
	for (VkSampler& sampler : m_vkSamplers) 
	{
		vkDestroySampler(m_vkDevice, sampler, nullptr);
	}
	vkDestroyCommandPool(m_vkDevice, m_vkCommandPool, nullptr);
	vkDestroyDevice(m_vkDevice, nullptr);
}

void VulkanDevice::createVkInstance() 
{
	if (enableValidationLayers && !checkValidationLayerSupport()) 
	{
		throw std::runtime_error("validation layers requested but not available");
	}
	VkApplicationInfo appInfo = {};
	appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
	appInfo.pApplicationName = "vulkan renderer";
	appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
	appInfo.pEngineName = "vulkan engine";
	appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
	appInfo.apiVersion = VK_API_VERSION_1_3;

	/*VkLayerSettingEXT gpuAvSetting = {};
	gpuAvSetting.pLayerName = "VK_LAYER_KHRONOS_validation";
	gpuAvSetting.pSettingName = "gpuav_enable";
	gpuAvSetting.type = VK_LAYER_SETTING_TYPE_BOOL32_EXT;
	gpuAvSetting.valueCount = 1;
	VkBool32 enableGpuAv = VK_TRUE;
	gpuAvSetting.pValues = &enableGpuAv;

	VkLayerSettingsCreateInfoEXT layerSettingsCreateInfo = {};
	layerSettingsCreateInfo.sType = VK_STRUCTURE_TYPE_LAYER_SETTINGS_CREATE_INFO_EXT;
	layerSettingsCreateInfo.settingCount = 1;
	layerSettingsCreateInfo.pSettings = &gpuAvSetting;*/
	
	auto exts = getRequiredExtensions();
	VkInstanceCreateInfo createInfo = {};
	createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
	createInfo.pApplicationInfo = &appInfo;
	createInfo.enabledExtensionCount = (uint32_t)exts.size();
	createInfo.ppEnabledExtensionNames = exts.data();
	//createInfo.pNext = &layerSettingsCreateInfo;
	
	if (enableValidationLayers) 
	{
		createInfo.ppEnabledLayerNames = validationLayers.data();
		createInfo.enabledLayerCount = static_cast<uint32_t>(validationLayers.size());
	}
	else { createInfo.enabledLayerCount = 0; }
	
	if (vkCreateInstance(&createInfo, nullptr, &m_vkInstance) != VK_SUCCESS) 
	{
		throw std::runtime_error("Failed to create Vulkan instance");
	}
}

void VulkanDevice::setupDebugMessenger() 
{
	if (!enableValidationLayers) { return; }
	VkDebugUtilsMessengerCreateInfoEXT debugMessengerCreateInfo = {};
	debugMessengerCreateInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
	debugMessengerCreateInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT | 
		VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | 
		VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
	debugMessengerCreateInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | 
		VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | 
		VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
	debugMessengerCreateInfo.pfnUserCallback = debugCallback;
	debugMessengerCreateInfo.pUserData = nullptr;
	
	auto func = (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(m_vkInstance, "vkCreateDebugUtilsMessengerEXT");
	if (func != nullptr) {
		if (func(m_vkInstance, &debugMessengerCreateInfo, nullptr, &m_vkDebugMessenger) != VK_SUCCESS) 
		{
			throw std::runtime_error("Failed to create debug");
		}
	}
	else 
	{
		std::cout << "extension not present" << "\n";
	}
}

VKAPI_ATTR VkBool32 VKAPI_CALL VulkanDevice::debugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
	VkDebugUtilsMessageTypeFlagsEXT messageType,
	const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
	void* pUserData)
{
	std::cerr << "\nvalidation layer: " << pCallbackData->pMessage << "\n";
	return VK_FALSE;
}

bool VulkanDevice::checkValidationLayerSupport() const
{
	uint32_t layerCount;
	vkEnumerateInstanceLayerProperties(&layerCount, nullptr);
	std::vector<VkLayerProperties> availableLayers(layerCount);
	vkEnumerateInstanceLayerProperties(&layerCount, availableLayers.data());

	for (const char* layerName : validationLayers) 
	{
		bool layerFound = false;
		for (auto& layerProperties : availableLayers) 
		{
			if (strcmp(layerName, layerProperties.layerName) == 0) { layerFound = true; break; }
		}
		if (!layerFound) 
		{
			return false;
		}
	}
	return true;
}

std::vector<const char*> VulkanDevice::getRequiredExtensions() const 
{
	uint32_t extCount;
	const char** exts = glfwGetRequiredInstanceExtensions(&extCount);
	std::vector<const char*> extensions(exts, exts + extCount);

	if (enableValidationLayers) { extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME); }
	return extensions;
}

void VulkanDevice::createSurface()
{
	if (glfwCreateWindowSurface(m_vkInstance, m_window.getWindow(), nullptr, &m_vkSurfaceKHR) != VK_SUCCESS) 
	{
		throw std::runtime_error("Failed to create Vulkan surface");
	}
}

QueueFamilyIndices VulkanDevice::findQueueIndices() 
{
	return findQueueIndices(m_vkPhysicalDevice);
}

VkFormat VulkanDevice::findSupportedFormat(const std::vector<VkFormat>& candidates, VkImageTiling imgTiling, VkFormatFeatureFlags2 formatFeatureFlags,
	std::string errorMsg) const
{
	for (VkFormat format : candidates) 
	{
		VkFormatProperties2 formatProperties;
		formatProperties.sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2;
		formatProperties.pNext = nullptr;
		vkGetPhysicalDeviceFormatProperties2(m_vkPhysicalDevice, format, &formatProperties);

		VkFormatFeatureFlags2 flags = formatProperties.formatProperties.optimalTilingFeatures & formatFeatureFlags;
		if (imgTiling == VK_IMAGE_TILING_LINEAR && (formatProperties.formatProperties.linearTilingFeatures & formatFeatureFlags) == formatFeatureFlags) 
		{
			return format;
		}
		else if (imgTiling == VK_IMAGE_TILING_OPTIMAL && flags == formatFeatureFlags) 
		{
			return format;
		}
	}

	throw std::runtime_error(errorMsg);
}

VkFormat VulkanDevice::findDepthFormat() const
{
	return findSupportedFormat(
		{ VK_FORMAT_D32_SFLOAT, VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT },
		VK_IMAGE_TILING_OPTIMAL,
		VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT
	);
}

QueueFamilyIndices VulkanDevice::findQueueIndices(VkPhysicalDevice device)
{
	uint32_t qFamPropertyCount = 0;

	vkGetPhysicalDeviceQueueFamilyProperties2(device, &qFamPropertyCount, nullptr);

	std::vector<VkQueueFamilyProperties2> qFamProperties(qFamPropertyCount);
	std::vector<VkQueueFamilyVideoPropertiesKHR> videoProperties(qFamPropertyCount);

	// Initialize the structures and their pNext chains.
	for (uint32_t i = 0; i < qFamPropertyCount; i++)
	{
		qFamProperties[i].sType = VK_STRUCTURE_TYPE_QUEUE_FAMILY_PROPERTIES_2;

		qFamProperties[i].pNext = &videoProperties[i];

		videoProperties[i].sType = VK_STRUCTURE_TYPE_QUEUE_FAMILY_VIDEO_PROPERTIES_KHR;

		videoProperties[i].pNext = nullptr;
	}

	vkGetPhysicalDeviceQueueFamilyProperties2(device, &qFamPropertyCount, qFamProperties.data());

	QueueFamilyIndices res;

	for (uint32_t i = 0; i < qFamPropertyCount; i++)
	{
		VkQueueFamilyProperties& queueProperties = qFamProperties[i].queueFamilyProperties;

		VkQueueFamilyVideoPropertiesKHR& videoProps = videoProperties[i];

		//Graphics queue
		if (queueProperties.queueFlags & VK_QUEUE_GRAPHICS_BIT)
		{
			if (!res.m_graphicsQueue.has_value()) { res.m_graphicsQueue = i; }
		}

		//Presentation queue
		VkBool32 presentSupport = VK_FALSE;

		vkGetPhysicalDeviceSurfaceSupportKHR(device, i, m_vkSurfaceKHR, &presentSupport);

		if (presentSupport && !res.m_presentQueue.has_value())
		{
			res.m_presentQueue = i;
		}

		//H.264 video decode queue
		bool supportsVideoDecode = queueProperties.queueFlags & VK_QUEUE_VIDEO_DECODE_BIT_KHR;

		bool supportsH264Decode = videoProps.videoCodecOperations & VK_VIDEO_CODEC_OPERATION_DECODE_H264_BIT_KHR;

		if (supportsVideoDecode && supportsH264Decode && !res.m_videoDecodeQueue.has_value())
		{
			res.m_videoDecodeQueue = i;
		}
		/*std::cout << "Queue Family " << i << '\n';

		std::cout << "Queue Count: "
			<< queueProperties.queueCount << '\n';

		std::cout << "Queue Flags: "
			<< queueProperties.queueFlags << '\n';

		std::cout << "Video Codec Operations: "
			<< videoProps.videoCodecOperations << '\n';*/
	}
	m_queueFamilyIndices = res;
	return res;
}

bool VulkanDevice::checkDeviceExtensionSupport(VkPhysicalDevice device, const std::vector<const char*>& requiredExtensions) const
{
	uint32_t extensionCount = 0;

	vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, nullptr);

	std::vector<VkExtensionProperties> availableExtensions(extensionCount);

	vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, availableExtensions.data());

	std::set<std::string> required(requiredExtensions.begin(), requiredExtensions.end());

	for (const auto& extension : availableExtensions)
	{
		required.erase(extension.extensionName);
	}

	return required.empty();
}

void VulkanDevice::queryH264DecodeCapabilities(VkVideoDecodeH264ProfileInfoKHR& h264Profile, VkVideoProfileInfoKHR& videoProfile, 
	VkVideoDecodeCapabilitiesKHR& decodeCapabilities, VkVideoCapabilitiesKHR& videoCapabilities) const
{
	//h.264 specific profile information
	h264Profile.sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_PROFILE_INFO_KHR;
	h264Profile.stdProfileIdc = STD_VIDEO_H264_PROFILE_IDC_BASELINE;
	h264Profile.pictureLayout = VK_VIDEO_DECODE_H264_PICTURE_LAYOUT_PROGRESSIVE_KHR;

	//general video profile information
	videoProfile.sType = VK_STRUCTURE_TYPE_VIDEO_PROFILE_INFO_KHR;
	videoProfile.videoCodecOperation = VK_VIDEO_CODEC_OPERATION_DECODE_H264_BIT_KHR;
	videoProfile.chromaSubsampling = VK_VIDEO_CHROMA_SUBSAMPLING_420_BIT_KHR;
	videoProfile.lumaBitDepth = VK_VIDEO_COMPONENT_BIT_DEPTH_8_BIT_KHR;
	videoProfile.chromaBitDepth = VK_VIDEO_COMPONENT_BIT_DEPTH_8_BIT_KHR;
	videoProfile.pNext = &h264Profile;

	VkVideoDecodeH264CapabilitiesKHR h264DecodeCapabilities{};
	h264DecodeCapabilities.sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_CAPABILITIES_KHR;

	//decode specific capabilities
	decodeCapabilities.sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_CAPABILITIES_KHR;
	decodeCapabilities.pNext = &h264DecodeCapabilities;

	//general video capabilities
	videoCapabilities.sType = VK_STRUCTURE_TYPE_VIDEO_CAPABILITIES_KHR;
	videoCapabilities.pNext = &decodeCapabilities;

	VkResult result = VulkanVideoFunctions::m_vkGetPhysicalDeviceVideoCapabilitiesKHR(m_vkPhysicalDevice, &videoProfile, &videoCapabilities);

	if (result != VK_SUCCESS)
	{
		throw std::runtime_error("Failed to query H.264 video capabilities: " + std::to_string(result));
	}

	
	
	//queryH264DecodeFormats(videoProfile);
	//print capabilities
	/*std::cout << "\n===== H.264 Decode Capabilities =====\n";

	std::cout << "Minimum coded extent: "
		<< videoCapabilities.minCodedExtent.width << " x "
		<< videoCapabilities.minCodedExtent.height << '\n';

	std::cout << "Maximum coded extent: "
		<< videoCapabilities.maxCodedExtent.width << " x "
		<< videoCapabilities.maxCodedExtent.height << '\n';

	std::cout << "Picture access granularity: "
		<< videoCapabilities.pictureAccessGranularity.width << " x "
		<< videoCapabilities.pictureAccessGranularity.height << '\n';

	std::cout << "Minimum bitstream buffer offset alignment: "
		<< videoCapabilities.minBitstreamBufferOffsetAlignment << '\n';

	std::cout << "Minimum bitstream buffer size alignment: "
		<< videoCapabilities.minBitstreamBufferSizeAlignment << '\n';

	std::cout << "Maximum DPB slots: "
		<< videoCapabilities.maxDpbSlots << '\n';

	std::cout << "Maximum active reference pictures: "
		<< videoCapabilities.maxActiveReferencePictures << '\n';

	std::cout << "Decode capability flags: "
		<< decodeCapabilities.flags << '\n';

	std::cout << "=====================================\n";*/
}

void VulkanDevice::queryH264DecodeFormats(const VkVideoProfileInfoKHR& videoProfile, VkVideoProfileListInfoKHR& profileListInfo, 
	std::vector<VkVideoFormatPropertiesKHR>& videoFormats) const
{
	VkPhysicalDeviceVideoFormatInfoKHR formatInfo{};
	formatInfo.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VIDEO_FORMAT_INFO_KHR;
	formatInfo.pNext = &profileListInfo;
	formatInfo.imageUsage = VK_IMAGE_USAGE_VIDEO_DECODE_DPB_BIT_KHR;//query decode output format

	uint32_t formatCount = 0;
	VkResult result = VulkanVideoFunctions::m_vkGetPhysicalDeviceVideoFormatPropertiesKHR(m_vkPhysicalDevice, &formatInfo, &formatCount, nullptr);

	if (result != VK_SUCCESS || formatCount == 0)
	{
		std::cout << "Failed to query decode output formats: " << result << '\n';
		return;
	}

	std::vector<VkVideoFormatPropertiesKHR> formats(formatCount);

	for (auto& format : formats)
	{
		format.sType = VK_STRUCTURE_TYPE_VIDEO_FORMAT_PROPERTIES_KHR;
	}

	result = VulkanVideoFunctions::m_vkGetPhysicalDeviceVideoFormatPropertiesKHR(m_vkPhysicalDevice, &formatInfo, &formatCount, formats.data());

	if (result != VK_SUCCESS)
	{
		std::cout << "Failed to retrieve decode output formats: " << result << '\n';
		return;
	}
	videoFormats = formats;
	/*std::cout << "\n===== H.264 Decode Output Formats =====\n";

	for (const auto& format : formats)
	{
		std::cout << "Format: " << format.format << '\n';
		std::cout << "Image Type: " << format.imageType << '\n';
		std::cout << "Image Tiling: " << format.imageTiling << '\n';
		std::cout << "Image Usage Flags: " << format.imageUsageFlags << '\n';
		std::cout << "Image Create Flags: " << format.imageCreateFlags << '\n';
		std::cout << "Component Mapping: "
			<< format.componentMapping.r << ", "
			<< format.componentMapping.g << ", "
			<< format.componentMapping.b << ", "
			<< format.componentMapping.a << '\n';
	}

	std::cout << "=======================================\n";*/
}

void VulkanDevice::pickPhysicalDevice() 
{
	uint32_t devCount;
	vkEnumeratePhysicalDevices(m_vkInstance, &devCount, nullptr);
	std::vector<VkPhysicalDevice> devices(devCount);
	vkEnumeratePhysicalDevices(m_vkInstance, &devCount, devices.data());

	VkPhysicalDeviceProperties devProperties;//used to pick the discrete gpu if found
	for (VkPhysicalDevice dev : devices) 
	{
		//check required extensions.
		if (!checkDeviceExtensionSupport(dev, m_deviceExtensions)) { continue; }

		QueueFamilyIndices indices = findQueueIndices(dev);

		bool suitableGPU = indices.isComplete() && indices.hasVideoDecode();

		if (!suitableGPU) { continue; }
		
		vkGetPhysicalDeviceProperties(dev, &devProperties);

		//best case: to select suitable device that is also the discrete gpu
		if (m_useIgpu && suitableGPU) 
		{
			if (devProperties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) 
			{
				m_vkPhysicalDevice = dev;
				m_vkPhysicalDeviceProperties = devProperties;
				break;
			}
			continue;
		}
		if (suitableGPU && devProperties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) 
		{
			m_vkPhysicalDevice = dev;
			m_vkPhysicalDeviceProperties = devProperties;
			break;
		}
		//otherwise select any suitable gpu
		else if (suitableGPU)
		{
			//no break, will check next gpu incase it is a discrete gpu
			m_vkPhysicalDevice = dev;
			m_vkPhysicalDeviceProperties = devProperties;
		}
	}
	LOG("GPU: " << devProperties.deviceName);
	if (!m_vkPhysicalDevice) { throw std::runtime_error("Failed to find suitable GPU"); }
}

void VulkanDevice::createDevice() 
{
	QueueFamilyIndices qfamInds = findQueueIndices();
	float qPriority = 1.f;
	//set ensures same queue index isn't iterated over twice
	std::set<uint32_t> queueFamilies = { qfamInds.m_graphicsQueue.value(), qfamInds.m_presentQueue.value() };
	if (qfamInds.hasVideoDecode()) { queueFamilies.insert(qfamInds.m_videoDecodeQueue.value()); }
	
	std::vector<VkDeviceQueueCreateInfo> qCreateInfo;
	for (uint32_t f : queueFamilies) 
	{
		VkDeviceQueueCreateInfo qCrInfo = {};
		qCrInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
		qCrInfo.queueCount = 1;
		qCrInfo.queueFamilyIndex = f;
		qCrInfo.pQueuePriorities = &qPriority;
		qCreateInfo.push_back(qCrInfo);
	}

	//enabling anisotropic filtering
	VkPhysicalDeviceFeatures physicalDeviceFeatures{};
	physicalDeviceFeatures.samplerAnisotropy = VK_TRUE;

	//enabling image sampler sion for YCbCr formats
	VkPhysicalDeviceVulkan11Features physicalDeviceVulkan11Features{};
	physicalDeviceVulkan11Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;
	physicalDeviceVulkan11Features.samplerYcbcrConversion = VK_TRUE;
	
	VkPhysicalDeviceFeatures2 physicalDeviceFeatures2{};
	physicalDeviceFeatures2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
	physicalDeviceFeatures2.features = physicalDeviceFeatures;
	physicalDeviceFeatures2.pNext = &physicalDeviceVulkan11Features;

	VkDeviceCreateInfo devCreateInfo = {};
	devCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
	devCreateInfo.queueCreateInfoCount = static_cast<uint32_t>(qCreateInfo.size());
	devCreateInfo.pQueueCreateInfos = qCreateInfo.data();
	devCreateInfo.enabledExtensionCount = static_cast<uint32_t>(m_deviceExtensions.size());
	devCreateInfo.ppEnabledExtensionNames = m_deviceExtensions.data();
	devCreateInfo.pNext = &physicalDeviceFeatures2;
	if (vkCreateDevice(m_vkPhysicalDevice, &devCreateInfo, nullptr, &m_vkDevice) != VK_SUCCESS) 
	{
		throw std::runtime_error("Failed to create Vulkan device");
	}
	vkGetDeviceQueue(m_vkDevice, qfamInds.m_graphicsQueue.value(), 0, &m_graphicsQueue);
	vkGetDeviceQueue(m_vkDevice, qfamInds.m_presentQueue.value(), 0, &m_presentQueue);
	if (qfamInds.hasVideoDecode()) { vkGetDeviceQueue(m_vkDevice, qfamInds.m_videoDecodeQueue.value(), 0, &m_videoDecodeQueue); }
}

void VulkanDevice::createCommandPool()
{
	QueueFamilyIndices qFamilyIndices = findQueueIndices();

	VkCommandPoolCreateInfo commandPoolCreateInfo = {};
	commandPoolCreateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
	commandPoolCreateInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT | VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
	commandPoolCreateInfo.queueFamilyIndex = qFamilyIndices.m_graphicsQueue.value();

	if (vkCreateCommandPool(m_vkDevice, &commandPoolCreateInfo, nullptr, &m_vkCommandPool) != VK_SUCCESS)
	{
		throw std::runtime_error("Failed to create Vulkan command pool");
	}
	
}

void VulkanDevice::createSamplers()
{
	//default texture sampler = index 0, shadow sampler = index 1
	//default sampler for normal srgb textures
	VkSamplerCreateInfo samplerCreateInfo{};
	samplerCreateInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
	samplerCreateInfo.magFilter = VK_FILTER_LINEAR;
	samplerCreateInfo.minFilter = VK_FILTER_LINEAR;
	samplerCreateInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
	samplerCreateInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
	samplerCreateInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
	samplerCreateInfo.anisotropyEnable = VK_TRUE;
	samplerCreateInfo.maxAnisotropy = getPhysicalDeviceProperties().limits.maxSamplerAnisotropy;
	samplerCreateInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
	VkSampler defaultTextureSampler;
	if (vkCreateSampler(m_vkDevice, &samplerCreateInfo, nullptr, &defaultTextureSampler) != VK_SUCCESS)
	{
		throw std::runtime_error("failed to create vulkan Sampler");
	}
	m_vkSamplers.push_back(defaultTextureSampler);

	//default sampler for shadow
	VkSamplerCreateInfo shadowSamplerCreateInfo{};
	shadowSamplerCreateInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
	shadowSamplerCreateInfo.minFilter = VK_FILTER_LINEAR;
	shadowSamplerCreateInfo.magFilter = VK_FILTER_LINEAR;
	shadowSamplerCreateInfo.anisotropyEnable = VK_FALSE;
	shadowSamplerCreateInfo.maxAnisotropy = 1.f;
	shadowSamplerCreateInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
	shadowSamplerCreateInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
	shadowSamplerCreateInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
	shadowSamplerCreateInfo.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
	shadowSamplerCreateInfo.compareEnable = VK_TRUE;
	shadowSamplerCreateInfo.compareOp = VK_COMPARE_OP_LESS_OR_EQUAL;

	VkSampler shadowMapSampler;
	if (vkCreateSampler(m_vkDevice, &shadowSamplerCreateInfo, nullptr, &shadowMapSampler) != VK_SUCCESS)
	{
		throw std::runtime_error("failed to create vulkan Sampler");
	}
	m_vkSamplers.push_back(shadowMapSampler);
}

void VulkanDevice::loadVulkanVideoFunctions()
{
	//loaded using physcial device
	VulkanVideoFunctions::m_vkGetPhysicalDeviceVideoCapabilitiesKHR =
		(PFN_vkGetPhysicalDeviceVideoCapabilitiesKHR)vkGetInstanceProcAddr(m_vkInstance, "vkGetPhysicalDeviceVideoCapabilitiesKHR");
	VulkanVideoFunctions::m_vkGetPhysicalDeviceVideoFormatPropertiesKHR =
		(PFN_vkGetPhysicalDeviceVideoFormatPropertiesKHR)vkGetInstanceProcAddr(m_vkInstance, "vkGetPhysicalDeviceVideoFormatPropertiesKHR");
	VulkanVideoFunctions::m_vkGetPhysicalDeviceVideoEncodeQualityLevelPropertiesKHR =
		(PFN_vkGetPhysicalDeviceVideoEncodeQualityLevelPropertiesKHR)vkGetInstanceProcAddr(m_vkInstance, "vkGetPhysicalDeviceVideoEncodeQualityLevelPropertiesKHR");
	
	//loaded using the logical device
	VulkanVideoFunctions::m_vkCreateVideoSessionKHR =
		(PFN_vkCreateVideoSessionKHR)vkGetDeviceProcAddr(m_vkDevice, "vkCreateVideoSessionKHR");
	VulkanVideoFunctions::m_vkDestroyVideoSessionKHR =
		(PFN_vkDestroyVideoSessionKHR)vkGetDeviceProcAddr(m_vkDevice, "vkDestroyVideoSessionKHR");
	VulkanVideoFunctions::m_vkGetVideoSessionMemoryRequirementsKHR =
		(PFN_vkGetVideoSessionMemoryRequirementsKHR)vkGetDeviceProcAddr(m_vkDevice, "vkGetVideoSessionMemoryRequirementsKHR");
	VulkanVideoFunctions::m_vkBindVideoSessionMemoryKHR =
		(PFN_vkBindVideoSessionMemoryKHR)vkGetDeviceProcAddr(m_vkDevice, "vkBindVideoSessionMemoryKHR");
	VulkanVideoFunctions::m_vkCreateVideoSessionParametersKHR =
		(PFN_vkCreateVideoSessionParametersKHR)vkGetDeviceProcAddr(m_vkDevice, "vkCreateVideoSessionParametersKHR");
	VulkanVideoFunctions::m_vkUpdateVideoSessionParametersKHR =
		(PFN_vkUpdateVideoSessionParametersKHR)vkGetDeviceProcAddr(m_vkDevice, "vkUpdateVideoSessionParametersKHR");
	VulkanVideoFunctions::m_vkDestroyVideoSessionParametersKHR =
		(PFN_vkDestroyVideoSessionParametersKHR)vkGetDeviceProcAddr(m_vkDevice, "vkDestroyVideoSessionParametersKHR");
	VulkanVideoFunctions::m_vkCmdBeginVideoCodingKHR =
		(PFN_vkCmdBeginVideoCodingKHR)vkGetDeviceProcAddr(m_vkDevice, "vkCmdBeginVideoCodingKHR");
	VulkanVideoFunctions::m_vkCmdControlVideoCodingKHR =
		(PFN_vkCmdControlVideoCodingKHR)vkGetDeviceProcAddr(m_vkDevice, "vkCmdControlVideoCodingKHR");
	VulkanVideoFunctions::m_vkCmdEndVideoCodingKHR =
		(PFN_vkCmdEndVideoCodingKHR)vkGetDeviceProcAddr(m_vkDevice, "vkCmdEndVideoCodingKHR");
	VulkanVideoFunctions::m_vkCmdDecodeVideoKHR =
		(PFN_vkCmdDecodeVideoKHR)vkGetDeviceProcAddr(m_vkDevice, "vkCmdDecodeVideoKHR");
	VulkanVideoFunctions::m_vkCmdEncodeVideoKHR =
		(PFN_vkCmdEncodeVideoKHR)vkGetDeviceProcAddr(m_vkDevice, "vkCmdEncodeVideoKHR");
}

SwapChainSupportDetails VulkanDevice::querySwapChainSupportDetails() const
{
	SwapChainSupportDetails details;

	//surface capabilites
	vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_vkPhysicalDevice, m_vkSurfaceKHR, &details.m_surfaceCapabilites);

	//surface formats
	uint32_t formatCount;
	vkGetPhysicalDeviceSurfaceFormatsKHR(m_vkPhysicalDevice, m_vkSurfaceKHR, &formatCount, nullptr);
	if (formatCount != 0) 
	{
		details.m_formats.resize(formatCount);
		vkGetPhysicalDeviceSurfaceFormatsKHR(m_vkPhysicalDevice, m_vkSurfaceKHR, &formatCount, details.m_formats.data());
	}

	//surface present modes
	uint32_t presentModeCount;
	vkGetPhysicalDeviceSurfaceFormatsKHR(m_vkPhysicalDevice, m_vkSurfaceKHR, &presentModeCount, nullptr);
	if (presentModeCount != 0)
	{
		details.m_presentModes.resize(presentModeCount);
		vkGetPhysicalDeviceSurfacePresentModesKHR(m_vkPhysicalDevice, m_vkSurfaceKHR, &presentModeCount, details.m_presentModes.data());
	}

	return details;
}

VkInstance VulkanDevice::getVkInstance() const { return m_vkInstance; }
VkDevice VulkanDevice::getDevice() const { return m_vkDevice; }
VkSurfaceKHR VulkanDevice::getSurface() const { return m_vkSurfaceKHR; }
float VulkanDevice::getAspect() const { return m_window.getAspect(); }
VkQueue VulkanDevice::getGraphicsQueue() const { return m_graphicsQueue; }
VkQueue VulkanDevice::getPresentQueue() const { return m_presentQueue; }
VkQueue VulkanDevice::getVideoDecodeQueue() const { return m_videoDecodeQueue; }
QueueFamilyIndices VulkanDevice::getQueueFamilyIndices() const { return m_queueFamilyIndices; }
VkCommandPool VulkanDevice::getCommandPool() const { return m_vkCommandPool; }
VkPhysicalDeviceProperties VulkanDevice::getPhysicalDeviceProperties() const { return m_vkPhysicalDeviceProperties; }
void VulkanDevice::getWindowFrameBufferSize(int* width, int* height) const { glfwGetFramebufferSize(m_window.getWindow(), width, height); }

uint32_t VulkanDevice::findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties, VkMemoryPropertyFlags alternativeProperties)
{
	VkPhysicalDeviceMemoryProperties physicalDevMemProperties{};
	vkGetPhysicalDeviceMemoryProperties(m_vkPhysicalDevice, &physicalDevMemProperties);

	for (uint32_t i = 0; i < physicalDevMemProperties.memoryTypeCount; i++) 
	{
		if (typeFilter & (1 << i) && (physicalDevMemProperties.memoryTypes[i].propertyFlags & properties) == properties)
		{
			return i;
		}
	}
	//check alternative memory property
	for (uint32_t i = 0; i < physicalDevMemProperties.memoryTypeCount; i++)
	{
		if (typeFilter & (1 << i) && (physicalDevMemProperties.memoryTypes[i].propertyFlags & alternativeProperties) == alternativeProperties)
		{
			return i;
		}
	}

	throw std::runtime_error("failed to find a suitable memory type");
}

VkCommandBuffer VulkanDevice::beginSingleTimeCommands() 
{
	VkCommandBufferAllocateInfo cmdBufferAllocateInfo{};
	cmdBufferAllocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	cmdBufferAllocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	cmdBufferAllocateInfo.commandPool = m_vkCommandPool;
	cmdBufferAllocateInfo.commandBufferCount = 1;

	VkCommandBuffer commandBuffer;
	if (vkAllocateCommandBuffers(m_vkDevice, &cmdBufferAllocateInfo, &commandBuffer) != VK_SUCCESS) 
	{
		throw std::runtime_error("failed to allocate single time Vulkan command buffer");
	}
	VkCommandBufferBeginInfo cmdBufferBeginInfo{};
	cmdBufferBeginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	cmdBufferBeginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

	vkBeginCommandBuffer(commandBuffer, &cmdBufferBeginInfo);

	return commandBuffer;
}

void VulkanDevice::endSingleTimeCommands(VkCommandBuffer commandBuffer) 
{
	vkEndCommandBuffer(commandBuffer);

	VkSubmitInfo submitInfo{};
	submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submitInfo.commandBufferCount = 1;
	submitInfo.pCommandBuffers = &commandBuffer;

	vkQueueSubmit(m_graphicsQueue, 1, &submitInfo, VK_NULL_HANDLE);
	vkQueueWaitIdle(m_graphicsQueue);

	vkFreeCommandBuffers(m_vkDevice, m_vkCommandPool, 1, &commandBuffer);
}

bool VulkanDevice::getShader(const std::string& shaderPath, VkShaderModule& shaderOut)
{
	auto it = m_shaderCache.find(shaderPath);
	if (it != m_shaderCache.end()) 
	{
		shaderOut = it->second;
		return true;
	}
	else 
	{
		return false;
	}
}

void VulkanDevice::addShader(const std::string& shaderPath, VkShaderModule shader)
{
	m_shaderCache[shaderPath] = shader;
}

VkSampler VulkanDevice::getDefaultTextureSampler() const
{
	return m_vkSamplers[0];
}

VkSampler VulkanDevice::getShadowMapSampler() const
{
	return m_vkSamplers[1];
}
