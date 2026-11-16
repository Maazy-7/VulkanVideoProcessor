#include <iostream>
#include "Window.h"
#include "VulkanDevice.h"
#include "VideoDecoder.h"

int main() 
{
	Window window(800, 600, "window");

	VulkanDevice device(window, 0);
	VideoDecoder decoder(device);
	decoder.allocateSessionMemory();

	while (!window.windowShouldClose())
	{
		if (glfwGetKey(window.getWindow(), GLFW_KEY_ESCAPE)) { window.setWindowClose(true); }
		window.pollEvents();
	}
	return 0;
}