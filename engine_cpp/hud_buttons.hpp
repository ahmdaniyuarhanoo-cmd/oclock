#pragma once

#if defined(__ANDROID__) || defined(USE_GLES3)
    #include <GLES3/gl3.h>
#else
    #include <GL/glew.h>
#endif

#include "shader.hpp"
#include <glm/glm.hpp>
#include <cstdint>
#include <string>
#include <vector>

struct HudButtonItem {
    std::string id;
    float x = 0.0f;
    float y = 0.0f;
    float w = 64.0f;
    float h = 64.0f;
    bool held = false;
    int activeFingerId = -1;
};

struct TouchHudFrameState {
    bool moveForward = false;
    bool moveBackward = false;
    bool moveRight = false;
    bool moveLeft = false;
    bool jumpHeld = false;
    bool breakPressed = false;
    bool placePressed = false;
    bool pausePressed = false;
    bool perspectivePressed = false;
};

class HudButtons {
public:
    enum class ClickedButton {
        None,
        Pause,
        Perspective,
        MoveForward,
        MoveBackward,
        MoveRight,
        MoveLeft,
        Jump,
        BreakBlock,
        PlaceBlock
    };

    HudButtons() = default;
    ~HudButtons();

    HudButtons(const HudButtons&) = delete;
    HudButtons& operator=(const HudButtons&) = delete;

    bool init();
    void layout(int screenW, int screenH);

    ClickedButton handleClick(double mouseX, double mouseY, int screenW, int screenH);
    bool onFingerDown(int64_t fingerId, float normX, float normY, int screenW, int screenH);
    bool onFingerMotion(int64_t fingerId, float normX, float normY, int screenW, int screenH);
    void onFingerUp(int64_t fingerId);

    TouchHudFrameState consumeFrameState();
    void render(ShaderProgram& uiShader, int screenW, int screenH, double mouseX, double mouseY, bool insideCube) const;

private:
    int screenW_ = 1080;
    int screenH_ = 680;
    GLuint quadVao_ = 0;
    GLuint quadVbo_ = 0;

    std::vector<HudButtonItem> buttons_;
    bool pendingBreak_ = false;
    bool pendingPlace_ = false;
    bool pendingPause_ = false;
    bool pendingPerspective_ = false;

    static bool contains(const HudButtonItem& b, float px, float py);
    void registerInstantAction(const std::string& id);
    ClickedButton idToClicked(const std::string& id) const;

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
        const HudButtonItem& btnRect,
        int gridN,
        float padRatio,
        const char* const* pattern,
        const glm::vec4& primaryColor,
        const glm::vec4& accentColor
    ) const;

    void drawGlyphMark(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const HudButtonItem& btn,
        const glm::vec4& fgColor
    ) const;
};