// Native 64-bit macOS font backend for the existing COSXFont interface.
#ifndef OSXFONT_CORETEXT_H
#define OSXFONT_CORETEXT_H
#include "tier1/utlstring.h"
#include <stddef.h>
#include <memory>

bool RegisterCoreTextFont(const void *data, size_t size);

class COSXFont
{
public:
    COSXFont();
    virtual ~COSXFont();
    virtual bool Create(const char *name, int tall, int weight, int blur, int scanlines, int flags);
    virtual void GetCharRGBA(wchar_t ch, int width, int height, unsigned char *rgba);
    virtual bool IsEqualTo(const char *name, int tall, int weight, int blur, int scanlines, int flags);
    virtual bool IsValid();
    virtual void GetCharABCWidths(int ch, int &a, int &b, int &c);
    virtual int GetHeight() { return m_iHeight; }
    virtual int GetAscent() { return m_iAscent; }
    virtual int GetDescent() { return m_iDescent; }
    virtual int GetMaxCharWidth() { return m_iMaxCharWidth; }
    virtual int GetFlags() { return m_iFlags; }
    virtual bool GetUnderlined() { return m_bUnderlined; }
    const char *GetName() { return m_szName.String(); }
    virtual int GetWeight() { return m_iWeight; }
    virtual void GetKernedCharWidth(wchar_t ch, wchar_t before, wchar_t after, float &wide, float &a, float &c);
protected:
    // Shared fields used by the existing CBitmapFont subclass.
    CUtlString m_szName;
    int m_iTall = 0, m_iWeight = 0, m_iFlags = 0;
    bool m_bAntiAliased = false, m_bRotary = false, m_bAdditive = false, m_bUnderlined = false;
    int m_iDropShadowOffset = 0, m_iOutlineSize = 0;
    int m_iHeight = 0, m_iMaxCharWidth = 0, m_iAscent = 0, m_iDescent = 0;
    int m_iScanLines = 0, m_iBlur = 0;
private:
    struct MetricsCache;
    std::unique_ptr<MetricsCache> m_Cache;
    const void *m_Font = nullptr; // CTFontRef; keep Apple SDK types out of shared headers.
};
#endif
