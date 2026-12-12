#pragma once

#include "animatedgameobject.h"

struct FlashAnimController : public AnimControllerBase {
	float currentTime = 0.f;
	ll::LightNode* baseNode = nullptr;
	ll::LightAnimation* currentAnim = nullptr;

	FlashAnimController() {};
	FlashAnimController(ll::LightMesh* meshRef);
};

class HFlashBang : public HAnimatedGameObject {
public:
	FlashAnimController controller;

	HFlashBang(ll::LightMesh* meshRef);
	void updateAnimation(float deltaTime, bool updateMatrices) override;
};