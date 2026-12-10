#include "hud_buttons.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/gtc/type_ptr.hpp>

namespace {

struct UiVert {
    float x;
    float y;
    float u;
    float v;
};

// شكل ترس بكسلي 12x12:
// '#' = جزء من الترس، '.' = فراغ، 'O' = ثقب مركزي
constexpr int GEAR_N = 12;
constexpr const char* GEAR_PATTERN[GEAR_N] = {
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

// شكل عين بكسلية 12x12:
// '#' = جفن/إطار العين، '.' = خارج العين، 'O' = بؤبؤ/كرة العين الملونة ديناميكياً
constexpr int EYE_N = 12;
constexpr const char* EYE_PATTERN[EYE_N] = {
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
    return true;
}

void HudButtons::computeRects(int screenW, int screenH, Rect& gearRect, Rect& eyeRect) const {
    const int minDim = std::max(1, std::min(screenW, screenH));
    const float btnSize = std::clamp(static_cast<float>(minDim) * 0.075f, 44.0f, 76.0f);
    const float margin = std::clamp(btnSize * 0.22f, 10.0f, 20.0f);
    const float gap = std::clamp(btnSize * 0.18f, 8.0f, 16.0f);

    const float fw = static_cast<float>(std::max(1, screenW));
    gearRect = Rect{fw - margin - btnSize, margin, btnSize, btnSize};
    eyeRect = Rect{gearRect.x - gap - btnSize, margin, btnSize, btnSize};
    (void)screenH;
}

bool HudButtons::contains(const Rect& r, double mx, double my) {
    const float fx = static_cast<float>(mx);
    const float fy = static_cast<float>(my);
    return (fx >= r.x && fx <= r.x + r.w && fy >= r.y && fy <= r.y + r.h);
}

HudButtons::ClickedButton HudButtons::handleClick(double mouseX, double mouseY, int screenW, int screenH) const {
    Rect gearRect{};
    Rect eyeRect{};
    computeRects(screenW, screenH, gearRect, eyeRect);

    if (contains(gearRect, mouseX, mouseY)) {
        return ClickedButton::Pause;
    }
    if (contains(eyeRect, mouseX, mouseY)) {
        return ClickedButton::Perspective;
    }
    return ClickedButton::None;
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
    const Rect& btnRect,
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

void HudButtons::render(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    double mouseX,
    double mouseY,
    bool insideCube
) const {
    if (screenW <= 0 || screenH <= 0 || quadVao_ == 0) return;

    Rect gearRect{};
    Rect eyeRect{};
    computeRects(screenW, screenH, gearRect, eyeRect);

    const bool gearHover = contains(gearRect, mouseX, mouseY);
    const bool eyeHover = contains(eyeRect, mouseX, mouseY);

    GLboolean depthWasEnabled = glIsEnabled(GL_DEPTH_TEST);
    GLboolean blendWasEnabled = glIsEnabled(GL_BLEND);

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    uiShader.use();

    const glm::vec4 bgNormal(0.08f, 0.11f, 0.16f, 0.78f);
    const glm::vec4 bgHover(0.16f, 0.22f, 0.31f, 0.90f);
    const glm::vec4 borderNormal(0.68f, 0.76f, 0.88f, 0.75f);
    const glm::vec4 borderHover(0.95f, 0.97f, 1.00f, 0.95f);
    const float borderPx = std::max(2.0f, std::round(gearRect.w * 0.05f));

    // 1) زر الترس (Settings / Pause)
    {
        const glm::vec4& bg = gearHover ? bgHover : bgNormal;
        const glm::vec4& br = gearHover ? borderHover : borderNormal;

        drawQuad(uiShader, screenW, screenH, gearRect.x, gearRect.y, gearRect.w, gearRect.h, bg);
        // إطار خارجي
        drawQuad(uiShader, screenW, screenH, gearRect.x, gearRect.y, gearRect.w, borderPx, br);
        drawQuad(uiShader, screenW, screenH, gearRect.x, gearRect.y + gearRect.h - borderPx, gearRect.w, borderPx, br);
        drawQuad(uiShader, screenW, screenH, gearRect.x, gearRect.y, borderPx, gearRect.h, br);
        drawQuad(uiShader, screenW, screenH, gearRect.x + gearRect.w - borderPx, gearRect.y, borderPx, gearRect.h, br);

        const glm::vec4 gearCol(0.90f, 0.93f, 0.97f, 1.0f);
        const glm::vec4 holeCol(0.08f, 0.11f, 0.16f, 0.95f);
        drawPixelGrid(uiShader, screenW, screenH, gearRect, GEAR_N, 0.18f, GEAR_PATTERN, gearCol, holeCol);
    }

    // 2) زر العين لتبديل المنظور (First-Person / Third-Person)
    {
        const glm::vec4& bg = eyeHover ? bgHover : bgNormal;
        const glm::vec4& br = eyeHover ? borderHover : borderNormal;

        drawQuad(uiShader, screenW, screenH, eyeRect.x, eyeRect.y, eyeRect.w, eyeRect.h, bg);
        // إطار خارجي
        drawQuad(uiShader, screenW, screenH, eyeRect.x, eyeRect.y, eyeRect.w, borderPx, br);
        drawQuad(uiShader, screenW, screenH, eyeRect.x, eyeRect.y + eyeRect.h - borderPx, eyeRect.w, borderPx, br);
        drawQuad(uiShader, screenW, screenH, eyeRect.x, eyeRect.y, borderPx, eyeRect.h, br);
        drawQuad(uiShader, screenW, screenH, eyeRect.x + eyeRect.w - borderPx, eyeRect.y, borderPx, eyeRect.h, br);

        const glm::vec4 lidCol(0.92f, 0.95f, 0.99f, 1.0f);
        // أزرق فيروزي في المنظور الأول، وبرتقالي ذهبي في المنظور الثالث
        const glm::vec4 irisCol = insideCube
            ? glm::vec4(0.16f, 0.86f, 0.96f, 1.0f)
            : glm::vec4(0.98f, 0.66f, 0.14f, 1.0f);

        drawPixelGrid(uiShader, screenW, screenH, eyeRect, EYE_N, 0.18f, EYE_PATTERN, lidCol, irisCol);
    }

    if (!blendWasEnabled) glDisable(GL_BLEND);
    if (depthWasEnabled) glEnable(GL_DEPTH_TEST);
}