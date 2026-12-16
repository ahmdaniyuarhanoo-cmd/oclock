// pause_menu.cpp
#include "pause_menu.hpp"
#include <algorithm>
#include <cctype>
#include <cstddef>

namespace {

struct PauseVert {
    float x;
    float y;
    float u;
    float v;
};

struct Glyph5x7 {
    char ch;
    uint8_t rows[7];
};

constexpr Glyph5x7 PAUSE_FONT_5X7[] = {
    {' ', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {'E', {0xF8, 0x80, 0x80, 0xF0, 0x80, 0x80, 0xF8}},
    {'I', {0xF8, 0x20, 0x20, 0x20, 0x20, 0x20, 0xF8}},
    {'M', {0x88, 0xD8, 0xA8, 0xA8, 0x88, 0x88, 0x88}},
    {'R', {0xF0, 0x88, 0x88, 0xF0, 0xA0, 0x90, 0x88}},
    {'S', {0x78, 0x80, 0x80, 0x70, 0x08, 0x08, 0xF0}},
    {'T', {0xF8, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20}},
    {'U', {0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x70}},
    {'X', {0x88, 0x88, 0x50, 0x20, 0x50, 0x88, 0x88}},
};

const uint8_t* lookup5x7(char c) {
    char up = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    for (const auto& g : PAUSE_FONT_5X7) {
        if (g.ch == up) return g.rows;
    }
    return PAUSE_FONT_5X7[0].rows;
}

} // namespace

PauseMenu::~PauseMenu() {
    if (quadVbo_ != 0) glDeleteBuffers(1, &quadVbo_);
    if (quadVao_ != 0) glDeleteVertexArrays(1, &quadVao_);
}

bool PauseMenu::init() {
    const PauseVert verts[6] = {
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
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(PauseVert), reinterpret_cast<const void*>(offsetof(PauseVert, x)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(PauseVert), reinterpret_cast<const void*>(offsetof(PauseVert, u)));

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
    return true;
}

void PauseMenu::computeButtons(int screenW, int screenH, Rect& resumeRect, Rect& exitRect) const {
    const float fw = static_cast<float>(screenW);
    const float fh = static_cast<float>(screenH);

    const float btnW = std::clamp(fw * 0.28f, 180.0f, 340.0f);
    const float btnH = std::clamp(fh * 0.13f, 52.0f, 84.0f);
    const float cx = (fw - btnW) * 0.5f;
    const float gap = std::clamp(fh * 0.04f, 16.0f, 32.0f);
    const float startY = fh * 0.5f - btnH - gap * 0.5f;

    resumeRect = {cx, startY, btnW, btnH};
    exitRect   = {cx, startY + btnH + gap, btnW, btnH};
}

PauseMenu::Action PauseMenu::handleClick(double px, double py, int screenW, int screenH) {
    if (!open_) return Action::None;

    Rect resumeRect, exitRect;
    computeButtons(screenW, screenH, resumeRect, exitRect);

    const float x = static_cast<float>(px);
    const float y = static_cast<float>(py);

    if (x >= resumeRect.x && x <= resumeRect.x + resumeRect.w &&
        y >= resumeRect.y && y <= resumeRect.y + resumeRect.h) {
        return Action::Resume;
    }

    if (x >= exitRect.x && x <= exitRect.x + exitRect.w &&
        y >= exitRect.y && y <= exitRect.y + exitRect.h) {
        return Action::Exit;
    }

    return Action::None;
}

void PauseMenu::drawQuad(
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

void PauseMenu::drawButtonLabel(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const std::string& text,
    const Rect& btn,
    const glm::vec4& col
) const {
    if (text.empty()) return;
    const float cell = std::max(3.0f, std::floor((btn.h * 0.56f) / 7.0f));
    const float adv = cell * 6.0f;
    const float totalW = static_cast<float>(text.size()) * adv - cell;
    const float totalH = cell * 7.0f;

    float startX = btn.x + (btn.w - totalW) * 0.5f;
    float startY = btn.y + (btn.h - totalH) * 0.5f;
    const glm::vec4 shadow(0.05f, 0.05f, 0.08f, 0.65f);

    for (size_t i = 0; i < text.size(); ++i) {
        const uint8_t* rows = lookup5x7(text[i]);
        float gx = startX + static_cast<float>(i) * adv;
        for (int r = 0; r < 7; ++r) {
            for (int c = 0; c < 5; ++c) {
                if ((rows[r] & (0x80u >> c)) != 0) {
                    float px = gx + static_cast<float>(c) * cell;
                    float py = startY + static_cast<float>(r) * cell;
                    drawQuad(uiShader, screenW, screenH, px + 1.5f, py + 1.5f, cell, cell, shadow);
                    drawQuad(uiShader, screenW, screenH, px, py, cell, cell, col);
                }
            }
        }
    }
}

void PauseMenu::render(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    double mouseX,
    double mouseY
) const {
    if (!open_ || screenW <= 0 || screenH <= 0 || quadVao_ == 0) return;

    GLboolean depthWas = glIsEnabled(GL_DEPTH_TEST);
    GLboolean blendWas = glIsEnabled(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    uiShader.use();
    drawQuad(uiShader, screenW, screenH, 0.0f, 0.0f, static_cast<float>(screenW), static_cast<float>(screenH),
             glm::vec4(0.05f, 0.07f, 0.14f, 0.55f));

    Rect resumeRect, exitRect;
    computeButtons(screenW, screenH, resumeRect, exitRect);

    const float mx = static_cast<float>(mouseX);
    const float my = static_cast<float>(mouseY);

    bool resHover = (mx >= resumeRect.x && mx <= resumeRect.x + resumeRect.w &&
                     my >= resumeRect.y && my <= resumeRect.y + resumeRect.h);
    bool exitHover = (mx >= exitRect.x && mx <= exitRect.x + exitRect.w &&
                      my >= exitRect.y && my <= exitRect.y + exitRect.h);

    // زر RESUME الأخضر
    drawQuad(uiShader, screenW, screenH, resumeRect.x, resumeRect.y, resumeRect.w, resumeRect.h,
             resHover ? glm::vec4(0.22f, 0.72f, 0.38f, 0.95f) : glm::vec4(0.14f, 0.55f, 0.28f, 0.90f));
    drawQuad(uiShader, screenW, screenH, resumeRect.x, resumeRect.y, resumeRect.w, 3.0f, glm::vec4(0.75f, 1.0f, 0.82f, 1.0f));
    drawQuad(uiShader, screenW, screenH, resumeRect.x, resumeRect.y + resumeRect.h - 3.0f, resumeRect.w, 3.0f, glm::vec4(0.75f, 1.0f, 0.82f, 1.0f));
    drawQuad(uiShader, screenW, screenH, resumeRect.x, resumeRect.y, 3.0f, resumeRect.h, glm::vec4(0.75f, 1.0f, 0.82f, 1.0f));
    drawQuad(uiShader, screenW, screenH, resumeRect.x + resumeRect.w - 3.0f, resumeRect.y, 3.0f, resumeRect.h, glm::vec4(0.75f, 1.0f, 0.82f, 1.0f));
    drawButtonLabel(uiShader, screenW, screenH, "RESUME", resumeRect, glm::vec4(1.0f, 1.0f, 0.96f, 1.0f));

    // زر EXIT الأحمر
    drawQuad(uiShader, screenW, screenH, exitRect.x, exitRect.y, exitRect.w, exitRect.h,
             exitHover ? glm::vec4(0.78f, 0.20f, 0.26f, 0.95f) : glm::vec4(0.58f, 0.14f, 0.20f, 0.90f));
    drawQuad(uiShader, screenW, screenH, exitRect.x, exitRect.y, exitRect.w, 3.0f, glm::vec4(1.0f, 0.72f, 0.75f, 1.0f));
    drawQuad(uiShader, screenW, screenH, exitRect.x, exitRect.y + exitRect.h - 3.0f, exitRect.w, 3.0f, glm::vec4(1.0f, 0.72f, 0.75f, 1.0f));
    drawQuad(uiShader, screenW, screenH, exitRect.x, exitRect.y, 3.0f, exitRect.h, glm::vec4(1.0f, 0.72f, 0.75f, 1.0f));
    drawQuad(uiShader, screenW, screenH, exitRect.x + exitRect.w - 3.0f, exitRect.y, 3.0f, exitRect.h, glm::vec4(1.0f, 0.72f, 0.75f, 1.0f));
    drawButtonLabel(uiShader, screenW, screenH, "EXIT", exitRect, glm::vec4(1.0f, 0.96f, 0.96f, 1.0f));

    if (!blendWas) glDisable(GL_BLEND);
    if (depthWas) glEnable(GL_DEPTH_TEST);
}