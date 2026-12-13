#pragma once

#include <iostream>
#include "PxPhysics.h"
#include "PxScene.h"
#include "PxSceneDesc.h"
#include "PxRigidStatic.h"
#include "foundation/PxFoundation.h"
#include "foundation/PxPhysicsVersion.h"
#include "extensions/PxDefaultErrorCallback.h"
#include "extensions/PxDefaultAllocator.h"
#include "extensions/PxDefaultCpuDispatcher.h"
#include "extensions/PxDefaultSimulationFilterShader.h"
#include "pvd/PxPvd.h"
#include "pvd/PxPvdTransport.h"
#include "pvd/PxPvdSceneClient.h"
#include "PxPhysicsAPI.h"
#include "common/PxTolerancesScale.h"
#include "cooking/PxTriangleMeshDesc.h"
#include "cooking/PxCooking.h"
#include "characterkinematic/PxController.h"
#include "characterkinematic/PxControllerManager.h"
#include "characterkinematic/PxCapsuleController.h"
#include "geometry/PxGeometryQuery.h"
#include "geometry/PxGeometryHit.h"
#include "PxRigidDynamic.h"

#include <unordered_map>
#include "glm/glm.hpp"
#include "glm/gtc/quaternion.hpp"
#include "light_loader/light_loader.h"
#include "network/hyacinth_network.h"
#include "ragdoll.h"

constexpr float FLASH_VELOCTIY = 20.f;

constexpr physx::PxU32 WORLD				= 1 << 0;
constexpr physx::PxU32 PLAYER_CAPSULE		= 1 << 1;
constexpr physx::PxU32 RAGDOLL				= 1 << 2;

enum PHYICS_HIT_TYPE {
	P_WORLD,
	P_CHARACTER
};

struct controllerUserData {
	uint32_t id;
};

struct hitReg {
	bool hit;
	uint32_t entityHitId;
	glm::vec3 footPosHit;
	glm::vec3 hitPos;
	glm::vec3 hitNormal;
	PHYICS_HIT_TYPE hitType;
};

static physx::PxVec3 physxVec(glm::vec3 v) {
	return physx::PxVec3(v.x, v.y, v.z);
}

static physx::PxExtendedVec3 physxEVec(glm::vec3 v) {
	return physx::PxExtendedVec3(v.x, v.y, v.z);
}

static glm::vec3 glmPhysxEVec(physx::PxExtendedVec3 v) {
	return glm::vec3(v.x, v.y, v.z);
}

static glm::vec3 glmPhysxVec(physx::PxVec3 v) {
	return glm::vec3(v.x, v.y, v.z);
}

class PhysicsManager {
private:
	bool recordMemoryAllocations = true;

	std::mutex charLock;

	physx::PxDefaultErrorCallback defaultErrorCallback;
	physx::PxDefaultAllocator defaultAllocatorCallback;
	physx::PxPvd* pVirtDebug = NULL;

	physx::PxFoundation* pFoundation = NULL;
	physx::PxPhysics* pPhysics = NULL;

	physx::PxDefaultCpuDispatcher* pDispatcher;
	physx::PxTolerancesScale pTolerancesScale;
	physx::PxMaterial* pMaterial = NULL;
	physx::PxMaterial* pFrictionMaterial = NULL;

	physx::PxControllerManager* pCManager = NULL;
	physx::PxCapsuleControllerDesc controllerDesc;

	std::unordered_map<uint32_t, Ragdoll> ragdolls;

	void loadShape(std::vector<physx::PxShape*>& shapes, ll::LightMesh* mesh, ll::LightNode* node);

public:
	physx::PxScene* pScene = NULL;
	physx::PxCapsuleGeometry capGeom;
	physx::PxSphereGeometry sphereGeom;
	physx::PxSphereGeometry jointGeom;
	std::vector<physx::PxTriangleMeshGeometry> worldGeom;
	std::unordered_map<uint32_t, physx::PxController*> clientControllers;
	std::unordered_map<uint32_t, PhysicsEnt> clientPhysicsObjects;
	std::unordered_map<uint32_t, physx::PxRigidDynamic*> worldObjects;
	std::vector<physx::PxShape*> createPhysicsFromMesh(ll::LightMesh* object);
	ThreadSafeQueue<Event> physicsEventQueue;

	void initPhysics(bool debug);
	void addRagdoll(uint32_t id, ll::LightMesh* meshRef);
	void addCharacterController(uint32_t cId, ll::LightMesh* meshRef);
	void removeCharacterController(uint32_t cId);
	void addStaticPhysicsObject(std::unique_ptr<ll::LightMesh>& object);
	void updatePhysicsServer(EntityManager* entityManager);
	void updateCamera(uint32_t eId, float camSpeed, SimulateStruct& p, Transform& t, bool serverSide, float deltaTime, CamRecoil* r = nullptr);
	void updatePlayerMovement(uint32_t eId, Entity* ent, Transform& t, SimulateStruct& s);
	void addNetworkEntityCapsuleCollider(uint32_t cId);
	void setNetworkEntityCapColliderPosition(ServerSnapshot* s, uint32_t selfId);

	void addDynamicNetworkSphere(uint32_t worldID, glm::vec3 spawnPos, glm::vec3 initialVelocity);
	void updateAllWorldObjects(std::unordered_map<uint32_t, Ordnance*>& ord, std::unordered_map<uint32_t, ServersideClient*>& clients);

	hitReg traceBullet(Transform& camTransform);

	hitReg playerShooting(uint32_t eId, Transform& t, rewindSnapshot* snapshotToTrace);
};