// world.cpp
#include "world.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iostream>

namespace {

struct CubeFaceDef {
    int nx;
    int ny;
    int nz;
    glm::vec3 normal;
    // 4 رؤوس لكل وجه بترتيب عكس عقارب الساعة
    glm::vec3 corners[4];
    float ao[4];
};

// الأوجه الستة للمكعب مع اتجاه الجار (nx, ny, nz) لفحص Face Culling
const std::array<CubeFaceDef, 6> CUBE_FACES = {{
    // +Y (أعلى)
    {
        0, 1, 0,
        glm::vec3(0.0f, 1.0f, 0.0f),
        {
            glm::vec3(-0.5f,  0.5f,  0.5f),
            glm::vec3( 0.5f,  0.5f,  0.5f),
            glm::vec3( 0.5f,  0.5f, -0.5f),
            glm::vec3(-0.5f,  0.5f, -0.5f)
        },
        {0.82f, 0.92f, 0.82f, 0.76f}
    },
    // -Y (أسفل)
    {
        0, -1, 0,
        glm::vec3(0.0f, -1.0f, 0.0f),
        {
            glm::vec3(-0.5f, -0.5f, -0.5f),
            glm::vec3( 0.5f, -0.5f, -0.5f),
            glm::vec3( 0.5f, -0.5f,  0.5f),
            glm::vec3(-0.5f, -0.5f,  0.5f)
        },
        {0.68f, 0.74f, 0.68f, 0.65f}
    },
    // +Z (أمام)
    {
        0, 0, 1,
        glm::vec3(0.0f, 0.0f, 1.0f),
        {
            glm::vec3(-0.5f, -0.5f,  0.5f),
            glm::vec3( 0.5f, -0.5f,  0.5f),
            glm::vec3( 0.5f,  0.5f,  0.5f),
            glm::vec3(-0.5f,  0.5f,  0.5f)
        },
        {0.74f, 0.80f, 0.92f, 0.82f}
    },
    // -Z (خلف)
    {
        0, 0, -1,
        glm::vec3(0.0f, 0.0f, -1.0f),
        {
            glm::vec3( 0.5f, -0.5f, -0.5f),
            glm::vec3(-0.5f, -0.5f, -0.5f),
            glm::vec3(-0.5f,  0.5f, -0.5f),
            glm::vec3( 0.5f,  0.5f, -0.5f)
        },
        {0.72f, 0.78f, 0.88f, 0.80f}
    },
    // +X (يمين)
    {
        1, 0, 0,
        glm::vec3(1.0f, 0.0f, 0.0f),
        {
            glm::vec3( 0.5f, -0.5f,  0.5f),
            glm::vec3( 0.5f, -0.5f, -0.5f),
            glm::vec3( 0.5f,  0.5f, -0.5f),
            glm::vec3( 0.5f,  0.5f,  0.5f)
        },
        {0.76f, 0.82f, 0.90f, 0.84f}
    },
    // -X (يسار)
    {
        -1, 0, 0,
        glm::vec3(-1.0f, 0.0f, 0.0f),
        {
            glm::vec3(-0.5f, -0.5f, -0.5f),
            glm::vec3(-0.5f, -0.5f,  0.5f),
            glm::vec3(-0.5f,  0.5f,  0.5f),
            glm::vec3(-0.5f,  0.5f, -0.5f)
        },
        {0.74f, 0.80f, 0.88f, 0.82f}
    }
}};

} // namespace

Perlin2D::Perlin2D(uint32_t seed) {
    for (int i = 0; i < 256; ++i) perm_[i] = i;
    uint32_t s = seed;
    for (int i = 255; i > 0; --i) {
        s = s * 1664525u + 1013904223u;
        int j = static_cast<int>(s % static_cast<uint32_t>(i + 1));
        std::swap(perm_[i], perm_[j]);
    }
    for (int i = 0; i < 512; ++i) perm_[i] = perm_[i & 255];
}

float Perlin2D::fade(float t) {
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

float Perlin2D::lerp(float a, float b, float t) {
    return a + t * (b - a);
}

float Perlin2D::grad(int hash, float x, float y) {
    switch (hash & 7) {
        case 0: return  x + y;
        case 1: return -x + y;
        case 2: return  x - y;
        case 3: return -x - y;
        case 4: return  x;
        case 5: return -x;
        case 6: return  y;
        default:return -y;
    }
}

float Perlin2D::noise(float x, float y) const {
    int xi = static_cast<int>(std::floor(x)) & 255;
    int yi = static_cast<int>(std::floor(y)) & 255;
    float xf = x - std::floor(x);
    float yf = y - std::floor(y);
    float u = fade(xf);
    float v = fade(yf);

    int aa = perm_[perm_[xi] + yi];
    int ab = perm_[perm_[xi] + yi + 1];
    int ba = perm_[perm_[xi + 1] + yi];
    int bb = perm_[perm_[xi + 1] + yi + 1];

    float x1 = lerp(grad(aa, xf, yf), grad(ba, xf - 1.0f, yf), u);
    float x2 = lerp(grad(ab, xf, yf - 1.0f), grad(bb, xf - 1.0f, yf - 1.0f), u);
    return lerp(x1, x2, v);
}

float Perlin2D::fbm(float x, float y, int octaves) const {
    float value = 0.0f;
    float amp = 0.5f;
    float freq = 1.0f;
    float norm = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        value += amp * noise(x * freq, y * freq);
        norm += amp;
        amp *= 0.5f;
        freq *= 2.02f;
    }
    return value / std::max(0.0001f, norm);
}

DynamicMesh::~DynamicMesh() {
    if (vbo_ != 0) glDeleteBuffers(1, &vbo_);
    if (vao_ != 0) glDeleteVertexArrays(1, &vao_);
}

void DynamicMesh::init() {
    if (vao_ == 0) glGenVertexArrays(1, &vao_);
    if (vbo_ == 0) glGenBuffers(1, &vbo_);

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(VoxelVertex), reinterpret_cast<const void*>(offsetof(VoxelVertex, pos)));

    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(VoxelVertex), reinterpret_cast<const void*>(offsetof(VoxelVertex, normal)));

    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(VoxelVertex), reinterpret_cast<const void*>(offsetof(VoxelVertex, uv)));

    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(VoxelVertex), reinterpret_cast<const void*>(offsetof(VoxelVertex, ao)));

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

void DynamicMesh::upload(const std::vector<VoxelVertex>& verts) {
    count_ = verts.size();
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    if (count_ > 0) {
        glBufferData(
            GL_ARRAY_BUFFER,
            static_cast<GLsizeiptr>(verts.size() * sizeof(VoxelVertex)),
            verts.data(),
            GL_DYNAMIC_DRAW
        );
    } else {
        glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

void DynamicMesh::draw() const {
    if (count_ == 0 || vao_ == 0) return;
    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(count_));
    glBindVertexArray(0);
}

World::World(uint32_t seed)
    : perlin_(seed), halfExtent_((CUBE_SIDE_COUNT * CELL_SIZE) * 0.5f) {}

World::~World() {
    if (atlasTex_ != 0) {
        glDeleteTextures(1, &atlasTex_);
        atlasTex_ = 0;
    }
}

int World::baseSurfaceY() const {
    return static_cast<int>(std::round(halfExtent_));
}

int World::minWorldY() const {
    return baseSurfaceY() - DEPTH_BELOW_SURFACE;
}

int World::maxWorldY() const {
    return baseSurfaceY() + BUILD_HEIGHT_ABOVE_SURFACE;
}

// أطلس 128x128 مقسم إلى 4x4 خلايا بكسلية (كل خلية 32x32 بكسل حاد)
bool World::initTextures() {
    constexpr int atlasW = 128;
    constexpr int atlasH = 128;
    constexpr int tilePx = 32;
    std::vector<uint8_t> pixels(atlasW * atlasH * 4, 255);

    auto setPx = [&](int px, int py, uint8_t r, uint8_t g, uint8_t b) {
        if (px < 0 || px >= atlasW || py < 0 || py >= atlasH) return;
        int idx = (py * atlasW + px) * 4;
        pixels[idx + 0] = r;
        pixels[idx + 1] = g;
        pixels[idx + 2] = b;
        pixels[idx + 3] = 255;
    };

    auto paintTile = [&](int tx, int ty, uint8_t baseR, uint8_t baseG, uint8_t baseB, int mode) {
        int ox = tx * tilePx;
        int oy = ty * tilePx;
        for (int y = 0; y < tilePx; ++y) {
            for (int x = 0; x < tilePx; ++x) {
                uint32_t h = static_cast<uint32_t>((ox + x) * 374761393u + (oy + y) * 668265263u);
                h = (h ^ (h >> 13)) * 1274126177u;
                int grain = static_cast<int>((h >> 28) & 3u) - 1;
                bool border = (x == 0 || y == 0 || x == tilePx - 1 || y == tilePx - 1);

                int r = baseR + grain * 16;
                int g = baseG + grain * 16;
                int b = baseB + grain * 16;

                if (mode == 1) { // عشب زمردي حيوي
                    if (y > tilePx - 6) { r -= 25; g += 28; b -= 10; }
                } else if (mode == 2) { // عنبر برتقالي دافئ
                    bool inner = (x >= 5 && x < tilePx - 5 && y >= 5 && y < tilePx - 5);
                    if (inner) { r = std::min(255, r + 35); g = std::min(255, g + 30); }
                } else if (mode == 3) { // كريستال فيروزي لامع
                    if ((x + y) % 7 == 0) { r = std::min(255, r + 45); g = std::min(255, g + 45); b = std::min(255, b + 35); }
                }

                if (border) {
                    r = static_cast<int>(r * 0.65f);
                    g = static_cast<int>(g * 0.65f);
                    b = static_cast<int>(b * 0.65f);
                }

                setPx(ox + x, oy + y,
                      static_cast<uint8_t>(std::clamp(r, 0, 255)),
                      static_cast<uint8_t>(std::clamp(g, 0, 255)),
                      static_cast<uint8_t>(std::clamp(b, 0, 255)));
            }
        }
    };

    paintTile(0, 0, 195, 212, 235, 0); // Stone
    paintTile(1, 0, 74,  198, 122, 1); // Grass
    paintTile(2, 0, 236, 198, 92,  0); // Sand
    paintTile(3, 0, 245, 132, 42,  2); // Amber
    paintTile(0, 1, 56,  196, 235, 3); // Crystal
    paintTile(1, 1, 68,  84,  118, 0); // MicroCore

    // خلية (2, 1): Bedrock أبيض مموج بكسلي
    {
        int ox = 2 * tilePx;
        int oy = 1 * tilePx;
        for (int y = 0; y < tilePx; ++y) {
            for (int x = 0; x < tilePx; ++x) {
                float wave1 = std::sin(x * 0.42f + std::cos(y * 0.35f) * 1.6f);
                float wave2 = std::cos((x + y) * 0.28f);
                float ripple = (wave1 * 0.65f + wave2 * 0.35f);

                uint32_t h = static_cast<uint32_t>((ox + x) * 374761393u + (oy + y) * 668265263u);
                h = (h ^ (h >> 13)) * 1274126177u;
                int micro = static_cast<int>((h >> 29) & 1u) * 6 - 3;

                int baseTone = static_cast<int>(235.0f + ripple * 17.0f) + micro;
                int r = baseTone;
                int g = baseTone + 2;
                int b = std::min(255, baseTone + 6);

                bool seam = (x == 0 || y == 0 || x == tilePx - 1 || y == tilePx - 1);
                if (seam) {
                    r -= 28;
                    g -= 26;
                    b -= 22;
                }

                setPx(ox + x, oy + y,
                      static_cast<uint8_t>(std::clamp(r, 175, 255)),
                      static_cast<uint8_t>(std::clamp(g, 178, 255)),
                      static_cast<uint8_t>(std::clamp(b, 182, 255)));
            }
        }
    }

    if (atlasTex_ == 0) {
        glGenTextures(1, &atlasTex_);
    }
    glBindTexture(GL_TEXTURE_2D, atlasTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, atlasW, atlasH, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    return true;
}

void World::getTileCoords(BlockType type, int& tx, int& ty) {
    switch (type) {
        case BlockType::Grass:     tx = 1; ty = 0; break;
        case BlockType::Sand:      tx = 2; ty = 0; break;
        case BlockType::Amber:     tx = 3; ty = 0; break;
        case BlockType::Crystal:   tx = 0; ty = 1; break;
        case BlockType::MicroCore: tx = 1; ty = 1; break;
        case BlockType::Bedrock:   tx = 2; ty = 1; break;
        case BlockType::Stone:
        default:                   tx = 0; ty = 0; break;
    }
}

glm::vec2 World::tileUV(BlockType type, float u01, float v01) {
    int tx = 0, ty = 0;
    getTileCoords(type, tx, ty);
    constexpr float invGrid = 1.0f / 4.0f;
    constexpr float pad = 0.002f;
    float u = (static_cast<float>(tx) + pad + u01 * (1.0f - 2.0f * pad)) * invGrid;
    float v = (static_cast<float>(ty) + pad + v01 * (1.0f - 2.0f * pad)) * invGrid;
    return glm::vec2(u, v);
}

int World::terrainSurfaceY(int gx, int gz) const {
    float wx = gx * CELL_SIZE;
    float wz = gz * CELL_SIZE;
    float nVal = perlin_.fbm(wx * 0.035f, wz * 0.035f, 4);
    int hOffset = static_cast<int>(std::round(nVal * 4.0f));
    return baseSurfaceY() + hOffset;
}

BlockType World::getBlockAt(int gx, int gy, int gz) const {
    auto key = std::make_tuple(gx, gy, gz);
    auto placedIt = placed_.find(key);
    if (placedIt != placed_.end()) {
        return placedIt->second;
    }
    if (broken_.find(key) != broken_.end()) {
        return BlockType::Air;
    }
    if (gy < minWorldY() || gy > maxWorldY()) {
        return BlockType::Air;
    }

    int surfY = terrainSurfaceY(gx, gz);
    if (gy == surfY) {
        return BlockType::Grass;
    }
    if (gy == surfY - 1) {
        return BlockType::Stone;
    }
    if (gy == surfY - 2) {
        return BlockType::Bedrock;
    }
    return BlockType::Air;
}

bool World::isSolidAt(int gx, int gy, int gz) const {
    return getBlockAt(gx, gy, gz) != BlockType::Air;
}

bool World::breakBlock(const glm::ivec3& coord, BlockType& outBrokenType) {
    BlockType t = getBlockAt(coord.x, coord.y, coord.z);
    if (t == BlockType::Air || t == BlockType::Bedrock) {
        return false;
    }

    auto key = std::make_tuple(coord.x, coord.y, coord.z);
    auto placedIt = placed_.find(key);
    if (placedIt != placed_.end()) {
        outBrokenType = placedIt->second;
        placed_.erase(placedIt);
    } else {
        outBrokenType = t;
        broken_.insert(key);
    }
    return true;
}

AABB World::makeBlockAABB(int gx, int gy, int gz) {
    float h = CELL_SIZE * 0.5f;
    glm::vec3 c(gx * CELL_SIZE, gy * CELL_SIZE, gz * CELL_SIZE);
    return AABB{c - glm::vec3(h), c + glm::vec3(h)};
}

bool World::intersects(const AABB& a, const AABB& b) {
    return (a.min.x < b.max.x && a.max.x > b.min.x) &&
           (a.min.y < b.max.y && a.max.y > b.min.y) &&
           (a.min.z < b.max.z && a.max.z > b.min.z);
}

bool World::placeBlock(const glm::ivec3& coord, BlockType type, const AABB& playerBox) {
    if (type == BlockType::Air) return false;
    if (coord.y < minWorldY() || coord.y > maxWorldY()) return false;
    if (getBlockAt(coord.x, coord.y, coord.z) != BlockType::Air) return false;

    if (intersects(makeBlockAABB(coord.x, coord.y, coord.z), playerBox)) {
        return false;
    }

    auto key = std::make_tuple(coord.x, coord.y, coord.z);
    broken_.erase(key);
    placed_[key] = type;
    return true;
}

RaycastHit World::raycast(const glm::vec3& origin, const glm::vec3& dir, float maxDist) const {
    RaycastHit result;
    glm::vec3 d = glm::normalize(dir);
    glm::vec3 o = origin + glm::vec3(0.5f * CELL_SIZE);

    int mapX = static_cast<int>(std::floor(o.x / CELL_SIZE));
    int mapY = static_cast<int>(std::floor(o.y / CELL_SIZE));
    int mapZ = static_cast<int>(std::floor(o.z / CELL_SIZE));

    float deltaDistX = (std::fabs(d.x) < 1e-6f) ? 1e30f : std::fabs(CELL_SIZE / d.x);
    float deltaDistY = (std::fabs(d.y) < 1e-6f) ? 1e30f : std::fabs(CELL_SIZE / d.y);
    float deltaDistZ = (std::fabs(d.z) < 1e-6f) ? 1e30f : std::fabs(CELL_SIZE / d.z);

    int stepX = (d.x < 0.0f) ? -1 : 1;
    int stepY = (d.y < 0.0f) ? -1 : 1;
    int stepZ = (d.z < 0.0f) ? -1 : 1;

    float sideDistX = (d.x < 0.0f)
        ? ((o.x - mapX * CELL_SIZE) / CELL_SIZE) * deltaDistX
        : (((mapX + 1) * CELL_SIZE - o.x) / CELL_SIZE) * deltaDistX;

    float sideDistY = (d.y < 0.0f)
        ? ((o.y - mapY * CELL_SIZE) / CELL_SIZE) * deltaDistY
        : (((mapY + 1) * CELL_SIZE - o.y) / CELL_SIZE) * deltaDistY;

    float sideDistZ = (d.z < 0.0f)
        ? ((o.z - mapZ * CELL_SIZE) / CELL_SIZE) * deltaDistZ
        : (((mapZ + 1) * CELL_SIZE - o.z) / CELL_SIZE) * deltaDistZ;

    glm::ivec3 lastNormal(0);
    float dist = 0.0f;

    for (int i = 0; i < 64; ++i) {
        BlockType t = getBlockAt(mapX, mapY, mapZ);
        if (t != BlockType::Air) {
            result.hit = true;
            result.blockCoord = glm::ivec3(mapX, mapY, mapZ);
            result.normal = lastNormal;
            result.type = t;
            return result;
        }

        if (sideDistX < sideDistY) {
            if (sideDistX < sideDistZ) {
                dist = sideDistX;
                sideDistX += deltaDistX;
                mapX += stepX;
                lastNormal = glm::ivec3(-stepX, 0, 0);
            } else {
                dist = sideDistZ;
                sideDistZ += deltaDistZ;
                mapZ += stepZ;
                lastNormal = glm::ivec3(0, 0, -stepZ);
            }
        } else {
            if (sideDistY < sideDistZ) {
                dist = sideDistY;
                sideDistY += deltaDistY;
                mapY += stepY;
                lastNormal = glm::ivec3(0, -stepY, 0);
            } else {
                dist = sideDistZ;
                sideDistZ += deltaDistZ;
                mapZ += stepZ;
                lastNormal = glm::ivec3(0, 0, -stepZ);
            }
        }

        if (dist > maxDist) break;
    }

    return result;
}

float World::maxSupportTopUnderPlayer(const glm::vec3& pos, float halfW) const {
    const float sampleOffsets[5][2] = {
        { 0.0f,   0.0f},
        {-halfW, -halfW},
        { halfW, -halfW},
        {-halfW,  halfW},
        { halfW,  halfW}
    };

    float maxTop = -1e30f;
    int footGy = static_cast<int>(std::floor((pos.y - 0.65f) / CELL_SIZE));
    for (int i = 0; i < 5; ++i) {
        int gx = static_cast<int>(std::floor((pos.x + sampleOffsets[i][0]) / CELL_SIZE));
        int gz = static_cast<int>(std::floor((pos.z + sampleOffsets[i][1]) / CELL_SIZE));

        for (int gy = footGy + 1; gy >= footGy - 3; --gy) {
            if (isSolidAt(gx, gy, gz)) {
                float topY = (gy + 0.5f) * CELL_SIZE;
                if (topY > maxTop) maxTop = topY;
                break;
            }
        }
    }
    return maxTop;
}

void World::moveAndCollidePlayer(glm::vec3& pos, glm::vec3& vel, float dt) const {
    constexpr float halfW = 0.42f;
    constexpr float playerH = 1.20f;

    auto makePlayerBox = [&](const glm::vec3& p) -> AABB {
        return AABB{
            glm::vec3(p.x - halfW, p.y - playerH * 0.5f, p.z - halfW),
            glm::vec3(p.x + halfW, p.y + playerH * 0.5f, p.z + halfW)
        };
    };

    auto collidesWorld = [&](const AABB& box) -> bool {
        int minX = static_cast<int>(std::floor(box.min.x / CELL_SIZE)) - 1;
        int maxX = static_cast<int>(std::floor(box.max.x / CELL_SIZE)) + 1;
        int minY = static_cast<int>(std::floor(box.min.y / CELL_SIZE)) - 1;
        int maxY = static_cast<int>(std::floor(box.max.y / CELL_SIZE)) + 1;
        int minZ = static_cast<int>(std::floor(box.min.z / CELL_SIZE)) - 1;
        int maxZ = static_cast<int>(std::floor(box.max.z / CELL_SIZE)) + 1;

        for (int gz = minZ; gz <= maxZ; ++gz) {
            for (int gy = minY; gy <= maxY; ++gy) {
                for (int gx = minX; gx <= maxX; ++gx) {
                    if (!isSolidAt(gx, gy, gz)) continue;
                    if (intersects(box, makeBlockAABB(gx, gy, gz))) {
                        return true;
                    }
                }
            }
        }
        return false;
    };

    pos.x += vel.x * dt;
    if (collidesWorld(makePlayerBox(pos))) {
        pos.x -= vel.x * dt;
        vel.x = 0.0f;
    }

    pos.z += vel.z * dt;
    if (collidesWorld(makePlayerBox(pos))) {
        pos.z -= vel.z * dt;
        vel.z = 0.0f;
    }

    pos.y += vel.y * dt;
    if (collidesWorld(makePlayerBox(pos))) {
        pos.y -= vel.y * dt;
        vel.y = 0.0f;
    }
}

void World::appendCube(std::vector<VoxelVertex>& out,
                       const glm::vec3& center,
                       float size,
                       BlockType type,
                       float baseAO) const {
    if (type == BlockType::Air) return;

    const glm::vec2 uvs[4] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
    const int idxTri[6] = {0, 1, 2, 0, 2, 3};

    for (const auto& f : CUBE_FACES) {
        for (int k = 0; k < 6; ++k) {
            int vi = idxTri[k];
            VoxelVertex v{};
            v.pos = center + f.corners[vi] * size;
            v.normal = f.normal;
            v.uv = tileUV(type, uvs[vi].x, uvs[vi].y);
            v.ao = std::clamp(f.ao[vi] * baseAO, 0.25f, 1.0f);
            out.push_back(v);
        }
    }
}

void World::appendCube(std::vector<VoxelVertex>& out,
                       int gx,
                       int gy,
                       int gz,
                       const glm::vec3& center,
                       float size,
                       BlockType type,
                       float baseAO,
                       bool cullNeighbors) const {
    if (type == BlockType::Air) return;

    const glm::vec2 uvs[4] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
    const int idxTri[6] = {0, 1, 2, 0, 2, 3};

    for (const auto& f : CUBE_FACES) {
        // حذف الوجه المخفي إذا كان المكعب المجاور في اتجاه الوجه صلباً
        if (cullNeighbors && isSolidAt(gx + f.nx, gy + f.ny, gz + f.nz)) {
            continue;
        }

        for (int k = 0; k < 6; ++k) {
            int vi = idxTri[k];
            VoxelVertex v{};
            v.pos = center + f.corners[vi] * size;
            v.normal = f.normal;
            v.uv = tileUV(type, uvs[vi].x, uvs[vi].y);
            v.ao = std::clamp(f.ao[vi] * baseAO, 0.25f, 1.0f);
            out.push_back(v);
        }
    }
}

void World::rebuildTerrainAround(DynamicMesh& mesh, const glm::vec3& focusPos) {
    static std::vector<VoxelVertex> verts;
    verts.clear();

    const int baseRadiusCells = static_cast<int>(std::ceil(VIEW_DISTANCE / CELL_SIZE));
    const int buildRadiusCells = baseRadiusCells + 4;
    const int baseX = static_cast<int>(std::floor(focusPos.x / CELL_SIZE));
    const int baseZ = static_cast<int>(std::floor(focusPos.z / CELL_SIZE));

    const int spanXZ = buildRadiusCells * 2 + 1;
    const size_t expectedVerts = static_cast<size_t>(spanXZ * spanXZ * 12);
    if (verts.capacity() < expectedVerts) {
        verts.reserve(expectedVerts);
    }

    // كاش مؤقت لارتفاع السطح حول مركز البناء لتفادي إعادة حساب perlin_.fbm لنفس العمود
    const int cachePad = 1;
    const int cacheSpan = spanXZ + cachePad * 2;
    const int cacheMinX = baseX - buildRadiusCells - cachePad;
    const int cacheMinZ = baseZ - buildRadiusCells - cachePad;
    static std::vector<int> surfaceCache;
    surfaceCache.resize(static_cast<size_t>(cacheSpan * cacheSpan));

    auto getCachedSurfaceY = [&](int gx, int gz) -> int {
        int ix = gx - cacheMinX;
        int iz = gz - cacheMinZ;
        if (ix >= 0 && ix < cacheSpan && iz >= 0 && iz < cacheSpan) {
            return surfaceCache[static_cast<size_t>(iz * cacheSpan + ix)];
        }
        return terrainSurfaceY(gx, gz);
    };

    for (int z = 0; z < cacheSpan; ++z) {
        for (int x = 0; x < cacheSpan; ++x) {
            surfaceCache[static_cast<size_t>(z * cacheSpan + x)] =
                terrainSurfaceY(cacheMinX + x, cacheMinZ + z);
        }
    }

    auto cachedBlockAt = [&](int gx, int gy, int gz) -> BlockType {
        auto key = std::make_tuple(gx, gy, gz);
        auto placedIt = placed_.find(key);
        if (placedIt != placed_.end()) {
            return placedIt->second;
        }
        if (broken_.find(key) != broken_.end()) {
            return BlockType::Air;
        }
        if (gy < minWorldY() || gy > maxWorldY()) {
            return BlockType::Air;
        }

        int surfY = getCachedSurfaceY(gx, gz);
        if (gy == surfY) {
            return BlockType::Grass;
        }
        if (gy == surfY - 1) {
            return BlockType::Stone;
        }
        if (gy == surfY - 2) {
            return BlockType::Bedrock;
        }
        return BlockType::Air;
    };

    auto cachedSolidAt = [&](int gx, int gy, int gz) -> bool {
        return cachedBlockAt(gx, gy, gz) != BlockType::Air;
    };

    const glm::vec2 uvs[4] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
    const int idxTri[6] = {0, 1, 2, 0, 2, 3};

    auto appendCulledBlock = [&](int gx, int gy, int gz, BlockType type) {
        if (type == BlockType::Air) return;
        glm::vec3 center(gx * CELL_SIZE, gy * CELL_SIZE, gz * CELL_SIZE);
        for (const auto& f : CUBE_FACES) {
            if (cachedSolidAt(gx + f.nx, gy + f.ny, gz + f.nz)) {
                continue;
            }
            for (int k = 0; k < 6; ++k) {
                int vi = idxTri[k];
                VoxelVertex v{};
                v.pos = center + f.corners[vi] * CELL_SIZE;
                v.normal = f.normal;
                v.uv = tileUV(type, uvs[vi].x, uvs[vi].y);
                v.ao = std::clamp(f.ao[vi], 0.25f, 1.0f);
                verts.push_back(v);
            }
        }
    };

    // 1. بناء طبقات التضاريس فقط (surfY - 2 إلى surfY) مع هامش +4 بلوكات
    for (int dz = -buildRadiusCells; dz <= buildRadiusCells; ++dz) {
        for (int dx = -buildRadiusCells; dx <= buildRadiusCells; ++dx) {
            int gx = baseX + dx;
            int gz = baseZ + dz;
            int surfY = getCachedSurfaceY(gx, gz);

            for (int gy = surfY - 2; gy <= surfY; ++gy) {
                BlockType t = cachedBlockAt(gx, gy, gz);
                if (t != BlockType::Air) {
                    appendCulledBlock(gx, gy, gz, t);
                }
            }
        }
    }

    // 2. إضافة البلوكات الموضوعة فعلياً (placed_) ضمن مدى الرؤية مهما كان ارتفاعها
    for (const auto& kv : placed_) {
        if (kv.second == BlockType::Air) continue;
        int gx = std::get<0>(kv.first);
        int gy = std::get<1>(kv.first);
        int gz = std::get<2>(kv.first);

        if (std::abs(gx - baseX) <= buildRadiusCells && std::abs(gz - baseZ) <= buildRadiusCells) {
            appendCulledBlock(gx, gy, gz, kv.second);
        }
    }

    mesh.upload(verts);
}
void World::buildCharacterMesh(DynamicMesh& mesh, float blockSize) const {
    constexpr int N = 8;
    float sub = blockSize / N;
    std::vector<VoxelVertex> verts;
    for (int z = 0; z < N; ++z) {
        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) {
                bool isBorder = (x == 0 || x == N - 1 || y == 0 || y == N - 1 || z == 0 || z == N - 1);
                bool isEye = (y == 5 && z == N - 1 && (x == 2 || x == 5));
                if (!isBorder) continue;

                glm::vec3 offset(
                    (static_cast<float>(x) - (N - 1) * 0.5f) * sub,
                    (static_cast<float>(y) - (N - 1) * 0.5f) * sub,
                    (static_cast<float>(z) - (N - 1) * 0.5f) * sub
                );
                BlockType bt = isEye ? BlockType::MicroCore : BlockType::Amber;
                float ao = isEye ? 0.55f : 0.95f;
                appendCube(verts, offset, sub * 0.98f, bt, ao);
            }
        }
    }
    mesh.upload(verts);
}

void World::buildSkyDomeMesh(DynamicMesh& mesh) const {
    std::vector<VoxelVertex> v;
    const int rings = 16;
    const int segs = 32;
    const float pi = 3.14159265f;
    const float twoPi = 6.2831853f;

    for (int r = 0; r < rings; ++r) {
        float p0 = (static_cast<float>(r) / rings) * (pi * 0.5f);
        float p1 = (static_cast<float>(r + 1) / rings) * (pi * 0.5f);
        for (int s = 0; s < segs; ++s) {
            float a0 = (static_cast<float>(s) / segs) * twoPi;
            float a1 = (static_cast<float>(s + 1) / segs) * twoPi;

            auto pt = [](float phi, float ang) {
                return glm::vec3(
                    std::cos(phi) * std::cos(ang),
                    std::sin(phi),
                    std::cos(phi) * std::sin(ang)
                );
            };

            VoxelVertex vv{};
            vv.pos = pt(p0, a0); v.push_back(vv);
            vv.pos = pt(p0, a1); v.push_back(vv);
            vv.pos = pt(p1, a1); v.push_back(vv);
            vv.pos = pt(p0, a0); v.push_back(vv);
            vv.pos = pt(p1, a1); v.push_back(vv);
            vv.pos = pt(p1, a0); v.push_back(vv);
        }
    }
    mesh.upload(v);
    
}
void World::exportChanges(
    std::map<std::tuple<int, int, int>, BlockType>& outPlaced,
    std::set<std::tuple<int, int, int>>& outBroken
) const {
    outPlaced = placed_;
    outBroken = broken_;
}

void World::importChanges(
    const std::map<std::tuple<int, int, int>, BlockType>& inPlaced,
    const std::set<std::tuple<int, int, int>>& inBroken
) {
    placed_ = inPlaced;
    broken_ = inBroken;
}