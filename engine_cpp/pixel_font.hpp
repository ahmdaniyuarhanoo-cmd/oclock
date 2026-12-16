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
#include <utility>
#include <vector>

enum class UiLanguage {
    EN,
    AR
};

class PixelFont {
public:
    struct Glyph8x8 {
        std::array<uint8_t, 8> rows{};
    };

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
    float lineHeight(float scale) const { return 9.0f * scale; }

private:
    GLuint glyphTex_ = 0;
    GLuint quadVao_ = 0;
    GLuint quadVbo_ = 0;

    static std::vector<uint32_t> decodeUtf8(const std::string& s);
    static bool isArabicCodepoint(uint32_t cp);
    static bool isArabicTransparent(uint32_t cp);
    static bool connectsRight(uint32_t cp);
    static bool connectsLeft(uint32_t cp);

    static std::vector<std::pair<uint32_t, int>> shapeArabicLine(const std::vector<uint32_t>& cps);
    static Glyph8x8 getGlyph(uint32_t cp, int joinForm);

    void drawGlyphQuad(
        ShaderProgram& uiShader,
        int screenW,
        int screenH,
        float x,
        float y,
        float w,
        float h,
        int glyphIndex,
        const glm::vec4& color
    ) const;
};