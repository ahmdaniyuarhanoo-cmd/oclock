#pragma once

#if defined(__ANDROID__) || defined(USE_GLES3)
#include <GLES3/gl3.h>
#else
#include <GL/glew.h>
#endif

#include "shader.hpp"
#include <glm/glm.hpp>
#include <string>

class PauseMenu {
public:
    enum class Action {
        None,
        Resume,
        Exit
    };

    PauseMenu() = default;
    ~PauseMenu();

    PauseMenu(const PauseMenu&) = delete;
    PauseMenu& operator=(const PauseMenu&) = delete;

    bool init();
    bool isOpen() const { return open_; }
    void setOpen(bool open) { open_ = open; }
    void toggle() { open_ = !open_; }

    Action handleClick(double px, double py, int screenW, int screenH);
    void render(ShaderProgram& uiShader, int screenW, int screenH, double mouseX, double mouseY) const;

private:
    struct Rect {
        float x = 0.0f;
        float y = 0.0f;
        float w = 0.0f;
        float h = 0.0f;
    };

    bool open_ = false;
    GLuint quadVao_ = 0;
    GLuint quadVbo_ = 0;

    void computeButtons(int screenW, int screenH, Rect& resumeRect, Rect& exitRect) const;
    void drawQuad(ShaderProgram& uiShader, int screenW, int screenH, float x, float y, float w, float h, const glm::vec4& color) const;
    void drawButtonLabel(ShaderProgram& uiShader, int screenW, int screenH, const std::string& text, const Rect& btn, const glm::vec4& col) const;
};