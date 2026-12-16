// pixel_font.cpp
#include "pixel_font.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace {

struct FontVert {
    float x;
    float y;
    float u;
    float v;
};

constexpr int ATLAS_COLS = 16;
constexpr int ATLAS_ROWS = 16;
constexpr int GLYPH_PX = 8;

PixelFont::Glyph8x8 makeAsciiGlyph(char c) {
    PixelFont::Glyph8x8 g{};
    switch (c) {
        case 'A': case 'a': g.rows = {0x18,0x24,0x42,0x7E,0x42,0x42,0x42,0x00}; break;
        case 'B': case 'b': g.rows = {0x7C,0x42,0x42,0x7C,0x42,0x42,0x7C,0x00}; break;
        case 'C': case 'c': g.rows = {0x3C,0x42,0x40,0x40,0x40,0x42,0x3C,0x00}; break;
        case 'D': case 'd': g.rows = {0x78,0x44,0x42,0x42,0x42,0x44,0x78,0x00}; break;
        case 'E': case 'e': g.rows = {0x7E,0x40,0x40,0x78,0x40,0x40,0x7E,0x00}; break;
        case 'F': case 'f': g.rows = {0x7E,0x40,0x40,0x78,0x40,0x40,0x40,0x00}; break;
        case 'G': case 'g': g.rows = {0x3C,0x42,0x40,0x4E,0x42,0x42,0x3C,0x00}; break;
        case 'H': case 'h': g.rows = {0x42,0x42,0x42,0x7E,0x42,0x42,0x42,0x00}; break;
        case 'I': case 'i': g.rows = {0x3E,0x08,0x08,0x08,0x08,0x08,0x3E,0x00}; break;
        case 'J': case 'j': g.rows = {0x1E,0x04,0x04,0x04,0x44,0x44,0x38,0x00}; break;
        case 'K': case 'k': g.rows = {0x44,0x48,0x50,0x60,0x50,0x48,0x44,0x00}; break;
        case 'L': case 'l': g.rows = {0x40,0x40,0x40,0x40,0x40,0x40,0x7E,0x00}; break;
        case 'M': case 'm': g.rows = {0x42,0x66,0x5A,0x42,0x42,0x42,0x42,0x00}; break;
        case 'N': case 'n': g.rows = {0x42,0x62,0x52,0x4A,0x46,0x42,0x42,0x00}; break;
        case 'O': case 'o': g.rows = {0x3C,0x42,0x42,0x42,0x42,0x42,0x3C,0x00}; break;
        case 'P': case 'p': g.rows = {0x7C,0x42,0x42,0x7C,0x40,0x40,0x40,0x00}; break;
        case 'Q': case 'q': g.rows = {0x3C,0x42,0x42,0x42,0x52,0x4A,0x34,0x00}; break;
        case 'R': case 'r': g.rows = {0x7C,0x42,0x42,0x7C,0x50,0x48,0x44,0x00}; break;
        case 'S': case 's': g.rows = {0x3C,0x42,0x40,0x3C,0x02,0x42,0x3C,0x00}; break;
        case 'T': case 't': g.rows = {0x7F,0x08,0x08,0x08,0x08,0x08,0x08,0x00}; break;
        case 'U': case 'u': g.rows = {0x42,0x42,0x42,0x42,0x42,0x42,0x3C,0x00}; break;
        case 'V': case 'v': g.rows = {0x42,0x42,0x42,0x42,0x24,0x24,0x18,0x00}; break;
        case 'W': case 'w': g.rows = {0x42,0x42,0x42,0x42,0x5A,0x66,0x42,0x00}; break;
        case 'X': case 'x': g.rows = {0x42,0x24,0x18,0x18,0x24,0x42,0x00,0x00}; break;
        case 'Y': case 'y': g.rows = {0x44,0x44,0x28,0x10,0x10,0x10,0x10,0x00}; break;
        case 'Z': case 'z': g.rows = {0x7E,0x04,0x08,0x10,0x20,0x40,0x7E,0x00}; break;
        case '0': g.rows = {0x3C,0x46,0x4A,0x52,0x62,0x42,0x3C,0x00}; break;
        case '1': g.rows = {0x18,0x28,0x08,0x08,0x08,0x08,0x3E,0x00}; break;
        case '2': g.rows = {0x3C,0x42,0x02,0x1C,0x20,0x40,0x7E,0x00}; break;
        case '3': g.rows = {0x3C,0x42,0x02,0x1C,0x02,0x42,0x3C,0x00}; break;
        case '4': g.rows = {0x0C,0x14,0x24,0x44,0x7E,0x04,0x04,0x00}; break;
        case '5': g.rows = {0x7E,0x40,0x7C,0x02,0x02,0x42,0x3C,0x00}; break;
        case '6': g.rows = {0x1C,0x20,0x40,0x7C,0x42,0x42,0x3C,0x00}; break;
        case '7': g.rows = {0x7E,0x02,0x04,0x08,0x10,0x10,0x10,0x00}; break;
        case '8': g.rows = {0x3C,0x42,0x42,0x3C,0x42,0x42,0x3C,0x00}; break;
        case '9': g.rows = {0x3C,0x42,0x42,0x3E,0x02,0x04,0x38,0x00}; break;
        case '/': g.rows = {0x02,0x04,0x08,0x10,0x20,0x40,0x00,0x00}; break;
        case '-': g.rows = {0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00}; break;
        case '_': g.rows = {0x00,0x00,0x00,0x00,0x00,0x00,0x7E,0x00}; break;
        case ':': g.rows = {0x00,0x18,0x18,0x00,0x18,0x18,0x00,0x00}; break;
        case '.': g.rows = {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00}; break;
        case '!': g.rows = {0x18,0x18,0x18,0x18,0x18,0x00,0x18,0x00}; break;
        case ' ':
        default:  g.rows = {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}; break;
    }
    return g;
}

// أشكال بكسلية عربية متصلة تمتد أفقياً من اليمين (بت 7) إلى اليسار (بت 0) على خط القاعدة (الصف 5)
PixelFont::Glyph8x8 makeArabicGlyph(uint32_t cp, int joinForm) {
    PixelFont::Glyph8x8 g{};
    const bool linkR = (joinForm == 2 || joinForm == 3); // يتصل باليمين
    const bool linkL = (joinForm == 1 || joinForm == 2); // يتصل باليسار
    const bool isTaaMarbuta = (cp == 0x0629);

    if (cp == 0x0623 || cp == 0x0625 || cp == 0x0622) cp = 0x0627;
    if (cp == 0x0649) cp = 0x064A;
    if (cp == 0x0629) cp = 0x0647;

    // جسر أفقياً ممتد ليضمن عدم وجود فراغات بين الحروف المتصلة
    const uint8_t bridgeR = linkR ? 0xF0 : 0x00;
    const uint8_t bridgeL = linkL ? 0x0F : 0x00;
    const uint8_t baseLine = 0x7E | bridgeR | bridgeL;

    switch (cp) {
        case 0x0627: // ا
            g.rows[0] = 0x18;
            g.rows[1] = 0x18;
            g.rows[2] = 0x18;
            g.rows[3] = 0x18;
            g.rows[4] = 0x18;
            g.rows[5] = 0x18 | bridgeR;
            break;

        case 0x0628: // ب
        case 0x062A: // ت
        case 0x062B: // ث
            g.rows[5] = baseLine;
            if (cp == 0x0628) {
                g.rows[7] = 0x18;
            } else if (cp == 0x062A) {
                g.rows[2] = 0x24;
                g.rows[3] = 0x24;
            } else {
                g.rows[1] = 0x18;
                g.rows[2] = 0x24;
            }
            break;

        case 0x062C: // ج
        case 0x062D: // ح
        case 0x062E: // خ
            g.rows[3] = 0x3C | bridgeL;
            g.rows[4] = 0x04;
            g.rows[5] = 0x38 | bridgeR | bridgeL;
            g.rows[6] = 0x24;
            g.rows[7] = 0x18;
            if (cp == 0x062C) g.rows[5] |= 0x10;
            else if (cp == 0x062E) g.rows[1] = 0x18;
            break;

        case 0x062F: // د
        case 0x0630: // ذ
            g.rows[2] = 0x18;
            g.rows[3] = 0x0C;
            g.rows[4] = 0x06;
            g.rows[5] = 0x7E | bridgeR;
            if (cp == 0x0630) g.rows[1] = 0x18;
            break;

        case 0x0631: // ر
        case 0x0632: // ز
            g.rows[4] = 0x18 | bridgeR;
            g.rows[5] = 0x0C;
            g.rows[6] = 0x18;
            g.rows[7] = 0x30;
            if (cp == 0x0632) g.rows[2] = 0x18;
            break;

        case 0x0633: // س
        case 0x0634: // ش
            g.rows[4] = 0x54;
            g.rows[5] = baseLine;
            g.rows[6] = 0x40;
            g.rows[7] = 0x3C;
            if (cp == 0x0634) {
                g.rows[1] = 0x18;
                g.rows[2] = 0x24;
            }
            break;

        case 0x0635: // ص
        case 0x0636: // ض
            g.rows[3] = 0x3C;
            g.rows[4] = 0x42;
            g.rows[5] = baseLine;
            g.rows[6] = 0x40;
            g.rows[7] = 0x3C;
            if (cp == 0x0636) g.rows[1] = 0x18;
            break;

        case 0x0637: // ط
        case 0x0638: // ظ
            g.rows[1] = 0x20;
            g.rows[2] = 0x20;
            g.rows[3] = 0x20;
            g.rows[4] = 0x3C;
            g.rows[5] = baseLine;
            if (cp == 0x0638) g.rows[1] |= 0x08;
            break;

        case 0x0639: // ع
        case 0x063A: // غ
            g.rows[3] = 0x3C;
            g.rows[4] = 0x20;
            g.rows[5] = 0x3E | bridgeR | bridgeL;
            g.rows[6] = 0x24;
            g.rows[7] = 0x18;
            if (cp == 0x063A) g.rows[1] = 0x20;
            break;

        case 0x0641: // ف
            g.rows[2] = 0x18;
            g.rows[3] = 0x3C;
            g.rows[4] = 0x24;
            g.rows[5] = baseLine;
            g.rows[6] = 0x40;
            g.rows[7] = 0x3C;
            g.rows[1] = 0x18;
            break;

        case 0x0642: // ق
            g.rows[2] = 0x18;
            g.rows[3] = 0x3C;
            g.rows[4] = 0x24;
            g.rows[5] = baseLine;
            g.rows[6] = 0x42;
            g.rows[7] = 0x3C;
            g.rows[1] = 0x24;
            break;

        case 0x0643: // ك
            g.rows[1] = 0x08;
            g.rows[2] = 0x10;
            g.rows[3] = 0x20;
            g.rows[4] = 0x10;
            g.rows[5] = baseLine;
            break;

        case 0x0644: // ل
            g.rows[0] = 0x20;
            g.rows[1] = 0x20;
            g.rows[2] = 0x20;
            g.rows[3] = 0x20;
            g.rows[4] = 0x20;
            g.rows[5] = 0x3E | bridgeR | bridgeL;
            g.rows[6] = 0x20;
            g.rows[7] = 0x1C;
            break;

        case 0x0645: // م
            g.rows[4] = 0x3C;
            g.rows[5] = baseLine;
            g.rows[6] = 0x20;
            g.rows[7] = 0x20;
            break;

        case 0x0646: // ن
            g.rows[2] = 0x18;
            g.rows[4] = 0x42 | bridgeR | bridgeL;
            g.rows[5] = 0x42 | bridgeR | bridgeL;
            g.rows[6] = 0x42;
            g.rows[7] = 0x3C;
            break;

        case 0x0647: // ه / ة
            g.rows[3] = 0x18;
            g.rows[4] = 0x3C;
            g.rows[5] = 0x42 | bridgeR | (linkL ? bridgeL : 0x00);
            g.rows[6] = 0x42;
            g.rows[7] = 0x3C;
            if (isTaaMarbuta) g.rows[1] = 0x24;
            break;

        case 0x0648: // و
            g.rows[3] = 0x3C;
            g.rows[4] = 0x24;
            g.rows[5] = 0x3E | bridgeR;
            g.rows[6] = 0x08;
            g.rows[7] = 0x38;
            break;

        case 0x064A: // ي
            g.rows[4] = 0x42 | bridgeR | bridgeL;
            g.rows[5] = 0x42 | bridgeR | bridgeL;
            g.rows[6] = 0x40;
            g.rows[7] = 0x7E;
            break;

        default:
            g.rows = {0x3C,0x42,0x42,0x42,0x42,0x42,0x3C,0x00};
            break;
    }
    return g;
}

} // namespace

PixelFont::~PixelFont() {
    if (quadVbo_ != 0) glDeleteBuffers(1, &quadVbo_);
    if (quadVao_ != 0) glDeleteVertexArrays(1, &quadVao_);
    if (glyphTex_ != 0) glDeleteTextures(1, &glyphTex_);
}

bool PixelFont::init() {
    const FontVert verts[6] = {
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
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(FontVert), reinterpret_cast<const void*>(offsetof(FontVert, x)));

    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(FontVert), reinterpret_cast<const void*>(offsetof(FontVert, u)));

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    const int atlasW = ATLAS_COLS * GLYPH_PX;
    const int atlasH = ATLAS_ROWS * GLYPH_PX;
    std::vector<uint8_t> pixels(atlasW * atlasH * 4, 0);

    auto writeGlyphToAtlas = [&](int idx, const Glyph8x8& g) {
        int gx = idx % ATLAS_COLS;
        int gy = idx / ATLAS_COLS;
        int ox = gx * GLYPH_PX;
        int oy = gy * GLYPH_PX;
        for (int r = 0; r < GLYPH_PX; ++r) {
            for (int c = 0; c < GLYPH_PX; ++c) {
                bool on = ((g.rows[r] >> (7 - c)) & 1u) != 0;
                int pIdx = ((oy + r) * atlasW + (ox + c)) * 4;
                pixels[pIdx + 0] = 255;
                pixels[pIdx + 1] = 255;
                pixels[pIdx + 2] = 255;
                pixels[pIdx + 3] = on ? 255 : 0;
            }
        }
    };

    for (int i = 0; i < 128; ++i) {
        writeGlyphToAtlas(i, makeAsciiGlyph(static_cast<char>(i)));
    }

    static const std::array<uint32_t, 22> arabicBase = {
        0x0627, 0x0628, 0x062A, 0x062B, 0x062C, 0x062D, 0x062E,
        0x062F, 0x0630, 0x0631, 0x0632, 0x0633, 0x0634, 0x0635,
        0x0636, 0x0637, 0x0638, 0x0639, 0x063A, 0x0641, 0x0642, 0x0643
    };
    int slot = 128;
    for (uint32_t cp : arabicBase) {
        for (int form = 0; form < 4 && slot < 256; ++form) {
            writeGlyphToAtlas(slot++, makeArabicGlyph(cp, form));
        }
    }
    static const std::array<uint32_t, 6> arabicTail = {
        0x0644, 0x0645, 0x0646, 0x0647, 0x0648, 0x064A
    };
    for (uint32_t cp : arabicTail) {
        for (int form = 0; form < 4 && slot < 256; ++form) {
            writeGlyphToAtlas(slot++, makeArabicGlyph(cp, form));
        }
    }

    if (glyphTex_ == 0) glGenTextures(1, &glyphTex_);
    glBindTexture(GL_TEXTURE_2D, glyphTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, atlasW, atlasH, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    return true;
}

std::vector<uint32_t> PixelFont::decodeUtf8(const std::string& s) {
    std::vector<uint32_t> out;
    size_t i = 0;
    while (i < s.size()) {
        uint8_t c = static_cast<uint8_t>(s[i]);
        if (c < 0x80) {
            out.push_back(c);
            i += 1;
        } else if ((c & 0xE0) == 0xC0 && i + 1 < s.size()) {
            uint32_t cp = ((c & 0x1F) << 6) | (static_cast<uint8_t>(s[i + 1]) & 0x3F);
            out.push_back(cp);
            i += 2;
        } else if ((c & 0xF0) == 0xE0 && i + 2 < s.size()) {
            uint32_t cp = ((c & 0x0F) << 12) |
                          ((static_cast<uint8_t>(s[i + 1]) & 0x3F) << 6) |
                          (static_cast<uint8_t>(s[i + 2]) & 0x3F);
            out.push_back(cp);
            i += 3;
        } else if ((c & 0xF8) == 0xF0 && i + 3 < s.size()) {
            uint32_t cp = ((c & 0x07) << 18) |
                          ((static_cast<uint8_t>(s[i + 1]) & 0x3F) << 12) |
                          ((static_cast<uint8_t>(s[i + 2]) & 0x3F) << 6) |
                          (static_cast<uint8_t>(s[i + 3]) & 0x3F);
            out.push_back(cp);
            i += 4;
        } else {
            i += 1;
        }
    }
    return out;
}

bool PixelFont::isArabicCodepoint(uint32_t cp) {
    return (cp >= 0x0600 && cp <= 0x06FF) || (cp >= 0x0750 && cp <= 0x077F);
}

bool PixelFont::isArabicTransparent(uint32_t cp) {
    return (cp >= 0x064B && cp <= 0x065F) || cp == 0x0670;
}

bool PixelFont::connectsRight(uint32_t cp) {
    if (cp == 0x0623 || cp == 0x0625 || cp == 0x0622) cp = 0x0627;
    if (cp == 0x0649) cp = 0x064A;
    if (cp == 0x0629) cp = 0x0647;
    switch (cp) {
        case 0x0627: case 0x0628: case 0x062A: case 0x062B:
        case 0x062C: case 0x062D: case 0x062E: case 0x062F:
        case 0x0630: case 0x0631: case 0x0632: case 0x0633:
        case 0x0634: case 0x0635: case 0x0636: case 0x0637:
        case 0x0638: case 0x0639: case 0x063A: case 0x0641:
        case 0x0642: case 0x0643: case 0x0644: case 0x0645:
        case 0x0646: case 0x0647: case 0x0648: case 0x064A:
            return true;
        default:
            return false;
    }
}

bool PixelFont::connectsLeft(uint32_t cp) {
    if (cp == 0x0623 || cp == 0x0625 || cp == 0x0622) cp = 0x0627;
    if (cp == 0x0649) cp = 0x064A;
    if (cp == 0x0629) cp = 0x0647;
    switch (cp) {
        case 0x0627: case 0x062F: case 0x0630:
        case 0x0631: case 0x0632: case 0x0648:
            return false;
        default:
            return connectsRight(cp);
    }
}

std::vector<std::pair<uint32_t, int>> PixelFont::shapeArabicLine(const std::vector<uint32_t>& cps) {
    std::vector<uint32_t> filtered;
    filtered.reserve(cps.size());
    for (uint32_t cp : cps) {
        if (!isArabicTransparent(cp)) {
            filtered.push_back(cp);
        }
    }

    std::vector<std::pair<uint32_t, int>> out;
    out.reserve(filtered.size());
    for (size_t i = 0; i < filtered.size(); ++i) {
        uint32_t cur = filtered[i];
        if (!isArabicCodepoint(cur)) {
            out.push_back({cur, 0});
            continue;
        }
        bool prevLinks = (i > 0) && isArabicCodepoint(filtered[i - 1]) && connectsLeft(filtered[i - 1]) && connectsRight(cur);
        bool nextLinks = (i + 1 < filtered.size()) && isArabicCodepoint(filtered[i + 1]) && connectsLeft(cur) && connectsRight(filtered[i + 1]);

        int form = 0;
        if (prevLinks && nextLinks) form = 2;
        else if (nextLinks) form = 1;
        else if (prevLinks) form = 3;
        else form = 0;

        out.push_back({cur, form});
    }
    return out;
}

PixelFont::Glyph8x8 PixelFont::getGlyph(uint32_t cp, int joinForm) {
    if (isArabicCodepoint(cp)) {
        return makeArabicGlyph(cp, joinForm);
    }
    if (cp < 128) {
        return makeAsciiGlyph(static_cast<char>(cp));
    }
    return makeAsciiGlyph('?');
}

float PixelFont::measureTextWidth(const std::string& utf8Text, float scale) const {
    auto cps = decodeUtf8(utf8Text);
    if (cps.empty()) return 0.0f;
    return static_cast<float>(cps.size()) * (8.0f * scale);
}

void PixelFont::drawGlyphQuad(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    float x,
    float y,
    float w,
    float h,
    int glyphIndex,
    const glm::vec4& color
) const {
    if (quadVao_ == 0 || glyphTex_ == 0) return;

    int gx = glyphIndex % ATLAS_COLS;
    int gy = glyphIndex / ATLAS_COLS;
    float u0 = static_cast<float>(gx) / ATLAS_COLS;
    float v0 = static_cast<float>(gy) / ATLAS_ROWS;
    float u1 = static_cast<float>(gx + 1) / ATLAS_COLS;
    float v1 = static_cast<float>(gy + 1) / ATLAS_ROWS;

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, glyphTex_);
    uiShader.setInt("uAtlas", 0);
    uiShader.setVec2("uScreenSize", static_cast<float>(screenW), static_cast<float>(screenH));
    uiShader.setVec4("uPosSize", x, y, w, h);
    uiShader.setVec4("uUVRect", u0, v0, u1, v1);
    uiShader.setVec4("uColor", color.r, color.g, color.b, color.a);
    uiShader.setInt("uUseTexture", 1);

    glBindVertexArray(quadVao_);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
}

void PixelFont::drawText(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    const std::string& utf8Text,
    float x,
    float y,
    float scale,
    const glm::vec4& color,
    bool alignRight
) const {
    auto cps = decodeUtf8(utf8Text);
    if (cps.empty()) return;

    bool hasArabic = false;
    for (uint32_t cp : cps) {
        if (isArabicCodepoint(cp)) {
            hasArabic = true;
            break;
        }
    }

    const float cellW = 8.0f * scale;
    const float cellH = 8.0f * scale;
    const float totalW = static_cast<float>(cps.size()) * cellW;

    uiShader.use();

    if (hasArabic) {
        auto shaped = shapeArabicLine(cps);
        float cursorX = alignRight ? (x - cellW) : (x + totalW - cellW);
        for (const auto& item : shaped) {
            uint32_t cp = item.first;
            int form = item.second;
            int glyphSlot = 0;
            if (isArabicCodepoint(cp)) {
                uint32_t normCp = cp;
                if (normCp == 0x0623 || normCp == 0x0625 || normCp == 0x0622) normCp = 0x0627;
                if (normCp == 0x0649) normCp = 0x064A;
                if (normCp == 0x0629) normCp = 0x0647;

                static const std::array<uint32_t, 28> order = {
                    0x0627, 0x0628, 0x062A, 0x062B, 0x062C, 0x062D, 0x062E,
                    0x062F, 0x0630, 0x0631, 0x0632, 0x0633, 0x0634, 0x0635,
                    0x0636, 0x0637, 0x0638, 0x0639, 0x063A, 0x0641, 0x0642,
                    0x0643, 0x0644, 0x0645, 0x0646, 0x0647, 0x0648, 0x064A
                };
                int idxFound = 0;
                for (size_t k = 0; k < order.size(); ++k) {
                    if (order[k] == normCp) {
                        idxFound = static_cast<int>(k);
                        break;
                    }
                }
                glyphSlot = 128 + idxFound * 4 + std::clamp(form, 0, 3);
            } else {
                glyphSlot = static_cast<int>(cp & 127u);
            }

            drawGlyphQuad(uiShader, screenW, screenH, cursorX, y, cellW, cellH, glyphSlot, color);
            cursorX -= cellW;
        }
    } else {
        float cursorX = alignRight ? (x - totalW) : x;
        for (uint32_t cp : cps) {
            int glyphSlot = static_cast<int>(cp & 127u);
            drawGlyphQuad(uiShader, screenW, screenH, cursorX, y, cellW, cellH, glyphSlot, color);
            cursorX += cellW;
        }
    }
}