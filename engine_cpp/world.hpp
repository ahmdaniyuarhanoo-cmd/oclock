// world.hpp
#pragma once

#if defined(__ANDROID__) || defined(USE_GLES3)
    #include <GLES3/gl3.h>
#else
    #include <GL/glew.h>
#endif

#include <glm/glm.hpp>
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <tuple>
#include <vector>

constexpr int CUBE_SIDE_COUNT = 1000;
constexpr float CELL_SIZE = 1.0f;
constexpr int BUILD_HEIGHT_ABOVE_SURFACE = 160;
constexpr int DEPTH_BELOW_SURFACE = 32;
constexpr float VIEW_CHUNKS = 20.0f;
constexpr float VIEW_DISTANCE = VIEW_CHUNKS * CELL_SIZE;

constexpr glm::vec3 HORIZON_COLOR(0.68f, 0.86f, 0.98f);
constexpr glm::vec3 ZENITH_COLOR(0.11f, 0.36f, 0.78f);

enum class BlockType : int {
    Air = 0,
    Stone = 1,
    Grass = 2,
    Sand = 3,
    Amber = 4,
    Crystal = 5,
    MicroCore = 6,
    Bedrock = 7
};

// أنواع بيانات بسيطة ومباشرة (GL_FLOAT) لتوافق OpenGL 3.3+ و OpenGL ES 3.0
struct VoxelVertex {
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 uv;
    float ao;
};

struct AABB {
    glm::vec3 min;
    glm::vec3 max;
};

struct RaycastHit {
    bool hit = false;
    glm::ivec3 blockCoord{0};
    glm::ivec3 normal{0};
    BlockType type = BlockType::Air;
};

class Perlin2D {
public:
    explicit Perlin2D(uint32_t seed = 1337u);
    float noise(float x, float y) const;
    float fbm(float x, float y, int octaves = 4) const;

private:
    std::array<int, 512> perm_{};
    static float fade(float t);
    static float lerp(float a, float b, float t);
    static float grad(int hash, float x, float y);
};

class DynamicMesh {
public:
    DynamicMesh() = default;
    ~DynamicMesh();

    DynamicMesh(const DynamicMesh&) = delete;
    DynamicMesh& operator=(const DynamicMesh&) = delete;

    void init();
    void upload(const std::vector<VoxelVertex>& verts);
    void draw() const;

private:
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    size_t count_ = 0;
};

class World {
public:
    explicit World(uint32_t seed = 2026u);
    ~World();

    bool initTextures();
    GLuint atlasTexture() const { return atlasTex_; }
    float halfExtent() const { return halfExtent_; }

    int baseSurfaceY() const;
    int minWorldY() const;
    int maxWorldY() const;

    int terrainSurfaceY(int gx, int gz) const;
    BlockType getBlockAt(int gx, int gy, int gz) const;
    bool isSolidAt(int gx, int gy, int gz) const;

    bool breakBlock(const glm::ivec3& coord, BlockType& outBrokenType);
    bool placeBlock(const glm::ivec3& coord, BlockType type, const AABB& playerBox);

    RaycastHit raycast(const glm::vec3& origin, const glm::vec3& dir, float maxDist = 7.5f) const;

    float maxSupportTopUnderPlayer(const glm::vec3& pos, float halfW) const;
    void moveAndCollidePlayer(glm::vec3& pos, glm::vec3& vel, float dt) const;

    void rebuildTerrainAround(DynamicMesh& mesh, const glm::vec3& focusPos);
    void buildCharacterMesh(DynamicMesh& mesh, float blockSize) const;
    void buildSkyDomeMesh(DynamicMesh& mesh) const;
    
    void exportChanges(
        std::map<std::tuple<int, int, int>, BlockType>& outPlaced,
        std::set<std::tuple<int, int, int>>& outBroken
    ) const;

    void importChanges(
        const std::map<std::tuple<int, int, int>, BlockType>& inPlaced,
        const std::set<std::tuple<int, int, int>>& inBroken
    );
    static glm::vec2 tileUV(BlockType type, float u01, float v01);

private:
    Perlin2D perlin_;
    float halfExtent_ = 0.0f;
    GLuint atlasTex_ = 0;

    // إحداثيات (gx, gy, gz) للبلوكات المكسورة والموضوعة
    std::set<std::tuple<int, int, int>> broken_;
    std::map<std::tuple<int, int, int>, BlockType> placed_;

    static void getTileCoords(BlockType type, int& tx, int& ty);
    static AABB makeBlockAABB(int gx, int gy, int gz);
    static bool intersects(const AABB& a, const AABB& b);

    void appendCube(
        std::vector<VoxelVertex>& out,
        const glm::vec3& center,
        float size,
        BlockType type,
        float baseAO
    ) const;

    void appendCube(
        std::vector<VoxelVertex>& out,
        int gx,
        int gy,
        int gz,
        const glm::vec3& center,
        float size,
        BlockType type,
        float baseAO,
        bool cullNeighbors
    ) const;
};