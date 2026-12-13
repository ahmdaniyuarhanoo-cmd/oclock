// world_save.cpp
#include "world_save.hpp"
#include "world.hpp"

#include <SDL.h>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>

namespace {

constexpr char SAVE_MAGIC[8] = {'O', 'C', 'W', 'L', 'D', 'S', 'A', 'V'};
constexpr uint32_t SAVE_VERSION = 1u;

template <typename T>
bool writePod(std::ofstream& out, const T& val) {
    out.write(reinterpret_cast<const char*>(&val), sizeof(T));
    return static_cast<bool>(out);
}

template <typename T>
bool readPod(std::ifstream& in, T& val) {
    in.read(reinterpret_cast<char*>(&val), sizeof(T));
    return static_cast<bool>(in);
}

} // namespace

std::string WorldSaveManager::getSaveDirectory() {
    char* prefPath = SDL_GetPrefPath(ORG_NAME, APP_NAME);
    if (!prefPath) {
        return "./";
    }
    std::string dir(prefPath);
    SDL_free(prefPath);
    return dir;
}

std::string WorldSaveManager::getSaveFilePath(unsigned int seed) {
    std::string dir = getSaveDirectory();
    if (!dir.empty() && dir.back() != '/' && dir.back() != '\\') {
        dir += '/';
    }
    return dir + "world_" + std::to_string(seed) + ".sav";
}

bool WorldSaveManager::hasSaveFile(unsigned int seed) {
    const std::string path = getSaveFilePath(seed);
    std::ifstream in(path, std::ios::binary);
    return in.good();
}

bool WorldSaveManager::saveWorld(unsigned int seed, const WorldSaveData& data) {
    const std::string path = getSaveFilePath(seed);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        std::cerr << "WorldSaveManager: failed to open save file for writing: " << path << "\n";
        return false;
    }

    out.write(SAVE_MAGIC, sizeof(SAVE_MAGIC));
    if (!out) return false;

    const uint32_t version = SAVE_VERSION;
    const uint32_t seedVal = static_cast<uint32_t>(seed);
    if (!writePod(out, version) || !writePod(out, seedVal)) return false;

    // إحداثيات اللاعب واتجاه الكاميرا والخانة النشطة
    if (!writePod(out, data.playerPos.x) ||
        !writePod(out, data.playerPos.y) ||
        !writePod(out, data.playerPos.z) ||
        !writePod(out, data.camForward.x) ||
        !writePod(out, data.camForward.y) ||
        !writePod(out, data.camForward.z) ||
        !writePod(out, data.lookPitch) ||
        !writePod(out, data.selectedHotbarIndex)) {
        return false;
    }

    // البلوكات الموضوعة (placed)
    const uint32_t placedCount = static_cast<uint32_t>(data.placed.size());
    if (!writePod(out, placedCount)) return false;
    for (const auto& kv : data.placed) {
        const int32_t gx = static_cast<int32_t>(std::get<0>(kv.first));
        const int32_t gy = static_cast<int32_t>(std::get<1>(kv.first));
        const int32_t gz = static_cast<int32_t>(std::get<2>(kv.first));
        const int32_t bt = static_cast<int32_t>(kv.second);
        if (!writePod(out, gx) || !writePod(out, gy) || !writePod(out, gz) || !writePod(out, bt)) {
            return false;
        }
    }

    // البلوكات المكسورة (broken)
    const uint32_t brokenCount = static_cast<uint32_t>(data.broken.size());
    if (!writePod(out, brokenCount)) return false;
    for (const auto& coord : data.broken) {
        const int32_t gx = static_cast<int32_t>(std::get<0>(coord));
        const int32_t gy = static_cast<int32_t>(std::get<1>(coord));
        const int32_t gz = static_cast<int32_t>(std::get<2>(coord));
        if (!writePod(out, gx) || !writePod(out, gy) || !writePod(out, gz)) {
            return false;
        }
    }

    // خانات الحقيبة والشريط السريع
    const uint32_t slotCount = static_cast<uint32_t>(data.inventorySlots.size());
    if (!writePod(out, slotCount)) return false;
    for (const auto& slot : data.inventorySlots) {
        const int32_t bt = static_cast<int32_t>(slot.blockType);
        const int32_t cnt = static_cast<int32_t>(slot.count);
        if (!writePod(out, bt) || !writePod(out, cnt)) {
            return false;
        }
    }

    out.flush();
    return static_cast<bool>(out);
}

bool WorldSaveManager::loadWorld(unsigned int seed, WorldSaveData& outData) {
    const std::string path = getSaveFilePath(seed);
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        return false;
    }

    char magic[8]{};
    in.read(magic, sizeof(magic));
    if (!in || std::memcmp(magic, SAVE_MAGIC, sizeof(SAVE_MAGIC)) != 0) {
        std::cerr << "WorldSaveManager: invalid save magic in " << path << "\n";
        return false;
    }

    uint32_t version = 0;
    uint32_t fileSeed = 0;
    if (!readPod(in, version) || version != SAVE_VERSION || !readPod(in, fileSeed)) {
        std::cerr << "WorldSaveManager: unsupported save version in " << path << "\n";
        return false;
    }

    WorldSaveData loaded;
    loaded.seed = fileSeed;

    if (!readPod(in, loaded.playerPos.x) ||
        !readPod(in, loaded.playerPos.y) ||
        !readPod(in, loaded.playerPos.z) ||
        !readPod(in, loaded.camForward.x) ||
        !readPod(in, loaded.camForward.y) ||
        !readPod(in, loaded.camForward.z) ||
        !readPod(in, loaded.lookPitch) ||
        !readPod(in, loaded.selectedHotbarIndex)) {
        return false;
    }

    uint32_t placedCount = 0;
    if (!readPod(in, placedCount) || placedCount > 2000000u) return false;
    for (uint32_t i = 0; i < placedCount; ++i) {
        int32_t gx = 0, gy = 0, gz = 0, bt = 0;
        if (!readPod(in, gx) || !readPod(in, gy) || !readPod(in, gz) || !readPod(in, bt)) {
            return false;
        }
        loaded.placed[std::make_tuple(gx, gy, gz)] = static_cast<BlockType>(bt);
    }

    uint32_t brokenCount = 0;
    if (!readPod(in, brokenCount) || brokenCount > 2000000u) return false;
    for (uint32_t i = 0; i < brokenCount; ++i) {
        int32_t gx = 0, gy = 0, gz = 0;
        if (!readPod(in, gx) || !readPod(in, gy) || !readPod(in, gz)) {
            return false;
        }
        loaded.broken.insert(std::make_tuple(gx, gy, gz));
    }

    uint32_t slotCount = 0;
    if (!readPod(in, slotCount) || slotCount > 1024u) return false;
    loaded.inventorySlots.reserve(slotCount);
    for (uint32_t i = 0; i < slotCount; ++i) {
        int32_t bt = 0, cnt = 0;
        if (!readPod(in, bt) || !readPod(in, cnt)) {
            return false;
        }
        loaded.inventorySlots.push_back(InventorySlotRecord{bt, cnt});
    }

    outData = std::move(loaded);
    return true;
}