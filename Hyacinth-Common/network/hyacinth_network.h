#pragma once

#include <stdint.h>
#include <iostream>
#include <vector>
#include <queue>
#include <deque>
#include <string>
#include <utility>
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <unordered_map>
#include "ecs/transform.h"
#include "ecs/entity.h"
#include "tp_character.h"
#include <chrono>
#include <sstream>
#include <thread>
#include <utility>
#include <shared_mutex>
#include <mutex>

#pragma comment(lib, "Ws2_32.lib")

constexpr int DEFAULT_LEN = 512;
constexpr int MAX_CONNECTIONS = 12;

// 2 fixed frames of input buffer for network jitter - tested 1, 128hz likes 2 better
constexpr int SERVER_INPUT_BUFFER = 2;

constexpr int SERVER_FRAME_LAG = 100;

// constexpr float SERVER_TIMESTEP = 0.1f;
constexpr float SERVER_TIMESTEP = 0.0078125f;

namespace {
	using namespace std::chrono_literals;
	// constexpr std::chrono::duration<double, std::milli> SERVER_TIMESTEP_MS = 100ms;
	constexpr std::chrono::duration<double, std::milli> SERVER_TIMESTEP_MS = 7.8125ms;
};

// max rewind is 140 ms (from official valorant servers)
// if server frame lag is 100, (for demo purposes), 100 * 7.8125, ceil is 782ms max rewind
constexpr int MAX_REWIND = (782 + static_cast<int>(SERVER_TIMESTEP * 1000.f) - 1) / static_cast<int>(SERVER_TIMESTEP * 1000.f);

static auto now() {
	return std::chrono::steady_clock::now();
}

static uint64_t getNowMs() {
	return std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now().time_since_epoch()
	).count();
}

struct ClientRequestConnectionPacket {
	uint32_t port = 0;
	uint32_t tick = 0;

	std::string toString();
	void fromString(std::string s);
};

struct ClientUpdatePacket {
	uint32_t id;
	uint32_t tick = 0;
	uint32_t ack = 0; 
	float pitch = 0.f;
	float yaw = 0.f;
	int8_t movementFB = 0;
	int8_t movementLR = 0;
	int8_t movementUD = 0;
	bool jump = false;
	bool sprint = false;
	bool crouch = false;
	bool lmb = false;
	bool r = false;
	bool num1 = false;
	bool num2 = false;

	uint64_t serverTimestamp;

	std::string toString();
	static ClientUpdatePacket fromString(std::string s);
};

const auto clientPacketCmp = [](const ClientUpdatePacket& a, const ClientUpdatePacket& b) {
	return a.tick > b.tick;
};

struct SimulateStruct {
	uint32_t id;
	uint32_t tick = 0;
	uint32_t ackedTick;
	uint64_t receivedTimestamp;
	float pitch = 0.f;
	float yaw = 0.f;
	int8_t movementFB = 0;
	int8_t movementLR = 0;
	bool jump = false;
	bool sprint = false;
	bool crouch = false;
	bool shooting = false;
	bool reloading = false;
	bool num1 = false;
	bool num2 = false;

	void addPacket(ClientUpdatePacket pack);
	void reset() {
		movementFB = 0;
		movementLR = 0;
		jump = false;
		shooting = false;
		sprint = false;
		crouch = false;
	}
};

struct ServersideClient {
	Entity entity;
	SimulateStruct bufferedPacket;
	uint32_t id;
	sockaddr_in clientAddr;
	ClientUpdatePacket previousInput;
	std::priority_queue<ClientUpdatePacket, std::vector<ClientUpdatePacket>, decltype(clientPacketCmp)> clientPacketBuffer;
	long long heartBeat;
	uint64_t ping = 0;
	int clientAddrLen;
	uint32_t tickBasis = 0;
	uint32_t tickBasisOffset = SERVER_INPUT_BUFFER;
	bool tickOffsetSet = false;

	// queue of <sendTick, timestamp>
	std::queue<std::pair<uint32_t, uint64_t>> sendTimestamps;
	bool foundTimestamp(uint32_t serverTickNum);

	// returns true if the correct packet for this current tick is found, false otherwise
	bool getPacketFor(uint32_t tickNum);
};

constexpr float FLASH_AIR_TIME = 1.6f;

enum FLASH_STATE {
	WINDUP,
	POP
};

struct Ordnance {
	Entity entity;
	FLASH_STATE currentState;
	float lifetimeTimer = 0.f;
	
	FLASH_STATE updateFlashState(float deltaTime) {
		lifetimeTimer += deltaTime;
		if (lifetimeTimer > FLASH_AIR_TIME) {
			currentState = POP;
		}
		return currentState;
	}
};

struct ServerSnapshot {
	std::vector<Entity> entities;
	uint32_t processedTickNum = 0;
	uint32_t serverTickNum = 0;
	uint64_t time = 0;

	std::string toString();
	static ServerSnapshot fromString(std::string s);
};

class InterpolationPacketBuffer {
public:
	float timeAggregate;
	std::pair<ServerSnapshot, ServerSnapshot> packetBuffer;
	std::shared_mutex packetBufferMutex;

	void newPacket(ServerSnapshot snap) {
		std::unique_lock<std::shared_mutex> l(packetBufferMutex);
		packetBuffer.first = packetBuffer.second;
		packetBuffer.second = snap;
		timeAggregate = 0.f;
	}

	ServerSnapshot getInterpolatedSimPacket(float timeDelta) {
		timeAggregate += timeDelta;
		if (timeAggregate > SERVER_TIMESTEP) {
			timeAggregate = SERVER_TIMESTEP;
		}
		float alpha = timeAggregate / SERVER_TIMESTEP;

		std::shared_lock<std::shared_mutex> l(packetBufferMutex);
		ServerSnapshot p;
		for (auto& fromEntity : packetBuffer.first.entities) {
			Entity* secondEnt = nullptr;
			for (auto& toEntity : packetBuffer.second.entities) {
				if (toEntity.id == fromEntity.id) {
					secondEnt = &toEntity;
				}
			}
			if (!secondEnt) continue;
			Entity newEntity;
			newEntity.camSpeed = fromEntity.camSpeed;
			newEntity.moveSpeed = fromEntity.moveSpeed;
			newEntity.id = fromEntity.id;
			newEntity.type = fromEntity.type;
			newEntity.transform = fromEntity.transform.lerpTo(secondEnt->transform, alpha);
			newEntity.isMoving = fromEntity.isMoving || secondEnt->isMoving;
			newEntity.health = secondEnt->health;
			newEntity.flashPercentage = glm::lerp(fromEntity.flashPercentage, secondEnt->flashPercentage, alpha);
			newEntity.flashNDCX = secondEnt->flashNDCX;
			newEntity.flashNDCY = secondEnt->flashNDCY;
			p.entities.push_back(newEntity);
		}
		return p;
	}
};

struct EntityManager {
	static constexpr uint8_t MAX = 10;
	std::shared_mutex clientsMutex;
	std::unordered_map<uint32_t, ServersideClient*> clients;
	std::unordered_map<uint32_t, Ordnance*> worldObjects;
	std::unordered_map<uint32_t, HTPCharacter*> characterGameObjects;
};

enum SERVER_EVENT {
	CLIENT_JOIN,
	CLIENT_DISCONNECT,
};

struct Event {
	SERVER_EVENT eventType;
	uint32_t clientID;
	ServersideClient* newClient;
	sockaddr_in clientAddr;
	int clientAddrSize;
};

template<typename T>
class ThreadSafeQueue {
private:
	std::mutex lock;
	std::queue<T> queue;

public:
	void push(const T& object) {
		std::lock_guard<std::mutex> l(lock);
		queue.push(object);
	}

	bool pop(T& objOut) {
		std::unique_lock<std::mutex> unL(lock);

		if (queue.empty()) {
			return false;
		}

		objOut = queue.front();
		queue.pop();
		return true;
	}
};

struct entityPositionSnapshot {
	uint32_t id;
	glm::vec3 pos;
};

struct rewindSnapshot {
	uint32_t tickNum;
	std::vector<entityPositionSnapshot> entityPositions;
};

class RewindRingBuffer {
private:
	struct arrItem {
		arrItem* prev = nullptr;
		arrItem* next = nullptr;
		rewindSnapshot item;
	};

	arrItem* head = nullptr;
	arrItem* tail = nullptr;
	int length = 0;

	void pop() {
		if (length == 0) return;

		if (length == 1) {
			delete head;
			head = tail = nullptr;
			length = 0;
			return;
		}

		arrItem* placeholder = head->next;
		head->next->prev = nullptr;
		delete head;
		head = placeholder;

		length--;
	}

public:
	void push(rewindSnapshot item) {
		arrItem* t = new arrItem();
		t->item = item;

		if (length == 0) {
			head = tail = t;
			length++;
			return;
		}

		tail->next = t;
		t->prev = tail;
		tail = t;
		length++;

		if (length >= MAX_REWIND) {
			pop();
		}
	}

	rewindSnapshot getSnapshotFromTick(uint32_t tickNum) {
		if (!head) {
			rewindSnapshot r;
			r.tickNum = INT_MAX;
			return r;
		}

		arrItem* t = head;
		while (t != tail && t->item.tickNum != tickNum) {
			t = t->next;
		}
		if (t->item.tickNum == tickNum) {
			return t->item;
		}
		else {
			rewindSnapshot r;
			r.tickNum = INT_MAX;
			return r;
		}
	}
};

// layer on top of network to simulate lag
class LagSimulator {
public:
	// map<deliver_time, packet>
	std::unordered_map<uint32_t, std::queue<ClientUpdatePacket>> lagPacketBuffer;
	std::mutex buffLock;
};