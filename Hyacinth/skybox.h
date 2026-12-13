#pragma once

#include "vkpipelineutils.h"
#include "vkdescriptorutils.h"
#include "vkimageutils.h"
#include "unit_cube.h"
#include "fullscreen_quad.h"
#include <string>
#include <array>
#include "stb_image/stb_image.h"


const std::array<std::string, 6> skyboxPaths = {
	assetPath("skybox/darkstorm/px.png"),
	assetPath("skybox/darkstorm/nx.png"),
	assetPath("skybox/darkstorm/py.png"),
	assetPath("skybox/darkstorm/ny.png"),
	assetPath("skybox/darkstorm/pz.png"),
	assetPath("skybox/darkstorm/nz.png")
};

constexpr VkFormat SKYBOX_FORMAT = VK_FORMAT_R32G32B32A32_SFLOAT;

class SkyboxHelper {
private:
	DescriptorAllocator				m_descriptorAllocator{};
	VkDescriptorSetLayout m_skyboxSetLayout;
	void createSkyboxImage();

public:
	VulkanImage				m_skyboxImage;
	VkDescriptorSet			m_skyboxSet;
	VulkanPipelineBuilder	m_skyboxPipelineUtil;

	void setup(SWChainImageFormat swapchainImageFormat, VkDescriptorSetLayout& uniformLayout);
	void drawSkybox(VkCommandBuffer& cmd);
	void shutdown();
};