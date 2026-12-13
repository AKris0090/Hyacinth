#include "pch.h"
#include "light_loader.h"
#include "tangentHelper.h" 

#define TINYGLTF3_IMPLEMENTATION
#define TINYGLTF3_ENABLE_FS
#define TINYGLTF3_ENABLE_STB_IMAGE
#pragma warning(push)
#pragma warning(disable: 4996)
#include "tinygltf-3.1.0/tiny_gltf_v3.h"
#pragma warning(pop)
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image/stb_image.h"

#define LPRINT(x) std::cout << "[LIGHTLOADER] " << x << std::endl;

static uint32_t numLoadingTasks = 0;
static uint32_t loaded = 0;
constexpr int PRINT_BAR_WIDTH = 50;

static void printProgress() {
    float loadProgress = (float) loaded / (float) numLoadingTasks;
    std::cout << "[";
    int pos = PRINT_BAR_WIDTH * (int) loadProgress;
    for (int i = 0; i < PRINT_BAR_WIDTH; i++) {
        if (i < pos) std::cout << "=";
        else if (i == pos) std::cout << ">";
        else std::cout << " ";
    }
    std::cout << "] " << (int)(loadProgress * 100.f) << "%\r";
    std::cout.flush();
}

static std::string tg3StrtoString(tg3_str tg) {
    if (tg.data == nullptr || tg.len == 0) return std::string();
    return std::string(tg.data, tg.len);
}

static ll::LightAABB getBoundingBox(std::vector<LightVertex>& vertices) {
    ll::LightAABB bounds;
    bounds.min = glm::vec4(glm::vec3(vertices[0].pos), 1.f);
    bounds.max = glm::vec4(glm::vec3(vertices[0].pos), 1.f);
    for (const auto& v : vertices) {
        bounds.grow(glm::vec4(v.pos.x, v.pos.y, v.pos.z, 1.f));
    }
    return bounds;
}

static ll::LightTexture loadTexture(const tg3_model& model, ll::L_TEXTURE_TYPE format, uint32_t imageIndex) {
    ll::LightTexture tex{};
    const tg3_image& curImage = model.images[imageIndex];

    if (curImage.buffer_view < 0) {
        throw std::runtime_error("[LIGHTLOADER] Image " + std::to_string(imageIndex) + " has no buffer view!");
    }

    const tg3_buffer_view& bv = model.buffer_views[curImage.buffer_view];
    const tg3_buffer& buffer = model.buffers[bv.buffer];

    const uint8_t* encoded = buffer.data.data + bv.byte_offset;
    uint64_t encoded_size = bv.byte_length;

    stbi_uc* pixels = stbi_load_from_memory(encoded, static_cast<int>(bv.byte_length), &tex.width, &tex.height, &tex.component, STBI_rgb_alpha);

    tex.texType = format;
    tex.component = 4;
    const size_t size = static_cast<size_t>(tex.width) * tex.height * 4;
    tex.textureData.resize(size);
    memcpy(tex.textureData.data(), pixels, size);
    stbi_image_free(pixels);

    if (curImage.name.len == 0) {
        tex.texName = "image_" + tg3StrtoString(curImage.uri);
    }
    else {
        tex.texName = tg3StrtoString(curImage.name);
    }

    return tex;
}

static void loadSkins(const tg3_model& model, std::unique_ptr<ll::LightMesh>& mesh) {
    tg3_skin glTFSkin = model.skins[0];
    mesh.get()->jointMatrixSize = glTFSkin.joints_count * sizeof(glm::mat4);
    ll::LightSkin& skinOut = mesh->skin;

    for (uint32_t i = 0; i < glTFSkin.joints_count; i++) {
        int jointIndex = glTFSkin.joints[i];
        ll::LightNode * node = mesh->getNodeByIndex(jointIndex);
        if (node)
        {
            skinOut.joints.push_back(node);
        }
    }

    if (glTFSkin.inverse_bind_matrices > -1)
    {
        const tg3_accessor& accessor = model.accessors[glTFSkin.inverse_bind_matrices];
        const tg3_buffer_view& buffer_view = model.buffer_views[accessor.buffer_view];
        const tg3_buffer& buffer = model.buffers[buffer_view.buffer];
        skinOut.inverseBindMatrices.resize(accessor.count);
        memcpy(skinOut.inverseBindMatrices.data(), &buffer.data.data[accessor.byte_offset + buffer_view.byte_offset], accessor.count * sizeof(glm::mat4));
    }

    loaded++;
    printProgress();
}

static void loadSingleAnimation(std::unique_ptr<ll::LightMesh>& meshToAddAnim, const tg3_model& model, size_t animIndex) {
    tg3_animation glTFAnimation = model.animations[animIndex];
    std::string animName = tg3StrtoString(glTFAnimation.name);

    meshToAddAnim->animations[animName] = ll::LightAnimation();
    meshToAddAnim->animations[animName].samplers.resize(glTFAnimation.samplers_count);
    for (size_t j = 0; j < glTFAnimation.samplers_count; j++)
    {
        tg3_animation_sampler glTFSampler = glTFAnimation.samplers[j];
        ll::LightAnimSampler& dstSampler = meshToAddAnim->animations[animName].samplers[j];
        dstSampler.interpolation = tg3StrtoString(glTFSampler.interpolation);

        {
            const tg3_accessor& accessor = model.accessors[glTFSampler.input];
            const tg3_buffer_view& buffer_view = model.buffer_views[accessor.buffer_view];
            const tg3_buffer& buffer = model.buffers[buffer_view.buffer];
            const void* dataPtr = &buffer.data.data[accessor.byte_offset + buffer_view.byte_offset];
            const float* buf = static_cast<const float*>(dataPtr);
            for (size_t index = 0; index < accessor.count; index++)
            {
                dstSampler.inputs.push_back(buf[index]);
            }
            for (auto input : meshToAddAnim->animations[animName].samplers[j].inputs)
            {
                if (input < meshToAddAnim->animations[animName].start)
                {
                    meshToAddAnim->animations[animName].start = input;
                };
                if (input > meshToAddAnim->animations[animName].end)
                {
                    meshToAddAnim->animations[animName].end = input;
                }
            }
        }

        {
            const tg3_accessor& accessor = model.accessors[glTFSampler.output];
            const tg3_buffer_view& buffer_view = model.buffer_views[accessor.buffer_view];
            const tg3_buffer& buffer = model.buffers[buffer_view.buffer];
            const void* dataPtr = &buffer.data.data[accessor.byte_offset + buffer_view.byte_offset];
            switch (accessor.type)
            {
            case TG3_TYPE_VEC3: {
                const glm::vec3* buf = static_cast<const glm::vec3*>(dataPtr);
                for (size_t index = 0; index < accessor.count; index++)
                {
                    dstSampler.outputsVec4.push_back(glm::vec4(buf[index], 0.0f));
                }
                break;
            }
            case TG3_TYPE_VEC4: {
                const glm::vec4* buf = static_cast<const glm::vec4*>(dataPtr);
                for (size_t index = 0; index < accessor.count; index++)
                {
                    dstSampler.outputsVec4.push_back(buf[index]);
                }
                break;
            }
            default: {
                LPRINT("Unknown accessor type");
                break;
            }
            }
        }
    }

    meshToAddAnim->animations[animName].channels.resize(glTFAnimation.channels_count);
    for (size_t j = 0; j < glTFAnimation.channels_count; j++)
    {
        tg3_animation_channel glTFChannel = glTFAnimation.channels[j];
        ll::LightAnimChannel& dstChannel = meshToAddAnim->animations[animName].channels[j];
        dstChannel.path = tg3StrtoString(glTFChannel.target.path);
        dstChannel.samplerIndex = glTFChannel.sampler;
        dstChannel.node = meshToAddAnim->getNodeByIndex(glTFChannel.target.node);
    }
}

static void loadAnimations(const tg3_model& input, std::unique_ptr<ll::LightMesh>& mesh) {
    for (size_t i = 0; i < input.animations_count; i++)
    {
        loadSingleAnimation(mesh, input, i);

        loaded++;
        printProgress();
    }
}

static int32_t findAttr(const tg3_primitive& p, const char* name) {
    for (uint32_t i = 0; i < p.attributes_count; i++) {
        if (tg3_str_equals_cstr(p.attributes[i].key, name)) return p.attributes[i].value;
    }
    return -1;
}

static void loadNode(const tg3_model& model, const tg3_node& nodeIn, std::unique_ptr<ll::LightMesh>& mesh, uint32_t nodeIndex, ll::LightNode* parent, uint32_t materialOffset) {
    SMikkTSpaceContext mikktContext = { .m_pInterface = &MikkTInterface };

    ll::LightNode* node = new ll::LightNode();
    node->parent = parent;
    node->nodeIndex = nodeIndex;
    node->nodeName = tg3StrtoString(nodeIn.name);
    if (parent) node->transform.parent = &parent->transform;

    if (nodeIn.skin > -1) {
        mesh->meshOwnerNode = node;
    }

    if (nodeIn.has_matrix) {
        glm::mat4 m = glm::mat4(glm::make_mat4(nodeIn.matrix));

        glm::vec3 skew;
        glm::vec4 perspective;

        glm::decompose(m, node->transform.scale, node->transform.rotation, node->transform.position, skew, perspective);
    }
    else {
        node->transform.position = glm::vec3(glm::make_vec3(nodeIn.translation));
        node->transform.rotation = glm::quat(glm::make_quat(nodeIn.rotation));
        node->transform.scale = glm::make_vec3(glm::make_vec3(nodeIn.scale));
    }

    if (nodeIn.children_count > 0) {
        for (size_t i = 0; i < nodeIn.children_count; i++) {
            mesh->numNodes++;
            loadNode(model, model.nodes[nodeIn.children[i]], mesh, nodeIn.children[i], node, materialOffset);
        }
    }

    if (nodeIn.mesh > -1) {
        mesh->numMeshedNodes++;
        const tg3_mesh gltfMesh = model.meshes[nodeIn.mesh];
        for (size_t i = 0; i < gltfMesh.primitives_count; i++) {
            const tg3_primitive& gltfPrim = gltfMesh.primitives[i];
            std::vector<LightVertex> primVertices;
            std::vector<uint32_t> primIndices;
            ll::LightPrimitive p;
            p.materialIndex = (gltfPrim.material < 0 ? 0 : gltfPrim.material) + materialOffset;
            if (gltfPrim.material < 0) p.materialIndex = 0; // first material should ALWAYS be a dummy mat
            bool hasSkin = false;

            uint32_t currentNumIndices = 0;
            uint32_t currentNumVertices = 0;

            // FOR VERTICES
            const float* positionBuff = nullptr;
            const float* normalsBuff = nullptr;
            const float* uvBuff = nullptr;
            const float* tangentsBuff = nullptr;
            const void* jointIndicesBuffer = nullptr;
            const float* jointWeightsBuffer = nullptr;

            int currentAttribute = -1;
            if ((currentAttribute = findAttr(gltfPrim, "POSITION")) >= 0) {
                const tg3_accessor& accessor = model.accessors[currentAttribute];
                const tg3_buffer_view& view = model.buffer_views[accessor.buffer_view];
                positionBuff = reinterpret_cast<const float*>(&(model.buffers[view.buffer].data.data[accessor.byte_offset + view.byte_offset]));
                currentNumVertices = static_cast<uint32_t>(accessor.count);
                currentAttribute = -1;
            }
            if ((currentAttribute = findAttr(gltfPrim, "NORMAL")) >= 0) {
                const tg3_accessor& accessor = model.accessors[currentAttribute];
                const tg3_buffer_view& view = model.buffer_views[accessor.buffer_view];
                normalsBuff = reinterpret_cast<const float*>(&(model.buffers[view.buffer].data.data[accessor.byte_offset + view.byte_offset]));
                currentAttribute = -1;
            }
            if ((currentAttribute = findAttr(gltfPrim, "TEXCOORD_0")) >= 0) {
                const tg3_accessor& accessor = model.accessors[currentAttribute];
                const tg3_buffer_view& view = model.buffer_views[accessor.buffer_view];
                uvBuff = reinterpret_cast<const float*>(&(model.buffers[view.buffer].data.data[accessor.byte_offset + view.byte_offset]));
                currentAttribute = -1;
            }
            if ((currentAttribute = findAttr(gltfPrim, "TANGENT")) >= 0) {
                const tg3_accessor& accessor = model.accessors[currentAttribute];
                const tg3_buffer_view& view = model.buffer_views[accessor.buffer_view];
                tangentsBuff = reinterpret_cast<const float*>(&(model.buffers[view.buffer].data.data[accessor.byte_offset + view.byte_offset]));
                currentAttribute = -1;
            }
            int jointType;
            if ((currentAttribute = findAttr(gltfPrim, "JOINTS_0")) >= 0) {
                const tg3_accessor& accessor = model.accessors[currentAttribute];
                jointType = accessor.component_type;
                const tg3_buffer_view& view = model.buffer_views[accessor.buffer_view];
                jointIndicesBuffer = reinterpret_cast<const void*>(&(model.buffers[view.buffer].data.data[accessor.byte_offset + view.byte_offset]));
                currentAttribute = -1;
            }
            if ((currentAttribute = findAttr(gltfPrim, "WEIGHTS_0")) >= 0) {
                const tg3_accessor& accessor = model.accessors[currentAttribute];
                const tg3_buffer_view& view = model.buffer_views[accessor.buffer_view];
                jointWeightsBuffer = reinterpret_cast<const float*>(&(model.buffers[view.buffer].data.data[accessor.byte_offset + view.byte_offset]));
                currentAttribute = -1;
            }

            hasSkin = (jointIndicesBuffer && jointWeightsBuffer);

            for (size_t vert = 0; vert < currentNumVertices; vert++) {
                LightVertex v{};

                v.pos = glm::make_vec3(&positionBuff[vert * 3]);
                v.normal = glm::normalize(glm::vec3(normalsBuff ? glm::make_vec3(&normalsBuff[vert * 3]) : glm::vec3(0.0f)));
                v.uv = uvBuff ? glm::make_vec2(&uvBuff[vert * 2]) : glm::vec3(0.0f);
                v.tangent = tangentsBuff ? glm::make_vec4(&tangentsBuff[vert * 4]) : glm::vec4(0.0f);

                if (hasSkin) {
                    switch (jointType) {
                    case TG3_COMPONENT_TYPE_UNSIGNED_SHORT: {
                        const uint16_t* buffer = static_cast<const uint16_t*>(jointIndicesBuffer);
                        v.jointIndices = glm::vec4(glm::make_vec4(&buffer[vert * 4]));
                        break;
                    }
                    case TG3_COMPONENT_TYPE_UNSIGNED_BYTE: {
                        const uint8_t* buffer = static_cast<const uint8_t*>(jointIndicesBuffer);
                        v.jointIndices = glm::vec4(glm::make_vec4(&buffer[vert * 4]));
                        break;
                    }
                    default:
                        std::cout << "Joint component type not supported" << std::endl;
                        break;
                    }
                }
                else {
                    v.jointIndices = glm::vec4(0.0f);
                }
                v.jointWeights = hasSkin ? glm::make_vec4(&jointWeightsBuffer[vert * 4]) : glm::vec4(0.0f);
                primVertices.push_back(v);
            }

            const tg3_accessor& accessor = model.accessors[gltfPrim.indices];
            const tg3_buffer_view& view = model.buffer_views[accessor.buffer_view];
            const tg3_buffer& buffer = model.buffers[view.buffer];

            switch (accessor.component_type) {
            case TG3_COMPONENT_TYPE_UNSIGNED_INT: {
                const uint32_t* buf = reinterpret_cast<const uint32_t*>(&buffer.data.data[accessor.byte_offset + view.byte_offset]);
                for (size_t index = 0; index < accessor.count; index++) {
                    primIndices.push_back(buf[index]);
                }
                break;
            }
            case TG3_COMPONENT_TYPE_UNSIGNED_SHORT: {
                const uint16_t* buf = reinterpret_cast<const uint16_t*>(&buffer.data.data[accessor.byte_offset + view.byte_offset]);
                for (size_t index = 0; index < accessor.count; index++) {
                    primIndices.push_back(buf[index]);
                }
                break;
            }
            case TG3_COMPONENT_TYPE_UNSIGNED_BYTE: {
                const uint8_t* buf = reinterpret_cast<const uint8_t*>(&buffer.data.data[accessor.byte_offset + view.byte_offset]);
                for (size_t index = 0; index < accessor.count; index++) {
                    primIndices.push_back(buf[index]);
                }
                break;
            }
            default:
                std::cout << "index component type not supported" << std::endl;
                throw std::runtime_error("index component type not supported");
            }

            if (!tangentsBuff) {
                LightGeomCapsule cap{
                    .v = primVertices,
                    .i = primIndices
                };
                generateTangents(&cap, mikktContext);
            }

            p.firstIndex = static_cast<uint32_t>(mesh->indices.size()) + mesh->firstIndex;
            p.indexCount = static_cast<uint32_t>(primIndices.size());
            p.firstVertex = static_cast<uint32_t>(mesh->vertices.size()) + mesh->vertexOffset;
            p.vertexCount = static_cast<uint32_t>(primVertices.size());

            p.bounds = getBoundingBox(primVertices);
            mesh->bounds.grow(p.bounds);

            for (auto& v : primVertices) {
                mesh->vertices.push_back(v);
                mesh->numVertices++;
            }

            for (auto& i : primIndices) {
                mesh->indices.push_back(i);
                mesh->indexCount++;
            }

            node->primitives.push_back(p);
        }
    }

    if (parent) {
        parent->children.push_back(node);
        if (nodeIn.mesh > -1) {
            mesh->meshedNodes.push_back(parent->children[parent->children.size() - 1]);
            mesh->numMeshedNodes++;
        }
    }
    else {
        mesh->parentNodes.push_back(node);
        if (nodeIn.mesh > -1) {
            mesh->meshedNodes.push_back(mesh->parentNodes[mesh->parentNodes.size() - 1]);
            mesh->numMeshedNodes++;
        }
    }

    mesh->numNodes++;

    loaded++;
    printProgress();
}

std::unique_ptr<ll::LightMesh> ll::loadFromFile(const std::string& filename, ll::LightLoaderOptions options) {
    LPRINT("Loading from : " + filename);

    std::unique_ptr<ll::LightMesh> mesh = std::make_unique<ll::LightMesh>();
    mesh->firstIndex = options.indexOffset;
    mesh->vertexOffset = options.vertexOffset;

    tg3_model m;
    tg3_error_stack errors;
    tg3_parse_options opts;

    tg3_parse_options_init(&opts);
    tg3_error_stack_init(&errors);

    opts.images_as_is = 0;

    tg3_error_code err = tg3_parse_file(&m, &errors, filename.c_str(), static_cast<uint32_t>(filename.length()), &opts);
    if (err != TG3_OK) {
        for (uint32_t i = 0; i < errors.count; i++) {
            fprintf(stderr, "[%d] %s\n", (int)errors.entries[i].severity, errors.entries[i].message ? errors.entries[i].message : "(null)");
        }
    }

    loaded = 0;
    numLoadingTasks = static_cast<uint32_t>(m.nodes_count + m.materials_count + m.images_count + m.skins_count + m.animations_count);

    const tg3_scene& scene = m.scenes[m.default_scene];
    for(uint32_t i = 0; i < scene.nodes_count; i++) {
        int nodeIndex = scene.nodes[i];
        const tg3_node& node = m.nodes[nodeIndex];
        loadNode(m, node, mesh, -1, nullptr, options.materialOffset);
    }

    if (options.loadMaterials) {
        std::vector<uint32_t> textureIndices(m.textures_count);
        for (size_t i = 0; i < m.textures_count; i++) {
            textureIndices[i] = m.textures[i].source;
        }

        std::unordered_set<uint32_t> imageIsSRGB;
        for (size_t i = 0; i < m.materials_count; i++) {
            ll::LightMaterialInstance material;
            const tg3_material& gltfMat = m.materials[i];
            const tg3_pbr_metallic_roughness& pbr = gltfMat.pbr_metallic_roughness;
            material.baseColor = glm::vec4(glm::make_vec4(pbr.base_color_factor));

            if (pbr.base_color_texture.index >= 0) {
                material.baseColorIndex = textureIndices[pbr.base_color_texture.index] + options.textureOffset;
                imageIsSRGB.insert(material.baseColorIndex - options.textureOffset);
            }
            else { material.baseColorIndex = ll::DUMMY_COLOR_TEX_INDEX; }
            if (gltfMat.normal_texture.index >= 0) {
                material.normalIndex = textureIndices[gltfMat.normal_texture.index] + options.textureOffset;
            }
            else { material.normalIndex = ll::DUMMY_NORMAL_TEX_INDEX; }
            if (pbr.metallic_roughness_texture.index >= 0) {
                material.metallicRoughnessIndex = textureIndices[pbr.metallic_roughness_texture.index] + options.textureOffset;
            }
            else { material.metallicRoughnessIndex = ll::DUMMY_METALROUGH_TEX_INDEX; }
            if (gltfMat.emissive_texture.index >= 0) {
                material.emissiveIndex = textureIndices[gltfMat.emissive_texture.index] + options.textureOffset;
            }
            else { material.emissiveIndex = ll::DUMMY_COLOR_TEX_INDEX; }
            material.alphaCutoff = (float) gltfMat.alpha_cutoff;

            material.metallic = (float) pbr.metallic_factor;
            material.roughness = (float) pbr.roughness_factor;

            mesh->materials.push_back(material);
            loaded++;
            printProgress();
        }

        for (uint32_t i = 0; i < m.images_count; i++) {
            ll::L_TEXTURE_TYPE format = (imageIsSRGB.find(i) == imageIsSRGB.end()) ? ll::L_TEXTURE_TYPE::L_UNORM : ll::L_TEXTURE_TYPE::L_RGB;
            mesh->textures.push_back(loadTexture(m, format, i));
            loaded++;
            printProgress();
        }
    }

    if (options.loadAnimations) {
        loadSkins(m, mesh);
        loadAnimations(m, mesh);
    }

    tg3_model_free(&m);
    tg3_error_stack_free(&errors);

    return mesh;
}

void ll::loadAnimation(const std::string& filename, const std::string& animName, std::unique_ptr<ll::LightMesh>& meshToAddAnim) {
    LPRINT("Loading from : " + filename);

    tinygltf3::Model model;
    tinygltf3::ErrorStack errors;
    tg3_error_code rc = tinygltf3::parse_file(model, errors, filename.c_str()); // detects .glb vs .gltf
    for (uint32_t i = 0; i < errors.count(); i++) LPRINT(errors.entry(i)->message);
    if (rc != TG3_OK) throw std::runtime_error("[LIGHTLOADER] Failed to load from gltf file!");
    const tg3_model& m = *model.get();

    size_t i = 0;
    for (; i < m.animations_count; i++) {
        if (tg3StrtoString(model->animations[i].name) == animName) {
            loadSingleAnimation(meshToAddAnim, m, i);
            break;
        }
    }
    if (i == m.animations_count) {
        LPRINT("Animation named: " + animName + " not found in file: " + filename);
        throw std::runtime_error("[LIGHTLOADER] Animation named: " + animName + " not found in file: " + filename);
    }
}

// NODE SEARCH FUNCTIONS /////////////////////////////

static ll:: LightNode* findNodeIndex(uint32_t index, ll::LightNode* current) {
    if (current->nodeIndex == index) {
        return current;
    }

    ll::LightNode* found = nullptr;
    if (current->children.size() > 0) {
        for (auto& child : current->children) {
            found = findNodeIndex(index, child);
            if (found != nullptr) {
                return found;
            }
        }
    }
    return found;
}

ll::LightNode* ll::LightMesh::getNodeByIndex(uint32_t index) {
    ll::LightNode* found = nullptr;
    for (auto& n : parentNodes) {
        found = findNodeIndex(index, n);
        if (found != nullptr) {
            break;
        }
    }
    if (found == nullptr) {
        LPRINT("TS does NOT have the node ur looking for :sob:");
        throw std::runtime_error("TS does NOT have the node ur looking for :sob:");
    }

    return found;
}

static ll::LightNode* findNodeName(std::string search, ll::LightNode* current) {
    if (current->nodeName == search) {
        return current;
    }

    ll::LightNode* found = nullptr;
    if (current->children.size() > 0) {
        for (auto& child : current->children) {
            found = findNodeName(search, child);
            if (found != nullptr) {
                return found;
            }
        }
    }
    return found;
}

ll::LightNode* ll::LightMesh::getNodeByName(std::string nodeName) {
    ll::LightNode* found = nullptr;
    for (auto& n : parentNodes) {
        found = findNodeName(nodeName, n);
        if (found != nullptr) {
            break;
        }
    }
    if (found == nullptr) {
        LPRINT("TS does NOT have the node ur looking for :sob:");
        throw std::runtime_error("TS does NOT have the node ur looking for :sob:");
    }

    return found;
}

bool ll::LightMesh::isParentOf(ll::LightNode* search, LightNode* target) {
    if (search == nullptr) {
        return false;
    }
    if (search == target) {
        return true;
    }
    return isParentOf(search->parent, target);
}
