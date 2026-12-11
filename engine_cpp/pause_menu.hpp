// pause_menu.hpp
#pragma once
#include "shader.hpp"
#if defined(__ANDROID__) || defined(USE_GLES3)
    #include <GLES3/gl3.h>
#else
    #include <GL/glew.h>
#endif

class PauseMenu {
public:
    enum class Action {
        None = 0,
        Resume = 1,
        Exit = 2
    };

    struct Rect2D {
        float x = 0.0f;
        float y = 0.0f;
        float w = 0.0f;
        float h = 0.0f;
    };

    PauseMenu() = default;
    ~PauseMenu();

    PauseMenu(const PauseMenu&) = delete;
    PauseMenu& operator=(const PauseMenu&) = delete;

    void init();

    bool isOpen() const { return isOpen_; }
    void setOpen(bool open) { isOpen_ = open; }
    void toggle() { isOpen_ = !isOpen_; }

    Action handleClick(double mouseX, double mouseY, int screenW, int screenH) const;
    void render(ShaderProgram& uiShader, int screenW, int screenH, double mouseX, double mouseY) const;

private:
    bool isOpen_ = false;
    GLuint vao_ = 0;
    GLuint vbo_ = 0;

    void computeLayout(int screenW, int screenH, Rect2D& panel, Rect2D& resumeBtn, Rect2D& exitBtn) const;
    void drawRect(ShaderProgram& uiShader, float x, float y, float w, float h,
                  float r, float g, float b, float a) const;
    void drawBorder(ShaderProgram& uiShader, float x, float y, float w, float h, float thickness,
                    float r, float g, float b, float a) const;
};