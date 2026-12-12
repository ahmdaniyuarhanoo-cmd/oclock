#include "main_menu.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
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

float lerpF(float a, float b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return a + (b - a) * t;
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

struct DialPalette {
    glm::vec3 center;
    glm::vec3 mid;
    glm::vec3 deep;
    glm::vec3 ring;
    glm::vec3 ornamentTint;
};

DialPalette paletteForTab(MainMenu::Tab tab) {
    switch (tab) {
        case MainMenu::Tab::Updates:
            return {
                glm::vec3(0.98f, 0.99f, 1.00f),
                glm::vec3(0.73f, 0.78f, 0.85f),
                glm::vec3(0.36f, 0.41f, 0.49f),
                glm::vec3(0.93f, 0.95f, 0.99f),
                glm::vec3(0.82f, 0.88f, 0.96f)
            };
        case MainMenu::Tab::Help:
            return {
                glm::vec3(0.47f, 0.96f, 0.76f),
                glm::vec3(0.11f, 0.60f, 0.46f),
                glm::vec3(0.04f, 0.24f, 0.20f),
                glm::vec3(0.55f, 0.95f, 0.80f),
                glm::vec3(0.75f, 0.96f, 0.86f)
            };
        case MainMenu::Tab::Worlds:
            return {
                glm::vec3(0.11f, 0.13f, 0.16f),
                glm::vec3(0.05f, 0.06f, 0.09f),
                glm::vec3(0.02f, 0.03f, 0.04f),
                glm::vec3(0.49f, 0.52f, 0.56f),
                glm::vec3(0.00f, 0.00f, 0.00f)
            };
        case MainMenu::Tab::Info:
        default:
            // بنفسجي ملكي متدرج مطابق لثيم البداية والساعة الفلكية
            return {
                glm::vec3(0.62f, 0.28f, 0.92f),
                glm::vec3(0.35f, 0.11f, 0.66f),
                glm::vec3(0.13f, 0.03f, 0.29f),
                glm::vec3(0.76f, 0.57f, 1.00f),
                glm::vec3(1.00f, 1.00f, 1.00f)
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

} // namespace

MainMenu::~MainMenu() {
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

    unsigned int rngState = 20261210u;
    auto nextRand01 = [&]() -> float {
        rngState = rngState * 1664525u + 1013904223u;
        return static_cast<float>(rngState & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
    };

    sparkles_.clear();
    sparkles_.reserve(95);
    const glm::vec4 sparkleCols[3] = {
        glm::vec4(1.00f, 0.89f, 0.54f, 0.96f),
        glm::vec4(0.76f, 0.57f, 1.00f, 0.94f),
        glm::vec4(0.92f, 0.96f, 1.00f, 0.96f)
    };
    for (int i = 0; i < 95; ++i) {
        float ang = nextRand01() * TWO_PI;
        float rad = std::sqrt(nextRand01()) * 0.85f;
        sparkles_.push_back({
            std::cos(ang) * rad,
            std::sin(ang) * rad,
            (i % 3 == 0) ? 2 : 1,
            sparkleCols[i % 3]
        });
    }

    bgStars_.clear();
    bgStars_.reserve(85);
    for (int i = 0; i < 85; ++i) {
        bgStars_.push_back({
            nextRand01(),
            nextRand01(),
            (i % 3 == 0) ? 2 : 1
        });
    }

    worlds_ = {
        {"Crescent World", 2026u},
        {"Emerald Highlands", 84921u},
        {"Obsidian Peaks", 51307u},
        {"Astral Sanctum", 99412u}
    };
    scrollOffset_ = 0;
    syncSelectedWorld(0);

    activeTab_ = Tab::Info;
    targetPointerRad_ = targetAngleForTab(activeTab_);
    pointerRad_ = targetPointerRad_;
    texDirty_ = true;

    layout(screenW_, screenH_);
    return true;
}

float MainMenu::targetAngleForTab(Tab t) {
    switch (t) {
        case Tab::Info:    return 0.0f;              // لليمين (0°)
        case Tab::Updates: return PI_F * 0.5f;        // للأسفل (+90°)
        case Tab::Help:    return PI_F;               // لليسار (180°)
        case Tab::Worlds:  return -PI_F * 0.5f;       // للأعلى (-90°)
        default:           return 0.0f;
    }
}

void MainMenu::selectTab(Tab t) {
    activeTab_ = t;
    targetPointerRad_ = targetAngleForTab(t);
    if (cachedTexTab_ != activeTab_) {
        texDirty_ = true;
    }
}

void MainMenu::update(float elapsedSec) {
    float dt = 0.0f;
    if (elapsedSec > elapsedSec_) {
        dt = std::min(0.1f, elapsedSec - elapsedSec_);
    }
    elapsedSec_ = elapsedSec;

    const float alpha = (dt > 0.0f) ? (1.0f - std::exp(-7.5f * dt)) : 1.0f;
    pointerRad_ += shortestAngleDiff(targetPointerRad_, pointerRad_) * alpha;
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
        selectedWorldName_ = "Default World";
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

    std::string uniqueName = "World #" + std::to_string(customCounter_++) + " (" + std::to_string(nextCustomSeed_ % 1000u) + ")";
    worlds_.push_back(WorldPreset{uniqueName, nextCustomSeed_});
    syncSelectedWorld(static_cast<int>(worlds_.size()) - 1);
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

    // 1. قوس الساعة العملاق على يسار الشاشة كـ هلال ذهبي فلكي
    const float refH = std::min(fh, fw * 0.5625f);
    watchR_ = refH * 0.78f;
    watchCx_ = fw * 0.14f;
    watchCy_ = fh * 0.36f;
    dialR_ = watchR_ * 0.70f;

    // 2. الساعة الصغيرة الدائرية (Subdial) داخل الميناء
    const float subAng = glm::radians(-90.0f + 4.25f * 30.0f);
    subCx_ = watchCx_ + std::cos(subAng) * (dialR_ * 0.54f);
    subCy_ = watchCy_ + std::sin(subAng) * (dialR_ * 0.54f);
    subR_ = std::max(22.0f, dialR_ * 0.22f);

    // 3. لوحة اليمين بإطار أسود وحدود فضية باهتة (#9aa4b2)
    const float margin = std::clamp(fw * 0.02f, 12.0f, 24.0f);
    const float panelX = std::max(watchCx_ + watchR_ * 0.58f, fw * 0.46f);
    const float panelW = std::max(220.0f, fw - panelX - margin);
    const float panelY = margin;
    const float panelH = std::max(190.0f, fh - margin * 2.0f);
    panelRect_ = {panelX, panelY, panelW, panelH};

    const float pad = 12.0f;
    const float innerX = panelX + pad;
    const float innerW = std::max(140.0f, panelW - pad * 2.0f);

    // زر خروج صغير أنيق في الزاوية العلوية اليمنى للوحة
    const float exitSz = std::clamp(panelH * 0.095f, 30.0f, 38.0f);
    exitCornerRect_ = {panelX + panelW - exitSz - 8.0f, panelY + 8.0f, exitSz, exitSz};

    // أزرار التبويبات الأربعة في الأعلى
    const float tabGap = 6.0f;
    const float tabsRowW = std::max(100.0f, innerW - exitSz - 8.0f);
    const float tabW = std::max(28.0f, (tabsRowW - tabGap * 3.0f) / 4.0f);
    const float tabH = std::clamp(panelH * 0.11f, 32.0f, 42.0f);
    const float tabY = panelY + 8.0f;

    for (int i = 0; i < 4; ++i) {
        tabRects_[i] = {
            innerX + static_cast<float>(i) * (tabW + tabGap),
            tabY,
            tabW,
            tabH
        };
    }

    // زر بدء اللعب الكبير في أسفل اللوحة
    const float playH = std::clamp(panelH * 0.17f, 44.0f, 64.0f);
    const float playY = panelY + panelH - playH - pad;
    startBtnRect_ = {innerX, playY, innerW, playH};

    // شريط أدوات العوالم (+ إنشاء، حذف، تمرير أعلى/أسفل)
    const float toolsY = tabY + tabH + 10.0f;
    const float toolH = 32.0f;
    const float toolBtnW = std::clamp(innerW * 0.20f, 36.0f, 56.0f);
    createWorldRect_ = {innerX, toolsY, toolBtnW, toolH};
    deleteWorldRect_ = {innerX + toolBtnW + tabGap, toolsY, toolBtnW, toolH};

    const float navBtnW = 34.0f;
    scrollDownRect_ = {innerX + innerW - navBtnW, toolsY, navBtnW, toolH};
    scrollUpRect_   = {innerX + innerW - navBtnW * 2.0f - tabGap, toolsY, navBtnW, toolH};

    // صفوف العوالم الظاهرة في القائمة (3 صفوف قابلة للتمرير)
    const float listTop = toolsY + toolH + 8.0f;
    const float listAvailH = std::max(54.0f, playY - 10.0f - listTop);
    const float rowGap = 5.0f;
    const float rowH = std::max(16.0f, (listAvailH - rowGap * 2.0f) / 3.0f);

    for (int r = 0; r < 3; ++r) {
        worldRowRects_[r] = {
            innerX,
            listTop + static_cast<float>(r) * (rowH + rowGap),
            innerW,
            rowH
        };
    }
}

bool MainMenu::contains(const RectF& r, float px, float py) {
    return (px >= r.x && px <= r.x + r.w && py >= r.y && py <= r.y + r.h);
}

MainMenu::Action MainMenu::evaluatePointClick(float px, float py, int screenW, int screenH) {
    layout(screenW, screenH);

    // النقر داخل الميناء يبدّل التبويبات بسلاسة
    if (std::hypot(px - watchCx_, py - watchCy_) <= dialR_ * 0.88f) {
        int nextIdx = (static_cast<int>(activeTab_) + 1) % 4;
        selectTab(static_cast<Tab>(nextIdx));
        return Action::None;
    }

    if (contains(exitCornerRect_, px, py)) {
        return Action::ExitGame;
    }

    for (int i = 0; i < 4; ++i) {
        if (contains(tabRects_[i], px, py)) {
            selectTab(static_cast<Tab>(i));
            return Action::None;
        }
    }

    if (contains(createWorldRect_, px, py)) {
        createNewWorldPreset();
        selectTab(Tab::Worlds);
        return Action::None;
    }

    if (contains(deleteWorldRect_, px, py)) {
        deleteSelectedWorld();
        selectTab(Tab::Worlds);
        return Action::None;
    }

    if (contains(scrollUpRect_, px, py)) {
        scrollWorlds(-1);
        selectTab(Tab::Worlds);
        return Action::None;
    }

    if (contains(scrollDownRect_, px, py)) {
        scrollWorlds(1);
        selectTab(Tab::Worlds);
        return Action::None;
    }

    const int n = static_cast<int>(worlds_.size());
    for (int r = 0; r < 3; ++r) {
        int worldIdx = scrollOffset_ + r;
        if (worldIdx < n && contains(worldRowRects_[r], px, py)) {
            syncSelectedWorld(worldIdx);
            selectTab(Tab::Worlds);
            return Action::None;
        }
    }

    if (contains(startBtnRect_, px, py)) {
        return Action::StartGame;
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
            return evaluatePointClick(px, py, screenW, screenH) != Action::None;
        }
    }
    return false;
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

    const glm::vec3 goldHi(1.00f, 0.96f, 0.78f);
    const glm::vec3 goldBright(0.96f, 0.78f, 0.36f);
    const glm::vec3 goldMid(0.83f, 0.62f, 0.22f);
    const glm::vec3 bronzeDk(0.33f, 0.21f, 0.07f);

    // 8 أهلة ذهبية متوازنة بانتظام تام كل 45 درجة حول المحيط + نجمة حمراء ياقوتية في قلب كل هلال
    struct CrescentItem { float x, y, r, ang; };
    CrescentItem crescents[8];
    const float cresRingR = (bezelInnerR + bezelOuterR) * 0.5f;
    const float cresR = std::max(8.0f, (bezelOuterR - bezelInnerR) * 0.38f);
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

            if (r > caseR + 1.5f) {
                rgba[idx + 0] = 0;
                rgba[idx + 1] = 0;
                rgba[idx + 2] = 0;
                rgba[idx + 3] = 0;
                continue;
            }

            float ang = std::atan2(dy, dx);
            glm::vec3 rgb(0.0f);

            if (r >= bezelInnerR) {
                float span = std::max(1.0f, bezelOuterR - bezelInnerR);
                float normR = std::clamp((r - bezelInnerR) / span, 0.0f, 1.0f);
                float polish = 0.5f + 0.5f * std::cos((normR - 0.38f) * PI_F * 2.2f);
                float sheen = 0.5f + 0.5f * std::cos(ang - 0.55f);

                rgb = lerpRgb(bronzeDk, goldMid, 0.35f + 0.65f * sheen);
                rgb = lerpRgb(rgb, goldBright, polish * 0.72f);

                // نقوش فيروزية محفورة على الإطار الذهبي
                float scroll = 0.55f * std::sin(ang * 28.0f + normR * 5.0f) +
                               0.45f * std::cos(ang * 14.0f - normR * 8.0f);
                if (normR > 0.14f && normR < 0.86f && scroll > 0.22f) {
                    glm::vec3 rawOrn = lerpRgb(
                        glm::vec3(0.08f, 0.46f, 0.48f),
                        glm::vec3(0.37f, 0.87f, 0.85f),
                        (scroll - 0.22f) / 0.65f
                    );
                    float lum = 0.299f * rawOrn.r + 0.587f * rawOrn.g + 0.114f * rawOrn.b;
                    glm::vec3 grayOrn(lum);
                    glm::vec3 styledOrn = grayOrn + (rawOrn - grayOrn) * pal.ornamentTint;
                    rgb = lerpRgb(rgb, styledOrn, 0.78f);
                }

                if (std::abs(r - bezelOuterR) < 1.2f || std::abs(r - bezelInnerR) < 1.2f) {
                    rgb = goldHi;
                }

                // رسم الأهلة الثمانية والنجوم الياقوتية الحمراء المتوهجة
                for (int k = 0; k < 8; ++k) {
                    const CrescentItem& c = crescents[k];
                    float dOut = std::hypot(px - c.x, py - c.y);
                    if (dOut <= c.r) {
                        float cutX = c.x + std::cos(c.ang) * (c.r * 0.42f);
                        float cutY = c.y + std::sin(c.ang) * (c.r * 0.42f);
                        float dCut = std::hypot(px - cutX, py - cutY);
                        if (dCut >= c.r * 0.84f) {
                            rgb = goldHi;
                        }
                        float stX = c.x + std::cos(c.ang) * (c.r * 0.50f);
                        float stY = c.y + std::sin(c.ang) * (c.r * 0.50f);
                        float starR = std::max(4.5f, c.r * 0.38f);
                        if (pointInOctagram(px, py, stX, stY, starR, c.ang)) {
                            float stDist = std::hypot(px - stX, py - stY) / starR;
                            rgb = lerpRgb(glm::vec3(1.00f, 0.76f, 0.80f), glm::vec3(0.92f, 0.14f, 0.24f), stDist);
                        }
                    }
                }
            } else {
                float rt = std::clamp(r / std::max(1.0f, bezelInnerR), 0.0f, 1.0f);
                float swirl = 0.5f + 0.5f * std::sin(ang * 3.0f + rt * 5.0f);
                if (rt < 0.55f) {
                    rgb = lerpRgb(pal.mid, pal.deep, rt / 0.55f);
                } else {
                    rgb = lerpRgb(pal.deep, pal.center, (1.0f - rt) * 0.35f);
                }
                rgb = lerpRgb(rgb, pal.ring, swirl * 0.25f);

                if (std::abs(r - bezelInnerR * 0.76f) < 1.1f || std::abs(r - bezelInnerR * 0.46f) < 1.0f) {
                    rgb = lerpRgb(rgb, goldMid, 0.72f);
                }
            }

            float alpha = (r > caseR) ? std::clamp(1.0f - (r - caseR) / 1.5f, 0.0f, 1.0f) : 1.0f;
            rgba[idx + 0] = static_cast<uint8_t>(std::clamp(rgb.r * 255.0f, 0.0f, 255.0f));
            rgba[idx + 1] = static_cast<uint8_t>(std::clamp(rgb.g * 255.0f, 0.0f, 255.0f));
            rgba[idx + 2] = static_cast<uint8_t>(std::clamp(rgb.b * 255.0f, 0.0f, 255.0f));
            rgba[idx + 3] = static_cast<uint8_t>(std::clamp(alpha * 255.0f, 0.0f, 255.0f));
        }
    }

    if (watchTex_ == 0) {
        glGenTextures(1, &watchTex_);
    }
    glBindTexture(GL_TEXTURE_2D, watchTex_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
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
    const float subR = bezelR * 0.88f;

    const glm::vec3 goldHi(1.00f, 0.92f, 0.60f);
    const glm::vec3 bronzeDk(0.34f, 0.22f, 0.08f);

    for (int y = 0; y < h; ++y) {
        float py = static_cast<float>(y) + 0.5f;
        float dy = py - cy;
        for (int x = 0; x < w; ++x) {
            float px = static_cast<float>(x) + 0.5f;
            float dx = px - cx;
            float r = std::hypot(dx, dy);
            size_t idx = static_cast<size_t>((y * w + x) * 4);

            if (r > bezelR + 1.2f) {
                rgba[idx + 0] = 0;
                rgba[idx + 1] = 0;
                rgba[idx + 2] = 0;
                rgba[idx + 3] = 0;
                continue;
            }

            float ang = std::atan2(dy, dx);
            glm::vec3 rgb(0.0f);

            if (r >= subR) {
                float rim = 0.5f + 0.5f * std::cos(ang - 0.65f);
                rgb = lerpRgb(bronzeDk, goldHi, rim);
            } else {
                float rt = std::clamp(r / std::max(1.0f, subR), 0.0f, 1.0f);
                if (rt < 0.45f) {
                    rgb = lerpRgb(pal.center, pal.mid, rt / 0.45f);
                } else {
                    rgb = lerpRgb(pal.mid, pal.deep, (rt - 0.45f) / 0.55f);
                }
                if (std::abs(r - subR * 0.80f) < 0.85f || std::abs(r - subR * 0.54f) < 0.80f) {
                    rgb = lerpRgb(rgb, pal.ring, 0.78f);
                }
            }

            // علامات الساعات الـ 12 داخل قرص البوصلة الدائري
            for (int k = 0; k < 12; ++k) {
                float tickAng = static_cast<float>(k) * (PI_F / 6.0f);
                float tx = cx + std::cos(tickAng) * (subR * 0.84f);
                float ty = cy + std::sin(tickAng) * (subR * 0.84f);
                float dTick = std::hypot(px - tx, py - ty);
                float tickRad = (k % 3 == 0) ? 2.6f : 1.6f;
                if (dTick <= tickRad) {
                    rgb = (k % 3 == 0) ? goldHi : pal.ring;
                }
            }

            float alpha = (r > bezelR) ? std::clamp(1.0f - (r - bezelR) / 1.2f, 0.0f, 1.0f) : 1.0f;
            rgba[idx + 0] = static_cast<uint8_t>(std::clamp(rgb.r * 255.0f, 0.0f, 255.0f));
            rgba[idx + 1] = static_cast<uint8_t>(std::clamp(rgb.g * 255.0f, 0.0f, 255.0f));
            rgba[idx + 2] = static_cast<uint8_t>(std::clamp(rgb.b * 255.0f, 0.0f, 255.0f));
            rgba[idx + 3] = static_cast<uint8_t>(std::clamp(alpha * 255.0f, 0.0f, 255.0f));
        }
    }

    if (subdialTex_ == 0) {
        glGenTextures(1, &subdialTex_);
    }
    glBindTexture(GL_TEXTURE_2D, subdialTex_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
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
    float borderPx
) const {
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

    for (int i = 0; i <= steps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(steps);
        float along = lerpF(-tailLen, length, t);
        float taper = (along >= 0.0f) ? lerpF(1.0f, 0.25f, along / std::max(1.0f, length)) : 0.85f;
        float w = std::max(1.5f, halfThick * 2.0f * taper);
        float px = cx + ux * along - nx * (w * 0.5f);
        float py = cy + uy * along - ny * (w * 0.5f);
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
    const float shaftHalfW = std::max(1.3f, radius * 0.055f);
    const float tailBack = -radius * 0.36f;
    const float fletchBack = -radius * 0.44f;
    const float fletchFront = -radius * 0.14f;
    const float fletchW = std::max(3.6f, headHalfW * 0.75f);

    auto emitPx = [&](float along, float perp, float sz, const glm::vec4& c) {
        float px = cx + ux * along + nx * perp - sz * 0.5f;
        float py = cy + uy * along + ny * perp - sz * 0.5f;
        drawQuad(uiShader, screenW, screenH, px, py, sz, sz, c);
    };

    // حافة خارجية بكسيلية حادة + جسم السهم
    for (int pass = 0; pass < 2; ++pass) {
        const glm::vec4& c = (pass == 0) ? outlineCol : fillCol;
        const float extra = (pass == 0) ? 1.5f : 0.0f;

        // العمود النحيف
        int shaftSteps = 14;
        for (int s = 0; s <= shaftSteps; ++s) {
            float a = lerpF(tailBack, headBase, static_cast<float>(s) / shaftSteps);
            emitPx(a, 0.0f, shaftHalfW * 2.0f + extra, c);
        }

        // رأس السهم المثلثي الحاد
        int headSteps = 9;
        for (int s = 0; s <= headSteps; ++s) {
            float frac = static_cast<float>(s) / headSteps;
            float a = lerpF(headBase, tipAlong, frac);
            float hw = (1.0f - frac) * headHalfW;
            int wSteps = std::max(1, static_cast<int>(hw * 1.6f));
            for (int k = -wSteps; k <= wSteps; ++k) {
                float p = (static_cast<float>(k) / std::max(1, wSteps)) * hw;
                emitPx(a, p, 2.2f + extra * 0.5f, c);
            }
        }

        // ريش الذيل المتشعب
        for (int side = -1; side <= 1; side += 2) {
            for (int f = 0; f <= 5; ++f) {
                float t = static_cast<float>(f) / 5.0f;
                float a = lerpF(fletchBack, fletchFront, t);
                float p = static_cast<float>(side) * lerpF(fletchW, shaftHalfW, t * 0.75f);
                emitPx(a, p, 2.2f + extra * 0.5f, c);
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
    const int cols = 8;
    const float padX = 8.0f;
    const float padY = std::max(3.0f, card.h * 0.22f);
    const float availW = std::max(16.0f, card.w * 0.26f);
    const float availH = std::max(6.0f, card.h - padY * 2.0f);
    const float stepW = availW / static_cast<float>(cols);
    const float barW = std::max(2.0f, stepW * 0.62f);

    const glm::vec4 c1 = selected ? glm::vec4(0.32f, 0.90f, 0.60f, 0.96f) : glm::vec4(0.75f, 0.58f, 0.98f, 0.85f);
    const glm::vec4 c2 = selected ? glm::vec4(0.98f, 0.82f, 0.34f, 0.96f) : glm::vec4(0.45f, 0.82f, 0.95f, 0.80f);

    for (int i = 0; i < cols; ++i) {
        unsigned int bits = (seed >> (i * 3)) & 0x7u;
        float ratio = 0.25f + (static_cast<float>(bits) / 7.0f) * 0.75f;
        float bh = std::max(3.0f, availH * ratio);
        float bx = card.x + padX + static_cast<float>(i) * stepW;
        float by = card.y + card.h - padY - bh;
        drawQuad(uiShader, screenW, screenH, bx, by, barW, bh, (i % 2 == 0) ? c1 : c2);
    }

    // شريط تعريفي يوضح رقم البذرة بصرياً داخل الصف
    const float meterX = card.x + padX + availW + 10.0f;
    const float meterMaxW = std::max(12.0f, card.x + card.w - padX - meterX);
    const float seedNorm = static_cast<float>(seed % 10000u) / 10000.0f;
    drawQuad(
        uiShader,
        screenW,
        screenH,
        meterX,
        card.y + card.h * 0.5f - 2.5f,
        std::max(10.0f, meterMaxW * (0.20f + 0.80f * seedNorm)),
        5.0f,
        selected ? glm::vec4(0.86f, 0.91f, 0.96f, 0.95f) : glm::vec4(0.55f, 0.62f, 0.72f, 0.75f)
    );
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
        ? glm::vec4(0.95f, 0.97f, 1.00f, 1.00f)
        : glm::vec4(0.604f, 0.643f, 0.698f, 0.88f);
    const float cx = rect.x + rect.w * 0.5f;
    const float cy = rect.y + rect.h * 0.5f;
    const float s = std::min(rect.w, rect.h) * 0.26f;

    switch (tab) {
        case Tab::Info:
            drawQuad(uiShader, screenW, screenH, cx - 2.0f, cy - s, 4.0f, 4.0f, col);
            drawQuad(uiShader, screenW, screenH, cx - 2.0f, cy - s * 0.25f, 4.0f, s * 1.25f, col);
            break;
        case Tab::Updates:
            drawQuad(uiShader, screenW, screenH, cx - s, cy + s * 0.2f, s * 0.5f, s * 0.8f, col);
            drawQuad(uiShader, screenW, screenH, cx - s * 0.25f, cy - s * 0.2f, s * 0.5f, s * 1.2f, col);
            drawQuad(uiShader, screenW, screenH, cx + s * 0.5f, cy - s * 0.7f, s * 0.5f, s * 1.7f, col);
            break;
        case Tab::Help:
            drawQuad(uiShader, screenW, screenH, cx - s * 0.5f, cy - s, s, 3.0f, col);
            drawQuad(uiShader, screenW, screenH, cx + s * 0.5f - 3.0f, cy - s, 3.0f, s * 0.9f, col);
            drawQuad(uiShader, screenW, screenH, cx - 2.0f, cy + s * 0.1f, 4.0f, 3.0f, col);
            drawQuad(uiShader, screenW, screenH, cx - 2.0f, cy + s * 0.7f, 4.0f, 4.0f, col);
            break;
        case Tab::Worlds:
            drawFrameBox(uiShader, screenW, screenH, {cx - s * 0.75f, cy - s * 0.75f, s * 1.5f, s * 1.5f}, col * 0.20f, col, 2.0f);
            break;
    }
}

void MainMenu::drawPlayIcon(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const RectF& btn,
    const glm::vec4& col
) const {
    const float h = btn.h * 0.44f;
    const float w = std::min(btn.w * 0.22f, h * 0.95f);
    const float startX = btn.x + btn.w * 0.5f - w * 0.45f;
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
    const float thick = std::max(2.0f, sz * 0.22f);

    // إطار الباب + سهم الخروج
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
    const float thick = std::max(2.5f, sz * 0.26f);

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
    const float thick = 2.2f;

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
        float py = cy + dir * (frac - 0.5f) * 8.0f;
        float span = (1.0f - frac) * 7.0f;
        drawQuad(uiShader, screenW, screenH, cx - span - 1.5f, py - 1.5f, 3.0f, 3.0f, col);
        drawQuad(uiShader, screenW, screenH, cx + span - 1.5f, py - 1.5f, 3.0f, 3.0f, col);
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

    // خلفية كونية داكنة مع نجوم متلألئة تملأ الشاشة
    drawQuad(uiShader, screenW, screenH, 0.0f, 0.0f, fw, fh, glm::vec4(0.024f, 0.039f, 0.071f, 1.0f));
    for (size_t i = 0; i < bgStars_.size(); ++i) {
        const BgStar& st = bgStars_[i];
        float twinkle = 0.45f + 0.55f * std::sin(elapsedSec_ * 1.8f + static_cast<float>(i) * 0.9f);
        float sz = static_cast<float>(st.size) * 2.0f;
        drawQuad(
            uiShader,
            screenW,
            screenH,
            st.nx * fw,
            st.ny * fh,
            sz,
            sz,
            glm::vec4(0.72f, 0.82f, 0.96f, 0.75f * twinkle)
        );
    }

    // قوس الساعة الفلكية العملاق على اليسار
    const float watchBox = watchR_ * 2.0f;
    drawTexturedQuad(
        uiShader,
        screenW,
        screenH,
        watchTex_,
        watchCx_ - watchR_,
        watchCy_ - watchR_,
        watchBox,
        watchBox,
        glm::vec4(1.0f, 1.0f, 1.0f, 1.0f)
    );

    // نجوم متلألئة داخل ميناء الساعة
    for (size_t i = 0; i < sparkles_.size(); ++i) {
        const Sparkle& sp = sparkles_[i];
        float sx = watchCx_ + sp.ux * dialR_ * 0.90f;
        float sy = watchCy_ + sp.uy * dialR_ * 0.90f;
        if (std::hypot(sx - watchCx_, sy - watchCy_) < dialR_ - 3.0f) {
            float twinkle = 0.55f + 0.45f * std::sin(elapsedSec_ * 2.5f + static_cast<float>(i) * 0.7f);
            glm::vec4 c = sp.color;
            c.a *= twinkle;
            float sz = static_cast<float>(sp.size) * 2.0f;
            drawQuad(uiShader, screenW, screenH, sx - sz * 0.5f, sy - sz * 0.5f, sz, sz, c);
        }
    }

    // الساعة الصغيرة الدائرية (Subdial) + سهم ماين كرافت البكسلي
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
        glm::vec4(1.0f, 1.0f, 1.0f, 1.0f)
    );
    drawMinecraftArrow(
        uiShader,
        screenW,
        screenH,
        subCx_,
        subCy_,
        pointerRad_,
        subR_,
        glm::vec4(0.98f, 0.84f, 0.46f, 1.0f),
        glm::vec4(1.00f, 0.98f, 0.86f, 0.95f)
    );

    // عقارب الساعة الكبيرة (نسبة 1:12)
    float initHourRad = glm::radians(-115.0f) + elapsedSec_ * 0.08f;
    float minuteRad = initHourRad + elapsedSec_ * 0.08f * 12.0f;
    drawRotatedNeedle(uiShader, screenW, screenH, watchCx_, watchCy_, initHourRad, dialR_ * 0.68f, dialR_ * 0.14f, 2.2f, glm::vec4(1.0f, 0.94f, 0.68f, 0.96f));
    drawRotatedNeedle(uiShader, screenW, screenH, watchCx_, watchCy_, minuteRad, dialR_ * 0.88f, dialR_ * 0.12f, 1.5f, glm::vec4(1.0f, 0.97f, 0.80f, 0.98f));
    drawQuad(uiShader, screenW, screenH, watchCx_ - 4.0f, watchCy_ - 4.0f, 8.0f, 8.0f, glm::vec4(1.0f, 0.95f, 0.72f, 1.0f));

    // لوحة اليمين: إطار أسود وحدود فضية باهتة (#9aa4b2)
    const glm::vec4 silverBorder(0.604f, 0.643f, 0.698f, 0.90f);
    const glm::vec4 darkPanel(0.027f, 0.035f, 0.059f, 0.94f);
    drawFrameBox(uiShader, screenW, screenH, panelRect_, darkPanel, silverBorder, 2.0f);

    // أزرار التبويبات الأربعة في الأعلى
    for (int i = 0; i < 4; ++i) {
        bool isAct = (static_cast<int>(activeTab_) == i);
        bool isHov = contains(tabRects_[i], mx, my);
        drawFrameBox(
            uiShader,
            screenW,
            screenH,
            tabRects_[i],
            isAct ? glm::vec4(0.11f, 0.14f, 0.22f, 0.98f) : (isHov ? glm::vec4(0.08f, 0.10f, 0.16f, 0.95f) : glm::vec4(0.043f, 0.055f, 0.090f, 0.94f)),
            isAct ? glm::vec4(0.89f, 0.91f, 0.94f, 0.98f) : silverBorder,
            isAct ? 2.0f : 1.5f
        );
        drawTabSymbol(uiShader, screenW, screenH, tabRects_[i], static_cast<Tab>(i), isAct);
    }

    // زر خروج صغير أنيق في الزاوية العلوية اليمنى للوحة
    bool exitHov = contains(exitCornerRect_, mx, my);
    drawFrameBox(
        uiShader,
        screenW,
        screenH,
        exitCornerRect_,
        exitHov ? glm::vec4(0.55f, 0.15f, 0.20f, 0.96f) : glm::vec4(0.05f, 0.06f, 0.10f, 0.95f),
        exitHov ? glm::vec4(0.98f, 0.50f, 0.55f, 0.98f) : silverBorder,
        1.5f
    );
    drawExitDoorIcon(uiShader, screenW, screenH, exitCornerRect_, glm::vec4(0.92f, 0.94f, 0.98f, 0.96f));

    // أزرار إدارة العوالم (+ إنشاء عالم جديد، حذف العالم المحدد، تمرير أعلى/أسفل)
    bool createHov = contains(createWorldRect_, mx, my);
    drawFrameBox(
        uiShader,
        screenW,
        screenH,
        createWorldRect_,
        createHov ? glm::vec4(0.12f, 0.22f, 0.34f, 0.96f) : glm::vec4(0.043f, 0.055f, 0.090f, 0.94f),
        silverBorder,
        1.5f
    );
    drawPlusIcon(uiShader, screenW, screenH, createWorldRect_, glm::vec4(0.86f, 0.91f, 0.96f, 0.96f));

    bool delHov = contains(deleteWorldRect_, mx, my);
    drawFrameBox(
        uiShader,
        screenW,
        screenH,
        deleteWorldRect_,
        delHov ? glm::vec4(0.45f, 0.14f, 0.18f, 0.96f) : glm::vec4(0.043f, 0.055f, 0.090f, 0.94f),
        silverBorder,
        1.5f
    );
    drawTrashIcon(uiShader, screenW, screenH, deleteWorldRect_, glm::vec4(0.86f, 0.91f, 0.96f, 0.92f));

    drawFrameBox(
        uiShader,
        screenW,
        screenH,
        scrollUpRect_,
        contains(scrollUpRect_, mx, my) ? glm::vec4(0.11f, 0.14f, 0.22f, 0.96f) : glm::vec4(0.043f, 0.055f, 0.090f, 0.94f),
        silverBorder,
        1.5f
    );
    drawChevronIcon(uiShader, screenW, screenH, scrollUpRect_, true, glm::vec4(0.86f, 0.91f, 0.96f, 0.95f));

    drawFrameBox(
        uiShader,
        screenW,
        screenH,
        scrollDownRect_,
        contains(scrollDownRect_, mx, my) ? glm::vec4(0.11f, 0.14f, 0.22f, 0.96f) : glm::vec4(0.043f, 0.055f, 0.090f, 0.94f),
        silverBorder,
        1.5f
    );
    drawChevronIcon(uiShader, screenW, screenH, scrollDownRect_, false, glm::vec4(0.86f, 0.91f, 0.96f, 0.95f));

    // صفوف العوالم (عدد غير محدود مع تمرير)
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
                isSel ? glm::vec4(0.10f, 0.22f, 0.19f, 0.96f) : (isHov ? glm::vec4(0.09f, 0.12f, 0.19f, 0.95f) : glm::vec4(0.043f, 0.055f, 0.090f, 0.92f)),
                isSel ? glm::vec4(0.35f, 0.90f, 0.60f, 0.98f) : silverBorder,
                isSel ? 2.0f : 1.5f
            );
            drawSeedBars(uiShader, screenW, screenH, rect, worlds_[idx].seed, isSel);
        } else {
            drawFrameBox(
                uiShader,
                screenW,
                screenH,
                rect,
                glm::vec4(0.03f, 0.04f, 0.065f, 0.55f),
                glm::vec4(0.36f, 0.40f, 0.46f, 0.45f),
                1.0f
            );
        }
    }

    // زر بدء اللعب الكبير في أسفل اللوحة
    bool startHov = contains(startBtnRect_, mx, my);
    drawFrameBox(
        uiShader,
        screenW,
        screenH,
        startBtnRect_,
        startHov ? glm::vec4(0.16f, 0.52f, 0.34f, 0.98f) : glm::vec4(0.11f, 0.38f, 0.25f, 0.96f),
        glm::vec4(0.45f, 0.95f, 0.66f, 0.98f),
        2.0f
    );
    drawPlayIcon(uiShader, screenW, screenH, startBtnRect_, glm::vec4(0.96f, 1.00f, 0.98f, 1.00f));

    if (!blendWasEnabled) glDisable(GL_BLEND);
    if (depthWasEnabled) glEnable(GL_DEPTH_TEST);
}