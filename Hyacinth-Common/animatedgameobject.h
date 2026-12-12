#pragma once

#include "light_loader/light_loader.h"
#include "ecs/entity.h" // for anim state stuff

enum TURN_ANIM_STATE {
	NEEDS_TURN_LEFT,
	NEEDS_TURN_RIGHT,
	TURNING,
	IDLE
};

// enum MOVEMENT_STATE {
// 	M_NULL_STATE,
// 	M_IDLE,
// 	M_WALKING,
// 	M_RUNNING
// };

enum ANIMATION_TYPE {
	A_TP_IDLE,
	A_TP_RUNNING,

	A_TP_LEFT_TURN,
	A_TP_RIGHT_TURN,

	A_PISTOL_EQUIP,
	A_PISTOL_IDLE,
	A_PISTOL_WALK,
	A_PISTOL_CROUCH_IDLE,
	A_PISTOL_CROUCH_WALK,
	A_PISTOL_SHOOT,
	A_PISTOL_RELOAD,

	A_GRENADE_EQUIP,
	A_GRENADE_IDLE,
	A_GRENADE_THROW,
};

class AnimControllerBase {
public:
	std::unordered_map<ANIMATION_TYPE, ll::LightAnimation*> animations;
	void updateTime();

	static void updateSamplers(ll::LightAnimation* animation, ll::LightAnimChannel* channel, Transform* t, float currentTime);
};

// not listed, but each needs an update function for parameters used in animation update
class HAnimatedGameObject {
private:
	void updateJoints();

public:
	bool active = true;
	bool isViewModel = false;
	HAnimatedGameObject* parentObject = nullptr;
	ll::LightNode* parentMeshNode = nullptr;
	Transform transform;
	ll::LightMesh* mesh = nullptr;
	std::unordered_map<uint32_t, Transform> prevNodeTransforms;
	std::unordered_map<uint32_t, Transform> nodeTransforms;
	glm::mat4* jointMatrixData = nullptr;

	virtual void updateAnimation(float deltaTime, bool updateMatrices = true);

	void destroy();

	// helpers for setting up node transform storage
	static void hookUpTransformParents(ll::LightNode* n, std::unordered_map<uint32_t, Transform>& nodeTransforms);
	static void addNodeTransform(ll::LightNode* n, std::unordered_map<uint32_t, Transform>& nodeTransforms);

	HAnimatedGameObject() {};
	HAnimatedGameObject(ll::LightMesh* meshRef);
	glm::mat4 getStackedNodeMatrix(ll::LightNode* node);
	void setParentObject(HAnimatedGameObject* aobject, ll::LightNode* childNode, ll::LightNode* parentNode);
};