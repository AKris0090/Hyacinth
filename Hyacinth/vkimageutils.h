#pragma once

#include <vulkan/vulkan.h>
#include "vkdeviceutils.h"
#include "vma/vk_mem_alloc.h"
#include <cmath>
#include <algorithm>
#include <array>

struct ImageState {
	VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
	VkPipelineStageFlags2 stage = VK_PIPELINE_STAGE_2_NONE;
	VkAccessFlags2 access = VK_ACCESS_2_NONE;
};

namespace StateBin {
	constexpr inline ImageState colorAttachment = { VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT };
	constexpr inline ImageState depthAttachment = { VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT };
	constexpr inline ImageState stencilAttachment = { VK_IMAGE_LAYOUT_STENCIL_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT };
	constexpr inline ImageState shaderRead = { VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_READ_BIT };
	constexpr inline ImageState present = { VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_NONE }; // this is so that the signal sema can wait on a non-none stage
};

class VulkanImage {
public:
	VkImage image;
	VkImageView stencilImageView;
	VkImageView imageView;
	VkSampler imageSampler;
	VmaAllocation imageAllocation;
	VkExtent3D extent;
	VkFormat imageFormat;
	uint32_t mipLevels = 1;
	uint32_t arrayLayers = 1;
	ImageState state;

	void resetState();
	void transitionImage(VkCommandBuffer& cmd, const ImageState& dstState, VkImageAspectFlags aspect);
};

namespace vkimageutils {
	extern float maxAnisotropy;

	void	setMaxAnisotropy(float max);
	float	getMaxAnisotropy();
	void	setLinear(VkFormatFeatureFlags flag);
	bool	getLinearBlit();

	void						createImageSampler(VulkanImage& image, VkSamplerAddressMode samplerMode = VK_SAMPLER_ADDRESS_MODE_REPEAT, VkBorderColor bColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK);
	VkImageView					createImageView(VulkanImage& image, uint32_t baseArrayLayer, uint32_t layerCount, VkImageAspectFlags aspectFlags, bool cube);
	VulkanImage					createImageandView(VkExtent3D size, uint32_t arrayLayers, VkFormat format, VkImageUsageFlags usage, VkSampleCountFlagBits numSamples, bool mipped, std::string qual = "", bool cube = false);
	VulkanImage					createTextureImage(void* data, VkExtent3D size, VkFormat format, VkImageUsageFlags usage, bool mipped);
	VulkanImage					createSkyboxImage(std::array<float*, 6>& data, VkExtent3D size, VkFormat format, VkImageUsageFlags usage);
	void						transitionTexImage(VkCommandBuffer& cmd, VulkanImage& image, VkImageLayout currentLayout, VkImageLayout newLayout, VkImageAspectFlags aspectMask);
	void						generateMipmaps(VkCommandBuffer& commandBuffer, VulkanImage& image);
	VkRenderingAttachmentInfo	createColorAttachmentInfo(VkImageView& msaaColorView, const VkClearValue& clearColor, VkImageLayout imageLayout, bool clear = true);
	VkRenderingAttachmentInfo	createDepthAttachmentInfo(VkImageView& msaaDepthView, bool clear = true);
	VkRenderingAttachmentInfo	createStencilAttachmentInfo(VkImageView& stencilImageView, bool clear = true, uint8_t clearValue = 0);
	VkRenderingAttachmentInfo	createShadowAttachmentInfo(VkImageView& view);
	VulkanImage					createImageFromFloatData(uint32_t width, uint32_t height, VkFormat format, void* data);

	void						transitionImage(VkCommandBuffer& cmd, VulkanImage& image, ImageState from, ImageState to, VkImageAspectFlags aspect);
	void destroyImage(VulkanImage& image);
}