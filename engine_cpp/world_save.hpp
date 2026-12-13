// world_save.hpp
#pragma once

#include <glm/glm.hpp>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

class World;
enum class BlockType : int;

struct InventorySlotRecord {
    int blockType = 0;
    int count = 0;
};

struct WorldSaveData {
    uint32_t seed = 2026u;
    glm::vec3 playerPos{0.0f};
    glm::vec3 camForward{0.0f, 0.0f, -1.0f};
    float lookPitch = 0.05f;
    int selectedHotbarIndex = 0;

    std::map<std::tuple<int, int, int>, BlockType> placed;
    std::set<std::tuple<int, int, int>> broken;
    std::vector<InventorySlotRecord> inventorySlots;
};

class WorldSaveManager {
public:
    static constexpr const char* ORG_NAME = "oclock";
    static constexpr const char* APP_NAME = "oclock_block";

    static std::string getSaveDirectory();
    static std::string getSaveFilePath(unsigned int seed);
    static bool hasSaveFile(unsigned int seed);

    static bool saveWorld(unsigned int seed, const WorldSaveData& data);
    static bool loadWorld(unsigned int seed, WorldSaveData& outData);
};