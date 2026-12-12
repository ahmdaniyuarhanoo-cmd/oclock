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

class HudButtons {
public:
    HudButtons() = default;
    ~HudButtons();

    HudButtons(const HudButtons&) = delete;
    HudButtons& operator=(const HudButtons&) = delete;

    bool init();
    void layout(int screenW, int screenH);
    void update(float elapsedSec, bool touchActive);

    // أحداث اللمس المباشر من main.cpp
    bool onFingerDown(int64_t fingerId, float normX, float normY, int screenW, int screenH, bool bagOpen);
    bool onFingerMotion(int64_t fingerId, float normX, float normY, int screenW, int screenH);
    bool onFingerUp(int64_t fingerId, float normX, float normY, int screenW, int screenH);

    // دعم النقر بالماوس للاختبار على سطح المكتب إذا لزم
    bool handleMouseClick(double px, double py, int screenW, int screenH, bool bagOpen);

    // قراءة اتجاه عصا الحركة (-1.0 إلى 1.0) واستهلاك نبضات القفز / الكسر / البناء
    float moveX() const { return moveX_; }
    float moveY() const { return moveY_; }
    bool consumeJumpPressed();
    bool consumeBreakPressed();
    bool consumePlacePressed();
    bool consumeBagToggled();
    bool consumeViewToggled();
    bool consumePauseToggled();
    bool consumeHotbarSelect(int& outSlot);
    bool consumeLookDelta(float& outDx, float& outDy);

    void render(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        bool bagOpen,
        bool thirdPerson,
        int selectedHotbarSlot
    ) const;

private:
    struct RectF {
        float x = 0.0f;
        float y = 0.0f;
        float w = 0.0f;
        float h = 0.0f;
    };

    static constexpr float DRAG_THRESHOLD_PX = 18.0f;
    static constexpr float TAP_MAX_SEC = 0.22f;
    static constexpr float HOLD_BREAK_SEC = 0.38f;

    int screenW_ = 1280;
    int screenH_ = 720;
    float elapsedSec_ = 0.0f;
    float lastUpdateSec_ = 0.0f;
    bool hasLastUpdate_ = false;
    bool touchActive_ = false;

    GLuint quadVao_ = 0;
    GLuint quadVbo_ = 0;

    // عصا التحكم المربعة الشفافة في أسفل اليسار
    RectF joyOuterRect_{};
    float joyThumbSize_ = 36.0f;
    float joyThumbOffsetX_ = 0.0f; // بالبكسل من مركز المربع الخارجي
    float joyThumbOffsetY_ = 0.0f;
    float moveX_ = 0.0f;
    float moveY_ = 0.0f;
    int64_t joyFingerId_ = -1;

    // زر القفز في أسفل اليمين
    RectF jumpRect_{};
    bool jumpHeld_ = false;
    int64_t jumpFingerId_ = -1;

    // أزرار علوية مساعدة (حقيبة، منظور، إيقاف)
    RectF bagRect_{};
    RectF viewRect_{};
    RectF pauseRect_{};

    // تتبع اللمس المباشر على الشاشة للكاميرا / النقر السريع (بناء) / الضغط المطوّل (كسر)
    int64_t worldFingerId_ = -1;
    float worldStartPx_ = 0.0f;
    float worldStartPy_ = 0.0f;
    float worldCurPx_ = 0.0f;
    float worldCurPy_ = 0.0f;
    float worldPrevPx_ = 0.0f;
    float worldPrevPy_ = 0.0f;
    float worldDownTime_ = 0.0f;
    bool worldDraggedBeyondThreshold_ = false;
    bool worldHoldBreakFired_ = false;
    float holdProgress_ = 0.0f; // 0.0 إلى 1.0

    float pendingLookDx_ = 0.0f;
    float pendingLookDy_ = 0.0f;

    // نبضات الأوامر لمرة واحدة
    bool jumpPressed_ = false;
    bool breakPressed_ = false;
    bool placePressed_ = false;
    bool bagToggled_ = false;
    bool viewToggled_ = false;
    bool pauseToggled_ = false;
    bool hasHotbarPulse_ = false;
    int hotbarPulseSlot_ = 0;

    static bool contains(const RectF& r, float px, float py);
    void updateJoystickFromPoint(float px, float py);
    void resetJoystick();
    void cancelWorldGesture();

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

    void drawHollowRect(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const RectF& r,
        const glm::vec4& borderCol,
        float borderPx
    ) const;

    void drawHoldProgressRing(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        float cx,
        float cy,
        float progress
    ) const;

    void drawJumpIcon(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const RectF& r,
        const glm::vec4& col
    ) const;

    void drawBagIcon(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const RectF& r,
        const glm::vec4& col
    ) const;

    void drawViewIcon(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const RectF& r,
        const glm::vec4& col
    ) const;

    void drawPauseIcon(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const RectF& r,
        const glm::vec4& col
    ) const;
};