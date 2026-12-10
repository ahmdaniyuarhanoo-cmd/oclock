// renderer_utils.hpp
#pragma once
#include "shader.hpp"
#include "world.hpp"
#include <GL/glew.h>
#include <glm/glm.hpp>

class BlockHighlightBox {
public:
    BlockHighlightBox() = default;
    ~BlockHighlightBox();

    BlockHighlightBox(const BlockHighlightBox&) = delete;
    BlockHighlightBox& operator=(const BlockHighlightBox&) = delete;

    bool init();
    void draw(const glm::mat4& viewProj, const glm::ivec3& blockCoord);

private:
    ShaderProgram lineShader_;
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
};