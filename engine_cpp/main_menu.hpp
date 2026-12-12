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

enum class GameState {
    MainMenu,
    Playing
};

struct WorldPreset {
    std::string name;
    unsigned int seed = 2026u;
};

class MainMenu {
public:
    enum class Action {
        None,
        StartGame,
        ExitGame
    };

    enum class Tab {
        Info = 0,     // معلومات اللعبة — السهم لليمين (0°)
        Updates = 1,  // التحديثات — السهم للأسفل (+90°)
        Help = 2,     // المساعدة — السهم لليسار (180°)
        Worlds = 3    // العوالم — السهم للأعلى (-90°)
    };

    MainMenu() = default;
    ~MainMenu();

    MainMenu(const MainMenu&) = delete;
    MainMenu& operator=(const MainMenu&) = delete;

    bool init();
    void layout(int screenW, int screenH);
    void update(float elapsedSec);

    // تعيد Action::StartGame فقط بعد انتهاء مشهد التوهج (0.9s)
    Action handleClick(double px, double py, int screenW, int screenH);
    bool onFingerDown(int64_t fingerId, float normX, float normY, int screenW, int screenH);
    bool onFingerUp(int64_t fingerId, float normX, float normY, int screenW, int screenH);

    // دعم إدخال نص لوحة مفاتيح الهاتف (SDL_TEXTINPUT / Backspace)
    void handleTextInput(const char* utf8Text);
    void handleBackspace();
    bool isEditingName() const { return editingName_; }
    void stopTextEditing();

    void render(ShaderProgram& uiShader, int screenW, int screenH, double mouseX, double mouseY) const;

    unsigned int selectedSeed() const { return selectedSeed_; }
    const std::string& selectedWorldName() const { return selectedWorldName_; }
    Tab activeTab() const { return activeTab_; }
    bool isLaunchSequenceActive() const { return launchActive_; }

private:
    struct RectF {
        float x = 0.0f;
        float y = 0.0f;
        float w = 0.0f;
        float h = 0.0f;
    };

    struct Sparkle {
        float ux;
        float uy;
        int size;
        glm::vec4 color;
    };

    struct BgStar {
        float nx;
        float ny;
        int size;
    };

    static constexpr int WATCH_TEX_SIZE = 192;
    static constexpr int SUBDIAL_TEX_SIZE = 64;
    static constexpr float LAUNCH_GLOW_DURATION = 0.9f;

    int screenW_ = 1280;
    int screenH_ = 720;
    float elapsedSec_ = 0.0f;
    bool hasLastElapsed_ = false;

    GLuint quadVao_ = 0;
    GLuint quadVbo_ = 0;
    mutable GLuint watchTex_ = 0;
    mutable GLuint subdialTex_ = 0;
    mutable Tab cachedTexTab_ = Tab::Info;
    mutable bool texDirty_ = true;

    Tab activeTab_ = Tab::Info;
    float pointerRad_ = 0.0f;
    float targetPointerRad_ = 0.0f;

    // حالة فتح وطيّ لوحة PANEL في منتصف اليمين
    bool panelExpanded_ = false;
    float panelExpandAnim_ = 0.0f; // 0.0 = زر PANEL مطوي، 1.0 = لوحة مفتوحة بالكامل

    // حالة مشهد التوهج عند بدء اللعب (0.9s)
    bool launchActive_ = false;
    float launchTimer_ = 0.0f;
    float launchGlow_ = 0.0f;
    bool launchReadyToEnter_ = false;

    std::vector<WorldPreset> worlds_;
    int selectedIndex_ = 0;
    int scrollOffset_ = 0;
    unsigned int selectedSeed_ = 2026u;
    std::string selectedWorldName_ = "CRESCENT WORLD";
    unsigned int nextCustomSeed_ = 7042u;
    unsigned int customCounter_ = 1u;

    // خانة اسم العالم الجديد وتعديل الاسم
    std::string draftWorldName_ = "NEW WORLD 1";
    bool editingName_ = false;

    std::vector<Sparkle> sparkles_;
    std::vector<BgStar> bgStars_;

    // هندسة الساعة الفلكية العملاقة على اليسار
    float watchCx_ = 0.0f;
    float watchCy_ = 0.0f;
    float watchR_ = 0.0f;
    float dialR_ = 0.0f;

    // هندسة ساعة البوصلة الفرعية الدائرية داخل الميناء
    float subCx_ = 0.0f;
    float subCy_ = 0.0f;
    float subR_ = 0.0f;

    // زر PANEL المطوي في منتصف الجانب الأيمن
    RectF collapsedPanelBtnRect_{};

    // لوحة اليمين المفتوحة
    RectF panelRect_{};
    RectF tabRects_[4]{};
    RectF collapseBtnRect_{};
    RectF exitCornerRect_{};
    RectF contentBoxRect_{};

    // عناصر تبويب العوالم (Worlds)
    RectF nameInputRect_{};
    RectF renameBtnRect_{};
    RectF createWorldRect_{};
    RectF deleteWorldRect_{};
    RectF scrollUpRect_{};
    RectF scrollDownRect_{};
    RectF worldRowRects_[3]{};

    // زر بدء اللعب الكبير في أسفل اللوحة
    RectF startBtnRect_{};

    int64_t activeFingerId_ = -1;
    float fingerDownPx_ = 0.0f;
    float fingerDownPy_ = 0.0f;

    static bool contains(const RectF& r, float px, float py);
    static float targetAngleForTab(Tab t);
    void selectTab(Tab t);
    void setPanelExpanded(bool expanded);
    void beginLaunchSequence();
    void syncSelectedWorld(int idx);
    void ensureSelectionVisible();
    void scrollWorlds(int deltaRows);
    void createNewWorldPreset();
    void renameSelectedWorld();
    void deleteSelectedWorld();
    void setEditingName(bool enable);
    Action evaluatePointClick(float px, float py, int screenW, int screenH);

    void rebuildWatchTexture(Tab tab) const;
    void rebuildSubdialTexture(Tab tab) const;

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

    void drawTexturedQuad(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        GLuint texId,
        float x,
        float y,
        float w,
        float h,
        const glm::vec4& tint
    ) const;

    void drawFrameBox(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const RectF& r,
        const glm::vec4& fillCol,
        const glm::vec4& borderCol,
        const glm::vec4& outlineCol,
        float borderPx
    ) const;

    // خط بكسلي 5x7
    static const uint8_t* glyph5x7(char c);
    float measureText5x7(const std::string& text, float pxSize, float letterSpacingPx = 1.5f) const;
    void drawText5x7(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const std::string& text,
        float x,
        float y,
        float pxSize,
        const glm::vec4& color,
        float maxWidth = -1.0f,
        float letterSpacingPx = 1.5f
    ) const;
    void drawCenteredText5x7(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const std::string& text,
        const RectF& box,
        float pxSize,
        const glm::vec4& color
    ) const;

    void drawRotatedNeedle(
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
    ) const;

    void drawMinecraftArrow(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        float cx,
        float cy,
        float angleRad,
        float radius,
        const glm::vec4& fillCol,
        const glm::vec4& outlineCol
    ) const;

    void drawSeedBars(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const RectF& card,
        unsigned int seed,
        bool selected
    ) const;

    void drawTabSymbol(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const RectF& rect,
        Tab tab,
        bool active
    ) const;

    void drawPlayIcon(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const RectF& btn,
        const glm::vec4& col
    ) const;

    void drawExitDoorIcon(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const RectF& btn,
        const glm::vec4& col
    ) const;

    void drawPlusIcon(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const RectF& btn,
        const glm::vec4& col
    ) const;

    void drawTrashIcon(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const RectF& btn,
        const glm::vec4& col
    ) const;

    void drawChevronIcon(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const RectF& btn,
        bool up,
        const glm::vec4& col
    ) const;

    void drawStarPortalBadge(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        float cx,
        float cy,
        float size,
        const glm::vec4& starCol,
        const glm::vec4& ringCol
    ) const;

    void renderCollapsedPanelButton(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        float mx,
        float my
    ) const;

    void renderExpandedPanel(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        float mx,
        float my
    ) const;

    void renderActiveTabContent(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        float mx,
        float my
    ) const;
};