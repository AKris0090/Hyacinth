#include "pch.h"
#include "flashbang.h"

// *********************** CONTROLLER *********************** //
FlashAnimController::FlashAnimController(ll::LightMesh* meshRef) {
	baseNode = meshRef->getNodeByName("base");
}

// *********************** OBJECT *********************** // 

void HFlashBang::updateAnimation(float deltaTime, bool updateMatrices) {
	HAnimatedGameObject::updateAnimation(deltaTime, updateMatrices);
}

HFlashBang::HFlashBang(ll::LightMesh* meshIn) : HAnimatedGameObject(meshIn) {
	controller = FlashAnimController(meshIn);
}