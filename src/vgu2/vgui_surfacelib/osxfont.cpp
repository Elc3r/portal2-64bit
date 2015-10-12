//========= Copyright 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <malloc.h>
#include <tier0/dbg.h>
#include <vgui/ISurface.h>
#include <tier0/mem.h>
#include <utlbuffer.h>
#include <vstdlib/vstrtools.h>

#include "vgui_surfacelib/osxfont.h"
#include "FontEffects.h"

#define DEBUG_FONT_CREATE 0

struct MetricsTweaks_t
{
	const char *m_windowsFontName;
	int m_sizeAdjust;
	float m_ascentMultiplier;
	float m_descentMultiplier;
	float m_leadingMultiplier;
};

static const MetricsTweaks_t g_defaultMetricTweaks = { NULL, 0, 1.0, 1.0, 1.0 };// -2, 1.0, 1.0, 1.0 };

static MetricsTweaks_t g_FontMetricTweaks[] =
{
	{ "Helvetica", 0, 1.0, 1.0, 1.05 },
	{ "Helvetica Bold", 0, 1.0, 1.0, 1.0 },
	{ "HL2cross", 0, 0.8, 1.0, 1.1},
	{ "Counter-Strike Logo", 0, 1.0, 1.0, 1.1},
	{ "TF2", -2, 1.0, 1.0, 1.0 },
	{ "TF2 Professor", -2, 1.0, 1.1, 1.1 },
	{ "TF2 Build", -2, 1.0, 1.0, 1.0 },
	{ "UniversLTStd-BoldCn", 0, 1.4, 1.0, 0.8 },	
	{ "UniversLTStd-Cn", 0, 1.2, 1.0, 1.0 },	
	//{ "TF2 Secondary", -2, 1.0, 1.0, 1.0 },
	//	{ "Verdana", 0, 1.25, 1.0, 1.0 },
};

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
COSXFont::COSXFont() : m_ExtendedABCWidthsCache(256, 0, &ExtendedABCWidthsCacheLessFunc), 
m_ExtendedKernedABCWidthsCache( 256, 0, &ExtendedKernedABCWidthsCacheLessFunc )
{
	m_iTall = 0;
  m_iAscent = 0;
  m_iDescent = 0;
	m_iWeight = 0;
	m_iFlags = 0;
	m_iMaxCharWidth = 0;
	m_bAntiAliased = false;
	m_bUnderlined = false;
	m_iBlur = 0;
	m_pGaussianDistribution = NULL;
	m_iScanLines = 0;
	m_bRotary = false;
	m_bAdditive = false;
	m_ContextRef = 0;
	m_pContextMemory = NULL;
	m_ATSUStyle = NULL;
}

//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
COSXFont::~COSXFont()
{
	if ( m_ContextRef )
	{
		CGContextRelease( m_ContextRef );
	}
	
	if ( m_pContextMemory )
		delete [] m_pContextMemory;
	
}

//-----------------------------------------------------------------------------
// Purpose: creates the font from windows.  returns false if font does not exist in the OS.
//-----------------------------------------------------------------------------
bool COSXFont::Create(const char *windowsFontName, int tall, int weight, int blur, int scanlines, int flags)
{
	// setup font properties
	m_szName = windowsFontName;
	m_iTall = tall;
	m_iWeight = weight;
	m_iFlags = flags;
	m_bAntiAliased = flags & FONTFLAG_ANTIALIAS;
#if 0
// the font used in portal2 looks ok (better, in fact) anti-aliased when small, 
	if ( tall < 20 )
	{
		m_bAntiAliased = false;
	}
#endif
	
	m_bUnderlined = flags & FONTFLAG_UNDERLINE;
	m_iDropShadowOffset = (flags & FONTFLAG_DROPSHADOW) ? 1 : 0;
	m_iOutlineSize = (flags & FONTFLAG_OUTLINE) ? 1 : 0;
	m_iBlur = blur;
	m_iScanLines = scanlines;
	m_bRotary = flags & FONTFLAG_ROTARY;
	m_bAdditive = flags & FONTFLAG_ADDITIVE;
	
	OSStatus err; 
	
	m_ATSUFont = kATSFontRefUnspecified;
	CFStringRef fontName = CFStringCreateWithCString( kCFAllocatorDefault, windowsFontName, kCFStringEncodingUTF8 );
	if ( fontName )
	{
		m_ATSUFont = ATSFontFindFromPostScriptName( fontName, kATSOptionFlagsDefault );
		CFRelease( fontName );
	}
#if DEBUG_FONT_CREATE
  else
    printf( "failed to create cfstringref (line %s)\n", __LINE__AS_STRING );
#endif
  
	if ( m_ATSUFont == kATSFontRefUnspecified )
	{
		CFStringRef fontName = CFStringCreateWithCString( kCFAllocatorDefault, windowsFontName, kCFStringEncodingUTF8 );
		if ( fontName )
		{
			m_ATSUFont = ATSFontFindFromName(fontName, kATSOptionFlagsDefault );
			CFRelease( fontName );
		}
#if DEBUG_FONT_CREATE
    else
      printf( "failed to create cfstringref (line %s)\n", __LINE__AS_STRING );
#endif
	}
	
	if ( m_ATSUFont == kATSFontRefUnspecified )
	{
#if DEBUG_FONT_CREATE
    printf( "failing create of %s (line %s)\n", m_szName.String(), __LINE__AS_STRING );
#endif
		m_szName = "";
		return false;		
	}
	
  CFStringRef returnedName;
  err = ATSFontGetName( m_ATSUFont, kATSOptionFlagsDefault, &returnedName );
  if ( err == noErr && returnedName )
  {
    CFStringRef fontName = CFStringCreateWithCString( kCFAllocatorDefault, windowsFontName, kCFStringEncodingUTF8 );
    if ( kCFCompareEqualTo != CFStringCompare( returnedName, fontName, kCFCompareCaseInsensitive) )
    {
#if DEBUG_FONT_CREATE
        printf( "failing create of %s (line %s)\n", m_szName.String(), __LINE__AS_STRING );
#endif
        m_szName = "";
        CFRelease( fontName );
        CFRelease( returnedName );
        return false;
    }
    CFRelease( fontName );
    CFRelease( returnedName );
  }
  
	err = ATSUCreateStyle(&m_ATSUStyle);
	if ( err != noErr )
	{
#if DEBUG_FONT_CREATE
    printf( "failing create of %s (line %s)\n", m_szName.String(), __LINE__AS_STRING );
#endif
		m_szName = "";
		return false;		
	}
	
	ATSFontMetrics aMetrics;
	err = ATSFontGetHorizontalMetrics ( m_ATSUFont, kATSOptionFlagsDefault, &aMetrics );
	if ( err != noErr )
	{
#if DEBUG_FONT_CREATE
    printf( "failing create of %s (line %s)\n", m_szName.String(), __LINE__AS_STRING );
#endif
		m_szName = "";
		return false;				
	}
	
	MetricsTweaks_t metricTweaks = g_defaultMetricTweaks;
	for ( int i = 0; i < Q_ARRAYSIZE( g_FontMetricTweaks ); i++ )
	{
		if ( !Q_stricmp( windowsFontName, g_FontMetricTweaks[i].m_windowsFontName ) )
		{
			metricTweaks = g_FontMetricTweaks[i];
			break;
		}
	}
	
	float floatFontSize = ((float)(m_iTall+metricTweaks.m_sizeAdjust)/(aMetrics.ascent - aMetrics.descent + aMetrics.leading));
	Fixed fontsize = FloatToFixed( floatFontSize );  // font size is based on 72dpi and not pixels, so convert to pixels
	Boolean isItalic = m_iFlags & FONTFLAG_ITALIC;
	Boolean isBold = Q_stristr( windowsFontName, "bold" ) != NULL;;
	Boolean isUnderlined = m_bUnderlined;
	
	const int nAttr = 6;
	ATSUAttributeTag styleTags[nAttr];	
	ATSUAttributeValuePtr styleValues[nAttr];
	ByteCount styleSizes[nAttr];	
	ATSStyleRenderingOptions renderOpt = m_bAntiAliased ? kATSStyleApplyAntiAliasing : kATSStyleNoAntiAliasing;
	
	styleTags[0] = kATSUFontTag;
	styleTags[1] = kATSUSizeTag;	
	styleTags[2] = kATSUQDItalicTag;
	styleTags[3] = kATSUQDBoldfaceTag;
	styleTags[4] = kATSUStyleRenderingOptionsTag;
	styleTags[5] = kATSUQDUnderlineTag;
	
	styleValues[0] = &m_ATSUFont;
	styleValues[1] = &fontsize;
	styleValues[2] = &isItalic;
	styleValues[3] = &isBold;
	styleValues[4] = &renderOpt;
	styleValues[5] = &isUnderlined;
	
	
	styleSizes[0] = sizeof(ATSUFontID);
	styleSizes[1] = sizeof(Fixed);
	styleSizes[2] = sizeof(Boolean);
	styleSizes[3] = sizeof(Boolean);	
	styleSizes[4] = sizeof(renderOpt);	
	styleSizes[5] = sizeof(Boolean);	
	
	err = ATSUSetAttributes( m_ATSUStyle, sizeof(styleTags)/sizeof(styleTags[0]), styleTags, styleSizes, styleValues );	
	if (err != noErr )
	{
#if DEBUG_FONT_CREATE
    printf( "failing create of %s (line %s)\n", m_szName.String(), __LINE__AS_STRING );
#endif
		m_szName = "";
		return false;		
	}
	
	// HACK HACK HACK
	// underlining seems to give back width metrics.
	err = ATSUCreateStyle(&m_ATSUMeasureStyle);
	if ( err != noErr )
	{
#if DEBUG_FONT_CREATE
    printf( "failing create of %s (line %s)\n", m_szName.String(), __LINE__AS_STRING );
#endif
		m_szName = "";
		return false;		
	}
	isUnderlined = false;
	err = ATSUSetAttributes( m_ATSUMeasureStyle, Q_ARRAYSIZE(styleTags), styleTags, styleSizes, styleValues );	
	if (err != noErr )
	{
#if DEBUG_FONT_CREATE
    printf( "failing create of %s (line %s)\n", m_szName.String(), __LINE__AS_STRING );
#endif
		m_szName = "";
		return false;		
	}
	
	m_iAscent = (aMetrics.ascent/(aMetrics.ascent-aMetrics.descent+aMetrics.leading))*(m_iTall+metricTweaks.m_sizeAdjust)*(metricTweaks.m_ascentMultiplier);
	m_iDescent = (aMetrics.descent/(aMetrics.ascent-aMetrics.descent+aMetrics.leading))*(m_iTall+metricTweaks.m_sizeAdjust)*(metricTweaks.m_descentMultiplier);

	m_iHeight = m_iTall + m_iDropShadowOffset + 2 * m_iOutlineSize;
	m_iMaxCharWidth = (metricTweaks.m_leadingMultiplier*aMetrics.maxAdvanceWidth*m_iTall)+0.5;
	
	const size_t bitsPerComponent = 8;
	unsigned int bytesPerRow = m_iMaxCharWidth * 4;
	m_pContextMemory = new char[ (int)bytesPerRow*m_iHeight ];
	Q_memset( m_pContextMemory, 0x0, (int) ( bytesPerRow*m_iHeight) ); 
	CGColorSpaceRef colorSpace = CGColorSpaceCreateDeviceRGB();
	m_ContextRef = CGBitmapContextCreate(
										 m_pContextMemory, m_iMaxCharWidth, m_iHeight,
										 bitsPerComponent,
										 bytesPerRow,
										 colorSpace,
										 kCGImageAlphaPremultipliedLast );
	
	CGColorSpaceRelease(colorSpace);
	
	CGContextSetAllowsAntialiasing( m_ContextRef, m_bAntiAliased );
	CGContextSetShouldAntialias ( m_ContextRef, m_bAntiAliased );
	CGContextSetTextDrawingMode ( m_ContextRef, kCGTextFill ); 
	CGContextSetRGBStrokeColor( m_ContextRef, 1.0, 1.0, 1.0, 1.0 );
	CGContextSetLineWidth( m_ContextRef, 1 );
	
	float color[] = { 1.0, 1.0, 1.0, 1.0 };
	ATSUAttributeTag theTag = kATSURGBAlphaColorTag;
	ByteCount theSize = sizeof(color);
	ATSUAttributeValuePtr theValue = &color;
	
	err = ATSUSetAttributes( m_ATSUStyle, 1, &theTag, &theSize, &theValue );
	if ( err != noErr )
	{
#if DEBUG_FONT_CREATE
    printf( "failing create of %s (line %s)\n", m_szName.String(), __LINE__AS_STRING );
#endif
		m_szName = "";
		return false;
	}	
		
	return true;
}


void COSXFont::GetKernedCharWidth( wchar_t ch, wchar_t chBefore, wchar_t chAfter, float &wide, float &abcA, float &abcC )
{
	abcA = abcC = wide = 0.0f;

	// look for it in the cache
	kerned_abc_cache_t finder = { ch, chBefore, chAfter };
	
	unsigned short iKerned = m_ExtendedKernedABCWidthsCache.Find(finder);
	if (m_ExtendedKernedABCWidthsCache.IsValidIndex(iKerned))
	{
		abcA = m_ExtendedKernedABCWidthsCache[iKerned].abc.abcA;
		abcC = m_ExtendedKernedABCWidthsCache[iKerned].abc.abcC;
		wide = m_ExtendedKernedABCWidthsCache[iKerned].abc.wide;
		return;
	}	
	
	if ( !m_ATSUStyle )
		return;
	
	CFCharacterSetRef badCharSetRef = CFCharacterSetGetPredefined ( kCFCharacterSetIllegal );
	wide = 0;
	abcA = 0;
	
	if ( ch == 0 )
		return;
	
	uint32 i = 0;
	uint32 iTarget = 0;
	bool bBadChar = false;
	wchar_t wchString[4];
	if ( chBefore != 0 )
	{
		bBadChar = CFCharacterSetIsLongCharacterMember ( badCharSetRef, chBefore );
		Assert(!bBadChar);
		if ( !bBadChar)
			wchString[i++] = chBefore;
	}
	
	iTarget = i;
	bBadChar = CFCharacterSetIsLongCharacterMember ( badCharSetRef, ch );
	Assert(!bBadChar);
	if ( bBadChar )
		return; // 0.0 width for bad characters.
	
	wchString[i++] = ch;
	
	if ( chAfter != 0 )
	{
		bBadChar = CFCharacterSetIsLongCharacterMember ( badCharSetRef, chAfter );
		Assert(!bBadChar);
		if ( !bBadChar)
			wchString[i++] = chAfter;
	}
	
	wchString[i] = 0;
	
	
	CFStringRef convertedKey = CFStringCreateWithBytes( kCFAllocatorDefault, (const UInt8 *)wchString, i*sizeof(wchar_t), kCFStringEncodingUTF32LE, false);
	if (!convertedKey)
		return;
	
	char *pchUTF16Text = (char *)malloc( i*2 );
	CFIndex usedBufLen = 0;
	
	CFStringGetBytes( convertedKey, CFRangeMake( 0, (int)i ), kCFStringEncodingUnicode, 0, false, (UInt8 *)pchUTF16Text, i*2, &usedBufLen );
	CFRelease( convertedKey );
	
	UniCharCount runLengths=kATSUToTextEnd;
	ATSUTextLayout tl;	
	OSStatus err = ATSUCreateTextLayoutWithTextPtr( (UniCharArrayPtr)pchUTF16Text, kATSUFromTextBeginning, kATSUToTextEnd, i, 1, &runLengths, &m_ATSUStyle, &tl );
	if ( err != noErr )
	{
		free( pchUTF16Text );
		return;
	}
	
	// prepare ATSUI drawing attributes
	static const ItemCount nMaxControls = 3;
	ATSUAttributeTag theTags[ nMaxControls ];
	ByteCount theSizes[ nMaxControls];
	ATSUAttributeValuePtr theValues[ nMaxControls ];
	ItemCount numcontrols = 0;
	
	ATSUTextMeasurement  lineWidth = IntToFixed( 32000 );
	theTags[numcontrols] = kATSULineWidthTag;
	theSizes[numcontrols] = sizeof( ATSUTextMeasurement );
	theValues[numcontrols++] = &lineWidth;
	
	Fract   alignment  = kATSUStartAlignment;
	theTags[numcontrols] = kATSULineFlushFactorTag;
	theSizes[numcontrols] = sizeof( Fract );
	theValues[numcontrols++] = &alignment;
	
	err = ATSUSetLayoutControls( tl, numcontrols, theTags, theSizes, theValues);
	if ( err != noErr )
		goto exitdestroytl;
	
	ATSLayoutRecord *layoutRecords;
	ItemCount glyphCount;	
	err = ATSUDirectGetLayoutDataArrayPtrFromTextLayout( tl, 0, kATSUDirectDataLayoutRecordATSLayoutRecordCurrent, (void **) &layoutRecords, &glyphCount );
	if(err == noErr)
	{
		ATSGlyphIdealMetrics *pScreenMetricts = new ATSGlyphIdealMetrics [i];
		err = ATSUGlyphGetIdealMetrics( m_ATSUStyle, i, &layoutRecords[0].glyphID, sizeof(ATSLayoutRecord), pScreenMetricts );
		if (err == noErr)
		{
			wide = pScreenMetricts[iTarget].advance.x;
			abcA = pScreenMetricts[iTarget].sideBearing.x - (float)m_iBlur - m_iOutlineSize;
			abcC = pScreenMetricts[iTarget].otherSideBearing.x - (float)m_iBlur - m_iDropShadowOffset - m_iOutlineSize;
		}
		delete [] pScreenMetricts;
	}
	
	if ( ch == L' ' && V_strstr( m_szName.String(), "Helvetica" ) == NULL
		&& V_strstr( m_szName.String(), "Verdana" ) == NULL
		&& !m_iFlags & FONTFLAG_ITALIC )
	{
		if ( m_iTall >= 20 )
			wide -= 3;
		if ( m_iTall >= 10 )
			wide -= 1;
		wide = MAX( wide, 0 );
	}
	
	if ( ( wide < 0.001f && abcA < 0.001f ) )
	{
		// for some fonts the kerning engine has an issue and considers the second character in a pair
		// (i.e the ee in bleed) to be zero width and abcA and the first char to be double width, 
		// so in that case fall back to simple 1 char metericsß
		int a,b,c;
		GetCharABCWidths( ch, a, b, c );
		wide = a+b+c;
		//abcA=MAX(ceil(abcA),a);	
		abcA = a;
		abcC = c;
	}
		
	// fix bad pairwise kerning between f and then i or l characters we see, the font is set to twice as wide as it should be
	if ( ch == L'f' && ( chAfter == L'i' || chAfter == L'l' ) )
	{
		wide /= 2;
	}
	
  // HACK HACK HACK
  // spaces want to dissapear - let's not let them - yes, this is a dirty hack.
  if ( ch == L' ' )
    abcC = 0.0f;
  
	//printf( "GetKernedCharWidth(%s): %c (%f, %f, %f) (%c, %c) (%i %i %i)\n", m_szName.String(), (char)ch, abcA, wide, abcC, chBefore, chAfter, m_iBlur, m_iOutlineSize, m_iDropShadowOffset );
	
	finder.abc.abcA = abcA;
	finder.abc.abcC = abcC;
	finder.abc.wide = wide;
	m_ExtendedKernedABCWidthsCache.Insert(finder);
	
exitdestroytl:
	ATSUDisposeTextLayout( tl );
	free( pchUTF16Text );
}


//-----------------------------------------------------------------------------
// Purpose: writes the char into the specified 32bpp texture
//-----------------------------------------------------------------------------
void COSXFont::GetCharRGBA( wchar_t ch, int rgbaWide, int rgbaTall, unsigned char *rgba )
{
	if (!m_ContextRef )
	{
		Assert( !"Context ref not setup to allow GetCharRGBA" );
		return;
	}
	
	UniChar buffer[2];
	buffer[0] = ch;
	buffer[1] = 0;
	UniCharCount runLength;
	runLength = 1;
	ATSUTextLayout tl;	
	OSStatus err = ATSUCreateTextLayoutWithTextPtr( buffer, 0, 1, 1, 1, &runLength, &m_ATSUStyle, &tl );
	if ( err != noErr )
	{
		return;
	}
	
	// prepare ATSUI drawing attributes
	static const ItemCount nMaxControls = 8;
	ATSUAttributeTag theTags[ nMaxControls ];
	ByteCount theSizes[ nMaxControls];
	ATSUAttributeValuePtr theValues[ nMaxControls ];
	ItemCount numcontrols = 0;
	
	// Tell ATSUI to use CoreGraphics
	theTags[numcontrols] = kATSUCGContextTag;
	theSizes[numcontrols] = sizeof( CGContextRef );
	theValues[numcontrols++] = &m_ContextRef;
	
	ATSUTextMeasurement  lineWidth = IntToFixed( 32000 );
	theTags[numcontrols] = kATSULineWidthTag;
	theSizes[numcontrols] = sizeof( ATSUTextMeasurement );
	theValues[numcontrols++] = &lineWidth;
	
	Fract   alignment  = kATSUStartAlignment;
	theTags[numcontrols] = kATSULineFlushFactorTag;
	theSizes[numcontrols] = sizeof( Fract );
	theValues[numcontrols++] = &alignment;
	
	err = ATSUSetLayoutControls ( tl, numcontrols, theTags, theSizes, theValues);
	if ( err != noErr )
		return;
	
	err = ATSUSetTransientFontMatching( tl , true ) ;
	if ( err != noErr )
		return;
	
	CGRect rect = { { 0, 0 }, { m_iMaxCharWidth, m_iHeight } };
	CGContextClearRect( m_ContextRef, rect );
	
	CGContextFlush( m_ContextRef );
	
	int abcA, abcB, abcC;
	
	GetCharABCWidths( ch, abcA, abcB, abcC );
	
	// You are not seeing a bug.  We need the background to have a full
	// alpha channel since it's going to bitblt in the overlay.  But osx when it renders
	// to a full alpha channel likes to 'antialias' the alpha as well as the color blending.
	// Turning off antialiasing doesn't just make the characters jagged, but when a font
	// is 1 pixel wide it ends up alpha blending into the background.  By rendering it
	// more than once we dominate this alpha.  Looking at worst case, 3 was the magic number.
	// Messing with the anti-aliasing settings on the bitmap, or the alpha config (including
	// alpha-skip-last) caused no change, or complete disabling of antialiasing.  Glad these
	// are cached.
	if ( m_iHeight < 20  )
		err = ATSUDrawText( tl, 0, 1, Long2Fix( -1* abcA + 1 ), Long2Fix( -m_iDescent ) );
	
	if ( m_iHeight < 16 || m_iFlags & FONTFLAG_CUSTOM )
		err = ATSUDrawText( tl, 0, 1, Long2Fix( -1* abcA + 1 ), Long2Fix( -m_iDescent ) );
	
	err = ATSUDrawText( tl, 0, 1, Long2Fix( -1* abcA + 1 ), Long2Fix( -m_iDescent ) );
	if ( err != noErr )
		return;
	
	char *pContextData = (char *)CGBitmapContextGetData( m_ContextRef );
	
	unsigned char *pchPixelData = rgba;
	for ( int y = 0; y < rgbaTall; y++ )
	{
		char *row = pContextData+y*m_iMaxCharWidth*4;
		Q_memcpy( pchPixelData, row, rgbaWide*4 );
		pchPixelData+= ( rgbaWide*4 );
	}
		
	// apply requested effects in specified order
	ApplyDropShadowToTexture( rgbaWide, rgbaTall, rgba, m_iDropShadowOffset );
	ApplyOutlineToTexture( rgbaWide, rgbaTall, rgba, m_iOutlineSize );
	ApplyGaussianBlurToTexture( rgbaWide, rgbaTall, rgba, m_iBlur );
	ApplyScanlineEffectToTexture( rgbaWide, rgbaTall, rgba, m_iScanLines );
	ApplyRotaryEffectToTexture( rgbaWide, rgbaTall, rgba, m_bRotary );
	
	ATSUDisposeTextLayout( tl );
}

//-----------------------------------------------------------------------------
// Purpose: gets the abc widths for a character
//-----------------------------------------------------------------------------
void COSXFont::GetCharABCWidths(int ch, int &a, int &b, int &c)
{
	Assert(IsValid());
	
	// look for it in the cache
	abc_cache_t finder = { (wchar_t)ch };
	
	unsigned short i = m_ExtendedABCWidthsCache.Find(finder);
	if (m_ExtendedABCWidthsCache.IsValidIndex(i))
	{
		a = m_ExtendedABCWidthsCache[i].abc.a;
		b = m_ExtendedABCWidthsCache[i].abc.b;
		c = m_ExtendedABCWidthsCache[i].abc.c;
		return;
	}
	
	static const int nChars = 2;
	static const int theChar = 0;
	// the input character is a wchar_t, in the current locale, we need a UCS-2 (UniChar)
	wchar_t inBuf[nChars];
	inBuf[0] = ch;
	inBuf[1] = 0;
	
	UniChar buffer[nChars];
	uint bufferLen = Q_ARRAYSIZE(buffer);
	
	if ( !V_UnicodeToUCS2( inBuf, sizeof(inBuf), (char*)buffer, sizeof(buffer) ) )
	{
		AssertMsg( false, "iconv failed" );
		return;
	}
	
	UniCharCount runLengths=kATSUToTextEnd;
	ATSUTextLayout tl;	
	OSStatus err = ATSUCreateTextLayoutWithTextPtr( buffer, 0, bufferLen, bufferLen, 1, &runLengths, &m_ATSUMeasureStyle, &tl );
	if ( err != noErr )
		return;
	
	// prepare ATSUI drawing attributes
	static const ItemCount nMaxControls = 3;
	ATSUAttributeTag theTags[ nMaxControls ];
	ByteCount theSizes[ nMaxControls];
	ATSUAttributeValuePtr theValues[ nMaxControls ];
	ItemCount numcontrols = 0;
	
	ATSUTextMeasurement  lineWidth = IntToFixed( 2000 );
	theTags[numcontrols] = kATSULineWidthTag;
	theSizes[numcontrols] = sizeof( ATSUTextMeasurement );
	theValues[numcontrols++] = &lineWidth;
	
	Fract   alignment  = kATSUStartAlignment;
	theTags[numcontrols] = kATSULineFlushFactorTag;
	theSizes[numcontrols] = sizeof( Fract );
	theValues[numcontrols++] = &alignment;
	
	err = ATSUSetLayoutControls( tl, numcontrols, theTags, theSizes, theValues);
	if ( err != noErr )
		return;
	
	ATSLayoutRecord *layoutRecords;
	ItemCount glyphCount;	
	err = ATSUDirectGetLayoutDataArrayPtrFromTextLayout( tl, 0, kATSUDirectDataLayoutRecordATSLayoutRecordCurrent, (void **) &layoutRecords, &glyphCount );
	if(err != noErr)
		return;
	
	ATSGlyphScreenMetrics gm[nChars];	
	err = ATSUGlyphGetScreenMetrics( m_ATSUMeasureStyle, nChars, &layoutRecords[0].glyphID, sizeof(ATSLayoutRecord), FALSE, FALSE, gm );
	if(err != noErr)
		return;
	
	finder.abc.a = ceil(gm[theChar].sideBearing.x - (float)m_iBlur - m_iOutlineSize);
	finder.abc.b = ceil(gm[theChar].deviceAdvance.x + (((float)m_iBlur + m_iOutlineSize) * 2) + m_iDropShadowOffset);
	finder.abc.c = ceil(gm[theChar].otherSideBearing.x - (float)m_iBlur - m_iDropShadowOffset - m_iOutlineSize);
	
	if ( m_iFlags & FONTFLAG_ITALIC )
	{
		finder.abc.b += 4.0f;
	}
	
	if ( finder.abc.a + finder.abc.b + finder.abc.c == 0 )
	{
		if ( finder.abc.b + finder.abc.c == 0 )
			finder.abc.c = 0;
		else if ( finder.abc.a + finder.abc.b == 0 )
			finder.abc.a = 0;
		else 
			finder.abc.a = finder.abc.c = 0;
	}
		
	if ( ch == L' ' && V_strstr( m_szName.String(), "Helvetica" ) == NULL
		&& V_strstr( m_szName.String(), "Verdana" ) == NULL
		&& !m_iFlags & FONTFLAG_ITALIC )
	{
		if (m_iHeight > 20 )
			finder.abc.b -= 3;
		if (m_iHeight > 10 )
			finder.abc.b -= 1;
	}
	
	if ( isspace( (char)ch ) ) 
	{
		if ( finder.abc.b  < 5 )  // hack to make sure our spaces are large enough to see
			finder.abc.b += 2;
	}

	if ( !V_stricmp( m_szName.String(), "UniversLTStd-BoldCn" ) && 
       ( (char)ch == '/' || (char)ch == '\\' || 
         (char)ch == 'W' || (char)ch == 't' ) )
	{
		finder.abc.b += 3; // bounding boxes are too small for the way we render this font, grow them a little
		finder.abc.c -= 1;
	}

  //printf( "GetCharABCWidths(%s): %c (%i, %i, %i)\n", m_szName.String(), (char)ch, finder.abc.a, finder.abc.b, finder.abc.c );
	
	a = finder.abc.a;
	b = finder.abc.b;
	c = finder.abc.c;		
	
	m_ExtendedABCWidthsCache.Insert(finder);
	
	ATSUDirectReleaseLayoutDataArrayPtr( NULL, kATSUDirectDataLayoutRecordATSLayoutRecordCurrent, (void**)&layoutRecords );
	ATSUDisposeTextLayout( tl );
}


//-----------------------------------------------------------------------------
// Purpose: returns true if the font is equivalent to that specified
//-----------------------------------------------------------------------------
bool COSXFont::IsEqualTo(const char *windowsFontName, int tall, int weight, int blur, int scanlines, int flags)
{
	if (!Q_stricmp(windowsFontName, m_szName.String() ) 
		&& m_iTall == tall
		&& m_iWeight == weight
		&& m_iBlur == blur
		&& m_iFlags == flags)
		return true;
	
	return false;
}

//-----------------------------------------------------------------------------
// Purpose: returns true only if this font is valid for use
//-----------------------------------------------------------------------------
bool COSXFont::IsValid()
{
	if ( !m_szName.IsEmpty() && m_szName.String()[0] )
		return true;
	
	return false;
}


//-----------------------------------------------------------------------------
// Purpose: returns the height of the font, in pixels
//-----------------------------------------------------------------------------
int COSXFont::GetHeight()
{
	assert(IsValid());
	return m_iHeight;
}

//-----------------------------------------------------------------------------
// Purpose: returns the ascent of the font, in pixels (ascent=units above the base line)
//-----------------------------------------------------------------------------
int COSXFont::GetAscent()
{
	assert(IsValid());
	return m_iAscent;
}

//-----------------------------------------------------------------------------
// Purpose: returns the ascent of the font, in pixels (ascent=units above the base line)
//-----------------------------------------------------------------------------
int COSXFont::GetDescent()
{
	assert(IsValid());
	return m_iDescent;
}

//-----------------------------------------------------------------------------
// Purpose: returns the maximum width of a character, in pixels
//-----------------------------------------------------------------------------
int COSXFont::GetMaxCharWidth()
{
	assert(IsValid());
	return m_iMaxCharWidth;
}

//-----------------------------------------------------------------------------
// Purpose: returns the flags used to make this font, used by the dynamic resizing code
//-----------------------------------------------------------------------------
int COSXFont::GetFlags()
{
	return m_iFlags;
}

//-----------------------------------------------------------------------------
// Purpose: Comparison function for abc widths storage
//-----------------------------------------------------------------------------
bool COSXFont::ExtendedABCWidthsCacheLessFunc(const abc_cache_t &lhs, const abc_cache_t &rhs)
{
	return lhs.wch < rhs.wch;
}

//-----------------------------------------------------------------------------
// Purpose: Comparison function for abc widths storage
//-----------------------------------------------------------------------------
bool COSXFont::ExtendedKernedABCWidthsCacheLessFunc(const kerned_abc_cache_t &lhs, const kerned_abc_cache_t &rhs)
{
	return lhs.wch < rhs.wch || ( lhs.wch == rhs.wch && lhs.wchBefore < rhs.wchBefore ) 
	|| ( lhs.wch == rhs.wch && lhs.wchBefore == rhs.wchBefore && lhs.wchAfter < rhs.wchAfter );
}


ATSUStyle *COSXFont::SetAsActiveFont( CGContextRef cgContext )
{
	CGContextSelectFont ( cgContext, m_szName.String(), m_iHeight, kCGEncodingMacRoman);
	return &m_ATSUStyle;
}


#ifdef DBGFLAG_VALIDATE
//-----------------------------------------------------------------------------
// Purpose: Ensure that all of our internal structures are consistent, and
//			account for all memory that we've allocated.
// Input:	validator -		Our global validator object
//			pchName -		Our name (typically a member var in our container)
//-----------------------------------------------------------------------------
void COSXFont::Validate( CValidator &validator, char *pchName )
{
	validator.Push( "COSXFont", this, pchName );
	
	m_ExtendedABCWidthsCache.Validate( validator, "m_ExtendedABCWidthsCache" );
	m_ExtendedKernedABCWidthsCache.Validate( validator, "m_ExtendedKernedABCWidthsCache" );
	validator.ClaimMemory( m_pGaussianDistribution );
	
	validator.Pop();
}
#endif // DBGFLAG_VALIDATE
