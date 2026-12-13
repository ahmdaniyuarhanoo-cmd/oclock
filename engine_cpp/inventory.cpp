// inventory.cpp
#include "inventory.hpp"
#include <algorithm>
#include <cmath>

Inventory::Inventory() {
    slots_[0] = {BlockType::Grass, 64};
    slots_[1] = {BlockType::Stone, 64};
    slots_[2] = {BlockType::Sand, 64};
    slots_[3] = {BlockType::Amber, 64};
    slots_[4] = {BlockType::Crystal, 64};
    slots_[5] = {BlockType::MicroCore, 64};

    slots_[9]  = {BlockType::Grass, 32};
    slots_[10] = {BlockType::Crystal, 24};
    slots_[11] = {BlockType::Amber, 18};
    slots_[12] = {BlockType::Sand, 40};
}

Inventory::~Inventory() {
    if (quadVbo_ != 0) glDeleteBuffers(1, &quadVbo_);
    if (quadVao_ != 0) glDeleteVertexArrays(1, &quadVao_);
}

void Inventory::initRender() {
    const float verts[] = {
        0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 0.0f, 1.0f, 0.0f,
        1.0f, 1.0f, 1.0f, 1.0f,

        0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 1.0f, 1.0f, 1.0f,
        0.0f, 1.0f, 0.0f, 1.0f
    };

    glGenVertexArrays(1, &quadVao_);
    glGenBuffers(1, &quadVbo_);
    glBindVertexArray(quadVao_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));

    glBindVertexArray(0);
}

void Inventory::setSelectedHotbarIndex(int idx) {
    if (idx >= 0 && idx < HOTBAR_SIZE) {
        selectedIndex_ = idx;
    }
}

void Inventory::scrollHotbar(int delta) {
    if (delta == 0) return;
    int next = (selectedIndex_ - delta) % HOTBAR_SIZE;
    if (next < 0) next += HOTBAR_SIZE;
    selectedIndex_ = next;
}

void Inventory::toggleOpen() {
    isOpen_ = !isOpen_;
    if (!isOpen_) draggedSlot_ = -1;
}

void Inventory::setOpen(bool open) {
    isOpen_ = open;
    if (!isOpen_) draggedSlot_ = -1;
}

BlockType Inventory::activeBlockType() const {
    const SlotItem& item = slots_[selectedIndex_];
    if (item.count > 0 && item.type != BlockType::Air) {
        return item.type;
    }
    return BlockType::Air;
}

bool Inventory::addItem(BlockType type, int amount) {
    if (type == BlockType::Air || amount <= 0) return false;

    for (int i = 0; i < TOTAL_SLOTS; ++i) {
        if (slots_[i].type == type && slots_[i].count > 0 && slots_[i].count < 99) {
            int canAdd = std::min(amount, 99 - slots_[i].count);
            slots_[i].count += canAdd;
            amount -= canAdd;
            if (amount <= 0) return true;
        }
    }

    for (int i = 0; i < TOTAL_SLOTS; ++i) {
        if (slots_[i].count <= 0 || slots_[i].type == BlockType::Air) {
            int put = std::min(amount, 99);
            slots_[i].type = type;
            slots_[i].count = put;
            amount -= put;
            if (amount <= 0) return true;
        }
    }

    return amount <= 0;
}

bool Inventory::consumeActiveBlock() {
    SlotItem& item = slots_[selectedIndex_];
    if (item.type == BlockType::Air || item.count <= 0) return false;
    item.count -= 1;
    if (item.count <= 0) {
        item.count = 0;
        item.type = BlockType::Air;
    }
    return true;
}

std::array<SlotRect, Inventory::HOTBAR_SIZE> Inventory::computeHotbarRects(int screenW, int screenH) const {
    std::array<SlotRect, HOTBAR_SIZE> rects{};
    float slotSize = std::clamp(screenW * 0.044f, 44.0f, 64.0f);
    float gap = 6.0f;
    float totalW = HOTBAR_SIZE * slotSize + (HOTBAR_SIZE - 1) * gap;
    float startX = (screenW - totalW) * 0.5f;
    float y = screenH - slotSize - 18.0f;

    for (int i = 0; i < HOTBAR_SIZE; ++i) {
        rects[i] = {startX + i * (slotSize + gap), y, slotSize, slotSize};
    }
    return rects;
}

void Inventory::getPanelRect(int screenW, int screenH, float& px, float& py, float& pw, float& ph) const {
    float slotSize = std::clamp(screenW * 0.044f, 44.0f, 64.0f);
    float gap = 6.0f;
    float pad = 18.0f;
    float gridW = MAIN_COLS * slotSize + (MAIN_COLS - 1) * gap;
    float gridH = (MAIN_ROWS + 1) * slotSize + MAIN_ROWS * gap + 18.0f;
    pw = gridW + pad * 2.0f;
    ph = gridH + pad * 2.0f;
    px = (screenW - pw) * 0.5f;
    py = (screenH - ph) * 0.5f;
}

std::array<SlotRect, Inventory::MAIN_SIZE> Inventory::computeMainGridRects(int screenW, int screenH) const {
    std::array<SlotRect, MAIN_SIZE> rects{};
    float slotSize = std::clamp(screenW * 0.044f, 44.0f, 64.0f);
    float gap = 6.0f;
    float pad = 18.0f;
    float px, py, pw, ph;
    getPanelRect(screenW, screenH, px, py, pw, ph);

    float startX = px + pad;
    float startY = py + pad;
    for (int r = 0; r < MAIN_ROWS; ++r) {
        for (int c = 0; c < MAIN_COLS; ++c) {
            int idx = r * MAIN_COLS + c;
            rects[idx] = {
                startX + c * (slotSize + gap),
                startY + r * (slotSize + gap),
                slotSize,
                slotSize
            };
        }
    }
    return rects;
}

void Inventory::handleMouseClick(double mouseX, double mouseY, int screenW, int screenH, bool isPress) {
    if (!isOpen_) return;

    float mx = static_cast<float>(mouseX);
    float my = static_cast<float>(mouseY);

    auto hb = computeHotbarRects(screenW, screenH);
    auto mainGrid = computeMainGridRects(screenW, screenH);

    auto findSlotAt = [&](float x, float y) -> int {
        for (int i = 0; i < HOTBAR_SIZE; ++i) {
            if (x >= hb[i].x && x <= hb[i].x + hb[i].w && y >= hb[i].y && y <= hb[i].y + hb[i].h) {
                return i;
            }
        }
        for (int i = 0; i < MAIN_SIZE; ++i) {
            if (x >= mainGrid[i].x && x <= mainGrid[i].x + mainGrid[i].w &&
                y >= mainGrid[i].y && y <= mainGrid[i].y + mainGrid[i].h) {
                return HOTBAR_SIZE + i;
            }
        }
        return -1;
    };

    int hitSlot = findSlotAt(mx, my);

    if (isPress) {
        if (hitSlot != -1 && slots_[hitSlot].count > 0 && slots_[hitSlot].type != BlockType::Air) {
            draggedSlot_ = hitSlot;
        }
    } else {
        if (draggedSlot_ != -1 && hitSlot != -1 && hitSlot != draggedSlot_) {
            std::swap(slots_[draggedSlot_], slots_[hitSlot]);
        }
        draggedSlot_ = -1;
    }
}

bool Inventory::handleHotbarTouch(float px, float py, int winW, int winH) {
    if (isOpen_) return false;

    auto hb = computeHotbarRects(winW, winH);
    const float padX = 4.0f;
    const float padY = 10.0f;

    for (int i = 0; i < HOTBAR_SIZE; ++i) {
        const SlotRect& r = hb[i];
        if (px >= r.x - padX && px <= r.x + r.w + padX &&
            py >= r.y - padY && py <= r.y + r.h + padY) {
            selectedIndex_ = i;
            return true;
        }
    }
    return false;
}

void Inventory::drawQuad(ShaderProgram& uiShader, float x, float y, float w, float h,
                       float r, float g, float b, float a,
                       bool useTex, float u0, float v0, float u1, float v1) const {
    uiShader.setVec4("uPosSize", x, y, w, h);
    uiShader.setVec4("uColor", r, g, b, a);
    uiShader.setVec4("uUVRect", u0, v0, u1, v1);
    uiShader.setInt("uUseTexture", useTex ? 1 : 0);

    glBindVertexArray(quadVao_);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
}

void Inventory::drawBorder(ShaderProgram& uiShader, float x, float y, float w, float h, float t,
                         float r, float g, float b, float a) const {
    drawQuad(uiShader, x, y, w, t, r, g, b, a, false, 0, 0, 1, 1);
    drawQuad(uiShader, x, y + h - t, w, t, r, g, b, a, false, 0, 0, 1, 1);
    drawQuad(uiShader, x, y + t, t, h - 2.0f * t, r, g, b, a, false, 0, 0, 1, 1);
    drawQuad(uiShader, x + w - t, y + t, t, h - 2.0f * t, r, g, b, a, false, 0, 0, 1, 1);
}

void Inventory::render(ShaderProgram& uiShader, GLuint atlasTex, int screenW, int screenH,
                       double mouseX, double mouseY, bool showCrosshair) const {
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    uiShader.use();
    uiShader.setVec2("uScreenSize", static_cast<float>(screenW), static_cast<float>(screenH));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, atlasTex);
    uiShader.setInt("uAtlas", 0);

    // علامة الزائد (+) تظهر فقط في منظور الشخص الأول وعند إغلاق الحقيبة
    if (!isOpen_ && showCrosshair) {
        float cx = screenW * 0.5f;
        float cy = screenH * 0.5f;
        drawQuad(uiShader, cx - 8.0f, cy - 1.5f, 16.0f, 3.0f, 1.0f, 1.0f, 1.0f, 0.85f, false, 0, 0, 1, 1);
        drawQuad(uiShader, cx - 1.5f, cy - 8.0f, 3.0f, 16.0f, 1.0f, 1.0f, 1.0f, 0.85f, false, 0, 0, 1, 1);
    }

    if (isOpen_) {
        drawQuad(uiShader, 0.0f, 0.0f, static_cast<float>(screenW), static_cast<float>(screenH),
                 0.05f, 0.09f, 0.16f, 0.45f, false, 0, 0, 1, 1);

        float px, py, pw, ph;
        getPanelRect(screenW, screenH, px, py, pw, ph);
        drawQuad(uiShader, px, py, pw, ph, 0.10f, 0.18f, 0.30f, 0.78f, false, 0, 0, 1, 1);
        drawBorder(uiShader, px, py, pw, ph, 3.0f, 0.28f, 0.82f, 0.96f, 0.92f);

        auto mainGrid = computeMainGridRects(screenW, screenH);
        for (int i = 0; i < MAIN_SIZE; ++i) {
            const SlotRect& r = mainGrid[i];
            const SlotItem& item = slots_[HOTBAR_SIZE + i];
            drawQuad(uiShader, r.x, r.y, r.w, r.h, 0.15f, 0.27f, 0.42f, 0.72f, false, 0, 0, 1, 1);
            drawBorder(uiShader, r.x, r.y, r.w, r.h, 2.0f, 0.45f, 0.86f, 0.98f, 0.65f);

            if (item.count > 0 && item.type != BlockType::Air) {
                glm::vec2 uv0 = World::tileUV(item.type, 0.0f, 0.0f);
                glm::vec2 uv1 = World::tileUV(item.type, 1.0f, 1.0f);
                float pad = r.w * 0.16f;
                drawQuad(uiShader, r.x + pad, r.y + pad, r.w - 2.0f * pad, r.h - 2.0f * pad,
                         1.0f, 1.0f, 1.0f, 1.0f, true, uv0.x, uv0.y, uv1.x, uv1.y);
            }
        }
    }

    auto hb = computeHotbarRects(screenW, screenH);
    for (int i = 0; i < HOTBAR_SIZE; ++i) {
        const SlotRect& r = hb[i];
        const SlotItem& item = slots_[i];
        bool active = (i == selectedIndex_);

        if (active) {
            drawQuad(uiShader, r.x - 2.0f, r.y - 2.0f, r.w + 4.0f, r.h + 4.0f,
                     0.18f, 0.34f, 0.52f, 0.88f, false, 0, 0, 1, 1);
            drawBorder(uiShader, r.x - 2.0f, r.y - 2.0f, r.w + 4.0f, r.h + 4.0f, 3.0f,
                       1.0f, 0.84f, 0.24f, 1.0f);
        } else {
            drawQuad(uiShader, r.x, r.y, r.w, r.h,
                     0.09f, 0.17f, 0.28f, 0.72f, false, 0, 0, 1, 1);
            drawBorder(uiShader, r.x, r.y, r.w, r.h, 2.0f,
                       0.32f, 0.78f, 0.95f, 0.75f);
        }

        if (item.count > 0 && item.type != BlockType::Air) {
            glm::vec2 uv0 = World::tileUV(item.type, 0.0f, 0.0f);
            glm::vec2 uv1 = World::tileUV(item.type, 1.0f, 1.0f);
            float pad = r.w * 0.16f;
            drawQuad(uiShader, r.x + pad, r.y + pad, r.w - 2.0f * pad, r.h - 2.0f * pad,
                     1.0f, 1.0f, 1.0f, 1.0f, true, uv0.x, uv0.y, uv1.x, uv1.y);
        }
    }

    if (isOpen_ && draggedSlot_ != -1 && slots_[draggedSlot_].count > 0) {
        float sz = std::clamp(screenW * 0.042f, 40.0f, 58.0f);
        float dx = static_cast<float>(mouseX) - sz * 0.5f;
        float dy = static_cast<float>(mouseY) - sz * 0.5f;
        glm::vec2 uv0 = World::tileUV(slots_[draggedSlot_].type, 0.0f, 0.0f);
        glm::vec2 uv1 = World::tileUV(slots_[draggedSlot_].type, 1.0f, 1.0f);
        drawQuad(uiShader, dx, dy, sz, sz, 1.0f, 1.0f, 1.0f, 0.92f, true, uv0.x, uv0.y, uv1.x, uv1.y);
        drawBorder(uiShader, dx, dy, sz, sz, 2.0f, 1.0f, 0.92f, 0.45f, 1.0f);
    }

    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}