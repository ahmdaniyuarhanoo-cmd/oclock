// hud_buttons.cpp
#include "hud_buttons.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace {

struct HudVert {
    float x;
    float y;
    float u;
    float v;
};

constexpr float TWO_PI = 6.28318530718f;

template <typename R>
R expandHitbox(const R& r, float padX, float padY) {
    return R{r.x - padX, r.y - padY, r.w + padX * 2.0f, r.h + padY * 2.0f};
}


} // namespace

HudButtons::~HudButtons() {
    if (quadVbo_ != 0) {
        glDeleteBuffers(1, &quadVbo_);
        quadVbo_ = 0;
    }
    if (quadVao_ != 0) {
        glDeleteVertexArrays(1, &quadVao_);
        quadVao_ = 0;
    }
}

bool HudButtons::init() {
    const HudVert verts[6] = {
        {0.0f, 0.0f, 0.0f, 0.0f},
        {1.0f, 0.0f, 1.0f, 0.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},

        {0.0f, 0.0f, 0.0f, 0.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
        {0.0f, 1.0f, 0.0f, 1.0f}
    };

    if (quadVao_ == 0) glGenVertexArrays(1, &quadVao_);
    if (quadVbo_ == 0) glGenBuffers(1, &quadVbo_);

    glBindVertexArray(quadVao_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(HudVert), reinterpret_cast<const void*>(offsetof(HudVert, x)));

    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(HudVert), reinterpret_cast<const void*>(offsetof(HudVert, u)));

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    layout(screenW_, screenH_);
    return true;
}

void HudButtons::layout(int screenW, int screenH) {
    screenW_ = std::max(320, screenW);
    screenH_ = std::max(240, screenH);

    const float fw = static_cast<float>(screenW_);
    const float fh = static_cast<float>(screenH_);
    const float margin = std::clamp(std::min(fw, fh) * 0.032f, 12.0f, 24.0f);

    // 1. عصا التحكم المربعة الشفافة في أسفل اليسار
    const float joySize = std::clamp(std::min(fw, fh) * 0.25f, 96.0f, 148.0f);
    joyOuterRect_ = {
        margin,
        fh - joySize - margin,
        joySize,
        joySize
    };
    joyThumbSize_ = std::clamp(joySize * 0.34f, 30.0f, 50.0f);

    // 2. زر القفز في أسفل اليمين بحجم أكبر لراحة الإبهام
    const float jumpSize = std::clamp(std::min(fw, fh) * 0.185f, 72.0f, 108.0f);
    jumpRect_ = {
        fw - jumpSize - margin,
        fh - jumpSize - margin,
        jumpSize,
        jumpSize
    };

    // 3. أزرار علوية مكبرة (~1.6x) مع زيادة التباعد بينها (الحقيبة، المنظور، الإيقاف)
    const float topBtn = std::clamp(std::min(fw, fh) * 0.15f, 56.0f, 76.0f);
    const float gap = std::clamp(std::min(fw, fh) * 0.032f, 14.0f, 22.0f);
    pauseRect_ = {fw - topBtn - margin, margin, topBtn, topBtn};
    viewRect_  = {pauseRect_.x - topBtn - gap, margin, topBtn, topBtn};
    bagRect_   = {viewRect_.x - topBtn - gap, margin, topBtn, topBtn};
}

bool HudButtons::contains(const RectF& r, float px, float py) {
    const float padX = std::max(6.0f, r.w * 0.14f);
    const float padY = std::max(6.0f, r.h * 0.14f);
    RectF hit = expandHitbox(r, padX, padY);
    return (px >= hit.x && px <= hit.x + hit.w && py >= hit.y && py <= hit.y + hit.h);
}

void HudButtons::updateJoystickFromPoint(float px, float py) {
    const float cx = joyOuterRect_.x + joyOuterRect_.w * 0.5f;
    const float cy = joyOuterRect_.y + joyOuterRect_.h * 0.5f;
    const float maxTravel = std::max(8.0f, (joyOuterRect_.w - joyThumbSize_) * 0.5f);

    float dx = px - cx;
    float dy = py - cy;
    float dist = std::hypot(dx, dy);
    if (dist > maxTravel && dist > 1e-5f) {
        float scale = maxTravel / dist;
        dx *= scale;
        dy *= scale;
    }

    joyThumbOffsetX_ = dx;
    joyThumbOffsetY_ = dy;
    moveX_ = std::clamp(dx / maxTravel, -1.0f, 1.0f);
    moveY_ = std::clamp(dy / maxTravel, -1.0f, 1.0f);
}

void HudButtons::resetJoystick() {
    joyFingerId_ = -1;
    joyThumbOffsetX_ = 0.0f;
    joyThumbOffsetY_ = 0.0f;
    moveX_ = 0.0f;
    moveY_ = 0.0f;
}

void HudButtons::cancelWorldGesture() {
    worldFingerId_ = -1;
    worldDraggedBeyondThreshold_ = false;
    worldHoldBreakFired_ = false;
    holdProgress_ = 0.0f;
}

void HudButtons::update(float elapsedSec, bool touchActive) {
    float dt = 0.016f;
    if (hasLastUpdate_) {
        dt = std::clamp(elapsedSec - lastUpdateSec_, 0.0f, 0.1f);
    } else {
        lastUpdateSec_ = elapsedSec;
        hasLastUpdate_ = true;
    }
    lastUpdateSec_ = elapsedSec;
    elapsedSec_ = elapsedSec;
    touchActive_ = touchActive;

    // معالجة الضغط المطوّل لكسر البلوكة عند ثبات الإصبع دون سحب
    if (worldFingerId_ != -1 && !worldDraggedBeyondThreshold_ && !worldHoldBreakFired_) {
        float heldSec = std::max(0.0f, elapsedSec_ - worldDownTime_);
        holdProgress_ = std::clamp(heldSec / HOLD_BREAK_SEC, 0.0f, 1.0f);
        if (heldSec >= HOLD_BREAK_SEC) {
            worldHoldBreakFired_ = true;
            holdProgress_ = 1.0f;
            breakPressed_ = true;
        }
    } else if (worldFingerId_ == -1 || worldDraggedBeyondThreshold_) {
        holdProgress_ = 0.0f;
    }
}

bool HudButtons::onFingerDown(int64_t fingerId, float normX, float normY, int screenW, int screenH, bool bagOpen) {
    layout(screenW, screenH);
    const float px = normX * static_cast<float>(screenW_);
    const float py = normY * static_cast<float>(screenH_);
    touchActive_ = true;

    // الأزرار العلوية (الحقيبة، المنظور، الإيقاف)
    if (contains(bagRect_, px, py)) {
        bagToggled_ = true;
        return true;
    }
    if (!bagOpen && contains(viewRect_, px, py)) {
        viewToggled_ = true;
        return true;
    }
    if (!bagOpen && contains(pauseRect_, px, py)) {
        pauseToggled_ = true;
        return true;
    }

    if (bagOpen) {
        return false;
    }

    // زر القفز في أسفل اليمين
    if (contains(jumpRect_, px, py)) {
        if (jumpFingerId_ == -1) {
            jumpFingerId_ = fingerId;
            jumpHeld_ = true;
            jumpPressed_ = true;
        }
        return true;
    }

    // عصا التحكم المربعة الشفافة في أسفل اليسار
    if (contains(joyOuterRect_, px, py)) {
        if (joyFingerId_ == -1) {
            joyFingerId_ = fingerId;
            updateJoystickFromPoint(px, py);
        }
        return true;
    }

    // لمس مباشر على الشاشة لتدوير الكاميرا أو النقر السريع للبناء أو الضغط المطوّل للكسر
    if (worldFingerId_ == -1) {
        worldFingerId_ = fingerId;
        worldStartPx_ = px;
        worldStartPy_ = py;
        worldCurPx_ = px;
        worldCurPy_ = py;
        worldPrevPx_ = px;
        worldPrevPy_ = py;
        worldDownTime_ = elapsedSec_;
        worldDraggedBeyondThreshold_ = false;
        worldHoldBreakFired_ = false;
        holdProgress_ = 0.0f;
    }
    return true;
}

bool HudButtons::onFingerMotion(int64_t fingerId, float normX, float normY, int screenW, int screenH) {
    layout(screenW, screenH);
    const float px = normX * static_cast<float>(screenW_);
    const float py = normY * static_cast<float>(screenH_);

    if (fingerId == joyFingerId_) {
        updateJoystickFromPoint(px, py);
        return true;
    }

    if (fingerId == worldFingerId_) {
        worldCurPx_ = px;
        worldCurPy_ = py;

        float totalDist = std::hypot(px - worldStartPx_, py - worldStartPy_);
        if (totalDist > DRAG_THRESHOLD_PX) {
            worldDraggedBeyondThreshold_ = true;
            holdProgress_ = 0.0f;
        }

        float stepDx = px - worldPrevPx_;
        float stepDy = py - worldPrevPy_;
        worldPrevPx_ = px;
        worldPrevPy_ = py;

        if (worldDraggedBeyondThreshold_) {
            pendingLookDx_ += stepDx;
            pendingLookDy_ += stepDy;
        }
        return true;
    }

    return false;
}

bool HudButtons::onFingerUp(int64_t fingerId, float normX, float normY, int screenW, int screenH) {
    layout(screenW, screenH);
    const float px = normX * static_cast<float>(screenW_);
    const float py = normY * static_cast<float>(screenH_);

    if (fingerId == joyFingerId_) {
        resetJoystick();
        return true;
    }

    if (fingerId == jumpFingerId_) {
        jumpFingerId_ = -1;
        jumpHeld_ = false;
        return true;
    }

    if (fingerId == worldFingerId_) {
        float heldSec = std::max(0.0f, elapsedSec_ - worldDownTime_);
        float dist = std::hypot(px - worldStartPx_, py - worldStartPy_);

        // نقر سريع (< 0.22s) بدون سحب (> 18px) يفعّل وضع البلوكة المختارة
        if (!worldDraggedBeyondThreshold_ && !worldHoldBreakFired_ &&
            dist <= DRAG_THRESHOLD_PX && heldSec < TAP_MAX_SEC) {
            placePressed_ = true;
        }

        cancelWorldGesture();
        return true;
    }

    return false;
}

bool HudButtons::handleMouseClick(double px, double py, int screenW, int screenH, bool bagOpen) {
    layout(screenW, screenH);
    const float x = static_cast<float>(px);
    const float y = static_cast<float>(py);

    if (contains(bagRect_, x, y)) {
        bagToggled_ = true;
        return true;
    }
    if (!bagOpen && contains(viewRect_, x, y)) {
        viewToggled_ = true;
        return true;
    }
    if (!bagOpen && contains(pauseRect_, x, y)) {
        pauseToggled_ = true;
        return true;
    }
    if (!bagOpen && contains(jumpRect_, x, y)) {
        jumpPressed_ = true;
        return true;
    }
    return false;
}

bool HudButtons::consumeJumpPressed() {
    if (!jumpPressed_) return false;
    jumpPressed_ = false;
    return true;
}

bool HudButtons::consumeBreakPressed() {
    if (!breakPressed_) return false;
    breakPressed_ = false;
    return true;
}

bool HudButtons::consumePlacePressed() {
    if (!placePressed_) return false;
    placePressed_ = false;
    return true;
}

bool HudButtons::consumeBagToggled() {
    if (!bagToggled_) return false;
    bagToggled_ = false;
    return true;
}

bool HudButtons::consumeViewToggled() {
    if (!viewToggled_) return false;
    viewToggled_ = false;
    return true;
}

bool HudButtons::consumePauseToggled() {
    if (!pauseToggled_) return false;
    pauseToggled_ = false;
    return true;
}

bool HudButtons::consumeHotbarSelect(int& outSlot) {
    if (!hasHotbarPulse_) return false;
    hasHotbarPulse_ = false;
    outSlot = hotbarPulseSlot_;
    return true;
}

bool HudButtons::consumeLookDelta(float& outDx, float& outDy) {
    outDx = pendingLookDx_;
    outDy = pendingLookDy_;
    pendingLookDx_ = 0.0f;
    pendingLookDy_ = 0.0f;
    return (std::abs(outDx) > 0.001f || std::abs(outDy) > 0.001f);
}

void HudButtons::drawQuad(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    float x,
    float y,
    float w,
    float h,
    const glm::vec4& color
) const {
    if (quadVao_ == 0 || w <= 0.0f || h <= 0.0f) return;

    uiShader.setVec2("uScreenSize", static_cast<float>(screenW), static_cast<float>(screenH));
    uiShader.setVec4("uPosSize", x, y, w, h);
    uiShader.setVec4("uUVRect", 0.0f, 0.0f, 1.0f, 1.0f);
    uiShader.setVec4("uColor", color.r, color.g, color.b, color.a);
    uiShader.setInt("uUseTexture", 0);

    glBindVertexArray(quadVao_);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
}

void HudButtons::drawHollowRect(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const RectF& r,
    const glm::vec4& borderCol,
    float borderPx
) const {
    drawQuad(uiShader, screenW, screenH, r.x, r.y, r.w, borderPx, borderCol);
    drawQuad(uiShader, screenW, screenH, r.x, r.y + r.h - borderPx, r.w, borderPx, borderCol);
    drawQuad(uiShader, screenW, screenH, r.x, r.y, borderPx, r.h, borderCol);
    drawQuad(uiShader, screenW, screenH, r.x + r.w - borderPx, r.y, borderPx, r.h, borderCol);
}

void HudButtons::drawHoldProgressRing(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    float cx,
    float cy,
    float progress
) const {
    if (progress <= 0.01f) return;
    const int segments = 24;
    const int activeSegs = std::clamp(static_cast<int>(std::ceil(progress * segments)), 1, segments);
    const float radius = 24.0f;
    const float pxSz = 4.0f;

    for (int i = 0; i < segments; ++i) {
        float ang = -TWO_PI * 0.25f + (static_cast<float>(i) / static_cast<float>(segments)) * TWO_PI;
        float x = cx + std::cos(ang) * radius - pxSz * 0.5f;
        float y = cy + std::sin(ang) * radius - pxSz * 0.5f;
        if (i < activeSegs) {
            drawQuad(uiShader, screenW, screenH, x, y, pxSz, pxSz, glm::vec4(1.00f, 0.86f, 0.36f, 0.96f));
        } else {
            drawQuad(uiShader, screenW, screenH, x, y, pxSz, pxSz, glm::vec4(1.00f, 1.00f, 1.00f, 0.22f));
        }
    }
}

void HudButtons::drawJumpIcon(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const RectF& r,
    const glm::vec4& col
) const {
    const float cx = r.x + r.w * 0.5f;
    const float cy = r.y + r.h * 0.5f;
    const float s = std::min(r.w, r.h) * 0.22f;

    drawQuad(uiShader, screenW, screenH, cx - 3.0f, cy - s * 0.2f, 6.0f, s * 1.2f, col);
    for (int k = 0; k < 5; ++k) {
        float t = static_cast<float>(k) / 4.0f;
        float y = cy - s + t * (s * 0.8f);
        float span = t * s * 0.85f;
        drawQuad(uiShader, screenW, screenH, cx - span - 2.0f, y, 4.0f, 4.0f, col);
        drawQuad(uiShader, screenW, screenH, cx + span - 2.0f, y, 4.0f, 4.0f, col);
    }
}

void HudButtons::drawBagIcon(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const RectF& r,
    const glm::vec4& col
) const {
    const float cx = r.x + r.w * 0.5f;
    const float cy = r.y + r.h * 0.5f;
    const float s = std::min(r.w, r.h) * 0.24f;
    drawHollowRect(uiShader, screenW, screenH, {cx - s, cy - s * 0.5f, s * 2.0f, s * 1.5f}, col, 2.5f);
    drawHollowRect(uiShader, screenW, screenH, {cx - s * 0.5f, cy - s, s, s * 0.5f}, col, 2.5f);
}

void HudButtons::drawViewIcon(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const RectF& r,
    const glm::vec4& col
) const {
    const float cx = r.x + r.w * 0.5f;
    const float cy = r.y + r.h * 0.5f;
    const float s = std::min(r.w, r.h) * 0.24f;
    drawHollowRect(uiShader, screenW, screenH, {cx - s, cy - s * 0.6f, s * 2.0f, s * 1.2f}, col, 2.0f);
    drawQuad(uiShader, screenW, screenH, cx - 3.0f, cy - 3.0f, 6.0f, 6.0f, col);
}

void HudButtons::drawPauseIcon(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const RectF& r,
    const glm::vec4& col
) const {
    const float cx = r.x + r.w * 0.5f;
    const float cy = r.y + r.h * 0.5f;
    const float s = std::min(r.w, r.h) * 0.24f;
    drawQuad(uiShader, screenW, screenH, cx - s * 0.65f, cy - s, s * 0.45f, s * 2.0f, col);
    drawQuad(uiShader, screenW, screenH, cx + s * 0.20f, cy - s, s * 0.45f, s * 2.0f, col);
}

void HudButtons::render(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    bool bagOpen,
    bool thirdPerson,
    int selectedHotbarSlot
) const {
    (void)thirdPerson;
    (void)selectedHotbarSlot;
    if (!touchActive_ || screenW <= 0 || screenH <= 0 || quadVao_ == 0) return;

    GLboolean depthWasEnabled = glIsEnabled(GL_DEPTH_TEST);
    GLboolean blendWasEnabled = glIsEnabled(GL_BLEND);

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    uiShader.use();

    const glm::vec4 faintWhiteBorder(1.0f, 1.0f, 1.0f, 0.36f);
    const glm::vec4 softFill(1.0f, 1.0f, 1.0f, 0.08f);
    const glm::vec4 thumbFill(1.0f, 1.0f, 1.0f, 0.24f);
    const glm::vec4 thumbBorder(1.0f, 1.0f, 1.0f, 0.62f);

    if (!bagOpen) {
        // 1. عصا التحكم المربعة الشفافة في أسفل اليسار
        drawQuad(uiShader, screenW, screenH, joyOuterRect_.x, joyOuterRect_.y, joyOuterRect_.w, joyOuterRect_.h, softFill);
        drawHollowRect(uiShader, screenW, screenH, joyOuterRect_, faintWhiteBorder, 2.0f);

        // علامة مركز خفيفة داخل المربع الخارجي
        float centerX = joyOuterRect_.x + joyOuterRect_.w * 0.5f;
        float centerY = joyOuterRect_.y + joyOuterRect_.h * 0.5f;
        drawQuad(uiShader, screenW, screenH, centerX - 3.0f, centerY - 3.0f, 6.0f, 6.0f, glm::vec4(1.0f, 1.0f, 1.0f, 0.20f));

        // مربع التحكم الأوسط المتحرك مع الإصبع
        RectF thumbRect{
            centerX + joyThumbOffsetX_ - joyThumbSize_ * 0.5f,
            centerY + joyThumbOffsetY_ - joyThumbSize_ * 0.5f,
            joyThumbSize_,
            joyThumbSize_
        };
        drawQuad(uiShader, screenW, screenH, thumbRect.x, thumbRect.y, thumbRect.w, thumbRect.h, thumbFill);
        drawHollowRect(uiShader, screenW, screenH, thumbRect, thumbBorder, 2.0f);

        // 2. زر القفز في أسفل اليمين
        drawQuad(
            uiShader,
            screenW,
            screenH,
            jumpRect_.x,
            jumpRect_.y,
            jumpRect_.w,
            jumpRect_.h,
            jumpHeld_ ? glm::vec4(1.0f, 1.0f, 1.0f, 0.22f) : softFill
        );
        drawHollowRect(uiShader, screenW, screenH, jumpRect_, jumpHeld_ ? thumbBorder : faintWhiteBorder, 2.0f);
        drawJumpIcon(uiShader, screenW, screenH, jumpRect_, glm::vec4(1.0f, 1.0f, 1.0f, 0.72f));

        // مؤشر تقدم الضغط المطوّل لكسر البلوكة عند ثبات الإصبع
        if (worldFingerId_ != -1 && !worldDraggedBeyondThreshold_ && holdProgress_ > 0.02f) {
            drawHoldProgressRing(uiShader, screenW, screenH, worldCurPx_, worldCurPy_, holdProgress_);
        }
    }

    // الأزرار العلوية المساعدة
    drawQuad(uiShader, screenW, screenH, bagRect_.x, bagRect_.y, bagRect_.w, bagRect_.h, softFill);
    drawHollowRect(uiShader, screenW, screenH, bagRect_, faintWhiteBorder, 2.0f);
    drawBagIcon(uiShader, screenW, screenH, bagRect_, glm::vec4(1.0f, 1.0f, 1.0f, 0.72f));

    if (!bagOpen) {
        drawQuad(uiShader, screenW, screenH, viewRect_.x, viewRect_.y, viewRect_.w, viewRect_.h, softFill);
        drawHollowRect(uiShader, screenW, screenH, viewRect_, faintWhiteBorder, 2.0f);
        drawViewIcon(uiShader, screenW, screenH, viewRect_, glm::vec4(1.0f, 1.0f, 1.0f, 0.72f));

        drawQuad(uiShader, screenW, screenH, pauseRect_.x, pauseRect_.y, pauseRect_.w, pauseRect_.h, softFill);
        drawHollowRect(uiShader, screenW, screenH, pauseRect_, faintWhiteBorder, 2.0f);
        drawPauseIcon(uiShader, screenW, screenH, pauseRect_, glm::vec4(1.0f, 1.0f, 1.0f, 0.72f));
    }

    if (!blendWasEnabled) glDisable(GL_BLEND);
    if (depthWasEnabled) glEnable(GL_DEPTH_TEST);
}