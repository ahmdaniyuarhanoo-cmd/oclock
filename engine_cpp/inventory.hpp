// inventory.hpp
#pragma once
#include "shader.hpp"
#include "world.hpp"
#include <array>
#if defined(__ANDROID__) || defined(USE_GLES3)
    #include <GLES3/gl3.h>
#else
    #include <GL/glew.h>
#endif

struct SlotItem {
    BlockType type = BlockType::Air;
    int count = 0;
};

struct SlotRect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
};

class Inventory {
public:
    static constexpr int HOTBAR_SIZE = 9;
    static constexpr int MAIN_ROWS = 3;
    static constexpr int MAIN_COLS = 9;
    static constexpr int MAIN_SIZE = MAIN_ROWS * MAIN_COLS; // 27 خانة
    static constexpr int TOTAL_SLOTS = HOTBAR_SIZE + MAIN_SIZE;

    Inventory();
    ~Inventory();

    void initRender();

    int selectedHotbarIndex() const { return selectedIndex_; }
    void setSelectedHotbarIndex(int idx);
    void scrollHotbar(int delta);

    bool isOpen() const { return isOpen_; }
    void toggleOpen();
    void setOpen(bool open);

    BlockType activeBlockType() const;
    bool addItem(BlockType type, int amount = 1);
    bool consumeActiveBlock();

    void handleMouseClick(double mouseX, double mouseY, int screenW, int screenH, bool isPress);
    bool handleHotbarTouch(float px, float py, int winW, int winH);
    void render(ShaderProgram& uiShader, GLuint atlasTex, int screenW, int screenH,
                double mouseX, double mouseY, bool showCrosshair) const;

private:
    std::array<SlotItem, TOTAL_SLOTS> slots_{};
    int selectedIndex_ = 0;
    bool isOpen_ = false;
    int draggedSlot_ = -1;

    GLuint quadVao_ = 0;
    GLuint quadVbo_ = 0;
    
    std::array<SlotRect, HOTBAR_SIZE> computeHotbarRects(int screenW, int screenH) const;
    std::array<SlotRect, MAIN_SIZE> computeMainGridRects(int screenW, int screenH) const;
    void getPanelRect(int screenW, int screenH, float& px, float& py, float& pw, float& ph) const;

    void drawQuad(ShaderProgram& uiShader, float x, float y, float w, float h,
                  float r, float g, float b, float a,
                  bool useTex, float u0, float v0, float u1, float v1) const;
    void drawBorder(ShaderProgram& uiShader, float x, float y, float w, float h, float thickness,
                    float r, float g, float b, float a) const;
};