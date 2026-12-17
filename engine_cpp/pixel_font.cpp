#include "pixel_font.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace {

struct FontVert {
    float x;
    float y;
    float u;
    float v;
};

constexpr uint32_t CP_LAM = 0x0644;
constexpr uint32_t CP_ALEF = 0x0627;
constexpr uint32_t CP_ALEF_HAMZA_ABOVE = 0x0623;
constexpr uint32_t CP_ALEF_HAMZA_BELOW = 0x0625;
constexpr uint32_t CP_ALEF_MADDA = 0x0622;

inline bool isArabicGlyphCodepoint(uint32_t cp) {
    return (cp >= 0x0600 && cp <= 0x06FF) ||
           (cp >= 0x0750 && cp <= 0x077F) ||
           (cp >= 0xFE70 && cp <= 0xFEFF);
}

// في الحروف العربية: البت 9 = أقصى اليمين، والبت 0 = أقصى اليسار
// rightCol: العمود الأيمن للمربع 2x2 (مثلاً 6 يعني البتين 6 و 5)
inline void stampDot2x2(std::array<uint16_t, PixelFont::GLYPH_H>& rows, int topRow, int rightCol) {
    if (topRow < 0 || topRow + 1 >= PixelFont::GLYPH_H) return;
    if (rightCol < 1 || rightCol >= PixelFont::GLYPH_W) return;
    const uint16_t mask = static_cast<uint16_t>((1u << rightCol) | (1u << (rightCol - 1)));
    rows[topRow] |= mask;
    rows[topRow + 1] |= mask;
}

// رسم عمود رأسي حاد بعرض بكسلين عند عمود محدد (0..9)
inline void stampVLine2(std::array<uint16_t, PixelFont::GLYPH_H>& rows, int topRow, int botRow, int col) {
    if (col < 1 || col >= PixelFont::GLYPH_W) return;
    const uint16_t mask = static_cast<uint16_t>((1u << col) | (1u << (col - 1)));
    const int r0 = std::max(0, topRow);
    const int r1 = std::min(PixelFont::GLYPH_H - 1, botRow);
    for (int r = r0; r <= r1; ++r) {
        rows[r] |= mask;
    }
}

// رسم عمود رأسي حاد بعرض بكسل واحد (لإظهار التجويف الداخلي بوضوح)
inline void stampVLine1(std::array<uint16_t, PixelFont::GLYPH_H>& rows, int topRow, int botRow, int col) {
    if (col < 0 || col >= PixelFont::GLYPH_W) return;
    const uint16_t mask = static_cast<uint16_t>(1u << col);
    const int r0 = std::max(0, topRow);
    const int r1 = std::min(PixelFont::GLYPH_H - 1, botRow);
    for (int r = r0; r <= r1; ++r) {
        rows[r] |= mask;
    }
}

// رسم خط أفقي حاد بين عمود أيمن (rightCol) وعمود أيسر (leftCol) في صف محدد
inline void stampHLine(std::array<uint16_t, PixelFont::GLYPH_H>& rows, int row, int rightCol, int leftCol) {
    if (row < 0 || row >= PixelFont::GLYPH_H) return;
    const int hi = std::min(PixelFont::GLYPH_W - 1, std::max(rightCol, leftCol));
    const int lo = std::max(0, std::min(rightCol, leftCol));
    for (int c = lo; c <= hi; ++c) {
        rows[row] |= static_cast<uint16_t>(1u << c);
    }
}

// رسم همزة بكسلية حقيقية (سقف + عطفة وسطى + ذيل أفقي)
inline void stampHamza(std::array<uint16_t, PixelFont::GLYPH_H>& rows, int topRow, int rightCol) {
    stampHLine(rows, topRow, rightCol, rightCol - 2);         // سقف علوي
    stampVLine1(rows, topRow, topRow + 1, rightCol);          // ضلع أيمن صغير
    stampHLine(rows, topRow + 1, rightCol, rightCol - 1);     // عطفة وسطى
    stampHLine(rows, topRow + 2, rightCol, rightCol - 3);     // ذيل أفقي سفلي
}

// شريط الوصل على BASELINE_ROW (من البت 9 يميناً إلى البت 0 يساراً) لالتحام الحروف بدون فراغات
inline uint16_t baseConnectorMask(bool linkR, bool linkL) {
    if (linkR && linkL) {
        return 0x03FFu; // اتصال كامل من البت 9 إلى البت 0
    }
    uint16_t m = 0;
    if (linkR) m |= 0x03E0u; // ذراع يميني يمتد حتى الحافة اليمنى (بتات 9..5)
    if (linkL) m |= 0x001Fu; // ذراع يساري يمتد حتى الحافة اليسرى (بتات 4..0)
    return m;
}

} // namespace

PixelFont::~PixelFont() {
    if (quadVbo_ != 0) glDeleteBuffers(1, &quadVbo_);
    if (quadVao_ != 0) glDeleteVertexArrays(1, &quadVao_);
    if (glyphTex_ != 0) glDeleteTextures(1, &glyphTex_);
}

PixelFont::GlyphBitmap PixelFont::makeAsciiPixelGlyph(char c) {
    GlyphBitmap g{};
    g.width = GLYPH_W;
    g.height = GLYPH_H;
    g.advancePx = 7;

    auto load8 = [&](const std::array<uint8_t, 8>& r8) {
        for (int i = 0; i < 8; ++i) {
            g.rows[1 + i] = static_cast<uint16_t>(r8[i]) << 1;
        }
    };

    switch (c) {
        case 'A': case 'a': load8({0x18,0x24,0x42,0x7E,0x42,0x42,0x42,0x00}); break;
        case 'B': case 'b': load8({0x7C,0x42,0x42,0x7C,0x42,0x42,0x7C,0x00}); break;
        case 'C': case 'c': load8({0x3C,0x42,0x40,0x40,0x40,0x42,0x3C,0x00}); break;
        case 'D': case 'd': load8({0x78,0x44,0x42,0x42,0x42,0x44,0x78,0x00}); break;
        case 'E': case 'e': load8({0x7E,0x40,0x40,0x78,0x40,0x40,0x7E,0x00}); break;
        case 'F': case 'f': load8({0x7E,0x40,0x40,0x78,0x40,0x40,0x40,0x00}); break;
        case 'G': case 'g': load8({0x3C,0x42,0x40,0x4E,0x42,0x42,0x3C,0x00}); break;
        case 'H': case 'h': load8({0x42,0x42,0x42,0x7E,0x42,0x42,0x42,0x00}); break;
        case 'I': case 'i': load8({0x3E,0x08,0x08,0x08,0x08,0x08,0x3E,0x00}); break;
        case 'J': case 'j': load8({0x1E,0x04,0x04,0x04,0x44,0x44,0x38,0x00}); break;
        case 'K': case 'k': load8({0x44,0x48,0x50,0x60,0x50,0x48,0x44,0x00}); break;
        case 'L': case 'l': load8({0x40,0x40,0x40,0x40,0x40,0x40,0x7E,0x00}); break;
        case 'M': case 'm': load8({0x42,0x66,0x5A,0x42,0x42,0x42,0x42,0x00}); break;
        case 'N': case 'n': load8({0x42,0x62,0x52,0x4A,0x46,0x42,0x42,0x00}); break;
        case 'O': case 'o': load8({0x3C,0x42,0x42,0x42,0x42,0x42,0x3C,0x00}); break;
        case 'P': case 'p': load8({0x7C,0x42,0x42,0x7C,0x40,0x40,0x40,0x00}); break;
        case 'Q': case 'q': load8({0x3C,0x42,0x42,0x42,0x52,0x4A,0x34,0x00}); break;
        case 'R': case 'r': load8({0x7C,0x42,0x42,0x7C,0x50,0x48,0x44,0x00}); break;
        case 'S': case 's': load8({0x3C,0x42,0x40,0x3C,0x02,0x42,0x3C,0x00}); break;
        case 'T': case 't': load8({0x7F,0x08,0x08,0x08,0x08,0x08,0x08,0x00}); break;
        case 'U': case 'u': load8({0x42,0x42,0x42,0x42,0x42,0x42,0x3C,0x00}); break;
        case 'V': case 'v': load8({0x42,0x42,0x42,0x42,0x24,0x24,0x18,0x00}); break;
        case 'W': case 'w': load8({0x42,0x42,0x42,0x42,0x5A,0x66,0x42,0x00}); break;
        case 'X': case 'x': load8({0x42,0x24,0x18,0x18,0x24,0x42,0x00,0x00}); break;
        case 'Y': case 'y': load8({0x44,0x44,0x28,0x10,0x10,0x10,0x10,0x00}); break;
        case 'Z': case 'z': load8({0x7E,0x04,0x08,0x10,0x20,0x40,0x7E,0x00}); break;
        case '0': load8({0x3C,0x46,0x4A,0x52,0x62,0x42,0x3C,0x00}); break;
        case '1': load8({0x18,0x28,0x08,0x08,0x08,0x08,0x3E,0x00}); break;
        case '2': load8({0x3C,0x42,0x02,0x1C,0x20,0x40,0x7E,0x00}); break;
        case '3': load8({0x3C,0x42,0x02,0x1C,0x02,0x42,0x3C,0x00}); break;
        case '4': load8({0x0C,0x14,0x24,0x44,0x7E,0x04,0x04,0x00}); break;
        case '5': load8({0x7E,0x40,0x7C,0x02,0x02,0x42,0x3C,0x00}); break;
        case '6': load8({0x1C,0x20,0x40,0x7C,0x42,0x42,0x3C,0x00}); break;
        case '7': load8({0x7E,0x02,0x04,0x08,0x10,0x10,0x10,0x00}); break;
        case '8': load8({0x3C,0x42,0x42,0x3C,0x42,0x42,0x3C,0x00}); break;
        case '9': load8({0x3C,0x42,0x42,0x3E,0x02,0x04,0x38,0x00}); break;
        case '/': load8({0x02,0x04,0x08,0x10,0x20,0x40,0x00,0x00}); g.advancePx = 8; break;
        case '-': load8({0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00}); break;
        case '_': load8({0x00,0x00,0x00,0x00,0x00,0x00,0x7E,0x00}); break;
        case ':': load8({0x00,0x18,0x18,0x00,0x18,0x18,0x00,0x00}); g.advancePx = 6; break;
        case '.': load8({0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00}); g.advancePx = 6; break;
        case '!': load8({0x18,0x18,0x18,0x18,0x18,0x00,0x18,0x00}); g.advancePx = 6; break;
        case '+': load8({0x00,0x08,0x08,0x3E,0x08,0x08,0x00,0x00}); break;
        case ' ':
            g.advancePx = 6;
            break;
        default:
            load8({0x7E,0x42,0x42,0x7E,0x42,0x42,0x7E,0x00});
            break;
    }
    return g;
}

// تشكيل الحروف العربية البكسلية في شبكة 10x12 على خط القاعدة (الصف 8)
// joinForm: 0 = مفرد، 1 = أول، 2 = وسط، 3 = آخر
PixelFont::GlyphBitmap PixelFont::makeArabicPixelGlyph(uint32_t cp, int joinForm) {
    GlyphBitmap g{};
    g.width = GLYPH_W;
    g.height = GLYPH_H;
    g.advancePx = GLYPH_W;

    const bool linkR = (joinForm == 2 || joinForm == 3);
    const bool linkL = (joinForm == 1 || joinForm == 2);
    const uint16_t conn = baseConnectorMask(linkR, linkL);
    const int baseRow = BASELINE_ROW;

    // أشكال دمج لام + ألف البكسلية
    if (cp == 0xFEFB || cp == 0xFEFC || cp == 0xFEF7 || cp == 0xFEF8 ||
        cp == 0xFEF9 || cp == 0xFEFA || cp == 0xFEF5 || cp == 0xFEF6) {
        const bool attachRight = (cp == 0xFEFC || cp == 0xFEF8 || cp == 0xFEFA || cp == 0xFEF6);
        if (attachRight) {
            stampHLine(g.rows, baseRow, 9, 7);
        }
        stampHLine(g.rows, baseRow, 7, 2);
        stampHLine(g.rows, baseRow + 1, 6, 3);
        stampVLine2(g.rows, 1, baseRow, 7);
        stampVLine2(g.rows, 1, baseRow - 1, 3);

        if (cp == 0xFEF7 || cp == 0xFEF8) {
            stampHamza(g.rows, 0, 4);
        } else if (cp == 0xFEF9 || cp == 0xFEFA) {
            stampHamza(g.rows, baseRow + 2, 4);
        } else if (cp == 0xFEF5 || cp == 0xFEF6) {
            stampHLine(g.rows, 0, 5, 2);
        }
        return g;
    }

    uint32_t baseCp = cp;
    bool hasHamzaAbove = false;
    bool hasHamzaBelow = false;
    bool hasMadda = false;

    if (baseCp == 0x0623) { baseCp = 0x0627; hasHamzaAbove = true; }
    else if (baseCp == 0x0625) { baseCp = 0x0627; hasHamzaBelow = true; }
    else if (baseCp == 0x0622) { baseCp = 0x0627; hasMadda = true; }
    else if (baseCp == 0x0649) { baseCp = 0x064A; }

    switch (baseCp) {
        case 0x0621: // ء (همزة مفردة على السطر)
            stampHamza(g.rows, baseRow - 3, 6);
            break;

        case 0x0624: // ؤ (واو + همزة فوقها)
            // رأس الواو المجوّف
            stampHLine(g.rows, baseRow - 3, 7, 3);
            stampHLine(g.rows, baseRow, 7, 3);
            stampVLine1(g.rows, baseRow - 3, baseRow, 7);
            stampVLine1(g.rows, baseRow - 3, baseRow, 3);
            // ذيل نازل للأسفل ينحني لليسار
            stampVLine1(g.rows, baseRow, baseRow + 2, 3);
            stampHLine(g.rows, baseRow + 2, 3, 1);
            // همزة بكسلية فوق الواو
            stampHamza(g.rows, baseRow - 7, 7);
            if (linkR) g.rows[baseRow] |= baseConnectorMask(true, false);
            break;

        case 0x0626: // ئ (نبرة + همزة فوقها)
            stampHLine(g.rows, baseRow, 7, 2);
            g.rows[baseRow] |= conn;
            if (joinForm == 0 || joinForm == 3) {
                stampVLine2(g.rows, baseRow - 2, baseRow, 7);
            }
            if (joinForm == 0 || joinForm == 1) {
                stampVLine2(g.rows, baseRow - 2, baseRow, 3);
            }
            stampHamza(g.rows, baseRow - 6, 7);
            break;

        case 0x0627: // ا / أ / إ / آ
            stampVLine2(g.rows, (hasHamzaAbove ? 4 : 1), baseRow, 5);
            if (linkR) {
                stampHLine(g.rows, baseRow, 9, 5);
            }
            if (hasHamzaAbove) stampHamza(g.rows, 0, 6);
            if (hasHamzaBelow) stampHamza(g.rows, baseRow + 1, 6);
            if (hasMadda) stampHLine(g.rows, 0, 7, 3);
            break;

        case 0x0628: // ب
        case 0x062A: // ت
        case 0x062B: // ث
            stampHLine(g.rows, baseRow, 7, 2);
            g.rows[baseRow] |= conn;
            if (joinForm == 0 || joinForm == 3) {
                stampVLine2(g.rows, baseRow - 2, baseRow, 7);
            }
            if (joinForm == 0 || joinForm == 1) {
                stampVLine2(g.rows, baseRow - 2, baseRow, 3);
            }
            if (baseCp == 0x0628) {
                stampDot2x2(g.rows, baseRow + 2, 5);
            } else if (baseCp == 0x062A) {
                stampDot2x2(g.rows, baseRow - 5, 6);
                stampDot2x2(g.rows, baseRow - 5, 3);
            } else {
                stampDot2x2(g.rows, baseRow - 6, 5);
                stampDot2x2(g.rows, baseRow - 4, 7);
                stampDot2x2(g.rows, baseRow - 4, 3);
            }
            break;

        case 0x062C: // ج
        case 0x062D: // ح
        case 0x062E: // خ
            // فتح الزاوية العلوية على النمط الكوفي البكسلي
            stampHLine(g.rows, baseRow - 4, 7, 2);
            stampVLine1(g.rows, baseRow - 3, baseRow - 2, 2);
            stampHLine(g.rows, baseRow, 7, 2);
            g.rows[baseRow] |= conn;
            if (joinForm == 0 || joinForm == 3) {
                stampHLine(g.rows, baseRow + 3, 7, 2);
                stampVLine1(g.rows, baseRow, baseRow + 3, 7);
                stampVLine1(g.rows, baseRow, baseRow + 3, 2);
            } else {
                stampVLine1(g.rows, baseRow - 4, baseRow, 7);
            }
            if (baseCp == 0x062C) {
                stampDot2x2(g.rows, baseRow - 2, 5);
            } else if (baseCp == 0x062E) {
                stampDot2x2(g.rows, baseRow - 7, 5);
            }
            break;

        case 0x062F: // د
        case 0x0630: // ذ
            stampHLine(g.rows, baseRow - 3, 6, 4);
            stampVLine2(g.rows, baseRow - 3, baseRow - 1, 6);
            stampHLine(g.rows, baseRow, 6, 3);
            if (linkR) g.rows[baseRow] |= baseConnectorMask(true, false);
            if (baseCp == 0x0630) {
                stampDot2x2(g.rows, baseRow - 6, 5);
            }
            break;

        case 0x0631: // ر
        case 0x0632: // ز
            stampVLine2(g.rows, baseRow - 2, baseRow, 6);
            stampHLine(g.rows, baseRow + 1, 6, 4);
            stampVLine2(g.rows, baseRow + 1, baseRow + 3, 4);
            if (linkR) g.rows[baseRow] |= baseConnectorMask(true, false);
            if (baseCp == 0x0632) {
                stampDot2x2(g.rows, baseRow - 5, 5);
            }
            break;

        case 0x0633: // س
        case 0x0634: // ش
            stampHLine(g.rows, baseRow, 8, 2);
            g.rows[baseRow] |= conn;
            stampVLine2(g.rows, baseRow - 2, baseRow, 8);
            stampVLine2(g.rows, baseRow - 2, baseRow, 6);
            stampVLine2(g.rows, baseRow - 2, baseRow, 4);
            if (joinForm == 0 || joinForm == 3) {
                stampHLine(g.rows, baseRow + 2, 8, 3);
                stampVLine2(g.rows, baseRow, baseRow + 2, 3);
            }
            if (baseCp == 0x0634) {
                stampDot2x2(g.rows, baseRow - 6, 6);
                stampDot2x2(g.rows, baseRow - 4, 8);
                stampDot2x2(g.rows, baseRow - 4, 4);
            }
            break;

        case 0x0635: // ص
        case 0x0636: // ض
            stampHLine(g.rows, baseRow, 8, 2);
            g.rows[baseRow] |= conn;
            stampHLine(g.rows, baseRow - 3, 7, 4);
            stampVLine2(g.rows, baseRow - 3, baseRow, 8);
            stampVLine2(g.rows, baseRow - 3, baseRow, 4);
            if (joinForm == 0 || joinForm == 3) {
                stampHLine(g.rows, baseRow + 2, 8, 3);
                stampVLine2(g.rows, baseRow, baseRow + 2, 3);
            }
            if (baseCp == 0x0636) {
                stampDot2x2(g.rows, baseRow - 6, 6);
            }
            break;

        case 0x0637: // ط
        case 0x0638: // ظ
            stampHLine(g.rows, baseRow, 8, 2);
            g.rows[baseRow] |= conn;
            stampHLine(g.rows, baseRow - 3, 7, 3);
            stampVLine2(g.rows, baseRow - 3, baseRow, 7);
            stampVLine2(g.rows, baseRow - 3, baseRow, 3);
            stampVLine2(g.rows, 1, baseRow - 3, 6);
            if (baseCp == 0x0638) {
                stampDot2x2(g.rows, 0, 4);
            }
            break;

        case 0x0639: // ع
        case 0x063A: // غ
            stampHLine(g.rows, baseRow, 7, 2);
            g.rows[baseRow] |= conn;
            if (joinForm == 1) {
                stampHLine(g.rows, baseRow - 3, 7, 4);
                stampVLine2(g.rows, baseRow - 3, baseRow, 7);
            } else if (joinForm == 2) {
                stampHLine(g.rows, baseRow - 2, 6, 4);
                stampVLine2(g.rows, baseRow - 2, baseRow, 4);
            } else {
                stampHLine(g.rows, baseRow - 3, 7, 4);
                stampVLine2(g.rows, baseRow - 3, baseRow, 4);
                stampHLine(g.rows, baseRow + 2, 7, 3);
                stampVLine2(g.rows, baseRow, baseRow + 2, 7);
                stampVLine2(g.rows, baseRow, baseRow + 2, 3);
            }
            if (baseCp == 0x063A) {
                stampDot2x2(g.rows, baseRow - 6, 5);
            }
            break;

        case 0x0641: // ف (رأس مجوّف واسع ومسطح على خط القاعدة)
        case 0x0642: // ق (رأس مجوّف واسع + صحن نازل في المفرد والآخر)
            stampHLine(g.rows, baseRow, 8, 2);
            g.rows[baseRow] |= conn;
            // رأس مربع مجوّف بفتحة داخلية واضحة (أعمدة 7..3، صفوف baseRow-4..baseRow)
            stampHLine(g.rows, baseRow - 4, 7, 3);
            stampVLine1(g.rows, baseRow - 4, baseRow, 7);
            stampVLine1(g.rows, baseRow - 4, baseRow, 3);
            if (baseCp == 0x0641) {
                if (joinForm == 0 || joinForm == 3) {
                    // نهاية الفاء المسطحة على خط القاعدة
                    stampVLine1(g.rows, baseRow - 2, baseRow, 2);
                }
                stampDot2x2(g.rows, baseRow - 7, 6);
            } else {
                if (joinForm == 0 || joinForm == 3) {
                    // صحن القاف ينزل أسفل خط القاعدة ويرتفع يساراً
                    stampVLine1(g.rows, baseRow, baseRow + 3, 7);
                    stampHLine(g.rows, baseRow + 3, 7, 2);
                    stampVLine1(g.rows, baseRow, baseRow + 3, 2);
                }
                stampDot2x2(g.rows, baseRow - 7, 7);
                stampDot2x2(g.rows, baseRow - 7, 4);
            }
            break;

        case 0x0643: // ك
            stampHLine(g.rows, baseRow, 8, 2);
            g.rows[baseRow] |= conn;
            if (joinForm == 1 || joinForm == 2) {
                // الشكل الكوفي البكسلي المائل/المتدرج: سقف أفقي علوي وساق يمنى وقاعدة
                stampHLine(g.rows, 2, 7, 3);
                stampVLine1(g.rows, 2, baseRow - 2, 3);
                stampHLine(g.rows, baseRow - 2, 7, 3);
                stampVLine1(g.rows, baseRow - 2, baseRow, 7);
            } else {
                // المفرد والآخر: صحن عريض وبداخله شارة الكاف البكسلية
                stampVLine1(g.rows, 1, baseRow, 7);
                stampVLine1(g.rows, baseRow - 3, baseRow, 2);
                // شارة الكاف (همزة الكاف الصغيرة داخل الصحن)
                stampHLine(g.rows, baseRow - 5, 6, 4);
                stampVLine1(g.rows, baseRow - 5, baseRow - 4, 6);
                stampHLine(g.rows, baseRow - 3, 6, 4);
            }
            break;

        case 0x0644: // ل (ساق طويلة ومستقيمة مع صحن واضح)
            stampVLine2(g.rows, 0, baseRow, 7);
            stampHLine(g.rows, baseRow, 7, 2);
            g.rows[baseRow] |= conn;
            if (joinForm == 0 || joinForm == 3) {
                stampHLine(g.rows, baseRow + 3, 7, 2);
                stampVLine1(g.rows, baseRow, baseRow + 3, 2);
            }
            break;

        case 0x0645: // م (رأس مربع مجوّف بفتحة واضحة + ذيل عمودي في المفرد والآخر)
            stampHLine(g.rows, baseRow, 8, 2);
            g.rows[baseRow] |= conn;
            stampHLine(g.rows, baseRow - 4, 7, 3);
            stampVLine1(g.rows, baseRow - 4, baseRow, 7);
            stampVLine1(g.rows, baseRow - 4, baseRow, 3);
            if (joinForm == 0 || joinForm == 3) {
                stampVLine2(g.rows, baseRow, baseRow + 3, 7);
            }
            break;

        case 0x0646: // ن
            stampHLine(g.rows, baseRow, 7, 2);
            g.rows[baseRow] |= conn;
            if (joinForm == 0 || joinForm == 3) {
                stampHLine(g.rows, baseRow + 2, 7, 3);
                stampVLine2(g.rows, baseRow - 2, baseRow + 2, 7);
                stampVLine2(g.rows, baseRow - 2, baseRow + 2, 3);
            } else {
                stampVLine2(g.rows, baseRow - 2, baseRow, 5);
            }
            stampDot2x2(g.rows, baseRow - 5, 5);
            break;

        case 0x0647: // ه / ة
            stampHLine(g.rows, baseRow, 8, 2);
            g.rows[baseRow] |= conn;
            stampHLine(g.rows, baseRow - 3, 7, 4);
            stampVLine2(g.rows, baseRow - 3, baseRow, 7);
            stampVLine2(g.rows, baseRow - 3, baseRow, 4);
            if (cp == 0x0629) {
                stampDot2x2(g.rows, baseRow - 6, 6);
                stampDot2x2(g.rows, baseRow - 6, 3);
            }
            break;

        case 0x0648: // و (رأس مربع مجوّف + ذيل نازل للأسفل ينحني لليسار)
            stampHLine(g.rows, baseRow - 4, 7, 3);
            stampHLine(g.rows, baseRow, 7, 3);
            stampVLine1(g.rows, baseRow - 4, baseRow, 7);
            stampVLine1(g.rows, baseRow - 4, baseRow, 3);
            stampVLine1(g.rows, baseRow, baseRow + 3, 3);
            stampHLine(g.rows, baseRow + 3, 3, 1);
            if (linkR) g.rows[baseRow] |= baseConnectorMask(true, false);
            break;

        case 0x064A: // ي / ى
            stampHLine(g.rows, baseRow, 8, 2);
            g.rows[baseRow] |= conn;
            if (joinForm == 0 || joinForm == 3) {
                stampHLine(g.rows, baseRow + 2, 7, 3);
                stampVLine2(g.rows, baseRow, baseRow + 2, 3);
            }
            if (cp == 0x064A) {
                stampDot2x2(g.rows, baseRow + 2, 6);
                stampDot2x2(g.rows, baseRow + 2, 3);
            }
            break;

        default:
            stampHLine(g.rows, baseRow - 4, 7, 3);
            stampHLine(g.rows, baseRow, 7, 3);
            stampVLine2(g.rows, baseRow - 4, baseRow, 7);
            stampVLine2(g.rows, baseRow - 4, baseRow, 3);
            break;
    }

    if (linkR) stampHLine(g.rows, baseRow, 9, 5);
    if (linkL) stampHLine(g.rows, baseRow, 4, 0);

    return g;
}

bool PixelFont::init() {
    slotByKey_.clear();
    entries_.clear();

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
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(FontVert),
                          reinterpret_cast<const void*>(offsetof(FontVert, x)));

    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(FontVert),
                          reinterpret_cast<const void*>(offsetof(FontVert, u)));

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    std::vector<std::pair<uint32_t, GlyphBitmap>> allGlyphs;
    allGlyphs.reserve(300);

    auto packKey = [](uint32_t cp, int form) -> uint32_t {
        return (static_cast<uint32_t>(form & 0x3) << 24) | (cp & 0x00FFFFFFu);
    };

    for (int i = 0; i < 128; ++i) {
        GlyphBitmap gb = makeAsciiPixelGlyph(static_cast<char>(i));
        uint32_t key = packKey(static_cast<uint32_t>(i), 0);
        allGlyphs.emplace_back(key, gb);
    }

    static const std::array<uint32_t, 31> arabicCps = {
        0x0621, 0x0622, 0x0623, 0x0624, 0x0625, 0x0626, 0x0627, 0x0628,
        0x0629, 0x062A, 0x062B, 0x062C, 0x062D, 0x062E, 0x062F, 0x0630,
        0x0631, 0x0632, 0x0633, 0x0634, 0x0635, 0x0636, 0x0637, 0x0638,
        0x0639, 0x063A, 0x0641, 0x0642, 0x0643, 0x0644, 0x0645,
    };
    static const std::array<uint32_t, 5> arabicCpsTail = {
        0x0646, 0x0647, 0x0648, 0x0649, 0x064A
    };

    for (uint32_t cp : arabicCps) {
        for (int form = 0; form < 4; ++form) {
            allGlyphs.emplace_back(packKey(cp, form), makeArabicPixelGlyph(cp, form));
        }
    }
    for (uint32_t cp : arabicCpsTail) {
        for (int form = 0; form < 4; ++form) {
            allGlyphs.emplace_back(packKey(cp, form), makeArabicPixelGlyph(cp, form));
        }
    }

    static const std::array<uint32_t, 8> lamAlefForms = {
        0xFEFB, 0xFEFC, 0xFEF7, 0xFEF8, 0xFEF9, 0xFEFA, 0xFEF5, 0xFEF6
    };
    for (uint32_t ligCp : lamAlefForms) {
        allGlyphs.emplace_back(packKey(ligCp, 0), makeArabicPixelGlyph(ligCp, 0));
    }

    const int count = static_cast<int>(allGlyphs.size());
    atlasCols_ = 16;
    atlasRows_ = std::max(1, (count + atlasCols_ - 1) / atlasCols_);

    const int atlasW = atlasCols_ * GLYPH_W;
    const int atlasH = atlasRows_ * GLYPH_H;
    std::vector<uint8_t> pixels(static_cast<std::size_t>(atlasW) * static_cast<std::size_t>(atlasH) * 4u, 0u);

    entries_.resize(static_cast<std::size_t>(count));

    for (int idx = 0; idx < count; ++idx) {
        const uint32_t key = allGlyphs[idx].first;
        const uint32_t rawCp = key & 0x00FFFFFFu;
        const bool isArabic = isArabicGlyphCodepoint(rawCp);
        const GlyphBitmap& gb = allGlyphs[idx].second;

        const int gx = idx % atlasCols_;
        const int gy = idx / atlasCols_;
        const int ox = gx * GLYPH_W;
        const int oy = gy * GLYPH_H;

        for (int r = 0; r < GLYPH_H; ++r) {
            const uint16_t rowBits = gb.rows[r];
            for (int c = 0; c < GLYPH_W; ++c) {
                // للعربية: c = 0 يقرأ البت 0 (يسار)، و c = 9 يقرأ البت 9 (يمين)
                const int bitPos = isArabic ? c : ((GLYPH_W - 1) - c);
                const bool on = ((rowBits >> bitPos) & 1u) != 0u;
                const std::size_t pIdx = (static_cast<std::size_t>(oy + r) * static_cast<std::size_t>(atlasW) +
                                          static_cast<std::size_t>(ox + c)) * 4u;
                pixels[pIdx + 0] = 255u;
                pixels[pIdx + 1] = 255u;
                pixels[pIdx + 2] = 255u;
                pixels[pIdx + 3] = on ? 255u : 0u;
            }
        }

        AtlasEntry entry{};
        entry.u0 = static_cast<float>(ox) / static_cast<float>(atlasW);
        entry.v0 = static_cast<float>(oy) / static_cast<float>(atlasH);
        entry.u1 = static_cast<float>(ox + GLYPH_W) / static_cast<float>(atlasW);
        entry.v1 = static_cast<float>(oy + GLYPH_H) / static_cast<float>(atlasH);
        entry.widthPx = static_cast<float>(gb.width);
        entry.heightPx = static_cast<float>(gb.height);
        entry.advancePx = static_cast<float>(gb.advancePx);

        entries_[static_cast<std::size_t>(idx)] = entry;
        slotByKey_[key] = idx;
    }

    if (glyphTex_ == 0) glGenTextures(1, &glyphTex_);
    glBindTexture(GL_TEXTURE_2D, glyphTex_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, atlasW, atlasH, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    return true;
}

std::vector<uint32_t> PixelFont::decodeUtf8(const std::string& s) {
    std::vector<uint32_t> out;
    out.reserve(s.size());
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
    return (cp >= 0x0600 && cp <= 0x06FF) ||
           (cp >= 0x0750 && cp <= 0x077F) ||
           (cp >= 0xFE70 && cp <= 0xFEFF);
}

bool PixelFont::isArabicTransparent(uint32_t cp) {
    return (cp >= 0x064B && cp <= 0x065F) || cp == 0x0670;
}

uint32_t PixelFont::normalizeArabicBase(uint32_t cp) {
    if (cp == 0x0623 || cp == 0x0625 || cp == 0x0622) return 0x0627;
    if (cp == 0x0649) return 0x064A;
    if (cp == 0x0629) return 0x0647;
    return cp;
}

bool PixelFont::connectsRight(uint32_t cp) {
    uint32_t b = normalizeArabicBase(cp);
    switch (b) {
        case 0x0621: case 0x0627: case 0x0628: case 0x062A: case 0x062B:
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
    uint32_t b = normalizeArabicBase(cp);
    switch (b) {
        case 0x0621: case 0x0627: case 0x062F: case 0x0630:
        case 0x0631: case 0x0632: case 0x0648:
            return false;
        default:
            return connectsRight(b);
    }
}

int PixelFont::resolveJoinForm(bool prevLinks, bool nextLinks) {
    if (prevLinks && nextLinks) return 2;
    if (nextLinks) return 1;
    if (prevLinks) return 3;
    return 0;
}

bool PixelFont::tryMatchLamAlef(uint32_t lamCp, uint32_t alefCp, bool prevLinks, uint32_t& outLigatureCp) {
    if (lamCp != CP_LAM) {
        return false;
    }
    switch (alefCp) {
        case CP_ALEF:
            outLigatureCp = prevLinks ? 0xFEFC : 0xFEFB;
            return true;
        case CP_ALEF_HAMZA_ABOVE:
            outLigatureCp = prevLinks ? 0xFEF8 : 0xFEF7;
            return true;
        case CP_ALEF_HAMZA_BELOW:
            outLigatureCp = prevLinks ? 0xFEFA : 0xFEF9;
            return true;
        case CP_ALEF_MADDA:
            outLigatureCp = prevLinks ? 0xFEF6 : 0xFEF5;
            return true;
        default:
            return false;
    }
}

std::vector<PixelFont::ShapedToken> PixelFont::shapeArabicLine(const std::vector<uint32_t>& cps) {
    std::vector<uint32_t> filtered;
    filtered.reserve(cps.size());
    for (uint32_t cp : cps) {
        if (!isArabicTransparent(cp)) {
            filtered.push_back(cp);
        }
    }

    auto packKey = [](uint32_t cp, int form) -> uint32_t {
        return (static_cast<uint32_t>(form & 0x3) << 24) | (cp & 0x00FFFFFFu);
    };

    const size_t n = filtered.size();
    std::vector<ShapedToken> out;
    out.reserve(n);

    size_t i = 0;
    while (i < n) {
        const uint32_t cur = filtered[i];
        const bool prevLinks = (i > 0) &&
                               isArabicCodepoint(filtered[i - 1]) &&
                               connectsLeft(filtered[i - 1]) &&
                               connectsRight(cur);

        uint32_t ligatureCp = 0;
        if (i + 1 < n && tryMatchLamAlef(cur, filtered[i + 1], prevLinks, ligatureCp)) {
            out.push_back(ShapedToken{packKey(ligatureCp, 0), true});
            i += 2;
            continue;
        }

        if (isArabicCodepoint(cur)) {
            const bool nextLinks = (i + 1 < n) &&
                                   isArabicCodepoint(filtered[i + 1]) &&
                                   connectsLeft(cur) &&
                                   connectsRight(filtered[i + 1]);
            const int form = resolveJoinForm(prevLinks, nextLinks);
            out.push_back(ShapedToken{packKey(cur, form), true});
            i += 1;
        } else {
            out.push_back(ShapedToken{packKey(cur < 128u ? cur : static_cast<uint32_t>('?'), 0), false});
            i += 1;
        }
    }

    // جعل المسافات ' ' الواقعة بين كلمتين عربيتين تأخذ isRTL = true لعكس الجملة العربية كاملة
    const uint32_t spaceKey = packKey(static_cast<uint32_t>(' '), 0);
    for (size_t k = 1; k + 1 < out.size(); ++k) {
        if (out[k].codepoint == spaceKey && out[k - 1].isRTL && out[k + 1].isRTL) {
            out[k].isRTL = true;
        }
    }

    size_t idx = 0;
    while (idx < out.size()) {
        if (out[idx].isRTL) {
            size_t start = idx;
            while (idx < out.size() && out[idx].isRTL) {
                ++idx;
            }
            std::reverse(out.begin() + static_cast<std::ptrdiff_t>(start),
                         out.begin() + static_cast<std::ptrdiff_t>(idx));
        } else {
            ++idx;
        }
    }

    return out;
}

const PixelFont::AtlasEntry* PixelFont::findEntry(uint32_t shapedKey) const {
    auto it = slotByKey_.find(shapedKey);
    if (it != slotByKey_.end() && it->second >= 0 &&
        static_cast<std::size_t>(it->second) < entries_.size()) {
        return &entries_[static_cast<std::size_t>(it->second)];
    }
    auto fb = slotByKey_.find(static_cast<uint32_t>('?'));
    if (fb != slotByKey_.end() && fb->second >= 0 &&
        static_cast<std::size_t>(fb->second) < entries_.size()) {
        return &entries_[static_cast<std::size_t>(fb->second)];
    }
    return nullptr;
}

float PixelFont::measureTextWidth(const std::string& utf8Text, float scale) const {
    if (utf8Text.empty()) return 0.0f;
    const auto cps = decodeUtf8(utf8Text);
    if (cps.empty()) return 0.0f;

    const auto shaped = shapeArabicLine(cps);
    float totalW = 0.0f;
    for (const auto& tok : shaped) {
        const AtlasEntry* e = findEntry(tok.codepoint);
        if (e != nullptr) {
            totalW += e->advancePx * scale;
        }
    }
    return totalW;
}

void PixelFont::drawGlyphQuad(
    ShaderProgram& uiShader,
    int screenW,
    int screenH,
    float x,
    float y,
    float w,
    float h,
    const AtlasEntry& entry,
    const glm::vec4& color
) const {
    if (quadVao_ == 0 || glyphTex_ == 0) return;

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, glyphTex_);
    uiShader.setInt("uAtlas", 0);
    uiShader.setVec2("uScreenSize", static_cast<float>(screenW), static_cast<float>(screenH));
    uiShader.setVec4("uPosSize", x, y, w, h);
    uiShader.setVec4("uUVRect", entry.u0, entry.v0, entry.u1, entry.v1);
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
    if (utf8Text.empty()) return;
    const auto cps = decodeUtf8(utf8Text);
    if (cps.empty()) return;

    const auto shaped = shapeArabicLine(cps);
    const float totalW = measureTextWidth(utf8Text, scale);

    float cursorX = alignRight ? (x - totalW) : x;
    const float cellH = static_cast<float>(GLYPH_H) * scale;

    uiShader.use();

    for (const auto& tok : shaped) {
        const AtlasEntry* e = findEntry(tok.codepoint);
        if (e != nullptr) {
            const float cellW = e->advancePx * scale;
            drawGlyphQuad(uiShader, screenW, screenH, cursorX, y, cellW, cellH, *e, color);
            cursorX += cellW;
        }
    }
}