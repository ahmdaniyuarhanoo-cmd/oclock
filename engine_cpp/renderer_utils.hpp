// renderer_utils.hpp
#pragma once
#include "shader.hpp"
#include "world.hpp"
#include <glm/glm.hpp>
#if defined(__ANDROID__) || defined(USE_GLES3)
    #include <GLES3/gl3.h>
#else
    #include <GL/glew.h>
#endif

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