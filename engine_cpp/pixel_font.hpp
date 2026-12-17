#pragma once

#include "shader.hpp"

#if defined(__ANDROID__) || defined(USE_GLES3)
#include <GLES3/gl3.h>
#else
#include <GL/glew.h>
#endif

#include <glm/glm.hpp>
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

enum class UiLanguage {
    EN,
    AR
};

class PixelFont {
public:
    // شبكة بكسلية أساسية 10x12 لكل شكل حرف (أول / وسط / آخر / مفرد / لا)
    // كل قيمة في الصف تمثل بتاً بعرض 10 أعمدة (البت 9 أقصى اليمين، البت 0 أقصى اليسار)
    static constexpr int GLYPH_W = 10;
    static constexpr int GLYPH_H = 12;
    static constexpr int BASELINE_ROW = 8;

    struct GlyphBitmap {
        uint8_t width = GLYPH_W;
        uint8_t height = GLYPH_H;
        int8_t advancePx = GLYPH_W;
        std::array<uint16_t, GLYPH_H> rows{};
    };

    using Glyph8x8 = GlyphBitmap;

    PixelFont() = default;
    ~PixelFont();

    PixelFont(const PixelFont&) = delete;
    PixelFont& operator=(const PixelFont&) = delete;

    bool init();

    void drawText(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        const std::string& utf8Text,
        float x,
        float y,
        float scale,
        const glm::vec4& color,
        bool alignRight = false
    ) const;

    float measureTextWidth(const std::string& utf8Text, float scale) const;
    float lineHeight(float scale) const { return static_cast<float>(GLYPH_H + 2) * scale; }

private:
    struct ShapedToken {
        uint32_t codepoint = 0;
        bool isRTL = false;
    };

    struct AtlasEntry {
        float u0 = 0.0f;
        float v0 = 0.0f;
        float u1 = 1.0f;
        float v1 = 1.0f;
        float widthPx = static_cast<float>(GLYPH_W);
        float heightPx = static_cast<float>(GLYPH_H);
        float advancePx = static_cast<float>(GLYPH_W);
    };

    GLuint glyphTex_ = 0;
    GLuint quadVao_ = 0;
    GLuint quadVbo_ = 0;

    int atlasCols_ = 16;
    int atlasRows_ = 16;
    std::unordered_map<uint32_t, int> slotByKey_;
    std::vector<AtlasEntry> entries_;

    static std::vector<uint32_t> decodeUtf8(const std::string& s);
    static bool isArabicCodepoint(uint32_t cp);
    static bool isArabicTransparent(uint32_t cp);
    static bool connectsRight(uint32_t cp);
    static bool connectsLeft(uint32_t cp);

    // 0 = مفرد (Isolated), 1 = أول (Initial), 2 = وسط (Medial), 3 = آخر (Final)
    static int resolveJoinForm(bool prevLinks, bool nextLinks);
    static uint32_t normalizeArabicBase(uint32_t cp);
    static bool tryMatchLamAlef(uint32_t lamCp, uint32_t alefCp, bool prevLinks, uint32_t& outLigatureCp);

    static std::vector<ShapedToken> shapeArabicLine(const std::vector<uint32_t>& cps);

    static GlyphBitmap makeAsciiPixelGlyph(char c);
    static GlyphBitmap makeArabicPixelGlyph(uint32_t cp, int joinForm);

    const AtlasEntry* findEntry(uint32_t shapedCp) const;

    void drawGlyphQuad(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        float x,
        float y,
        float w,
        float h,
        const AtlasEntry& entry,
        const glm::vec4& color
    ) const;
};