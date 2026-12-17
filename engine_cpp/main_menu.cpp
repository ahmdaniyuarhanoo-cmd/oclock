// main_menu.cpp
#include "main_menu.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <SDL.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>

namespace {

struct MenuVert {
    float x;
    float y;
    float u;
    float v;
};

constexpr float TWO_PI = 6.28318530718f;
constexpr float PI_F = 3.14159265359f;

struct GlyphEntry {
    char ch;
    uint8_t rows[7];
};

constexpr GlyphEntry FONT_5X7[] = {
    {' ', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {'!', {0x20, 0x20, 0x20, 0x20, 0x20, 0x00, 0x20}},
    {'"', {0x50, 0x50, 0x20, 0x00, 0x00, 0x00, 0x00}},
    {'#', {0x50, 0xF8, 0x50, 0x50, 0xF8, 0x50, 0x00}},
    {'+', {0x00, 0x20, 0x20, 0xF8, 0x20, 0x20, 0x00}},
    {',', {0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x40}},
    {'-', {0x00, 0x00, 0x00, 0xF8, 0x00, 0x00, 0x00}},
    {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20}},
    {'/', {0x08, 0x10, 0x10, 0x20, 0x40, 0x40, 0x80}},
    {'0', {0x70, 0x88, 0x98, 0xA8, 0xC8, 0x88, 0x70}},
    {'1', {0x20, 0x60, 0x20, 0x20, 0x20, 0x20, 0xF8}},
    {'2', {0x70, 0x88, 0x08, 0x30, 0x40, 0x80, 0xF8}},
    {'3', {0xF0, 0x08, 0x08, 0x70, 0x08, 0x08, 0xF0}},
    {'4', {0x10, 0x30, 0x50, 0x90, 0xF8, 0x10, 0x10}},
    {'5', {0xF8, 0x80, 0xF0, 0x08, 0x08, 0x88, 0x70}},
    {'6', {0x70, 0x80, 0x80, 0xF0, 0x88, 0x88, 0x70}},
    {'7', {0xF8, 0x08, 0x10, 0x20, 0x40, 0x40, 0x40}},
    {'8', {0x70, 0x88, 0x88, 0x70, 0x88, 0x88, 0x70}},
    {'9', {0x70, 0x88, 0x88, 0x78, 0x08, 0x08, 0x70}},
    {':', {0x00, 0x20, 0x20, 0x00, 0x20, 0x20, 0x00}},
    {'?', {0x70, 0x88, 0x08, 0x30, 0x20, 0x00, 0x20}},
    {'A', {0x70, 0x88, 0x88, 0xF8, 0x88, 0x88, 0x88}},
    {'B', {0xF0, 0x88, 0x88, 0xF0, 0x88, 0x88, 0xF0}},
    {'C', {0x70, 0x88, 0x80, 0x80, 0x80, 0x88, 0x70}},
    {'D', {0xE0, 0x90, 0x88, 0x88, 0x88, 0x90, 0xE0}},
    {'E', {0xF8, 0x80, 0x80, 0xF0, 0x80, 0x80, 0xF8}},
    {'F', {0xF8, 0x80, 0x80, 0xF0, 0x80, 0x80, 0x80}},
    {'G', {0x70, 0x88, 0x80, 0xB8, 0x88, 0x88, 0x78}},
    {'H', {0x88, 0x88, 0x88, 0xF8, 0x88, 0x88, 0x88}},
    {'I', {0xF8, 0x20, 0x20, 0x20, 0x20, 0x20, 0xF8}},
    {'J', {0x38, 0x10, 0x10, 0x10, 0x10, 0x90, 0x60}},
    {'K', {0x88, 0x90, 0xA0, 0xC0, 0xA0, 0x90, 0x88}},
    {'L', {0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0xF8}},
    {'M', {0x88, 0xD8, 0xA8, 0xA8, 0x88, 0x88, 0x88}},
    {'N', {0x88, 0xC8, 0xA8, 0x98, 0x88, 0x88, 0x88}},
    {'O', {0x70, 0x88, 0x88, 0x88, 0x88, 0x88, 0x70}},
    {'P', {0xF0, 0x88, 0x88, 0xF0, 0x80, 0x80, 0x80}},
    {'Q', {0x70, 0x88, 0x88, 0x88, 0xA8, 0x90, 0x68}},
    {'R', {0xF0, 0x88, 0x88, 0xF0, 0xA0, 0x90, 0x88}},
    {'S', {0x78, 0x80, 0x80, 0x70, 0x08, 0x08, 0xF0}},
    {'T', {0xF8, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20}},
    {'U', {0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x70}},
    {'V', {0x88, 0x88, 0x88, 0x88, 0x50, 0x50, 0x20}},
    {'W', {0x88, 0x88, 0x88, 0x88, 0xA8, 0xD8, 0x88}},
    {'X', {0x88, 0x88, 0x50, 0x20, 0x50, 0x88, 0x88}},
    {'Y', {0x88, 0x88, 0x50, 0x20, 0x20, 0x20, 0x20}},
    {'Z', {0xF8, 0x08, 0x10, 0x20, 0x40, 0x80, 0xF8}},
    {'(', {0x10, 0x20, 0x40, 0x40, 0x40, 0x20, 0x10}},
    {')', {0x40, 0x20, 0x10, 0x10, 0x10, 0x20, 0x40}},
    {'[', {0x70, 0x40, 0x40, 0x40, 0x40, 0x40, 0x70}},
    {']', {0x70, 0x10, 0x10, 0x10, 0x10, 0x10, 0x70}},
    {'_', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF8}},
};

float lerpF(float a, float b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return a + (b - a) * t;
}

float smoothstep01(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

glm::vec3 lerpRgb(const glm::vec3& a, const glm::vec3& b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return a + (b - a) * t;
}

float shortestAngleDiff(float target, float current) {
    float diff = std::fmod(target - current + PI_F, TWO_PI);
    if (diff < 0.0f) diff += TWO_PI;
    return diff - PI_F;
}

char toUpperAscii(char c) {
    return static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
}

std::string sanitizeWorldName(const std::string& raw) {
    std::string out;
    out.reserve(22);
    for (char ch : raw) {
        if (static_cast<unsigned char>(ch) >= 32 && static_cast<unsigned char>(ch) <= 126) {
            out.push_back(toUpperAscii(ch));
            if (out.size() >= 20) break;
        }
    }
    while (!out.empty() && out.back() == ' ') {
        out.pop_back();
    }
    return out;
}

struct DialPalette {
    glm::vec3 center;
    glm::vec3 mid;
    glm::vec3 deep;
    glm::vec3 ring;
    glm::vec3 ornament;
};

DialPalette paletteForTab(MainMenu::Tab tab) {
    switch (tab) {
        case MainMenu::Tab::Updates:
            return {
                glm::vec3(1.00f, 0.96f, 0.72f),
                glm::vec3(0.32f, 0.72f, 0.98f),
                glm::vec3(0.11f, 0.25f, 0.62f),
                glm::vec3(0.75f, 0.95f, 1.00f),
                glm::vec3(0.20f, 0.95f, 0.88f)
            };
        case MainMenu::Tab::Help:
            return {
                glm::vec3(0.78f, 1.00f, 0.74f),
                glm::vec3(0.14f, 0.78f, 0.56f),
                glm::vec3(0.05f, 0.28f, 0.26f),
                glm::vec3(0.72f, 1.00f, 0.88f),
                glm::vec3(0.22f, 0.96f, 0.85f)
            };
        case MainMenu::Tab::Worlds:
            return {
                glm::vec3(0.98f, 0.78f, 0.34f),
                glm::vec3(0.36f, 0.22f, 0.78f),
                glm::vec3(0.12f, 0.18f, 0.44f),
                glm::vec3(0.68f, 0.86f, 1.00f),
                glm::vec3(0.22f, 0.95f, 0.88f)
            };
        case MainMenu::Tab::Info:
        default:
            return {
                glm::vec3(1.00f, 0.86f, 0.44f),
                glm::vec3(0.68f, 0.28f, 0.98f),
                glm::vec3(0.20f, 0.24f, 0.66f),
                glm::vec3(0.92f, 0.74f, 1.00f),
                glm::vec3(0.20f, 0.96f, 0.88f)
            };
    }
}

bool pointInOctagram(float px, float py, float sx, float sy, float outerR, float rotAng) {
    const float innerR = outerR * 0.38f;
    const int points = 8;
    float vx[16];
    float vy[16];
    for (int i = 0; i < points * 2; ++i) {
        float a = rotAng + static_cast<float>(i) * (PI_F / static_cast<float>(points));
        float rad = (i % 2 == 0) ? outerR : innerR;
        vx[i] = sx + std::cos(a) * rad;
        vy[i] = sy + std::sin(a) * rad;
    }

    bool inside = false;
    int j = 15;
    for (int i = 0; i < 16; ++i) {
        float xi = vx[i], yi = vy[i];
        float xj = vx[j], yj = vy[j];
        float dy = (yj - yi);
        bool cond = ((yi > py) != (yj > py)) &&
                    (px < (xj - xi) * (py - yi) / ((std::abs(dy) > 1e-6f) ? dy : 1e-6f) + xi);
        if (cond) inside = !inside;
        j = i;
    }
    return inside;
}

inline void drawCenteredButtonLabel(
    const PixelFont& font,
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const std::string& label,
    float btnX,
    float btnY,
    float btnW,
    float btnH,
    const glm::vec4& color,
    float minScale = 1.0f,
    float maxScaleCap = 4.0f
) {
    if (label.empty() || btnW <= 0.0f || btnH <= 0.0f) return;

    const float lh1 = font.lineHeight(1.0f);
    const float maxScaleByH = (lh1 > 0.0f) ? ((btnH * 0.60f) / lh1) : minScale;

    const float w1 = font.measureTextWidth(label, 1.0f);
    const float maxScaleByW = (w1 > 0.0f) ? ((btnW * 0.86f) / w1) : maxScaleByH;

    float scale = std::min({maxScaleByH, maxScaleByW, maxScaleCap});
    if (scale < minScale) {
        scale = std::min(maxScaleByW, minScale);
    }

    const float textW = font.measureTextWidth(label, scale);
    const float textH = font.lineHeight(scale);
    const float tx = std::round(btnX + (btnW - textW) * 0.5f);
    const float ty = std::round(btnY + (btnH - textH) * 0.5f);

    font.drawText(uiShader, screenW, screenH, label, tx, ty, scale, color, false);
}

} // namespace

MainMenu::~MainMenu() {
    stopTextEditing();
    if (subdialTex_ != 0) {
        glDeleteTextures(1, &subdialTex_);
        subdialTex_ = 0;
    }
    if (watchTex_ != 0) {
        glDeleteTextures(1, &watchTex_);
        watchTex_ = 0;
    }
    if (quadVbo_ != 0) {
        glDeleteBuffers(1, &quadVbo_);
        quadVbo_ = 0;
    }
    if (quadVao_ != 0) {
        glDeleteVertexArrays(1, &quadVao_);
        quadVao_ = 0;
    }
}

bool MainMenu::init() {
    const MenuVert verts[6] = {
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
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(MenuVert), reinterpret_cast<const void*>(offsetof(MenuVert, x)));

    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(MenuVert), reinterpret_cast<const void*>(offsetof(MenuVert, u)));

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    font_.init();
    socialPanel_.init();

    unsigned int rngState = 20261210u;
    auto nextRand01 = [&]() -> float {
        rngState = rngState * 1664525u + 1013904223u;
        return static_cast<float>(rngState & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
    };

    sparkles_.clear();
    sparkles_.reserve(110);
    const glm::vec4 sparkleCols[4] = {
        glm::vec4(1.00f, 0.90f, 0.48f, 1.00f),
        glm::vec4(0.84f, 0.62f, 1.00f, 1.00f),
        glm::vec4(0.45f, 0.92f, 1.00f, 1.00f),
        glm::vec4(1.00f, 0.98f, 0.88f, 1.00f)
    };
    for (int i = 0; i < 110; ++i) {
        float ang = nextRand01() * TWO_PI;
        float rad = std::sqrt(nextRand01()) * 0.86f;
        sparkles_.push_back({
            std::cos(ang) * rad,
            std::sin(ang) * rad,
            (i % 2 == 0) ? 4 : 2,
            sparkleCols[i % 4]
        });
    }

    bgStars_.clear();
    bgStars_.reserve(105);
    for (int i = 0; i < 105; ++i) {
        bgStars_.push_back({
            nextRand01(),
            nextRand01(),
            (i % 3 == 0) ? 4 : 2
        });
    }

    worlds_ = {
        {"CRESCENT WORLD", 2026u},
        {"EMERALD HIGHLANDS", 84921u},
        {"OBSIDIAN PEAKS", 51307u},
        {"ASTRAL SANCTUM", 99412u}
    };
    scrollOffset_ = 0;
    syncSelectedWorld(0);
    draftWorldName_ = "NEW WORLD 1";
    editingName_ = false;

    panelExpanded_ = false;
    panelExpandAnim_ = 0.0f;

    launchActive_ = false;
    launchTimer_ = 0.0f;
    launchGlow_ = 0.0f;
    launchReadyFlag_ = false;

    activeTab_ = Tab::Info;
    targetPointerRad_ = targetAngleForTab(activeTab_);
    pointerRad_ = targetPointerRad_;
    texDirty_ = true;

    layout(screenW_, screenH_);
    return true;
}

float MainMenu::targetAngleForTab(Tab t) {
    switch (t) {
        case Tab::Info:    return 0.0f;
        case Tab::Updates: return PI_F * 0.5f;
        case Tab::Help:    return PI_F;
        case Tab::Worlds:  return -PI_F * 0.5f;
        default:           return 0.0f;
    }
}

void MainMenu::setPanelExpanded(bool expanded) {
    panelExpanded_ = expanded;
    if (!panelExpanded_) {
        stopTextEditing();
    }
}

void MainMenu::beginLaunchSequence() {
    stopTextEditing();
    socialPanel_.setOpen(false);
    if (!launchActive_) {
        launchActive_ = true;
        launchTimer_ = 0.0f;
        launchGlow_ = 0.0f;
        launchReadyFlag_ = false;
    }
}

bool MainMenu::consumeLaunchReady() {
    if (launchReadyFlag_) {
        launchReadyFlag_ = false;
        launchActive_ = false;
        launchTimer_ = 0.0f;
        launchGlow_ = 0.0f;
        return true;
    }
    return false;
}

void MainMenu::setEditingName(bool enable) {
    if (editingName_ == enable) return;
    editingName_ = enable;
    if (editingName_) {
        SDL_StartTextInput();
    } else if (!socialPanel_.isOpen()) {
        SDL_StopTextInput();
    }
}

void MainMenu::stopTextEditing() {
    setEditingName(false);
}

void MainMenu::handleTextInput(const char* utf8Text) {
    if (utf8Text == nullptr) return;
    if (socialPanel_.isOpen()) {
        socialPanel_.handleTextInput(utf8Text);
        return;
    }
    if (!editingName_) return;
    for (const char* p = utf8Text; *p != '\0'; ++p) {
        unsigned char uc = static_cast<unsigned char>(*p);
        if (uc >= 32 && uc <= 126) {
            if (draftWorldName_.size() < 20) {
                draftWorldName_.push_back(toUpperAscii(static_cast<char>(uc)));
            }
        }
    }
}

void MainMenu::handleBackspace() {
    if (socialPanel_.isOpen()) {
        socialPanel_.handleBackspace();
        return;
    }
    if (!editingName_) return;
    if (!draftWorldName_.empty()) {
        draftWorldName_.pop_back();
    }
}

void MainMenu::selectTab(Tab t) {
    if (activeTab_ != Tab::Worlds && t != Tab::Worlds) {
        stopTextEditing();
    }
    activeTab_ = t;
    targetPointerRad_ = targetAngleForTab(t);
    if (cachedTexTab_ != activeTab_) {
        texDirty_ = true;
    }
}

void MainMenu::update(float elapsedSec) {
    float dt = 0.016f;
    if (hasLastElapsed_) {
        dt = std::clamp(elapsedSec - elapsedSec_, 0.0f, 0.1f);
    } else {
        hasLastElapsed_ = true;
    }
    elapsedSec_ = elapsedSec;
    socialPanel_.update(dt);

    const float targetExpand = panelExpanded_ ? 1.0f : 0.0f;
    const float expandAlpha = 1.0f - std::exp(-11.0f * dt);
    panelExpandAnim_ += (targetExpand - panelExpandAnim_) * expandAlpha;
    if (std::abs(targetExpand - panelExpandAnim_) < 0.004f) {
        panelExpandAnim_ = targetExpand;
    }

    const float ptrAlpha = 1.0f - std::exp(-8.5f * dt);
    pointerRad_ += shortestAngleDiff(targetPointerRad_, pointerRad_) * ptrAlpha;

    if (launchActive_) {
        launchTimer_ += dt;
        float progress = std::clamp(launchTimer_ / LAUNCH_GLOW_DURATION, 0.0f, 1.0f);
        launchGlow_ = smoothstep01(progress);
        if (launchTimer_ >= LAUNCH_GLOW_DURATION) {
            launchReadyFlag_ = true;
        }
    }
}

void MainMenu::ensureSelectionVisible() {
    const int visibleRows = 3;
    const int n = static_cast<int>(worlds_.size());
    if (n <= visibleRows) {
        scrollOffset_ = 0;
        return;
    }
    if (selectedIndex_ >= 0) {
        if (selectedIndex_ < scrollOffset_) {
            scrollOffset_ = selectedIndex_;
        } else if (selectedIndex_ >= scrollOffset_ + visibleRows) {
            scrollOffset_ = selectedIndex_ - visibleRows + 1;
        }
    }
    scrollOffset_ = std::clamp(scrollOffset_, 0, std::max(0, n - visibleRows));
}

void MainMenu::scrollWorlds(int deltaRows) {
    const int visibleRows = 3;
    const int n = static_cast<int>(worlds_.size());
    if (n <= visibleRows) {
        scrollOffset_ = 0;
        return;
    }
    scrollOffset_ = std::clamp(scrollOffset_ + deltaRows, 0, n - visibleRows);
}

void MainMenu::syncSelectedWorld(int idx) {
    if (worlds_.empty()) {
        selectedIndex_ = -1;
        scrollOffset_ = 0;
        selectedSeed_ = 2026u;
        selectedWorldName_ = "DEFAULT WORLD";
        return;
    }
    selectedIndex_ = std::clamp(idx, 0, static_cast<int>(worlds_.size()) - 1);
    selectedSeed_ = worlds_[selectedIndex_].seed;
    selectedWorldName_ = worlds_[selectedIndex_].name;
    ensureSelectionVisible();
}

void MainMenu::createNewWorldPreset() {
    nextCustomSeed_ = (nextCustomSeed_ * 1664525u + 1013904223u + customCounter_ * 7919u) & 0x00FFFFFFu;
    if (nextCustomSeed_ < 1000u) {
        nextCustomSeed_ += 1000u;
    }

    std::string chosen = sanitizeWorldName(draftWorldName_);
    if (chosen.empty()) {
        chosen = "WORLD " + std::to_string(customCounter_);
    }

    worlds_.push_back(WorldPreset{chosen, nextCustomSeed_});
    ++customCounter_;
    draftWorldName_ = "NEW WORLD " + std::to_string(customCounter_);
    syncSelectedWorld(static_cast<int>(worlds_.size()) - 1);
}

void MainMenu::renameSelectedWorld() {
    if (worlds_.empty() || selectedIndex_ < 0 || selectedIndex_ >= static_cast<int>(worlds_.size())) {
        return;
    }
    std::string chosen = sanitizeWorldName(draftWorldName_);
    if (chosen.empty()) {
        chosen = "WORLD " + std::to_string(selectedIndex_ + 1);
    }
    worlds_[selectedIndex_].name = chosen;
    selectedWorldName_ = chosen;
    ++customCounter_;
    draftWorldName_ = "NEW WORLD " + std::to_string(customCounter_);
}

void MainMenu::deleteSelectedWorld() {
    if (worlds_.empty() || selectedIndex_ < 0 || selectedIndex_ >= static_cast<int>(worlds_.size())) {
        return;
    }
    worlds_.erase(worlds_.begin() + selectedIndex_);
    if (worlds_.empty()) {
        syncSelectedWorld(-1);
    } else {
        syncSelectedWorld(std::min(selectedIndex_, static_cast<int>(worlds_.size()) - 1));
    }
}

void MainMenu::layout(int screenW, int screenH) {
    screenW_ = std::max(320, screenW);
    screenH_ = std::max(240, screenH);

    const float fw = static_cast<float>(screenW_);
    const float fh = static_cast<float>(screenH_);

    // 1. قوس الساعة العملاق على يسار الشاشة
    const float refH = std::min(fh, fw * 0.5625f);
    watchR_ = refH * 0.78f;
    watchCx_ = fw * 0.14f;
    watchCy_ = fh * 0.36f;
    dialR_ = watchR_ * 0.70f;

    // 2. الساعة الصغيرة الدائرية (Subdial) داخل الميناء
    const float subAng = glm::radians(-90.0f + 4.25f * 30.0f);
    subCx_ = watchCx_ + std::cos(subAng) * (dialR_ * 0.54f);
    subCy_ = watchCy_ + std::sin(subAng) * (dialR_ * 0.54f);
    subR_ = std::max(24.0f, dialR_ * 0.22f);

    // 3. زر EN / AR في أسفل يمين الشاشة بتناسق مع الساعة
    const float langW = 108.0f * UI_SCALE_1_7X;
    const float langH = 36.0f * UI_SCALE_1_7X;
    const float rightMargin = std::clamp(fw * 0.025f, 14.0f, 28.0f);
    const float bottomMargin = std::clamp(fh * 0.03f, 14.0f, 26.0f);
    langBtnRect_ = {
        fw - langW - rightMargin,
        fh - langH - bottomMargin,
        langW,
        langH
    };

    // 4. زر PANEL وزر SOCIAL بجانب بعضهما في منتصف الجانب الأيمن (مكبران 1.7x)
    const float pillW = std::clamp(fw * 0.145f, 118.0f, 175.0f) * UI_SCALE_1_7X;
    const float pillH = std::clamp(fh * 0.105f, 42.0f, 56.0f) * UI_SCALE_1_7X;
    const float btnGap = 10.0f * UI_SCALE_1_7X;
    const float midY = (fh - pillH) * 0.5f;

    collapsedSocialBtnRect_ = {
        fw - pillW - rightMargin,
        midY,
        pillW,
        pillH
    };
    collapsedPanelBtnRect_ = {
        collapsedSocialBtnRect_.x - pillW - btnGap,
        midY,
        pillW,
        pillH
    };

    // 5. اللوحة المفتوحة تغطي الشاشة بأكملها ليبقى القرص الفلكي واضحاً خلف الشفافية 0.52
    panelRect_ = {0.0f, 0.0f, fw, fh};

    const float pad = 16.0f * UI_SCALE_1_7X;
    const float innerX = pad;
    const float innerW = std::max(220.0f, fw - pad * 2.0f);

    const float topBtnSz = 36.0f * UI_SCALE_1_7X;
    const float topGap = 8.0f * UI_SCALE_1_7X;
    exitCornerRect_ = {fw - topBtnSz - 12.0f * UI_SCALE_1_7X, 12.0f * UI_SCALE_1_7X, topBtnSz, topBtnSz};
    collapseBtnRect_ = {exitCornerRect_.x - topBtnSz - topGap, 12.0f * UI_SCALE_1_7X, topBtnSz, topBtnSz};

    const float tabGap = 8.0f * UI_SCALE_1_7X;
    const float tabsRowW = std::max(180.0f, collapseBtnRect_.x - innerX - 12.0f * UI_SCALE_1_7X);
    const float tabW = std::max(44.0f, (tabsRowW - tabGap * 3.0f) / 4.0f);
    const float tabH = 38.0f * UI_SCALE_1_7X;
    const float tabY = 12.0f * UI_SCALE_1_7X;

    for (int i = 0; i < 4; ++i) {
        tabRects_[i] = {
            innerX + static_cast<float>(i) * (tabW + tabGap),
            tabY,
            tabW,
            tabH
        };
    }

    const float playH = 54.0f * UI_SCALE_1_7X;
    const float playY = fh - playH - 14.0f * UI_SCALE_1_7X;
    startBtnRect_ = {innerX, playY, innerW, playH};

    const float bodyTop = tabY + tabH + 12.0f * UI_SCALE_1_7X;
    const float bodyH = std::max(120.0f, playY - 12.0f * UI_SCALE_1_7X - bodyTop);
    contentBoxRect_ = {innerX, bodyTop, innerW, bodyH};

    const float inputH = 34.0f * UI_SCALE_1_7X;
    const float renameW = std::clamp(innerW * 0.20f, 75.0f, 125.0f) * UI_SCALE_1_7X;
    nameInputRect_ = {innerX + 10.0f, bodyTop + 10.0f, std::max(90.0f, innerW - renameW - tabGap - 20.0f), inputH};
    renameBtnRect_ = {nameInputRect_.x + nameInputRect_.w + tabGap, bodyTop + 10.0f, renameW, inputH};

    const float toolsY = nameInputRect_.y + inputH + 8.0f * UI_SCALE_1_7X;
    const float toolH = 32.0f * UI_SCALE_1_7X;
    const float actBtnW = 48.0f * UI_SCALE_1_7X;
    createWorldRect_ = {nameInputRect_.x, toolsY, actBtnW, toolH};
    deleteWorldRect_ = {createWorldRect_.x + actBtnW + tabGap, toolsY, actBtnW, toolH};

    const float navW = 38.0f * UI_SCALE_1_7X;
    scrollDownRect_ = {nameInputRect_.x + nameInputRect_.w + renameW + tabGap - navW, toolsY, navW, toolH};
    scrollUpRect_   = {scrollDownRect_.x - navW - tabGap, toolsY, navW, toolH};

    const float rowsTop = toolsY + toolH + 10.0f * UI_SCALE_1_7X;
    const float rowsAvailH = std::max(72.0f, (bodyTop + bodyH - 10.0f) - rowsTop);
    const float rowGap = 6.0f * UI_SCALE_1_7X;
    const float rowH = std::max(24.0f, (rowsAvailH - rowGap * 2.0f) / 3.0f);
    const float rowsW = std::max(160.0f, innerW - 20.0f);

    for (int r = 0; r < 3; ++r) {
        worldRowRects_[r] = {
            nameInputRect_.x,
            rowsTop + static_cast<float>(r) * (rowH + rowGap),
            rowsW,
            rowH
        };
    }
}

bool MainMenu::contains(const RectF& r, float px, float py) {
    return (px >= r.x && px <= r.x + r.w && py >= r.y && py <= r.y + r.h);
}

MainMenu::Action MainMenu::evaluatePointClick(float px, float py, int screenW, int screenH) {
    layout(screenW, screenH);

    if (launchActive_) {
        return Action::None;
    }

    if (socialPanel_.isOpen()) {
        socialPanel_.handleClick(px, py, screenW, screenH, lang_);
        return Action::None;
    }

    // زر تبديل اللغة EN / AR في أسفل اليمين (عندما لا تكون PANEL مفتوحة)
    if (!panelExpanded_ && contains(langBtnRect_, px, py)) {
        lang_ = (lang_ == UiLanguage::EN) ? UiLanguage::AR : UiLanguage::EN;
        return Action::None;
    }

    if (!panelExpanded_) {
        if (contains(collapsedSocialBtnRect_, px, py)) {
            stopTextEditing();
            socialPanel_.toggleOpen();
            return Action::None;
        }
        if (contains(collapsedPanelBtnRect_, px, py)) {
            setPanelExpanded(true);
        }
        return Action::None;
    }

    if (contains(collapseBtnRect_, px, py)) {
        setPanelExpanded(false);
        return Action::None;
    }

    if (contains(exitCornerRect_, px, py)) {
        stopTextEditing();
        return Action::ExitGame;
    }

    for (int i = 0; i < 4; ++i) {
        if (contains(tabRects_[i], px, py)) {
            selectTab(static_cast<Tab>(i));
            return Action::None;
        }
    }

    if (activeTab_ == Tab::Worlds) {
        if (contains(nameInputRect_, px, py)) {
            setEditingName(true);
            return Action::None;
        }

        if (contains(renameBtnRect_, px, py)) {
            renameSelectedWorld();
            setEditingName(false);
            return Action::None;
        }

        if (contains(createWorldRect_, px, py)) {
            createNewWorldPreset();
            setEditingName(false);
            return Action::None;
        }

        if (contains(deleteWorldRect_, px, py)) {
            deleteSelectedWorld();
            setEditingName(false);
            return Action::None;
        }

        if (contains(scrollUpRect_, px, py)) {
            scrollWorlds(-1);
            setEditingName(false);
            return Action::None;
        }

        if (contains(scrollDownRect_, px, py)) {
            scrollWorlds(1);
            setEditingName(false);
            return Action::None;
        }

        const int n = static_cast<int>(worlds_.size());
        for (int r = 0; r < 3; ++r) {
            int worldIdx = scrollOffset_ + r;
            if (worldIdx < n && contains(worldRowRects_[r], px, py)) {
                syncSelectedWorld(worldIdx);
                draftWorldName_ = worlds_[worldIdx].name;
                setEditingName(false);
                return Action::None;
            }
        }
    }

    setEditingName(false);

    if (contains(startBtnRect_, px, py)) {
        beginLaunchSequence();
        return Action::None;
    }

    return Action::None;
}

MainMenu::Action MainMenu::handleClick(double px, double py, int screenW, int screenH) {
    return evaluatePointClick(static_cast<float>(px), static_cast<float>(py), screenW, screenH);
}

bool MainMenu::onFingerDown(int64_t fingerId, float normX, float normY, int screenW, int screenH) {
    layout(screenW, screenH);
    const float px = normX * static_cast<float>(screenW_);
    const float py = normY * static_cast<float>(screenH_);
    if (activeFingerId_ == -1) {
        activeFingerId_ = fingerId;
        fingerDownPx_ = px;
        fingerDownPy_ = py;
    }
    return true;
}

bool MainMenu::onFingerUp(int64_t fingerId, float normX, float normY, int screenW, int screenH) {
    layout(screenW, screenH);
    const float px = normX * static_cast<float>(screenW_);
    const float py = normY * static_cast<float>(screenH_);
    if (activeFingerId_ == fingerId) {
        const float dist = std::hypot(px - fingerDownPx_, py - fingerDownPy_);
        activeFingerId_ = -1;
        if (dist <= 28.0f) {
            Action act = evaluatePointClick(px, py, screenW, screenH);
            return act == Action::ExitGame || act == Action::StartGame;
        }
    }
    return false;
}

const uint8_t* MainMenu::glyph5x7(char c) {
    char up = toUpperAscii(c);
    for (const auto& g : FONT_5X7) {
        if (g.ch == up) return g.rows;
    }
    return FONT_5X7[0].rows;
}

float MainMenu::measureText5x7(const std::string& text, float pxSize, float letterSpacingPx) const {
    if (text.empty()) return 0.0f;
    float cell = std::max(2.0f, std::floor(pxSize / 7.0f));
    float adv = cell * 5.0f + std::max(2.0f, cell * 0.5f + letterSpacingPx);
    return static_cast<float>(text.size()) * adv - letterSpacingPx;
}

void MainMenu::drawText5x7(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const std::string& text,
    float x,
    float y,
    float pxSize,
    const glm::vec4& color,
    float maxWidth,
    float letterSpacingPx
) const {
    if (text.empty()) return;
    float cell = std::max(2.0f, std::floor(pxSize / 7.0f));
    float adv = cell * 5.0f + std::max(2.0f, cell * 0.5f + letterSpacingPx);
    const glm::vec4 shadowCol(0.03f, 0.04f, 0.09f, color.a * 0.75f);

    float cursorX = x;
    for (char c : text) {
        if (maxWidth > 0.0f && (cursorX + cell * 5.0f) > (x + maxWidth)) {
            break;
        }
        const uint8_t* rows = glyph5x7(c);
        for (int r = 0; r < 7; ++r) {
            uint8_t bits = rows[r];
            for (int col = 0; col < 5; ++col) {
                if ((bits & (0x80u >> col)) != 0) {
                    float px = cursorX + static_cast<float>(col) * cell;
                    float py = y + static_cast<float>(r) * cell;
                    drawQuad(uiShader, screenW, screenH, px + 1.5f, py + 1.5f, cell, cell, shadowCol);
                    drawQuad(uiShader, screenW, screenH, px, py, cell, cell, color);
                }
            }
        }
        cursorX += adv;
    }
}

void MainMenu::drawCenteredText5x7(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const std::string& text,
    const RectF& box,
    float pxSize,
    const glm::vec4& color
) const {
    float cell = std::max(2.0f, std::floor(pxSize / 7.0f));
    float textH = cell * 7.0f;
    float textW = measureText5x7(text, pxSize, 1.0f);
    float tx = box.x + std::max(6.0f, (box.w - textW) * 0.5f);
    float ty = box.y + (box.h - textH) * 0.5f;
    drawText5x7(uiShader, screenW, screenH, text, tx, ty, pxSize, color, box.w - 10.0f, 1.0f);
}

void MainMenu::rebuildWatchTexture(Tab tab) const {
    const int w = WATCH_TEX_SIZE;
    const int h = WATCH_TEX_SIZE;
    std::vector<uint8_t> rgba(static_cast<size_t>(w * h * 4), 0);

    const DialPalette pal = paletteForTab(tab);
    const float cx = w * 0.5f;
    const float cy = h * 0.5f;
    const float caseR = w * 0.485f;
    const float bezelOuterR = caseR * 0.96f;
    const float bezelInnerR = caseR * 0.70f;

    const glm::vec3 inkOutline(0.07f, 0.05f, 0.14f);
    const glm::vec3 goldHi(1.00f, 0.96f, 0.68f);
    const glm::vec3 goldBright(1.00f, 0.80f, 0.30f);
    const glm::vec3 goldMid(0.86f, 0.60f, 0.16f);
    const glm::vec3 bronzeDk(0.42f, 0.24f, 0.07f);

    struct CrescentItem { float x, y, r, ang; };
    CrescentItem crescents[8];
    const float cresRingR = (bezelInnerR + bezelOuterR) * 0.5f;
    const float cresR = std::max(5.0f, (bezelOuterR - bezelInnerR) * 0.39f);
    for (int i = 0; i < 8; ++i) {
        float a = glm::radians(static_cast<float>(i) * 45.0f);
        crescents[i] = {
            cx + std::cos(a) * cresRingR,
            cy + std::sin(a) * cresRingR,
            cresR,
            a
        };
    }

    for (int y = 0; y < h; ++y) {
        float py = static_cast<float>(y) + 0.5f;
        float dy = py - cy;
        for (int x = 0; x < w; ++x) {
            float px = static_cast<float>(x) + 0.5f;
            float dx = px - cx;
            float r = std::hypot(dx, dy);
            size_t idx = static_cast<size_t>((y * w + x) * 4);

            if (r > caseR + 1.2f) {
                rgba[idx + 0] = 0;
                rgba[idx + 1] = 0;
                rgba[idx + 2] = 0;
                rgba[idx + 3] = 0;
                continue;
            }

            if (r >= caseR - 1.2f) {
                rgba[idx + 0] = static_cast<uint8_t>(inkOutline.r * 255.0f);
                rgba[idx + 1] = static_cast<uint8_t>(inkOutline.g * 255.0f);
                rgba[idx + 2] = static_cast<uint8_t>(inkOutline.b * 255.0f);
                rgba[idx + 3] = 255;
                continue;
            }

            float ang = std::atan2(dy, dx);
            glm::vec3 rgb(0.0f);

            if (r >= bezelInnerR) {
                float span = std::max(1.0f, bezelOuterR - bezelInnerR);
                float normR = std::clamp((r - bezelInnerR) / span, 0.0f, 1.0f);
                float polish = 0.5f + 0.5f * std::cos((normR - 0.36f) * PI_F * 2.2f);
                float sheen = 0.5f + 0.5f * std::cos(ang - 0.55f);

                rgb = lerpRgb(bronzeDk, goldMid, 0.35f + 0.65f * sheen);
                rgb = lerpRgb(rgb, goldBright, polish * 0.78f);

                float scroll = 0.55f * std::sin(ang * 24.0f + normR * 5.0f) +
                               0.45f * std::cos(ang * 12.0f - normR * 7.0f);
                if (normR > 0.16f && normR < 0.84f && scroll > 0.25f) {
                    rgb = lerpRgb(rgb, pal.ornament, 0.85f);
                }

                if (std::abs(r - bezelOuterR) < 1.1f || std::abs(r - bezelInnerR) < 1.1f) {
                    rgb = inkOutline;
                } else if (std::abs(r - (bezelOuterR - 1.8f)) < 1.0f || std::abs(r - (bezelInnerR + 1.8f)) < 1.0f) {
                    rgb = goldHi;
                }

                for (int k = 0; k < 8; ++k) {
                    const CrescentItem& c = crescents[k];
                    float dOut = std::hypot(px - c.x, py - c.y);
                    if (dOut <= c.r) {
                        if (dOut >= c.r - 1.0f) {
                            rgb = inkOutline;
                        } else {
                            float cutX = c.x + std::cos(c.ang) * (c.r * 0.42f);
                            float cutY = c.y + std::sin(c.ang) * (c.r * 0.42f);
                            float dCut = std::hypot(px - cutX, py - cutY);
                            rgb = (dCut >= c.r * 0.84f) ? goldHi : goldMid;

                            float stX = c.x + std::cos(c.ang) * (c.r * 0.50f);
                            float stY = c.y + std::sin(c.ang) * (c.r * 0.50f);
                            float starR = std::max(2.6f, c.r * 0.39f);
                            if (pointInOctagram(px, py, stX, stY, starR, c.ang)) {
                                float stDist = std::hypot(px - stX, py - stY) / starR;
                                rgb = lerpRgb(glm::vec3(1.00f, 0.72f, 0.76f), glm::vec3(0.95f, 0.12f, 0.26f), stDist);
                            }
                        }
                    }
                }
            } else {
                float rt = std::clamp(r / std::max(1.0f, bezelInnerR), 0.0f, 1.0f);
                float swirl = 0.5f + 0.5f * std::sin(ang * 3.0f + rt * 5.0f);
                if (rt < 0.50f) {
                    rgb = lerpRgb(pal.center, pal.mid, rt / 0.50f);
                } else {
                    rgb = lerpRgb(pal.mid, pal.deep, (rt - 0.50f) / 0.50f);
                }
                rgb = lerpRgb(rgb, pal.ring, swirl * 0.28f);

                if (std::abs(r - bezelInnerR * 0.76f) < 0.9f || std::abs(r - bezelInnerR * 0.46f) < 0.85f) {
                    rgb = lerpRgb(rgb, goldBright, 0.75f);
                }
            }

            rgba[idx + 0] = static_cast<uint8_t>(std::clamp(rgb.r * 255.0f, 0.0f, 255.0f));
            rgba[idx + 1] = static_cast<uint8_t>(std::clamp(rgb.g * 255.0f, 0.0f, 255.0f));
            rgba[idx + 2] = static_cast<uint8_t>(std::clamp(rgb.b * 255.0f, 0.0f, 255.0f));
            rgba[idx + 3] = 255;
        }
    }

    if (watchTex_ == 0) {
        glGenTextures(1, &watchTex_);
    }
    glBindTexture(GL_TEXTURE_2D, watchTex_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glBindTexture(GL_TEXTURE_2D, 0);

    rebuildSubdialTexture(tab);
    cachedTexTab_ = tab;
    texDirty_ = false;
}

void MainMenu::rebuildSubdialTexture(Tab tab) const {
    const int w = SUBDIAL_TEX_SIZE;
    const int h = SUBDIAL_TEX_SIZE;
    std::vector<uint8_t> rgba(static_cast<size_t>(w * h * 4), 0);

    const DialPalette pal = paletteForTab(tab);
    const float cx = w * 0.5f;
    const float cy = h * 0.5f;
    const float bezelR = w * 0.47f;
    const float subR = bezelR * 0.86f;

    const glm::vec3 inkOutline(0.07f, 0.05f, 0.14f);
    const glm::vec3 goldHi(1.00f, 0.94f, 0.62f);
    const glm::vec3 bronzeDk(0.42f, 0.24f, 0.07f);

    for (int y = 0; y < h; ++y) {
        float py = static_cast<float>(y) + 0.5f;
        float dy = py - cy;
        for (int x = 0; x < w; ++x) {
            float px = static_cast<float>(x) + 0.5f;
            float dx = px - cx;
            float r = std::hypot(dx, dy);
            size_t idx = static_cast<size_t>((y * w + x) * 4);

            if (r > bezelR + 1.0f) {
                rgba[idx + 0] = 0;
                rgba[idx + 1] = 0;
                rgba[idx + 2] = 0;
                rgba[idx + 3] = 0;
                continue;
            }

            float ang = std::atan2(dy, dx);
            glm::vec3 rgb(0.0f);

            if (r >= bezelR - 1.1f) {
                rgb = inkOutline;
            } else if (r >= subR) {
                float rim = 0.5f + 0.5f * std::cos(ang - 0.65f);
                rgb = lerpRgb(bronzeDk, goldHi, rim);
            } else {
                float rt = std::clamp(r / std::max(1.0f, subR), 0.0f, 1.0f);
                if (rt < 0.45f) {
                    rgb = lerpRgb(pal.center, pal.mid, rt / 0.45f);
                } else {
                    rgb = lerpRgb(pal.mid, pal.deep, (rt - 0.45f) / 0.55f);
                }
                if (std::abs(r - subR * 0.80f) < 0.85f || std::abs(r - subR * 0.52f) < 0.80f) {
                    rgb = lerpRgb(rgb, pal.ring, 0.80f);
                }
            }

            for (int k = 0; k < 12; ++k) {
                float tickAng = static_cast<float>(k) * (PI_F / 6.0f);
                float tx = cx + std::cos(tickAng) * (subR * 0.84f);
                float ty = cy + std::sin(tickAng) * (subR * 0.84f);
                float dTick = std::hypot(px - tx, py - ty);
                float tickRad = (k % 3 == 0) ? 1.7f : 1.1f;
                if (dTick <= tickRad) {
                    rgb = (k % 3 == 0) ? goldHi : pal.ring;
                }
            }

            rgba[idx + 0] = static_cast<uint8_t>(std::clamp(rgb.r * 255.0f, 0.0f, 255.0f));
            rgba[idx + 1] = static_cast<uint8_t>(std::clamp(rgb.g * 255.0f, 0.0f, 255.0f));
            rgba[idx + 2] = static_cast<uint8_t>(std::clamp(rgb.b * 255.0f, 0.0f, 255.0f));
            rgba[idx + 3] = 255;
        }
    }

    if (subdialTex_ == 0) {
        glGenTextures(1, &subdialTex_);
    }
    glBindTexture(GL_TEXTURE_2D, subdialTex_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glBindTexture(GL_TEXTURE_2D, 0);
}

void MainMenu::drawQuad(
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

void MainMenu::drawTexturedQuad(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    GLuint texId,
    float x,
    float y,
    float w,
    float h,
    const glm::vec4& tint
) const {
    if (quadVao_ == 0 || texId == 0 || w <= 0.0f || h <= 0.0f) return;

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texId);

    uiShader.setVec2("uScreenSize", static_cast<float>(screenW), static_cast<float>(screenH));
    uiShader.setVec4("uPosSize", x, y, w, h);
    uiShader.setVec4("uUVRect", 0.0f, 0.0f, 1.0f, 1.0f);
    uiShader.setVec4("uColor", tint.r, tint.g, tint.b, tint.a);
    uiShader.setInt("uAtlas", 0);
    uiShader.setInt("uUseTexture", 1);

    glBindVertexArray(quadVao_);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void MainMenu::drawFrameBox(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const RectF& r,
    const glm::vec4& fillCol,
    const glm::vec4& borderCol,
    const glm::vec4& outlineCol,
    float borderPx
) const {
    if (r.w <= 2.0f || r.h <= 2.0f) return;
    if (outlineCol.a > 0.005f) {
        drawQuad(uiShader, screenW, screenH, r.x - 1.5f, r.y - 1.5f, r.w + 3.0f, r.h + 3.0f, outlineCol);
    }
    drawQuad(uiShader, screenW, screenH, r.x, r.y, r.w, r.h, fillCol);
    drawQuad(uiShader, screenW, screenH, r.x, r.y, r.w, borderPx, borderCol);
    drawQuad(uiShader, screenW, screenH, r.x, r.y + r.h - borderPx, r.w, borderPx, borderCol);
    drawQuad(uiShader, screenW, screenH, r.x, r.y, borderPx, r.h, borderCol);
    drawQuad(uiShader, screenW, screenH, r.x + r.w - borderPx, r.y, borderPx, r.h, borderCol);
}

void MainMenu::drawRotatedNeedle(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    float cx,
    float cy,
    float angleRad,
    float length,
    float tailLen,
    float halfThick,
    const glm::vec4& col
) const {
    const int steps = std::max(10, static_cast<int>((length + tailLen) / 3.0f));
    const float ux = std::cos(angleRad);
    const float uy = std::sin(angleRad);
    const float nx = -uy;
    const float ny = ux;
    const glm::vec4 outline(0.08f, 0.05f, 0.16f, col.a);

    for (int i = 0; i <= steps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(steps);
        float along = lerpF(-tailLen, length, t);
        float taper = (along >= 0.0f) ? lerpF(1.0f, 0.25f, along / std::max(1.0f, length)) : 0.85f;
        float w = std::max(2.0f, halfThick * 2.0f * taper);
        float px = cx + ux * along - nx * (w * 0.5f);
        float py = cy + uy * along - ny * (w * 0.5f);
        drawQuad(uiShader, screenW, screenH, px - 1.0f, py - 1.0f, w + 2.0f, w + 2.0f, outline);
        drawQuad(uiShader, screenW, screenH, px, py, w, w, col);
    }
}

void MainMenu::drawMinecraftArrow(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    float cx,
    float cy,
    float angleRad,
    float radius,
    const glm::vec4& fillCol,
    const glm::vec4& outlineCol
) const {
    const float ux = std::cos(angleRad);
    const float uy = std::sin(angleRad);
    const float nx = -uy;
    const float ny = ux;

    const float tipAlong = radius * 0.80f;
    const float headLen = std::max(8.0f, radius * 0.34f);
    const float headBase = std::max(0.0f, tipAlong - headLen);
    const float headHalfW = std::max(4.5f, radius * 0.20f);
    const float shaftHalfW = std::max(1.4f, radius * 0.055f);
    const float tailBack = -radius * 0.36f;
    const float fletchBack = -radius * 0.44f;
    const float fletchFront = -radius * 0.14f;
    const float fletchW = std::max(3.6f, headHalfW * 0.75f);

    auto emitPx = [&](float along, float perp, float sz, const glm::vec4& c) {
        float px = cx + ux * along + nx * perp - sz * 0.5f;
        float py = cy + uy * along + ny * perp - sz * 0.5f;
        drawQuad(uiShader, screenW, screenH, px, py, sz, sz, c);
    };

    for (int pass = 0; pass < 2; ++pass) {
        const glm::vec4& c = (pass == 0) ? outlineCol : fillCol;
        const float extra = (pass == 0) ? 1.8f : 0.0f;

        int shaftSteps = 14;
        for (int s = 0; s <= shaftSteps; ++s) {
            float a = lerpF(tailBack, headBase, static_cast<float>(s) / shaftSteps);
            emitPx(a, 0.0f, shaftHalfW * 2.0f + extra, c);
        }

        int headSteps = 9;
        for (int s = 0; s <= headSteps; ++s) {
            float frac = static_cast<float>(s) / headSteps;
            float a = lerpF(headBase, tipAlong, frac);
            float hw = (1.0f - frac) * headHalfW;
            int wSteps = std::max(1, static_cast<int>(hw * 1.6f));
            for (int k = -wSteps; k <= wSteps; ++k) {
                float p = (static_cast<float>(k) / std::max(1, wSteps)) * hw;
                emitPx(a, p, 2.4f + extra * 0.5f, c);
            }
        }

        for (int side = -1; side <= 1; side += 2) {
            for (int f = 0; f <= 5; ++f) {
                float t = static_cast<float>(f) / 5.0f;
                float a = lerpF(fletchBack, fletchFront, t);
                float p = static_cast<float>(side) * lerpF(fletchW, shaftHalfW, t * 0.75f);
                emitPx(a, p, 2.4f + extra * 0.5f, c);
            }
        }
    }
}

void MainMenu::drawSeedBars(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const RectF& card,
    unsigned int seed,
    bool selected
) const {
    const int cols = 5;
    const float padX = 8.0f;
    const float padY = std::max(4.0f, card.h * 0.20f);
    const float availW = std::max(24.0f, card.w * 0.14f * UI_SCALE_1_7X);
    const float availH = std::max(8.0f, card.h - padY * 2.0f);
    const float stepW = availW / static_cast<float>(cols);
    const float barW = std::max(3.5f, stepW * 0.62f);

    const glm::vec4 c1 = selected ? glm::vec4(0.35f, 0.96f, 0.64f, 1.00f) : glm::vec4(0.84f, 0.64f, 1.00f, 0.95f);
    const glm::vec4 c2 = selected ? glm::vec4(1.00f, 0.86f, 0.36f, 1.00f) : glm::vec4(0.42f, 0.88f, 1.00f, 0.92f);

    for (int i = 0; i < cols; ++i) {
        unsigned int bits = (seed >> (i * 3)) & 0x7u;
        float ratio = 0.25f + (static_cast<float>(bits) / 7.0f) * 0.75f;
        float bh = std::max(4.0f, availH * ratio);
        float bx = card.x + padX + static_cast<float>(i) * stepW;
        float by = card.y + card.h - padY - bh;
        drawQuad(uiShader, screenW, screenH, bx, by, barW, bh, (i % 2 == 0) ? c1 : c2);
    }
}

void MainMenu::drawTabSymbol(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const RectF& rect,
    Tab tab,
    bool active
) const {
    const glm::vec4 col = active
        ? glm::vec4(1.00f, 0.92f, 0.52f, 1.00f)
        : glm::vec4(0.84f, 0.90f, 0.99f, 0.95f);

    const bool isAr = (lang_ == UiLanguage::AR);
    std::string label;
    if (tab == Tab::Info) label = isAr ? "معلومات" : "INFO";
    else if (tab == Tab::Updates) label = isAr ? "تحديثات" : "UPDATES";
    else if (tab == Tab::Help) label = isAr ? "مساعدة" : "HELP";
    else label = isAr ? "العوالم" : "WORLDS";

    drawCenteredButtonLabel(font_, uiShader, screenW, screenH, label,
                            rect.x, rect.y, rect.w, rect.h, col);
}

void MainMenu::drawPlayIcon(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const RectF& btn,
    const glm::vec4& col
) const {
    const float h = btn.h * 0.44f;
    const float w = std::min(btn.w * 0.14f, h * 0.92f);
    const float startX = btn.x + btn.w * 0.25f;
    const float cy = btn.y + btn.h * 0.5f;

    const int steps = 12;
    const float sliceW = w / static_cast<float>(steps);
    for (int s = 0; s < steps; ++s) {
        float t = 1.0f - static_cast<float>(s) / static_cast<float>(steps);
        float sh = std::max(2.0f, h * t);
        float sx = startX + static_cast<float>(s) * sliceW;
        drawQuad(uiShader, screenW, screenH, sx, cy - sh * 0.5f, std::ceil(sliceW), sh, col);
    }
}

void MainMenu::drawExitDoorIcon(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const RectF& btn,
    const glm::vec4& col
) const {
    const float sz = std::min(btn.w, btn.h) * 0.46f;
    const float cx = btn.x + btn.w * 0.5f;
    const float cy = btn.y + btn.h * 0.5f;
    const float thick = std::max(3.2f, sz * 0.22f);

    drawQuad(uiShader, screenW, screenH, cx - sz * 0.55f, cy - sz * 0.55f, sz * 0.60f, thick, col);
    drawQuad(uiShader, screenW, screenH, cx - sz * 0.55f, cy + sz * 0.55f - thick, sz * 0.60f, thick, col);
    drawQuad(uiShader, screenW, screenH, cx - sz * 0.55f, cy - sz * 0.55f, thick, sz * 1.1f, col);
    drawQuad(uiShader, screenW, screenH, cx - sz * 0.10f, cy - thick * 0.5f, sz * 0.65f, thick, col);
    drawQuad(uiShader, screenW, screenH, cx + sz * 0.32f, cy - thick * 1.4f, thick, thick * 3.8f, col);
}

void MainMenu::drawPlusIcon(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const RectF& btn,
    const glm::vec4& col
) const {
    const float sz = std::min(btn.w, btn.h) * 0.44f;
    const float cx = btn.x + btn.w * 0.5f;
    const float cy = btn.y + btn.h * 0.5f;
    const float thick = std::max(3.5f, sz * 0.26f);

    drawQuad(uiShader, screenW, screenH, cx - sz * 0.5f, cy - thick * 0.5f, sz, thick, col);
    drawQuad(uiShader, screenW, screenH, cx - thick * 0.5f, cy - sz * 0.5f, thick, sz, col);
}

void MainMenu::drawTrashIcon(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const RectF& btn,
    const glm::vec4& col
) const {
    const float sz = std::min(btn.w, btn.h) * 0.44f;
    const float cx = btn.x + btn.w * 0.5f;
    const float cy = btn.y + btn.h * 0.5f;
    const float thick = 3.2f;

    drawQuad(uiShader, screenW, screenH, cx - sz * 0.5f, cy - sz * 0.35f, sz, thick, col);
    drawQuad(uiShader, screenW, screenH, cx - sz * 0.35f, cy - sz * 0.35f, thick, sz * 0.85f, col);
    drawQuad(uiShader, screenW, screenH, cx + sz * 0.35f - thick, cy - sz * 0.35f, thick, sz * 0.85f, col);
    drawQuad(uiShader, screenW, screenH, cx - sz * 0.35f, cy + sz * 0.50f - thick, sz * 0.70f, thick, col);
}

void MainMenu::drawChevronIcon(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const RectF& btn,
    bool up,
    const glm::vec4& col
) const {
    const float cx = btn.x + btn.w * 0.5f;
    const float cy = btn.y + btn.h * 0.5f;
    const float dir = up ? -1.0f : 1.0f;

    for (int s = 0; s < 5; ++s) {
        float frac = static_cast<float>(s) / 4.0f;
        float py = cy + dir * (frac - 0.5f) * 13.0f;
        float span = (1.0f - frac) * 11.0f;
        drawQuad(uiShader, screenW, screenH, cx - span - 2.0f, py - 2.0f, 4.5f, 4.5f, col);
        drawQuad(uiShader, screenW, screenH, cx + span - 2.0f, py - 2.0f, 4.5f, 4.5f, col);
    }
}

void MainMenu::drawStarPortalBadge(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    float cx,
    float cy,
    float size,
    const glm::vec4& starCol,
    const glm::vec4& ringCol
) const {
    const float r = size * 0.5f;
    const float arm = std::max(4.0f, size * 0.16f);
    const float core = std::max(5.5f, size * 0.34f);
    drawQuad(uiShader, screenW, screenH, cx - r, cy - r, size, size, ringCol);
    drawQuad(uiShader, screenW, screenH, cx - r + 3.0f, cy - r + 3.0f, size - 6.0f, size - 6.0f, glm::vec4(0.14f, 0.10f, 0.28f, 0.85f));
    drawQuad(uiShader, screenW, screenH, cx - arm * 0.5f, cy - r + 4.0f, arm, size - 8.0f, starCol);
    drawQuad(uiShader, screenW, screenH, cx - r + 4.0f, cy - arm * 0.5f, size - 8.0f, arm, starCol);
    drawQuad(uiShader, screenW, screenH, cx - core * 0.5f, cy - core * 0.5f, core, core, glm::vec4(1.00f, 0.96f, 0.72f, 1.00f));
}

void MainMenu::renderLanguageToggle(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    float mx,
    float my
) const {
    if (panelExpanded_) return;

    const bool hov = contains(langBtnRect_, mx, my);
    const float pulse = 0.5f + 0.5f * std::sin(elapsedSec_ * 3.2f);
    drawFrameBox(
        uiShader,
        screenW,
        screenH,
        langBtnRect_,
        hov ? glm::vec4(0.26f, 0.17f, 0.08f, 0.88f) : glm::vec4(0.13f, 0.10f, 0.22f, 0.82f),
        glm::vec4(1.00f, 0.82f, 0.32f, 0.88f + 0.12f * pulse),
        glm::vec4(0.0f, 0.0f, 0.0f, 0.0f),
        3.0f
    );
    const std::string txt = (lang_ == UiLanguage::AR) ? "EN / AR" : "AR / EN";
    drawCenteredButtonLabel(font_, uiShader, screenW, screenH, txt,
                            langBtnRect_.x, langBtnRect_.y, langBtnRect_.w, langBtnRect_.h,
                            glm::vec4(1.00f, 0.93f, 0.58f, 1.00f));
}

void MainMenu::renderCollapsedPanelButton(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    float mx,
    float my
) const {
    const bool hovPanel = contains(collapsedPanelBtnRect_, mx, my);
    const bool hovSocial = contains(collapsedSocialBtnRect_, mx, my);
    const float pulse = 0.5f + 0.5f * std::sin(elapsedSec_ * 4.0f);

    drawFrameBox(
        uiShader,
        screenW,
        screenH,
        collapsedPanelBtnRect_,
        hovPanel ? glm::vec4(0.22f, 0.15f, 0.44f, 0.90f) : glm::vec4(0.11f, 0.14f, 0.30f, 0.85f),
        glm::vec4(1.00f, 0.84f, 0.38f, 0.85f + 0.15f * pulse),
        glm::vec4(0.0f, 0.0f, 0.0f, 0.0f),
        3.0f
    );

    const float badgeSz = std::min(44.0f, collapsedPanelBtnRect_.h * 0.56f);
    drawStarPortalBadge(
        uiShader,
        screenW,
        screenH,
        collapsedPanelBtnRect_.x + 14.0f + badgeSz * 0.5f,
        collapsedPanelBtnRect_.y + collapsedPanelBtnRect_.h * 0.5f,
        badgeSz,
        glm::vec4(1.00f, 0.88f, 0.42f, 1.00f),
        glm::vec4(0.56f, 0.84f, 1.00f, 0.95f)
    );

    const std::string panelLabel = (lang_ == UiLanguage::AR) ? "لوحة" : "PANEL";
    const float panelTextX = collapsedPanelBtnRect_.x + 20.0f + badgeSz;
    const float panelTextW = std::max(10.0f, collapsedPanelBtnRect_.w - (26.0f + badgeSz));
    drawCenteredButtonLabel(font_, uiShader, screenW, screenH, panelLabel,
                            panelTextX, collapsedPanelBtnRect_.y, panelTextW, collapsedPanelBtnRect_.h,
                            glm::vec4(1.00f, 0.96f, 0.78f, 1.00f));

    drawFrameBox(
        uiShader,
        screenW,
        screenH,
        collapsedSocialBtnRect_,
        hovSocial ? glm::vec4(0.28f, 0.16f, 0.50f, 0.90f) : glm::vec4(0.15f, 0.11f, 0.32f, 0.85f),
        glm::vec4(0.88f, 0.62f, 1.00f, 0.85f + 0.15f * pulse),
        glm::vec4(0.0f, 0.0f, 0.0f, 0.0f),
        3.0f
    );

    const std::string socialLabel = (lang_ == UiLanguage::AR) ? "تواصل" : "SOCIAL";
    drawCenteredButtonLabel(font_, uiShader, screenW, screenH, socialLabel,
                            collapsedSocialBtnRect_.x, collapsedSocialBtnRect_.y,
                            collapsedSocialBtnRect_.w, collapsedSocialBtnRect_.h,
                            glm::vec4(1.00f, 0.94f, 1.00f, 1.00f));
}

void MainMenu::renderExpandedPanel(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    float mx,
    float my
) const {
    const float t = smoothstep01(panelExpandAnim_);
    if (t <= 0.01f) return;

    const float targetCx = panelRect_.x + panelRect_.w * 0.5f;
    const float targetCy = panelRect_.y + panelRect_.h * 0.5f;
    const float startCx = collapsedPanelBtnRect_.x + collapsedPanelBtnRect_.w * 0.5f;
    const float startCy = collapsedPanelBtnRect_.y + collapsedPanelBtnRect_.h * 0.5f;

    const float curW = lerpF(collapsedPanelBtnRect_.w, panelRect_.w, t);
    const float curH = lerpF(collapsedPanelBtnRect_.h, panelRect_.h, t);
    const float curX = lerpF(startCx, targetCx, t) - curW * 0.5f;
    const float curY = lerpF(startCy, targetCy, t) - curH * 0.5f;

    const RectF animRect{curX, curY, curW, curH};
    const glm::vec4 silverBorder(0.76f, 0.84f, 0.96f, 0.85f * t);
    // خلفية شبه شفافة alpha = 0.52 بدون خلفية سوداء معتمة تحتها لتظهر الساعة والأهلة بوضوح
    const glm::vec4 panelFill(0.08f, 0.14f, 0.24f, 0.52f * t);
    const glm::vec4 noOutline(0.0f, 0.0f, 0.0f, 0.0f);

    drawFrameBox(uiShader, screenW, screenH, animRect, panelFill, silverBorder, noOutline, 2.5f);

    if (t < 0.72f) return;

    for (int i = 0; i < 4; ++i) {
        bool isAct = (static_cast<int>(activeTab_) == i);
        bool isHov = contains(tabRects_[i], mx, my);
        drawFrameBox(
            uiShader,
            screenW,
            screenH,
            tabRects_[i],
            isAct ? glm::vec4(0.24f, 0.16f, 0.46f, 0.72f) : (isHov ? glm::vec4(0.16f, 0.22f, 0.38f, 0.65f) : glm::vec4(0.10f, 0.14f, 0.28f, 0.58f)),
            isAct ? glm::vec4(1.00f, 0.86f, 0.42f, 0.95f) : silverBorder,
            noOutline,
            isAct ? 3.0f : 2.0f
        );
        drawTabSymbol(uiShader, screenW, screenH, tabRects_[i], static_cast<Tab>(i), isAct);
    }

    bool colHov = contains(collapseBtnRect_, mx, my);
    drawFrameBox(
        uiShader,
        screenW,
        screenH,
        collapseBtnRect_,
        colHov ? glm::vec4(0.22f, 0.28f, 0.46f, 0.75f) : glm::vec4(0.10f, 0.14f, 0.28f, 0.62f),
        glm::vec4(1.00f, 0.86f, 0.42f, 0.90f),
        noOutline,
        2.5f
    );
    drawCenteredText5x7(uiShader, screenW, screenH, "-", collapseBtnRect_, 16.0f * UI_SCALE_1_7X, glm::vec4(1.00f, 0.94f, 0.72f, 1.00f));

    bool exitHov = contains(exitCornerRect_, mx, my);
    drawFrameBox(
        uiShader,
        screenW,
        screenH,
        exitCornerRect_,
        exitHov ? glm::vec4(0.72f, 0.18f, 0.26f, 0.78f) : glm::vec4(0.22f, 0.10f, 0.18f, 0.65f),
        exitHov ? glm::vec4(1.00f, 0.62f, 0.66f, 0.95f) : glm::vec4(0.96f, 0.56f, 0.60f, 0.88f),
        noOutline,
        2.5f
    );
    drawExitDoorIcon(uiShader, screenW, screenH, exitCornerRect_, glm::vec4(1.00f, 0.96f, 0.96f, 1.00f));

    renderActiveTabContent(uiShader, screenW, screenH, mx, my);

    bool startHov = contains(startBtnRect_, mx, my);
    drawFrameBox(
        uiShader,
        screenW,
        screenH,
        startBtnRect_,
        startHov ? glm::vec4(0.22f, 0.68f, 0.42f, 0.78f) : glm::vec4(0.14f, 0.50f, 0.30f, 0.68f),
        glm::vec4(0.66f, 1.00f, 0.78f, 0.95f),
        noOutline,
        3.0f
    );
    drawPlayIcon(uiShader, screenW, screenH, startBtnRect_, glm::vec4(1.00f, 1.00f, 0.96f, 1.00f));

    const std::string playStr = (lang_ == UiLanguage::AR) ? "ابدا اللعب" : "PLAY";
    drawCenteredButtonLabel(font_, uiShader, screenW, screenH, playStr,
                            startBtnRect_.x, startBtnRect_.y, startBtnRect_.w, startBtnRect_.h,
                            glm::vec4(1.00f, 1.00f, 0.96f, 1.00f));
}

void MainMenu::renderActiveTabContent(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    float mx,
    float my
) const {
    const glm::vec4 cardFill(0.08f, 0.14f, 0.24f, 0.52f);
    const glm::vec4 cardBorder(0.66f, 0.84f, 1.00f, 0.85f);
    const glm::vec4 noOutline(0.0f, 0.0f, 0.0f, 0.0f);

    const glm::vec4 titleGold(1.00f, 0.90f, 0.46f, 1.00f);
    const glm::vec4 brightText(1.00f, 1.00f, 1.00f, 1.00f);
    const glm::vec4 mainText(0.90f, 0.95f, 1.00f, 0.98f);
    const glm::vec4 accentAqua(0.45f, 0.96f, 0.90f, 1.00f);

    drawFrameBox(uiShader, screenW, screenH, contentBoxRect_, cardFill, cardBorder, noOutline, 2.5f);

    const bool isAr = (lang_ == UiLanguage::AR);
    const float bx = contentBoxRect_.x + 18.0f;
    const float by = contentBoxRect_.y + 16.0f;
    const float titleScale = 2.5f * UI_SCALE_1_7X * 0.65f;
    const float bodyScale = 2.1f * UI_SCALE_1_7X * 0.65f;
    const float titleStep = font_.lineHeight(titleScale) + 10.0f;
    const float bodyStep = font_.lineHeight(bodyScale) + 8.0f;

    if (activeTab_ == Tab::Info) {
        float y = by;
        font_.drawText(uiShader, screenW, screenH, isAr ? "عالم اوكلوك المكعب" : "OCLOCK'S BLOCK", bx, y, titleScale, titleGold);
        y += titleStep;
        font_.drawText(uiShader, screenW, screenH, isAr ? "النسخة: V0.1.1-ALPHA" : "VER: V0.1.1-ALPHA", bx, y, bodyScale, brightText);
        y += bodyStep;
        font_.drawText(uiShader, screenW, screenH, "CPP17 / GLES 3.0", bx, y, bodyScale, accentAqua);
        y += bodyStep;
        font_.drawText(uiShader, screenW, screenH, isAr ? "محرك عوالم بكسلي" : "PIXEL VOXEL WORLD", bx, y, bodyScale, mainText);
        y += bodyStep;
        font_.drawText(uiShader, screenW, screenH, isAr ? "محرك الشمس والسماء" : "SUN & SKY ENGINE", bx, y, bodyScale, mainText);
    } else if (activeTab_ == Tab::Updates) {
        float y = by;
        font_.drawText(uiShader, screenW, screenH, isAr ? "جديد V0.1.1-ALPHA" : "V0.1.1-ALPHA NEW", bx, y, titleScale, titleGold);
        y += titleStep;
        font_.drawText(uiShader, screenW, screenH, isAr ? "- ساعة فلكية وخط عربي" : "- PIXEL WATCH & ARABIC FONT", bx, y, bodyScale, brightText);
        y += bodyStep;
        font_.drawText(uiShader, screenW, screenH, isAr ? "- عوالم متعددة وبذور" : "- CUSTOM SEEDS & SOCIAL", bx, y, bodyScale, accentAqua);
        y += titleStep;
        font_.drawText(uiShader, screenW, screenH, isAr ? "اساس V0.1.0-ALPHA" : "V0.1.0-ALPHA CORE", bx, y, titleScale, titleGold);
        y += titleStep;
        font_.drawText(uiShader, screenW, screenH, isAr ? "- تحسين الرؤية والحقيبة" : "- CULLING & BAG", bx, y, bodyScale, mainText);
    } else if (activeTab_ == Tab::Help) {
        float y = by;
        font_.drawText(uiShader, screenW, screenH, isAr ? "دليل التحكم" : "CONTROLS GUIDE", bx, y, titleScale, titleGold);
        y += titleStep;
        font_.drawText(uiShader, screenW, screenH, isAr ? "WASD + SPACE: حركة وقفز" : "WASD + SPACE: MOVE", bx, y, bodyScale, brightText);
        y += bodyStep;
        font_.drawText(uiShader, screenW, screenH, isAr ? "كسر وبناء باللمس او الفارة" : "LMB / RMB: DIG/PUT", bx, y, bodyScale, accentAqua);
        y += bodyStep;
        font_.drawText(uiShader, screenW, screenH, "1-9 E F1 ESC: KEYS", bx, y, bodyScale, mainText);
        y += bodyStep;
        font_.drawText(uiShader, screenW, screenH, isAr ? "اللمس: سحب وتحكم HUD" : "TOUCH: DRAG & HUD", bx, y, bodyScale, brightText);
    } else {
        bool inputHov = contains(nameInputRect_, mx, my);
        drawFrameBox(
            uiShader,
            screenW,
            screenH,
            nameInputRect_,
            editingName_ ? glm::vec4(0.18f, 0.26f, 0.46f, 0.72f) : (inputHov ? glm::vec4(0.15f, 0.21f, 0.38f, 0.65f) : glm::vec4(0.08f, 0.14f, 0.24f, 0.58f)),
            editingName_ ? titleGold : cardBorder,
            noOutline,
            editingName_ ? 3.0f : 2.0f
        );
        std::string shownInput = draftWorldName_ + (editingName_ ? "_" : "");
        font_.drawText(
            uiShader,
            screenW,
            screenH,
            shownInput,
            nameInputRect_.x + 12.0f,
            nameInputRect_.y + (nameInputRect_.h - font_.lineHeight(bodyScale)) * 0.5f,
            bodyScale,
            editingName_ ? titleGold : brightText
        );

        bool renHov = contains(renameBtnRect_, mx, my);
        drawFrameBox(
            uiShader,
            screenW,
            screenH,
            renameBtnRect_,
            renHov ? glm::vec4(0.24f, 0.34f, 0.56f, 0.75f) : glm::vec4(0.14f, 0.20f, 0.38f, 0.65f),
            accentAqua,
            noOutline,
            2.0f
        );
        const std::string renStr = isAr ? "تسمية" : "RENAME";
        drawCenteredButtonLabel(font_, uiShader, screenW, screenH, renStr,
                                renameBtnRect_.x, renameBtnRect_.y, renameBtnRect_.w, renameBtnRect_.h,
                                brightText);

        drawFrameBox(
            uiShader,
            screenW,
            screenH,
            createWorldRect_,
            contains(createWorldRect_, mx, my) ? glm::vec4(0.18f, 0.52f, 0.36f, 0.75f) : glm::vec4(0.12f, 0.34f, 0.24f, 0.65f),
            glm::vec4(0.58f, 1.00f, 0.74f, 0.95f),
            noOutline,
            2.0f
        );
        drawPlusIcon(uiShader, screenW, screenH, createWorldRect_, brightText);

        drawFrameBox(
            uiShader,
            screenW,
            screenH,
            deleteWorldRect_,
            contains(deleteWorldRect_, mx, my) ? glm::vec4(0.68f, 0.18f, 0.26f, 0.75f) : glm::vec4(0.42f, 0.12f, 0.18f, 0.65f),
            glm::vec4(1.00f, 0.58f, 0.62f, 0.95f),
            noOutline,
            2.0f
        );
        drawTrashIcon(uiShader, screenW, screenH, deleteWorldRect_, brightText);

        drawFrameBox(
            uiShader,
            screenW,
            screenH,
            scrollUpRect_,
            contains(scrollUpRect_, mx, my) ? glm::vec4(0.20f, 0.26f, 0.44f, 0.72f) : glm::vec4(0.12f, 0.16f, 0.32f, 0.62f),
            cardBorder,
            noOutline,
            2.0f
        );
        drawChevronIcon(uiShader, screenW, screenH, scrollUpRect_, true, brightText);

        drawFrameBox(
            uiShader,
            screenW,
            screenH,
            scrollDownRect_,
            contains(scrollDownRect_, mx, my) ? glm::vec4(0.20f, 0.26f, 0.44f, 0.72f) : glm::vec4(0.12f, 0.16f, 0.32f, 0.62f),
            cardBorder,
            noOutline,
            2.0f
        );
        drawChevronIcon(uiShader, screenW, screenH, scrollDownRect_, false, brightText);

        const int n = static_cast<int>(worlds_.size());
        for (int r = 0; r < 3; ++r) {
            int idx = scrollOffset_ + r;
            const RectF& rect = worldRowRects_[r];
            if (idx < n) {
                bool isSel = (idx == selectedIndex_);
                bool isHov = contains(rect, mx, my);
                drawFrameBox(
                    uiShader,
                    screenW,
                    screenH,
                    rect,
                    isSel ? glm::vec4(0.14f, 0.38f, 0.30f, 0.72f) : (isHov ? glm::vec4(0.16f, 0.22f, 0.40f, 0.65f) : glm::vec4(0.08f, 0.14f, 0.24f, 0.52f)),
                    isSel ? glm::vec4(0.54f, 1.00f, 0.72f, 0.95f) : cardBorder,
                    noOutline,
                    isSel ? 3.0f : 2.0f
                );
                drawSeedBars(uiShader, screenW, screenH, rect, worlds_[idx].seed, isSel);

                float barAreaW = std::max(24.0f, rect.w * 0.14f * UI_SCALE_1_7X) + 14.0f;
                float tx = rect.x + barAreaW;
                float ty = rect.y + (rect.h - font_.lineHeight(bodyScale)) * 0.5f;
                std::string label = worlds_[idx].name + " #" + std::to_string(worlds_[idx].seed);
                font_.drawText(
                    uiShader,
                    screenW,
                    screenH,
                    label,
                    tx,
                    ty,
                    bodyScale,
                    isSel ? titleGold : brightText
                );
            } else {
                drawFrameBox(
                    uiShader,
                    screenW,
                    screenH,
                    rect,
                    glm::vec4(0.08f, 0.14f, 0.24f, 0.40f),
                    glm::vec4(0.45f, 0.56f, 0.74f, 0.45f),
                    noOutline,
                    1.5f
                );
            }
        }
    }
}

void MainMenu::render(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    double mouseX,
    double mouseY
) const {
    if (screenW <= 0 || screenH <= 0 || quadVao_ == 0) return;

    if (texDirty_ || watchTex_ == 0 || subdialTex_ == 0 || cachedTexTab_ != activeTab_) {
        rebuildWatchTexture(activeTab_);
    }

    GLboolean depthWasEnabled = glIsEnabled(GL_DEPTH_TEST);
    GLboolean blendWasEnabled = glIsEnabled(GL_BLEND);

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    uiShader.use();

    const float fw = static_cast<float>(screenW);
    const float fh = static_cast<float>(screenH);
    const float mx = static_cast<float>(mouseX);
    const float my = static_cast<float>(mouseY);
    const float glow = launchActive_ ? launchGlow_ : 0.0f;

    glm::vec4 bgCol = glm::vec4(
        lerpF(0.055f, 0.24f, glow),
        lerpF(0.075f, 0.22f, glow),
        lerpF(0.185f, 0.46f, glow),
        1.0f
    );
    drawQuad(uiShader, screenW, screenH, 0.0f, 0.0f, fw, fh, bgCol);

    for (size_t i = 0; i < bgStars_.size(); ++i) {
        const BgStar& st = bgStars_[i];
        float twinkle = 0.55f + 0.45f * std::sin(elapsedSec_ * 2.4f + static_cast<float>(i) * 0.9f);
        float sz = static_cast<float>(st.size) * (1.0f + glow * 0.75f);
        glm::vec4 starC = glm::vec4(
            lerpF(0.82f, 1.00f, glow),
            lerpF(0.90f, 0.96f, glow),
            1.00f,
            std::min(1.0f, (0.75f + glow * 0.25f) * twinkle)
        );
        drawQuad(uiShader, screenW, screenH, st.nx * fw, st.ny * fh, sz, sz, starC);
    }

    const float watchBox = watchR_ * 2.0f;
    glm::vec4 watchTint(
        1.0f + glow * 0.45f,
        1.0f + glow * 0.35f,
        1.0f + glow * 0.20f,
        1.0f
    );
    drawTexturedQuad(
        uiShader,
        screenW,
        screenH,
        watchTex_,
        watchCx_ - watchR_,
        watchCy_ - watchR_,
        watchBox,
        watchBox,
        watchTint
    );

    for (size_t i = 0; i < sparkles_.size(); ++i) {
        const Sparkle& sp = sparkles_[i];
        float sx = watchCx_ + sp.ux * dialR_ * 0.90f;
        float sy = watchCy_ + sp.uy * dialR_ * 0.90f;
        if (std::hypot(sx - watchCx_, sy - watchCy_) < dialR_ - 3.0f) {
            float twinkle = 0.60f + 0.40f * std::sin(elapsedSec_ * 3.0f + static_cast<float>(i) * 0.7f);
            glm::vec4 c = sp.color;
            c.r = std::min(1.0f, c.r + glow * 0.35f);
            c.g = std::min(1.0f, c.g + glow * 0.30f);
            c.b = std::min(1.0f, c.b + glow * 0.20f);
            c.a = std::min(1.0f, (c.a + glow * 0.35f) * twinkle);
            float sz = static_cast<float>(sp.size) * (1.0f + glow * 0.8f);
            drawQuad(uiShader, screenW, screenH, sx - sz * 0.5f, sy - sz * 0.5f, sz, sz, c);
        }
    }

    const float subBox = subR_ * 2.24f;
    drawTexturedQuad(
        uiShader,
        screenW,
        screenH,
        subdialTex_,
        subCx_ - subBox * 0.5f,
        subCy_ - subBox * 0.5f,
        subBox,
        subBox,
        watchTint
    );
    drawMinecraftArrow(
        uiShader,
        screenW,
        screenH,
        subCx_,
        subCy_,
        pointerRad_,
        subR_,
        glm::vec4(1.00f, 0.88f, 0.42f, 1.0f),
        glm::vec4(1.00f, 0.99f, 0.90f, 1.0f)
    );

    float initHourRad = glm::radians(-115.0f) + elapsedSec_ * 0.08f;
    float minuteRad = initHourRad + elapsedSec_ * 0.08f * 11.0f;
    drawRotatedNeedle(uiShader, screenW, screenH, watchCx_, watchCy_, initHourRad, dialR_ * 0.68f, dialR_ * 0.14f, 2.4f, glm::vec4(1.0f, 0.95f, 0.64f, 1.0f));
    drawRotatedNeedle(uiShader, screenW, screenH, watchCx_, watchCy_, minuteRad, dialR_ * 0.88f, dialR_ * 0.12f, 1.6f, glm::vec4(1.0f, 0.98f, 0.82f, 1.0f));
    drawQuad(uiShader, screenW, screenH, watchCx_ - 4.5f, watchCy_ - 4.5f, 9.0f, 9.0f, glm::vec4(1.0f, 0.96f, 0.68f, 1.0f));

    if (panelExpandAnim_ < 0.04f) {
        renderCollapsedPanelButton(uiShader, screenW, screenH, mx, my);
    } else {
        renderExpandedPanel(uiShader, screenW, screenH, mx, my);
    }

    renderLanguageToggle(uiShader, screenW, screenH, mx, my);

    if (launchActive_ && glow > 0.0f) {
        drawQuad(
            uiShader,
            screenW,
            screenH,
            0.0f,
            0.0f,
            fw,
            fh,
            glm::vec4(1.00f, 0.94f, 0.72f, glow * 0.72f)
        );
    }

    socialPanel_.render(uiShader, font_, screenW, screenH, lang_);
    if (!panelExpanded_ && !socialPanel_.isOpen()) {
        socialPanel_.renderTopRightBadge(uiShader, font_, screenW, screenH);
    }

    if (!blendWasEnabled) glDisable(GL_BLEND);
    if (depthWasEnabled) glEnable(GL_DEPTH_TEST);
}