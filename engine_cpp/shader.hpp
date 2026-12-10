// shader.hpp
#pragma once
#include <GL/glew.h>
#include <string>

class ShaderProgram {
public:
    ShaderProgram() = default;
    ~ShaderProgram();

    ShaderProgram(const ShaderProgram&) = delete;
    ShaderProgram& operator=(const ShaderProgram&) = delete;

    bool compile(const char* vsSrc, const char* fsSrc);
    void use() const;
    GLuint id() const { return id_; }

    void setInt(const char* name, int v) const;
    void setFloat(const char* name, float v) const;
    void setVec2(const char* name, float x, float y) const;
    void setVec3(const char* name, float x, float y, float z) const;
    void setVec4(const char* name, float x, float y, float z, float w) const;
    void setMat4(const char* name, const float* ptr) const;

private:
    GLuint id_ = 0;
    static GLuint compileStage(GLenum type, const char* src);
};