#pragma once

#if defined(__ANDROID__) || defined(USE_GLES3)
    #include <GLES3/gl3.h>
#else
    #include <GL/glew.h>
#endif

#include "shader.hpp"
#include <glm/glm.hpp>

class HudButtons {
public:
    enum class ClickedButton {
        None,
        Pause,
        Perspective
    };

    HudButtons() = default;
    ~HudButtons();

    HudButtons(const HudButtons&) = delete;
    HudButtons& operator=(const HudButtons&) = delete;

    bool init();
    void render(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        double mouseX,
        double mouseY,
        bool insideCube
    ) const;

    ClickedButton handleClick(double mouseX, double mouseY, int screenW, int screenH) const;

private:
    struct Rect {
        float x = 0.0f;
        float y = 0.0f;
        float w = 0.0f;
        float h = 0.0f;
    };

    GLuint quadVao_ = 0;
    GLuint quadVbo_ = 0;

    void computeRects(int screenW, int screenH, Rect& gearRect, Rect& eyeRect) const;
    static bool contains(const Rect& r, double mx, double my);
    void drawQuad(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        float x,
        float y,
        float w,
        float h,
        const glm::vec4& color
    ) const;

    void drawPixelGrid(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const Rect& btnRect,
        int gridN,
        float padRatio,
        const char* const* pattern,
        const glm::vec4& primaryColor,
        const glm::vec4& accentColor
    ) const;
};