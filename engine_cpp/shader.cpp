// shader.cpp
#include "shader.hpp"
#include <iostream>

ShaderProgram::~ShaderProgram() {
    if (id_ != 0) {
        glDeleteProgram(id_);
        id_ = 0;
    }
}

GLuint ShaderProgram::compileStage(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    int ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        std::cerr << "Shader stage error: " << log << "\n";
        glDeleteShader(s);
        return 0;
    }
    return s;
}

bool ShaderProgram::compile(const char* vsSrc, const char* fsSrc) {
    GLuint vs = compileStage(GL_VERTEX_SHADER, vsSrc);
    if (!vs) return false;
    GLuint fs = compileStage(GL_FRAGMENT_SHADER, fsSrc);
    if (!fs) {
        glDeleteShader(vs);
        return false;
    }
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    int ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
        std::cerr << "Shader link error: " << log << "\n";
        glDeleteProgram(prog);
        return false;
    }

    if (id_ != 0) glDeleteProgram(id_);
    id_ = prog;
    return true;
}

void ShaderProgram::use() const {
    glUseProgram(id_);
}

void ShaderProgram::setInt(const char* name, int v) const {
    glUniform1i(glGetUniformLocation(id_, name), v);
}

void ShaderProgram::setFloat(const char* name, float v) const {
    glUniform1f(glGetUniformLocation(id_, name), v);
}

void ShaderProgram::setVec2(const char* name, float x, float y) const {
    glUniform2f(glGetUniformLocation(id_, name), x, y);
}

void ShaderProgram::setVec3(const char* name, float x, float y, float z) const {
    glUniform3f(glGetUniformLocation(id_, name), x, y, z);
}

void ShaderProgram::setVec4(const char* name, float x, float y, float z, float w) const {
    glUniform4f(glGetUniformLocation(id_, name), x, y, z, w);
}

void ShaderProgram::setMat4(const char* name, const float* ptr) const {
    glUniformMatrix4fv(glGetUniformLocation(id_, name), 1, GL_FALSE, ptr);
}