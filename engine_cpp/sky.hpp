// sky.hpp
#pragma once
#include "shader.hpp"
#include "world.hpp"
#include <glm/glm.hpp>

class Sky {
public:
    Sky() = default;
    ~Sky() = default;

    Sky(const Sky&) = delete;
    Sky& operator=(const Sky&) = delete;

    bool init(const World& world);
    void render(const glm::mat4& proj, const glm::mat4& view, float nowTime);

private:
    ShaderProgram shader_;
    DynamicMesh domeMesh_;
};