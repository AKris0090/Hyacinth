#include "hcinth_assetdrawer.h"

std::unique_ptr<ll::LightMesh>& HAssetDrawer::getStaticMeshRef(std::string meshName) {
	auto found = staticMeshes.find(meshName);
	if (found == staticMeshes.end()) {
		throw std::runtime_error("yo TWIN that mesh does NOT EXIST");
	}
	else {
		return found->second;
	}
}

std::unique_ptr<ll::LightMesh>& HAssetDrawer::getAnimatedMeshRef(std::string meshName) {
	auto found = skinnedMeshes.find(meshName);
	if (found == skinnedMeshes.end()) {
		throw std::runtime_error("yo TWIN that skinned mesh does NOT EXIST");
	}
	else {
		return found->second;
	}
}

void HAssetDrawer::uploadBuffersToGPU() {
	// vertex buffer
	size_t vertexBufferSize = sizeof(Vertex) * vertices.size();
	g_vertexBuffer = vkdeviceutils::createBuffer(vertexBufferSize, VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR, VMA_MEMORY_USAGE_GPU_ONLY, 0, "vertex_buffer");
	vkdeviceutils::uploadToBuffer(g_vertexBuffer, vertexBufferSize, vertices.data());

	// index buffer
	size_t indexBufferSize = sizeof(uint32_t) * indices.size();
	g_indexBuffer = vkdeviceutils::createBuffer(indexBufferSize, VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR, VMA_MEMORY_USAGE_GPU_ONLY, 0, "index_buffer");
	vkdeviceutils::uploadToBuffer(g_indexBuffer, indexBufferSize, indices.data());

	// material info buffer
	size_t materialDataBufferSize = sizeof(ll::LightMaterialInstance) * materials.size();
	materialInfoBuffer = vkdeviceutils::createBuffer(materialDataBufferSize, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, VMA_MEMORY_USAGE_GPU_ONLY, 0, "material_info_ssbo");
	vkdeviceutils::uploadToBuffer(materialInfoBuffer, materialDataBufferSize, materials.data());
}

void HAssetDrawer::bindTextures(VkDescriptorSet& textureSet) {
	uint32_t textureOffset = 0;
	for (auto& tex : textures) {
		vkdescriptorutils::queueWriteImage(textureSet, 0, textureOffset, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, tex, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
		textureOffset++;
	}
}

void HAssetDrawer::createAddTextureFromFile(std::string filepath, VkFormat format) {
	VulkanImage texImage{};
	stbi_uc* pixels = nullptr;
	int texWidth, texHeight, texChannels;
	pixels = stbi_load(assetPath(filepath).c_str(), &texWidth, &texHeight, &texChannels, STBI_rgb_alpha);
	if (!pixels) {
		throw std::runtime_error("failed to load dummy image " + filepath + "!");
	}
	texImage.extent.width = texWidth;
	texImage.extent.height = texHeight;

	VkExtent3D imageExtents{};
	imageExtents.width = texImage.extent.width;
	imageExtents.height = texImage.extent.height;
	imageExtents.depth = 1;

	texImage = vkimageutils::createTextureImage((void*)pixels, imageExtents, format, VK_IMAGE_USAGE_SAMPLED_BIT, true);
	vkimageutils::createImageSampler(texImage);
	textures.push_back(texImage);

	stbi_image_free(pixels);
}

void HAssetDrawer::addDummyTextures() {
	for (const auto& [path, format] : DUMMY_TEX_PATHS) {
		createAddTextureFromFile(path, format);
	}
}

void HAssetDrawer::addUITextures() {
	for (const auto& [path, format] : UI_TEXTURE_PATHS) {
		createAddTextureFromFile(path, format);
	}
	for (const auto& [path, format] : WORLD_UI_TEXTURE_PATHS) {
		createAddTextureFromFile(path, format);
	}
	for (const auto& [path, format] : DECAL_TEXTURE_PATHS) {
		createAddTextureFromFile(path, format);
	}
	decalMatOffset = static_cast<uint32_t>(materials.size());
	materials.push_back(ll::LightMaterialInstance{
		.baseColorIndex = static_cast<uint32_t>(textures.size() - 1),
		.normalIndex = ll::DUMMY_NORMAL_TEX_INDEX,
		.metallicRoughnessIndex = ll::DUMMY_METALROUGH_TEX_INDEX,
		.alphaCutoff = 0.5f
	}); // add decal texture
}

void HAssetDrawer::loadAnimation(std::string meshName, std::string filename, std::string animName) {
	if (skinnedMeshes.find(meshName) == skinnedMeshes.end()) {
		std::cout << "Animation: " << animName << " not found in file : " << filename << std::endl;
		throw std::runtime_error("Animation not found in file: " + filename);
	}
	ll::loadAnimation(filename, animName, skinnedMeshes[meshName]);
}

void HAssetDrawer::loadMesh(std::string fileName, std::string meshName, bool skinned, bool loadMaterials) {
	ll::LightLoaderOptions op{};
	op.vertexOffset = static_cast<uint32_t>(vertices.size());
	op.indexOffset = static_cast<uint32_t>(indices.size());
	op.textureOffset = static_cast<uint32_t>(textures.size());
	op.materialOffset = static_cast<uint32_t>(materials.size());
	op.loadAnimations = skinned;
	op.loadMaterials = true;

	std::unique_ptr<ll::LightMesh> owned = ll::loadFromFile(fileName, op);
	ll::LightMesh* m = owned.get();
	m->meshName = meshName;
	skinned ? skinnedMeshes[meshName] = std::move(owned) : staticMeshes[meshName] = std::move(owned);

	// offload vertices/indices
	AABB bounds{
		.min = m->bounds.min,
		.max = m->bounds.max
	};

	for (const auto& v : m->vertices) {
		vertices.push_back(Vertex{
			.pos = glm::vec4(v.pos, v.uv.x),
			.normal = glm::vec4(v.normal, v.uv.y),
			.tangent = v.tangent,
			.jointIndices = v.jointIndices,
			.jointWeights = v.jointWeights
		});
	}

	if (indices.empty()) {
		indices.swap(m->indices);
	}
	else {
		indices.insert(indices.end(), m->indices.begin(), m->indices.end());
	}

	if (loadMaterials) {
		// create textures and materials
		for (const auto& t : m->textures) {
			VkExtent3D imageExtents{};
			imageExtents.width = t.width;
			imageExtents.height = t.height;
			imageExtents.depth = 1;
			VkFormat format = (t.texType == ll::L_TEXTURE_TYPE::L_UNORM) ? VK_FORMAT_R8G8B8A8_UNORM : VK_FORMAT_R8G8B8A8_SRGB;

			VulkanImage texImage = vkimageutils::createTextureImage((void*)t.textureData.data(), imageExtents, format, VK_IMAGE_USAGE_SAMPLED_BIT, true);
			vkimageutils::createImageSampler(texImage);
			textures.push_back(texImage);
		}

		if (materials.empty()) {
			materials.swap(m->materials);
		}
		else {
			materials.insert(materials.end(), m->materials.begin(), m->materials.end());
		}
	}
}

HAssetDrawer::HAssetDrawer() {
	FullscreenQuad::addFullscreenQuad(vertices, indices);
	UnitCube::addUnitCube(vertices, indices);

	materials.push_back(ll::LightMaterialInstance{
		.baseColorIndex = ll::DUMMY_COLOR_TEX_INDEX,
		.normalIndex = ll::DUMMY_NORMAL_TEX_INDEX,
		.metallicRoughnessIndex = ll::DUMMY_METALROUGH_TEX_INDEX,
		.alphaCutoff = 0.5f
	});
}

void HAssetDrawer::shutdown() {
	vkdeviceutils::destroyBuffer(g_vertexBuffer);
	vkdeviceutils::destroyBuffer(g_indexBuffer);
	vkdeviceutils::destroyBuffer(materialInfoBuffer);

	for (auto& t : textures) {
		vkimageutils::destroyImage(t);
	}
}