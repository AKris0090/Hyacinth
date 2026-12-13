#pragma once

#include "light_loader/light_loader.h"

class HStaticGameObject {
public:
	Transform transform;
	ll::LightMesh* mesh;

	HStaticGameObject() {};
	HStaticGameObject(ll::LightMesh* meshRef);
};