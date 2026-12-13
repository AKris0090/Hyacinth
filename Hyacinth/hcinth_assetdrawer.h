#pragma once

#include "vkimageutils.h"
#include "vkdescriptorutils.h"

#include "light_loader/light_loader.h"

#include "fullscreen_quad.h"
#include "unit_cube.h"

#include "stb_image/stb_image.h"
#include "assets_helper.h"

const std::vector<std::pair<std::string, VkFormat>> DUMMY_TEX_PATHS = {
	{ "shaders/dummyNormal.png", VK_FORMAT_R8G8B8A8_UNORM },
	{ "shaders/dummyMetallicRoughness.png", VK_FORMAT_R8G8B8A8_UNORM },
	{ "shaders/dummyColor.png", VK_FORMAT_R8G8B8A8_SRGB }
};

const std::vector<std::pair<std::string, VkFormat>> UI_TEXTURE_PATHS = {
	{ "ui/crosshair.png", VK_FORMAT_R8G8B8A8_SRGB },
	{ "ui/characterportrait.png", VK_FORMAT_R8G8B8A8_SRGB },
	{ "ui/bullet.png", VK_FORMAT_R8G8B8A8_SRGB },
	{ "ui/flash.png", VK_FORMAT_R8G8B8A8_SRGB }
};

const std::vector<std::pair<std::string, VkFormat>> WORLD_UI_TEXTURE_PATHS = {
	{ "ui/healthbar.png", VK_FORMAT_R8G8B8A8_SRGB }
};

const std::vector<std::pair<std::string, VkFormat>> DECAL_TEXTURE_PATHS = {
	{ "decals/wall_hole.png", VK_FORMAT_R8G8B8A8_SRGB }
};

const std::vector<std::pair<std::string, std::string>> EXTRA_OBJECTS = {
	{ "objects/sphere.glb", "unit_sphere" }
};

constexpr int DUMMY_MATERIAL = 0;

static std::string getFilePathExtension(const std::string& FileName) {
	if (FileName.find_last_of(".") != std::string::npos)
		return FileName.substr(FileName.find_last_of(".") + 1);
	return "";
}

// need mesh represnetation object to hold a global ID and a base vertex offset into the global vertex buffer

// KEY IDEA: lightloader should only be for loading objects into memory. Scene should only be for objects and renderItems, objects should have a mesh reference ( either static or skinned )
// if object has a static mesh, then check if the mesh ID is already in static mesh renderItems. If present, add to instance count and throw in the transform matrix into buffer                                        

// one object per renderable instance in the scene

class HAssetDrawer {
public:
	std::vector<Vertex>		vertices;
	VulkanBuffer			g_vertexBuffer;

	std::vector<uint32_t>	indices;
	VulkanBuffer			g_indexBuffer;

	uint32_t meshCount = 0;
	uint32_t skinnedVertexCount = 0;
	std::unordered_map<std::string, std::unique_ptr<ll::LightMesh>> staticMeshes;
	std::unordered_map<std::string, std::unique_ptr<ll::LightMesh>> skinnedMeshes;

	uint32_t decalMatOffset = 0;

	std::vector<ll::LightMaterialInstance> materials;
	VulkanBuffer materialInfoBuffer;

	std::vector<VulkanImage> textures;

	void loadMesh(std::string fileName, std::string meshName, bool skinned, bool loadMaterials);
	void loadAnimation(std::string meshName, std::string filename, std::string animName);

	std::unique_ptr<ll::LightMesh>& getStaticMeshRef(std::string meshName);
	std::unique_ptr<ll::LightMesh>& getAnimatedMeshRef(std::string meshName);

	void uploadBuffersToGPU();
	void createAddTextureFromFile(std::string filepath, VkFormat format);
	void addDummyTextures();
	void addUITextures();
	void bindTextures(VkDescriptorSet& textureSet);
	void shutdown();

	HAssetDrawer();
};