#include "hud_buttons.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace {

struct UiVert {
    float x;
    float y;
    float u;
    float v;
};

constexpr int ICON_N = 12;

// 1) أزرار الحركة: أسهم اتجاهية عريضة 12x12
constexpr const char* ARROW_UP_PATTERN[ICON_N] = {
    ".....##.....",
    "....####....",
    "...######...",
    "..########..",
    ".##########.",
    "############",
    "...######...",
    "...######...",
    "...######...",
    "...######...",
    "...######...",
    "............"
};

constexpr const char* ARROW_DOWN_PATTERN[ICON_N] = {
    "............",
    "...######...",
    "...######...",
    "...######...",
    "...######...",
    "...######...",
    "############",
    ".##########.",
    "..########..",
    "...######...",
    "....####....",
    ".....##....."
};

constexpr const char* ARROW_LEFT_PATTERN[ICON_N] = {
    ".....#......",
    "....##......",
    "...###......",
    "..####......",
    ".#####......",
    "############",
    "############",
    ".#####......",
    "..####......",
    "...###......",
    "....##......",
    ".....#......"
};

constexpr const char* ARROW_RIGHT_PATTERN[ICON_N] = {
    "......#.....",
    "......##....",
    "......###...",
    "......####..",
    "......#####.",
    "############",
    "############",
    "......#####.",
    "......####..",
    "......###...",
    "......##....",
    "......#....."
};

// 2) زر القفز: سهمان صاعدان متتاليان ('#' السفلي، 'O' العلوي بلون سماوي مشرق)
constexpr const char* JUMP_DOUBLE_UP_PATTERN[ICON_N] = {
    ".....OO.....",
    "....OOOO....",
    "...OOOOOO...",
    "..OO.OO.OO..",
    ".....OO.....",
    ".....##.....",
    "....####....",
    "...######...",
    "..##.##.##..",
    ".....##.....",
    "............",
    "............"
};

// 3) زر الكسر: معول بكسلي مائل ('O' رأس كريستالي أزرق فاتح، '#' مقبض عنبري/خشبي)
constexpr const char* PICKAXE_PATTERN[ICON_N] = {
    ".....OOOOOO.",
    "...OOOOOOOO.",
    "..OOO....OOO",
    ".OOO......OO",
    ".OO........O",
    "..O.....##..",
    ".......##...",
    "......##....",
    ".....##.....",
    "....##......",
    "...##.......",
    "..##........"
};

// 4) زر البناء: مكعب بكسلي مجسم ('O' أبيض للوجه العلوي، '#' أخضر زمردي فاتح للجوانب)
constexpr const char* CUBE_BLOCK_PATTERN[ICON_N] = {
    ".....OO.....",
    "...OOOOOO...",
    ".OOOOOOOOOO.",
    "OOOOOOOOOOOO",
    "##.OOOOOO.##",
    "####.OO.####",
    "######..####",
    "########.###",
    "##########.#",
    ".##########.",
    "...########.",
    ".....####..."
};

// الترس والعين العلويان (12x12)
constexpr const char* GEAR_PATTERN[ICON_N] = {
    "....####....",
    "....####....",
    "..##....##..",
    ".###.##.###.",
    "####.##.####",
    "###..OO..###",
    "###..OO..###",
    "####.##.####",
    ".###.##.###.",
    "..##....##..",
    "....####....",
    "....####...."
};

constexpr const char* EYE_PATTERN[ICON_N] = {
    "............",
    "............",
    "...######...",
    ".##......##.",
    "##...OO...##",
    "#...OOOO...#",
    "#...OOOO...#",
    "##...OO...##",
    ".##......##.",
    "...######...",
    "............",
    "............"
};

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
    const UiVert verts[6] = {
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
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(UiVert), reinterpret_cast<const void*>(offsetof(UiVert, x)));

    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(UiVert), reinterpret_cast<const void*>(offsetof(UiVert, u)));

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    buttons_ = {
        {"pause",       0, 0, 56, 56, false, -1},
        {"perspective", 0, 0, 56, 56, false, -1},

        // أسفل اليسار: حركة (أمام، خلف، يسار، يمين)
        {"move_fwd",    0, 0, 60, 60, false, -1},
        {"move_back",   0, 0, 60, 60, false, -1},
        {"move_left",   0, 0, 60, 60, false, -1},
        {"move_right",  0, 0, 60, 60, false, -1},

        // أسفل اليمين: فعل (قفز، كسر، بناء)
        {"jump",        0, 0, 66, 66, false, -1},
        {"break_block", 0, 0, 66, 66, false, -1},
        {"place_block", 0, 0, 66, 66, false, -1},
    };

    layout(screenW_, screenH_);
    return true;
}

void HudButtons::layout(int screenW, int screenH) {
    screenW_ = std::max(320, screenW);
    screenH_ = std::max(240, screenH);

    const int minDim = std::min(screenW_, screenH_);
    const float topBtn = std::clamp(static_cast<float>(minDim) * 0.075f, 44.0f, 76.0f);
    const float moveSz = std::clamp(static_cast<float>(minDim) * 0.095f, 52.0f, 82.0f);
    const float actSz  = std::clamp(static_cast<float>(minDim) * 0.105f, 58.0f, 90.0f);
    const float margin = std::clamp(topBtn * 0.22f, 12.0f, 22.0f);
    const float gapTop = std::clamp(topBtn * 0.18f, 8.0f, 16.0f);
    const float moveGap = 8.0f;
    const float actGap  = 10.0f;

    const float fw = static_cast<float>(screenW_);
    const float fh = static_cast<float>(screenH_);

    auto setRect = [&](const std::string& id, float x, float y, float w, float h) {
        for (auto& b : buttons_) {
            if (b.id == id) {
                b.x = x;
                b.y = y;
                b.w = w;
                b.h = h;
                return;
            }
        }
    };

    // أعلى اليمين: الترس والعين
    setRect("pause",       fw - margin - topBtn, margin, topBtn, topBtn);
    setRect("perspective", fw - margin - topBtn * 2.0f - gapTop, margin, topBtn, topBtn);

    // أسفل اليسار: أمام / خلف / يسار / يمين
    const float dpadX = margin + moveSz + moveGap;
    const float dpadY = fh - margin - (moveSz * 2.0f + moveGap);
    setRect("move_fwd",   dpadX,                           dpadY,                  moveSz, moveSz);
    setRect("move_back",  dpadX,                           dpadY + moveSz + moveGap, moveSz, moveSz);
    setRect("move_left",  margin,                          dpadY + moveSz + moveGap, moveSz, moveSz);
    setRect("move_right", margin + (moveSz + moveGap) * 2.0f, dpadY + moveSz + moveGap, moveSz, moveSz);

    // أسفل اليمين: قفز (أعلى)، كسر (يسار أسفل)، بناء (يمين أسفل)
    const float rightX = fw - margin - actSz;
    const float bottomY = fh - margin - actSz;
    setRect("jump",        rightX,                    bottomY - (actSz + actGap), actSz, actSz);
    setRect("break_block", rightX - (actSz + actGap), bottomY,                   actSz, actSz);
    setRect("place_block", rightX,                    bottomY,                   actSz, actSz);
}

bool HudButtons::contains(const HudButtonItem& b, float px, float py) {
    return (px >= b.x && px <= b.x + b.w && py >= b.y && py <= b.y + b.h);
}

void HudButtons::registerInstantAction(const std::string& id) {
    if (id == "break_block") pendingBreak_ = true;
    else if (id == "place_block") pendingPlace_ = true;
    else if (id == "pause") pendingPause_ = true;
    else if (id == "perspective") pendingPerspective_ = true;
}

HudButtons::ClickedButton HudButtons::idToClicked(const std::string& id) const {
    if (id == "pause") return ClickedButton::Pause;
    if (id == "perspective") return ClickedButton::Perspective;
    if (id == "move_fwd") return ClickedButton::MoveForward;
    if (id == "move_back") return ClickedButton::MoveBackward;
    if (id == "move_right") return ClickedButton::MoveRight;
    if (id == "move_left") return ClickedButton::MoveLeft;
    if (id == "jump") return ClickedButton::Jump;
    if (id == "break_block") return ClickedButton::BreakBlock;
    if (id == "place_block") return ClickedButton::PlaceBlock;
    return ClickedButton::None;
}

HudButtons::ClickedButton HudButtons::handleClick(double mouseX, double mouseY, int screenW, int screenH) {
    layout(screenW, screenH);
    const float px = static_cast<float>(mouseX);
    const float py = static_cast<float>(mouseY);

    for (auto& b : buttons_) {
        if (contains(b, px, py)) {
            registerInstantAction(b.id);
            return idToClicked(b.id);
        }
    }
    return ClickedButton::None;
}

bool HudButtons::onFingerDown(int64_t fingerId, float normX, float normY, int screenW, int screenH) {
    layout(screenW, screenH);
    const float px = normX * static_cast<float>(screenW_);
    const float py = normY * static_cast<float>(screenH_);

    for (auto& b : buttons_) {
        if (contains(b, px, py)) {
            b.held = true;
            b.activeFingerId = static_cast<int>(fingerId);
            registerInstantAction(b.id);
            return true;
        }
    }
    return false;
}

bool HudButtons::onFingerMotion(int64_t fingerId, float normX, float normY, int screenW, int screenH) {
    layout(screenW, screenH);
    const float px = normX * static_cast<float>(screenW_);
    const float py = normY * static_cast<float>(screenH_);

    bool heldByFinger = false;
    for (auto& b : buttons_) {
        if (b.activeFingerId == static_cast<int>(fingerId)) {
            const bool inside = contains(b, px, py);
            b.held = inside;
            if (!inside) {
                b.activeFingerId = -1;
            } else {
                heldByFinger = true;
            }
        }
    }
    return heldByFinger;
}

void HudButtons::onFingerUp(int64_t fingerId) {
    for (auto& b : buttons_) {
        if (b.activeFingerId == static_cast<int>(fingerId)) {
            b.held = false;
            b.activeFingerId = -1;
        }
    }
}

TouchHudFrameState HudButtons::consumeFrameState() {
    TouchHudFrameState out;
    auto isHeld = [&](const std::string& id) -> bool {
        for (const auto& b : buttons_) {
            if (b.id == id) return b.held;
        }
        return false;
    };

    out.moveForward = isHeld("move_fwd");
    out.moveBackward = isHeld("move_back");
    out.moveRight = isHeld("move_right");
    out.moveLeft = isHeld("move_left");
    out.jumpHeld = isHeld("jump");

    out.breakPressed = pendingBreak_;
    out.placePressed = pendingPlace_;
    out.pausePressed = pendingPause_;
    out.perspectivePressed = pendingPerspective_;

    pendingBreak_ = false;
    pendingPlace_ = false;
    pendingPause_ = false;
    pendingPerspective_ = false;
    return out;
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

void HudButtons::drawPixelGrid(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const HudButtonItem& btnRect,
    int gridN,
    float padRatio,
    const char* const* pattern,
    const glm::vec4& primaryColor,
    const glm::vec4& accentColor
) const {
    const float pad = btnRect.w * padRatio;
    const float innerSize = std::max(1.0f, btnRect.w - 2.0f * pad);
    const float cellSize = innerSize / static_cast<float>(gridN);
    const float startX = btnRect.x + pad;
    const float startY = btnRect.y + pad;

    for (int row = 0; row < gridN; ++row) {
        const char* line = pattern[row];
        for (int col = 0; col < gridN; ++col) {
            const char ch = line[col];
            if (ch == '.') continue;

            const float px = startX + static_cast<float>(col) * cellSize;
            const float py = startY + static_cast<float>(row) * cellSize;
            const glm::vec4 colVec = (ch == 'O') ? accentColor : primaryColor;

            drawQuad(
                uiShader,
                screenW,
                screenH,
                std::floor(px),
                std::floor(py),
                std::ceil(cellSize),
                std::ceil(cellSize),
                colVec
            );
        }
    }
}

void HudButtons::drawGlyphMark(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const HudButtonItem& b,
    const glm::vec4& fgColor
) const {
    if (b.id == "move_fwd") {
        drawPixelGrid(uiShader, screenW, screenH, b, ICON_N, 0.16f, ARROW_UP_PATTERN, fgColor, fgColor);
    } else if (b.id == "move_back") {
        drawPixelGrid(uiShader, screenW, screenH, b, ICON_N, 0.16f, ARROW_DOWN_PATTERN, fgColor, fgColor);
    } else if (b.id == "move_left") {
        drawPixelGrid(uiShader, screenW, screenH, b, ICON_N, 0.16f, ARROW_LEFT_PATTERN, fgColor, fgColor);
    } else if (b.id == "move_right") {
        drawPixelGrid(uiShader, screenW, screenH, b, ICON_N, 0.16f, ARROW_RIGHT_PATTERN, fgColor, fgColor);
    } else if (b.id == "jump") {
        // سهمان صاعدان متتاليان بلون سماوي مشرق
        const glm::vec4 skyBright(0.28f, 0.88f, 1.00f, 1.00f);
        const glm::vec4 skyLower(0.14f, 0.72f, 0.96f, 0.96f);
        drawPixelGrid(uiShader, screenW, screenH, b, ICON_N, 0.16f, JUMP_DOUBLE_UP_PATTERN, skyLower, skyBright);
    } else if (b.id == "break_block") {
        // معول بكسلي مائل: مقبض عنبري/خشبي دافئ + رأس كريستالي أزرق فاتح
        const glm::vec4 amberHandle(0.95f, 0.56f, 0.18f, 1.00f);
        const glm::vec4 crystalHead(0.36f, 0.86f, 1.00f, 1.00f);
        drawPixelGrid(uiShader, screenW, screenH, b, ICON_N, 0.15f, PICKAXE_PATTERN, amberHandle, crystalHead);
    } else if (b.id == "place_block") {
        // مكعب بكسلي مجسم: أخضر زمردي فاتح + أبيض
        const glm::vec4 emeraldLight(0.32f, 0.88f, 0.54f, 1.00f);
        const glm::vec4 crispWhite(0.96f, 0.99f, 1.00f, 1.00f);
        drawPixelGrid(uiShader, screenW, screenH, b, ICON_N, 0.15f, CUBE_BLOCK_PATTERN, emeraldLight, crispWhite);
    } else {
        (void)fgColor;
    }
}

void HudButtons::render(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    double mouseX,
    double mouseY,
    bool insideCube
) const {
    if (screenW <= 0 || screenH <= 0 || quadVao_ == 0) return;

    GLboolean depthWasEnabled = glIsEnabled(GL_DEPTH_TEST);
    GLboolean blendWasEnabled = glIsEnabled(GL_BLEND);

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    uiShader.use();

    const glm::vec4 bgNormal(0.08f, 0.11f, 0.16f, 0.78f);
    const glm::vec4 bgActive(0.18f, 0.28f, 0.40f, 0.92f);
    const glm::vec4 borderNormal(0.68f, 0.76f, 0.88f, 0.75f);
    const glm::vec4 borderActive(0.95f, 0.97f, 1.00f, 0.95f);

    const float mx = static_cast<float>(mouseX);
    const float my = static_cast<float>(mouseY);

    for (const auto& b : buttons_) {
        const bool active = b.held || contains(b, mx, my);
        const glm::vec4& bg = active ? bgActive : bgNormal;
        const glm::vec4& br = active ? borderActive : borderNormal;
        const float borderPx = std::max(2.0f, std::round(b.w * 0.05f));

        drawQuad(uiShader, screenW, screenH, b.x, b.y, b.w, b.h, bg);
        drawQuad(uiShader, screenW, screenH, b.x, b.y, b.w, borderPx, br);
        drawQuad(uiShader, screenW, screenH, b.x, b.y + b.h - borderPx, b.w, borderPx, br);
        drawQuad(uiShader, screenW, screenH, b.x, b.y, borderPx, b.h, br);
        drawQuad(uiShader, screenW, screenH, b.x + b.w - borderPx, b.y, borderPx, b.h, br);

        if (b.id == "pause") {
            drawPixelGrid(
                uiShader, screenW, screenH, b, ICON_N, 0.18f, GEAR_PATTERN,
                glm::vec4(0.90f, 0.93f, 0.97f, 1.0f),
                glm::vec4(0.08f, 0.11f, 0.16f, 0.95f)
            );
        } else if (b.id == "perspective") {
            const glm::vec4 irisCol = insideCube
                ? glm::vec4(0.16f, 0.86f, 0.96f, 1.0f)
                : glm::vec4(0.98f, 0.66f, 0.14f, 1.0f);
            drawPixelGrid(
                uiShader, screenW, screenH, b, ICON_N, 0.18f, EYE_PATTERN,
                glm::vec4(0.92f, 0.95f, 0.99f, 1.0f),
                irisCol
            );
        } else {
            drawGlyphMark(uiShader, screenW, screenH, b, glm::vec4(0.90f, 0.95f, 1.00f, 0.96f));
        }
    }

    if (!blendWasEnabled) glDisable(GL_BLEND);
    if (depthWasEnabled) glEnable(GL_DEPTH_TEST);
}