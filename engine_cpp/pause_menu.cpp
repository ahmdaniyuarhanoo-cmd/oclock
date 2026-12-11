// pause_menu.cpp
#include "pause_menu.hpp"
#include <algorithm>

PauseMenu::~PauseMenu() {
    if (vbo_ != 0) {
        glDeleteBuffers(1, &vbo_);
        vbo_ = 0;
    }
    if (vao_ != 0) {
        glDeleteVertexArrays(1, &vao_);
        vao_ = 0;
    }
}

void PauseMenu::init() {
    const float verts[] = {
        0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 0.0f, 1.0f, 0.0f,
        1.0f, 1.0f, 1.0f, 1.0f,

        0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 1.0f, 1.0f, 1.0f,
        0.0f, 1.0f, 0.0f, 1.0f
    };

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));

    glBindVertexArray(0);
}

void PauseMenu::computeLayout(int screenW, int screenH, Rect2D& panel, Rect2D& resumeBtn, Rect2D& exitBtn) const {
    panel.w = std::clamp(screenW * 0.36f, 320.0f, 440.0f);
    panel.h = std::clamp(screenH * 0.28f, 165.0f, 215.0f);
    panel.x = (screenW - panel.w) * 0.5f;
    panel.y = (screenH - panel.h) * 0.5f;

    float gap = 18.0f;
    float btnW = (panel.w - 48.0f - gap) * 0.5f;
    float btnH = 44.0f;
    float btnY = panel.y + panel.h - btnH - 24.0f;

    resumeBtn = {panel.x + 24.0f, btnY, btnW, btnH};
    exitBtn = {resumeBtn.x + btnW + gap, btnY, btnW, btnH};
}

PauseMenu::Action PauseMenu::handleClick(double mouseX, double mouseY, int screenW, int screenH) const {
    if (!isOpen_) return Action::None;

    Rect2D panel, resumeBtn, exitBtn;
    computeLayout(screenW, screenH, panel, resumeBtn, exitBtn);

    float mx = static_cast<float>(mouseX);
    float my = static_cast<float>(mouseY);

    if (mx >= resumeBtn.x && mx <= resumeBtn.x + resumeBtn.w &&
        my >= resumeBtn.y && my <= resumeBtn.y + resumeBtn.h) {
        return Action::Resume;
    }

    if (mx >= exitBtn.x && mx <= exitBtn.x + exitBtn.w &&
        my >= exitBtn.y && my <= exitBtn.y + exitBtn.h) {
        return Action::Exit;
    }

    return Action::None;
}

void PauseMenu::drawRect(ShaderProgram& uiShader, float x, float y, float w, float h,
                         float r, float g, float b, float a) const {
    uiShader.setVec4("uPosSize", x, y, w, h);
    uiShader.setVec4("uColor", r, g, b, a);
    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
}

void PauseMenu::drawBorder(ShaderProgram& uiShader, float x, float y, float w, float h, float t,
                           float r, float g, float b, float a) const {
    drawRect(uiShader, x, y, w, t, r, g, b, a);
    drawRect(uiShader, x, y + h - t, w, t, r, g, b, a);
    drawRect(uiShader, x, y + t, t, h - 2.0f * t, r, g, b, a);
    drawRect(uiShader, x + w - t, y + t, t, h - 2.0f * t, r, g, b, a);
}

void PauseMenu::render(ShaderProgram& uiShader, int screenW, int screenH, double mouseX, double mouseY) const {
    if (!isOpen_) return;

    Rect2D panel, resumeBtn, exitBtn;
    computeLayout(screenW, screenH, panel, resumeBtn, exitBtn);

    Action hovered = handleClick(mouseX, mouseY, screenW, screenH);
    bool hoverResume = (hovered == Action::Resume);
    bool hoverExit = (hovered == Action::Exit);

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    uiShader.use();
    uiShader.setVec2("uScreenSize", static_cast<float>(screenW), static_cast<float>(screenH));
    uiShader.setInt("uUseTexture", 0);
    uiShader.setVec4("uUVRect", 0.0f, 0.0f, 1.0f, 1.0f);

    drawRect(uiShader, 0.0f, 0.0f, static_cast<float>(screenW), static_cast<float>(screenH),
             0.04f, 0.07f, 0.12f, 0.58f);

    drawRect(uiShader, panel.x, panel.y, panel.w, panel.h, 0.11f, 0.18f, 0.29f, 0.88f);
    drawBorder(uiShader, panel.x, panel.y, panel.w, panel.h, 2.5f, 0.55f, 0.85f, 0.98f, 0.85f);

    drawRect(uiShader, panel.x + 24.0f, panel.y + 24.0f, panel.w - 48.0f, 10.0f,
             0.95f, 0.72f, 0.24f, 0.90f);
    drawRect(uiShader, panel.x + 24.0f, panel.y + 44.0f, (panel.w - 48.0f) * 0.65f, 8.0f,
             0.78f, 0.88f, 0.98f, 0.70f);

    // زر متابعة اللعب (أخضر)
    if (hoverResume) {
        drawRect(uiShader, resumeBtn.x, resumeBtn.y, resumeBtn.w, resumeBtn.h,
                 0.18f, 0.84f, 0.44f, 0.95f);
    } else {
        drawRect(uiShader, resumeBtn.x, resumeBtn.y, resumeBtn.w, resumeBtn.h,
                 0.12f, 0.66f, 0.34f, 0.85f);
    }
    drawBorder(uiShader, resumeBtn.x, resumeBtn.y, resumeBtn.w, resumeBtn.h, 2.0f,
               0.62f, 0.98f, 0.75f, 0.95f);

    // زر الخروج من اللعبة (أحمر)
    if (hoverExit) {
        drawRect(uiShader, exitBtn.x, exitBtn.y, exitBtn.w, exitBtn.h,
                 0.94f, 0.24f, 0.28f, 0.95f);
    } else {
        drawRect(uiShader, exitBtn.x, exitBtn.y, exitBtn.w, exitBtn.h,
                 0.76f, 0.15f, 0.20f, 0.85f);
    }
    drawBorder(uiShader, exitBtn.x, exitBtn.y, exitBtn.w, exitBtn.h, 2.0f,
               1.0f, 0.65f, 0.68f, 0.95f);

    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}