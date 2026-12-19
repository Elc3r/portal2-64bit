// CoreText/CoreGraphics replacement for ATSU on the macOS 64-bit target.
#include <CoreText/CoreText.h>
#include <CoreGraphics/CoreGraphics.h>
#include <algorithm>
#include <cmath>
#include <vector>
#include <mutex>
#include <unordered_map>
#include "vgui_surfacelib/osxfont.h"
#include "vgui/ISurface.h"
#include "fonteffects.h"

namespace {
struct RegisteredFonts
{
    std::vector<CGFontRef> fonts;
    ~RegisteredFonts()
    {
        for (auto font : fonts)
        { CTFontManagerUnregisterGraphicsFont(font, nullptr); CGFontRelease(font); }
    }
} registered;
CTLineRef Line(CTFontRef font, const uint32_t *text, int count)
{
    CFStringRef string = CFStringCreateWithBytes(nullptr, reinterpret_cast<const UInt8 *>(text), count * 4,
                                               kCFStringEncodingUTF32LE, false);
    if (!string) return nullptr;
    const void *keys[] = {kCTFontAttributeName, kCTForegroundColorFromContextAttributeName};
    const void *values[] = {font, kCFBooleanTrue};
    CFDictionaryRef attributes = CFDictionaryCreate(nullptr, keys, values, 2,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFAttributedStringRef attributed = CFAttributedStringCreate(nullptr, string, attributes);
    CTLineRef line = CTLineCreateWithAttributedString(attributed);
    CFRelease(attributed); CFRelease(attributes); CFRelease(string);
    return line;
}
uint32_t Scalar(int ch)
{ return ch >= 0 && ch <= 0x10ffff && !(ch >= 0xd800 && ch <= 0xdfff) ? ch : 0xfffd; }
bool Matches(CFStringRef requested, CFStringRef actual)
{
    bool match = actual && CFStringCompare(requested, actual, kCFCompareCaseInsensitive) == kCFCompareEqualTo;
    if (actual) CFRelease(actual);
    return match;
}
}
bool RegisterCoreTextFont(const void *bytes, size_t size)
{
    if (!bytes || !size) return false;
    CFDataRef data = CFDataCreate(nullptr, static_cast<const UInt8 *>(bytes), size);
    CGDataProviderRef provider = CGDataProviderCreateWithCFData(data);
    CGFontRef font = CGFontCreateWithDataProvider(provider);
    CFRelease(provider); CFRelease(data);
    if (!font) return false;
    CFErrorRef error = nullptr;
    bool result = CTFontManagerRegisterGraphicsFont(font, &error);
    if (result) registered.fonts.push_back(font);
    else
    {
        result = error && CFErrorGetCode(error) == kCTFontManagerErrorAlreadyRegistered;
        CGFontRelease(font);
    }
    if (error) CFRelease(error);
    return result;
}
// Keep metrics local to the sized, styled font. Long console sessions can
// produce arbitrarily many different runs, so bound both tables.
struct COSXFont::MetricsCache
{
    struct ABC { int a, b, c; };
    struct Kerned { float wide, a, c; };
    std::mutex mutex;
    std::unordered_map<uint32_t, ABC> glyphs;
    std::unordered_map<uint64_t, Kerned> runs;
};

COSXFont::COSXFont() = default;
COSXFont::~COSXFont() { if (m_Font) CFRelease(m_Font); }
bool COSXFont::Create(const char *name, int tall, int weight, int blur, int scanlines, int flags)
{
    if (m_Font) CFRelease(m_Font);
    m_Cache.reset();
    m_Font = nullptr; m_szName = "";
    if (!name || !*name || tall <= 0 || tall > 512 || blur < 0 || blur > 32) return false;
    CFStringRef requested = CFStringCreateWithCString(nullptr, name, kCFStringEncodingUTF8);
    if (!requested) return false;
    CTFontRef font = CTFontCreateWithName(requested, tall, nullptr);
    bool match = Matches(requested, CTFontCopyFamilyName(font));
    match = Matches(requested, CTFontCopyPostScriptName(font)) || match;
    match = Matches(requested, CTFontCopyFullName(font)) || match;
    CFRelease(requested);
    if (!match) { CFRelease(font); return false; } // Let FontManager select its fallback.
    CTFontSymbolicTraits traits = 0;
    if (weight >= 600) traits |= kCTFontBoldTrait;
    if (flags & vgui::ISurface::FONTFLAG_ITALIC) traits |= kCTFontItalicTrait;
    if (traits)
    {
        CTFontRef styled = CTFontCreateCopyWithSymbolicTraits(font, 0, nullptr, traits, traits);
        if (styled) { CFRelease(font); font = styled; }
    }
    // VGUI's requested tall is the line height, not CoreText's em size.
    double units = CTFontGetAscent(font) + CTFontGetDescent(font) + CTFontGetLeading(font);
    if (units > 0)
    {
        CTFontRef sized = CTFontCreateCopyWithAttributes(font, tall * CTFontGetSize(font) / units, nullptr, nullptr);
        CFRelease(font); font = sized;
    }
    m_Cache.reset(new MetricsCache);
    m_Font = font; m_szName = name;
    m_iTall = tall; m_iWeight = weight; m_iFlags = flags;
    m_bAntiAliased = (flags & vgui::ISurface::FONTFLAG_ANTIALIAS) != 0;
    m_bUnderlined = (flags & vgui::ISurface::FONTFLAG_UNDERLINE) != 0;
    m_bRotary = (flags & vgui::ISurface::FONTFLAG_ROTARY) != 0;
    m_bAdditive = (flags & vgui::ISurface::FONTFLAG_ADDITIVE) != 0;
    m_iDropShadowOffset = (flags & vgui::ISurface::FONTFLAG_DROPSHADOW) ? 1 : 0;
    m_iOutlineSize = (flags & vgui::ISurface::FONTFLAG_OUTLINE) ? 1 : 0;
    m_iBlur = blur; m_iScanLines = scanlines;
    m_iAscent = static_cast<int>(std::ceil(CTFontGetAscent(font)));
    m_iDescent = static_cast<int>(std::ceil(CTFontGetDescent(font)));
    m_iHeight = tall + 2 * (blur + m_iOutlineSize) + m_iDropShadowOffset;
    m_iMaxCharWidth = static_cast<int>(std::ceil(CTFontGetBoundingBox(font).size.width)) +
                      2 * (blur + m_iOutlineSize) + m_iDropShadowOffset;
    return true;
}
bool COSXFont::IsValid() { return !m_szName.IsEmpty(); }
bool COSXFont::IsEqualTo(const char *name, int tall, int weight, int blur, int scanlines, int flags)
{
    return name && !Q_stricmp(name, m_szName.String()) && tall == m_iTall && weight == m_iWeight &&
           blur == m_iBlur && scanlines == m_iScanLines && flags == m_iFlags;
}
void COSXFont::GetCharABCWidths(int ch, int &a, int &b, int &c)
{
    a = b = c = 0;
    if (!m_Font) return;
    uint32_t scalar = Scalar(ch);
    std::lock_guard<std::mutex> lock(m_Cache->mutex);
    auto &glyphs = m_Cache->glyphs;
    auto it = glyphs.find(scalar);
    if (it != glyphs.end())
    {
        a = it->second.a; b = it->second.b; c = it->second.c;
        return;
    }
    CTLineRef line = Line(static_cast<CTFontRef>(m_Font), &scalar, 1);
    if (!line) return;
    CGRect bounds = CTLineGetBoundsWithOptions(line, kCTLineBoundsUseGlyphPathBounds);
    double advance = CTLineGetTypographicBounds(line, nullptr, nullptr, nullptr);
    int pad = m_iBlur + m_iOutlineSize;
    a = static_cast<int>(std::floor(bounds.origin.x)) - pad;
    b = static_cast<int>(std::ceil(bounds.origin.x + bounds.size.width)) - a + pad + m_iDropShadowOffset;
    if (m_bUnderlined) { a = std::min(a, 0); b = std::max(b, static_cast<int>(std::ceil(advance)) - a); }
    c = static_cast<int>(std::ceil(advance)) - a - b;
    CFRelease(line);
    if (glyphs.size() >= 2048) glyphs.clear();
    glyphs.emplace(scalar, MetricsCache::ABC{a, b, c});
}
void COSXFont::GetKernedCharWidth(wchar_t ch, wchar_t before, wchar_t after, float &wide, float &a, float &c)
{
    // Each Unicode scalar fits in 21 bits. Include both neighbours because
    // kerning depends on the surrounding characters.
    const uint64_t key = Scalar(ch) | (uint64_t(Scalar(before)) << 21) | (uint64_t(Scalar(after)) << 42);
    if (m_Cache)
    {
        std::lock_guard<std::mutex> lock(m_Cache->mutex);
        auto it = m_Cache->runs.find(key);
        if (it != m_Cache->runs.end())
        {
            wide = it->second.wide; a = it->second.a; c = it->second.c;
            return;
        }
    }
    int ia, ib, ic;
    GetCharABCWidths(ch, ia, ib, ic);
    a = ia; c = ic; wide = ia + ib + ic;
    if (!m_Font) return;
    uint32_t text[3]; int count = 0;
    if (before) text[count++] = Scalar(before);
    text[count++] = Scalar(ch);
    if (after) text[count++] = Scalar(after);
    CTLineRef line = Line(static_cast<CTFontRef>(m_Font), text, count);
    if (!line) return;
    CFIndex begin = before ? (Scalar(before) > 0xffff ? 2 : 1) : 0;
    CFIndex end = begin + (Scalar(ch) > 0xffff ? 2 : 1);
    wide = CTLineGetOffsetForStringIndex(line, end, nullptr) - CTLineGetOffsetForStringIndex(line, begin, nullptr);
    CFRelease(line);
    std::lock_guard<std::mutex> lock(m_Cache->mutex);
    auto &runs = m_Cache->runs;
    if (runs.size() >= 8192) runs.clear();
    runs.emplace(key, MetricsCache::Kerned{wide, a, c});
}
void COSXFont::GetCharRGBA(wchar_t ch, int width, int height, unsigned char *rgba)
{
    if (!rgba || width <= 0 || height <= 0) return;
    memset(rgba, 0, static_cast<size_t>(width) * height * 4);
    if (!m_Font) return;
    uint32_t scalar = Scalar(ch);
    CTLineRef line = Line(static_cast<CTFontRef>(m_Font), &scalar, 1);
    if (!line) return;
    std::vector<unsigned char> bitmap(static_cast<size_t>(width) * height * 4);
    CGColorSpaceRef colors = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(bitmap.data(), width, height, 8, width * 4, colors,
        kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(colors);
    if (!context) { CFRelease(line); return; }
    int a, b, c; GetCharABCWidths(ch, a, b, c);
    CGContextSetShouldAntialias(context, m_bAntiAliased);
    CGContextSetShouldSmoothFonts(context, false);
    CGContextSetRGBFillColor(context, 1, 1, 1, 1);
    double baseline = height - (m_iBlur + m_iOutlineSize) - m_iAscent;
    CGContextSetTextPosition(context, -a, baseline);
    CTLineDraw(line, context);
    if (m_bUnderlined)
        CGContextFillRect(context, CGRectMake(-a, baseline + CTFontGetUnderlinePosition(static_cast<CTFontRef>(m_Font)),
            a + b + c, std::max(1.0, CTFontGetUnderlineThickness(static_cast<CTFontRef>(m_Font)))));
    CGContextRelease(context); CFRelease(line);
    // Bitmap rows are already top-down. VGUI consumes straight white RGBA,
    // except that the shared Gaussian effect reads coverage from the red
    // channel before producing its own straight RGBA result.
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
        {
            unsigned char alpha = bitmap[(static_cast<size_t>(y) * width + x) * 4 + 3];
            unsigned char *pixel = rgba + (static_cast<size_t>(y) * width + x) * 4;
            pixel[0] = pixel[1] = pixel[2] = m_iBlur ? alpha : 255;
            pixel[3] = alpha;
        }
    ApplyDropShadowToTexture(width, height, rgba, m_iDropShadowOffset);
    ApplyOutlineToTexture(width, height, rgba, m_iOutlineSize);
    ApplyGaussianBlurToTexture(width, height, rgba, m_iBlur);
    ApplyScanlineEffectToTexture(width, height, rgba, m_iScanLines);
    ApplyRotaryEffectToTexture(width, height, rgba, m_bRotary);
}
