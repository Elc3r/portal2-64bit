//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: macOS IAvi implementation (AVI/OpenDML recording and AVI materials).
//
//=============================================================================

#include "avi/iavi.h"
#include "avi.h"
#include "filesystem.h"
#include "tier1/strtools.h"
#include "tier1/utllinkedlist.h"
#include "tier1/keyvalues.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/materialsystemutil.h"
#include "materialsystem/itexture.h"
#include "vtf/vtf.h"
#include "pixelwriter.h"
#include "tier3/tier3.h"

#if defined( PLATFORM_64BITS )
#include "ffmpeg_movie.h"
#endif

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace
{

const uint32 kAviFlagHasIndex      = 0x00000010u;
const uint32 kAviFlagIsInterleaved = 0x00000100u;
const uint32 kAviFlagTrustCkType   = 0x00000800u;
const uint32 kAviIdxKeyframe       = 0x00000010u;

const uint8  kAviIndexOfIndexes    = 0x00u;
const uint8  kAviIndexOfChunks     = 0x01u;

const uint32 kMaxSuperIndexEntries = 256u;
const uint32 kSuperIndexPayloadSize = 24u + kMaxSuperIndexEntries * 16u;
const uint32 kDmlhPayloadSize       = 248u;
const uint64 kDefaultMaxRiffBytes   = 1024ULL * 1024ULL * 1024ULL; // 1 GiB per RIFF segment

inline uint32 MakeFourCC( char a, char b, char c, char d )
{
	return ( static_cast<uint32>( static_cast<uint8>( a ) ) ) |
	       ( static_cast<uint32>( static_cast<uint8>( b ) ) << 8 ) |
	       ( static_cast<uint32>( static_cast<uint8>( c ) ) << 16 ) |
	       ( static_cast<uint32>( static_cast<uint8>( d ) ) << 24 );
}

inline bool WriteBytes( FILE *fp, const void *pData, size_t nBytes )
{
	return nBytes == 0 || fwrite( pData, 1, nBytes, fp ) == nBytes;
}

inline bool WriteU8( FILE *fp, uint8 v )
{
	return WriteBytes( fp, &v, 1 );
}

inline bool WriteU16( FILE *fp, uint16 v )
{
	uint8 b[2] = {
		static_cast<uint8>( v & 0xFFu ),
		static_cast<uint8>( ( v >> 8 ) & 0xFFu )
	};
	return WriteBytes( fp, b, 2 );
}

inline bool WriteU32( FILE *fp, uint32 v )
{
	uint8 b[4] = {
		static_cast<uint8>( v & 0xFFu ),
		static_cast<uint8>( ( v >> 8 ) & 0xFFu ),
		static_cast<uint8>( ( v >> 16 ) & 0xFFu ),
		static_cast<uint8>( ( v >> 24 ) & 0xFFu )
	};
	return WriteBytes( fp, b, 4 );
}

inline bool WriteU64( FILE *fp, uint64 v )
{
	return WriteU32( fp, static_cast<uint32>( v & 0xFFFFFFFFULL ) ) &&
	       WriteU32( fp, static_cast<uint32>( v >> 32 ) );
}

inline bool WriteZeros( FILE *fp, size_t nBytes )
{
	static const uint8 kZeroBuf[256] = { 0 };
	while ( nBytes > 0 )
	{
		size_t chunk = ( nBytes < sizeof( kZeroBuf ) ) ? nBytes : sizeof( kZeroBuf );
		if ( !WriteBytes( fp, kZeroBuf, chunk ) )
			return false;
		nBytes -= chunk;
	}
	return true;
}

inline bool PatchU32( FILE *fp, uint64 offset, uint32 v )
{
	if ( fseeko( fp, static_cast<off_t>( offset ), SEEK_SET ) != 0 )
		return false;
	return WriteU32( fp, v );
}

struct Idx1Entry_t
{
	uint32 m_ChunkId;
	uint32 m_Flags;
	uint32 m_Offset;
	uint32 m_Size;
};

struct StdIndexEntry_t
{
	uint32 m_DataOffset; // Relative to segment movi base (points to chunk payload)
	uint32 m_Size;       // Bit 31 == 0 -> keyframe
};

struct SuperIndexEntry_t
{
	uint64 m_Offset;   // Absolute file offset of ix00/ix01 chunk header
	uint32 m_Size;     // Total byte size of ix00/ix01 chunk including 8-byte header
	uint32 m_Duration; // Number of frames/samples covered by this standard index
};

} // namespace


//-----------------------------------------------------------------------------
//
// Class used to write out AVI files (uncompressed 24-bit BGR + 16-bit PCM WAV,
// with automatic OpenDML 2.0 AVIX segmentation for recordings exceeding 1 GiB).
//
//-----------------------------------------------------------------------------
class CAviFile
{
public:
	CAviFile();
	~CAviFile();

	bool Init( const AVIParams_t& params, void *hWnd );
	void Shutdown();
	void AppendMovieSound( short *buf, size_t bufsize );
	void AppendMovieFrame( const BGR888_t *pRGBData );
	bool IsValid() const { return m_bValid; }

private:
	void Reset();
	bool CreateVideoStreams( const AVIParams_t& params, void *hWnd );
	bool CreateAudioStream( const AVIParams_t& params );
	bool WriteHeaders();
	bool RotateRiffSegment();
	bool WriteStandardIndex( uint32 ixFourCC, uint32 chunkFourCC, const std::vector<StdIndexEntry_t> &entries, uint32 duration, std::vector<SuperIndexEntry_t> &superEntries );
	bool CloseCurrentSegment( bool bWriteOpenDMLIndex );
	bool PatchSuperIndex( uint64 chunkOffset, uint32 chunkFourCC, const std::vector<SuperIndexEntry_t> &entries );
	bool FinalizeFile();
	bool ResolveOutputPath( const AVIParams_t &params, char *pOutPath, size_t outPathSize );

	FILE			*m_pFile;
	bool			m_bValid;
	bool			m_bHasAudio;
	bool			m_bOpenDML;

	int				m_nWidth;
	int				m_nHeight;
	int				m_nRowStride;
	uint32			m_nVideoFrameSizeBytes;
	int				m_nFrameRate;
	int				m_nFrameScale;

	int				m_nSampleRate;
	int				m_nSampleBits;
	int				m_nNumChannels;
	uint32			m_nAudioBlockAlign;

	uint32			m_nFrame;
	uint32			m_nFirstRiffFrames;
	uint64			m_nSample;
	uint64			m_nTotalAudioBytes;
	uint32			m_nMaxAudioChunkBytes;
	uint32			m_nSegmentVideoFrames;
	uint32			m_nSegmentAudioFrames;
	uint64			m_nMaxRiffBytes;

	uint64			m_nCurrentRiffOffset;
	uint64			m_nCurrentMoviListOffset;
	uint64			m_nCurrentMoviDataOffset;

	uint64			m_nAvihTotalFramesOffset;
	uint64			m_nAvihMaxBytesPerSecOffset;
	uint64			m_nVideoStrhLengthOffset;
	uint64			m_nVideoIndxChunkOffset;
	uint64			m_nAudioStrhLengthOffset;
	uint64			m_nAudioStrhSuggestedBufOffset;
	uint64			m_nAudioIndxChunkOffset;
	uint64			m_nDmlhTotalFramesOffset;

	std::vector<uint8>				m_FrameBuffer;
	std::vector<Idx1Entry_t>		m_Idx1Entries;
	std::vector<StdIndexEntry_t>	m_SegmentVideoEntries;
	std::vector<StdIndexEntry_t>	m_SegmentAudioEntries;
	std::vector<SuperIndexEntry_t>	m_VideoSuperEntries;
	std::vector<SuperIndexEntry_t>	m_AudioSuperEntries;
};


//-----------------------------------------------------------------------------
// Constructor / Destructor
//-----------------------------------------------------------------------------
CAviFile::CAviFile()
	: m_pFile( NULL )
{
	Reset();
}

CAviFile::~CAviFile()
{
	Shutdown();
}


//-----------------------------------------------------------------------------
// Reset the avi file state
//-----------------------------------------------------------------------------
void CAviFile::Reset()
{
	if ( m_pFile )
	{
		fclose( m_pFile );
		m_pFile = NULL;
	}

	m_bValid = false;
	m_bHasAudio = false;
	m_bOpenDML = false;

	m_nWidth = 0;
	m_nHeight = 0;
	m_nRowStride = 0;
	m_nVideoFrameSizeBytes = 0;
	m_nFrameRate = 0;
	m_nFrameScale = 1;

	m_nSampleRate = 0;
	m_nSampleBits = 0;
	m_nNumChannels = 0;
	m_nAudioBlockAlign = 0;

	m_nFrame = 0;
	m_nFirstRiffFrames = 0;
	m_nSample = 0;
	m_nTotalAudioBytes = 0;
	m_nMaxAudioChunkBytes = 0;
	m_nSegmentVideoFrames = 0;
	m_nSegmentAudioFrames = 0;
	m_nMaxRiffBytes = kDefaultMaxRiffBytes;

	m_nCurrentRiffOffset = 0;
	m_nCurrentMoviListOffset = 0;
	m_nCurrentMoviDataOffset = 0;

	m_nAvihTotalFramesOffset = 0;
	m_nAvihMaxBytesPerSecOffset = 0;
	m_nVideoStrhLengthOffset = 0;
	m_nVideoIndxChunkOffset = 0;
	m_nAudioStrhLengthOffset = 0;
	m_nAudioStrhSuggestedBufOffset = 0;
	m_nAudioIndxChunkOffset = 0;
	m_nDmlhTotalFramesOffset = 0;

	m_FrameBuffer.clear();
	m_Idx1Entries.clear();
	m_SegmentVideoEntries.clear();
	m_SegmentAudioEntries.clear();
	m_VideoSuperEntries.clear();
	m_AudioSuperEntries.clear();
}


bool CAviFile::ResolveOutputPath( const AVIParams_t &params, char *pOutPath, size_t outPathSize )
{
	if ( !params.m_pFileName[0] || !pOutPath || outPathSize == 0 )
		return false;

	char avifilename[512];
	Q_snprintf( avifilename, sizeof( avifilename ), "%s", params.m_pFileName );
	Q_SetExtension( avifilename, ".avi", sizeof( avifilename ) );

	if ( Q_IsAbsolutePath( avifilename ) || !g_pFullFileSystem )
	{
		Q_strncpy( pOutPath, avifilename, outPathSize );
		return true;
	}

	const char *pPathID = params.m_pPathID[0] ? params.m_pPathID : "MOD";

	// Ensure parent subdirectories exist under the target search path.
	char dirPath[512];
	if ( Q_ExtractFilePath( avifilename, dirPath, sizeof( dirPath ) ) && dirPath[0] )
	{
		g_pFullFileSystem->CreateDirHierarchy( dirPath, pPathID );
	}

	// Create/truncate via IFileSystem first so RelativePathToFullPath resolves the
	// actual writable path (e.g., game/portal2/<name>.avi) even for a brand-new file.
	FileHandle_t hTouch = g_pFullFileSystem->Open( avifilename, "wb", pPathID );
	if ( hTouch != FILESYSTEM_INVALID_HANDLE )
	{
		g_pFullFileSystem->Close( hTouch );
	}

	pOutPath[0] = '\0';
	g_pFullFileSystem->RelativePathToFullPath( avifilename, pPathID, pOutPath, static_cast<int>( outPathSize ) );
	if ( !pOutPath[0] )
	{
		Q_strncpy( pOutPath, avifilename, outPathSize );
	}
	return true;
}


//-----------------------------------------------------------------------------
// Start recording an AVI
//-----------------------------------------------------------------------------
bool CAviFile::Init( const AVIParams_t& params, void *hWnd )
{
	Reset();

	if ( params.m_nWidth <= 0 || params.m_nHeight <= 0 || params.m_nFrameRate <= 0 || params.m_nFrameScale <= 0 )
	{
		Warning( "CAviFile::Init: invalid AVI parameters (%dx%d, rate=%d/%d)\n",
			params.m_nWidth, params.m_nHeight, params.m_nFrameRate, params.m_nFrameScale );
		return false;
	}

	char fullavifilename[512];
	if ( !ResolveOutputPath( params, fullavifilename, sizeof( fullavifilename ) ) )
		return false;

	m_pFile = fopen( fullavifilename, "wb" );
	if ( !m_pFile )
	{
		Warning( "CAviFile::Init: failed to open '%s' for writing\n", fullavifilename );
		return false;
	}

	m_nFrameRate = params.m_nFrameRate;
	m_nFrameScale = params.m_nFrameScale;
	m_nWidth = params.m_nWidth;
	m_nHeight = params.m_nHeight;

	if ( !CreateVideoStreams( params, hWnd ) )
	{
		Reset();
		return false;
	}

	if ( !CreateAudioStream( params ) )
	{
		Reset();
		return false;
	}

	if ( !WriteHeaders() )
	{
		Warning( "CAviFile::Init: failed writing AVI headers to '%s'\n", fullavifilename );
		Reset();
		return false;
	}

	m_bValid = true;
	return true;
}


bool CAviFile::CreateVideoStreams( const AVIParams_t& params, void *hWnd )
{
	(void)hWnd;
	(void)params;

	// Windows 24-bit BI_RGB DIB scanlines are padded to 4-byte boundaries.
	m_nRowStride = ( m_nWidth * 3 + 3 ) & ~3;
	uint64 frameBytes = static_cast<uint64>( m_nRowStride ) * static_cast<uint64>( m_nHeight );
	if ( frameBytes == 0 || frameBytes > 0x7FFFFFFFULL )
		return false;

	m_nVideoFrameSizeBytes = static_cast<uint32>( frameBytes );
	m_FrameBuffer.assign( static_cast<size_t>( m_nVideoFrameSizeBytes ), 0 );
	return true;
}


bool CAviFile::CreateAudioStream( const AVIParams_t& params )
{
	if ( params.m_nSampleRate > 0 && params.m_nNumChannels > 0 && params.m_nSampleBits > 0 && ( params.m_nSampleBits % 8 ) == 0 )
	{
		m_bHasAudio = true;
		m_nSampleRate = params.m_nSampleRate;
		m_nSampleBits = params.m_nSampleBits;
		m_nNumChannels = params.m_nNumChannels;
		m_nAudioBlockAlign = static_cast<uint32>( m_nNumChannels * ( m_nSampleBits / 8 ) );
	}
	else
	{
		m_bHasAudio = false;
		m_nSampleRate = 0;
		m_nSampleBits = 0;
		m_nNumChannels = 0;
		m_nAudioBlockAlign = 0;
	}
	return true;
}


bool CAviFile::WriteHeaders()
{
	const uint32 kStreamCount = m_bHasAudio ? 2u : 1u;
	const uint32 kMicroSecPerFrame = static_cast<uint32>(
		llround( 1000000.0 * static_cast<double>( m_nFrameScale ) / static_cast<double>( m_nFrameRate ) ) );
	const double fps = static_cast<double>( m_nFrameRate ) / static_cast<double>( m_nFrameScale );
	const uint64 audioBytesPerSec = m_bHasAudio ? static_cast<uint64>( m_nSampleRate ) * m_nAudioBlockAlign : 0ULL;
	const uint64 maxBytesPerSec64 = static_cast<uint64>( fps * m_nVideoFrameSizeBytes ) + audioBytesPerSec;
	const uint32 kMaxBytesPerSec = ( maxBytesPerSec64 > 0xFFFFFFFFULL ) ? 0xFFFFFFFFu : static_cast<uint32>( maxBytesPerSec64 );

	// RIFF 'AVI ' header (size patched on segment close)
	m_nCurrentRiffOffset = static_cast<uint64>( ftello( m_pFile ) );
	if ( !WriteU32( m_pFile, MakeFourCC( 'R', 'I', 'F', 'F' ) ) ||
	     !WriteU32( m_pFile, 0 ) ||
	     !WriteU32( m_pFile, MakeFourCC( 'A', 'V', 'I', ' ' ) ) )
		return false;

	// LIST 'hdrl'
	uint64 hdrlListOffset = static_cast<uint64>( ftello( m_pFile ) );
	if ( !WriteU32( m_pFile, MakeFourCC( 'L', 'I', 'S', 'T' ) ) ||
	     !WriteU32( m_pFile, 0 ) ||
	     !WriteU32( m_pFile, MakeFourCC( 'h', 'd', 'r', 'l' ) ) )
		return false;

	// 'avih' (MainAVIHeader, 56 bytes)
	if ( !WriteU32( m_pFile, MakeFourCC( 'a', 'v', 'i', 'h' ) ) ||
	     !WriteU32( m_pFile, 56u ) ||
	     !WriteU32( m_pFile, kMicroSecPerFrame ) )
		return false;
	m_nAvihMaxBytesPerSecOffset = static_cast<uint64>( ftello( m_pFile ) );
	if ( !WriteU32( m_pFile, kMaxBytesPerSec ) ||
	     !WriteU32( m_pFile, 0u ) || // dwPaddingGranularity
	     !WriteU32( m_pFile, kAviFlagHasIndex | kAviFlagIsInterleaved | kAviFlagTrustCkType ) )
		return false;
	m_nAvihTotalFramesOffset = static_cast<uint64>( ftello( m_pFile ) );
	if ( !WriteU32( m_pFile, 0u ) || // dwTotalFrames (patched)
	     !WriteU32( m_pFile, 0u ) || // dwInitialFrames
	     !WriteU32( m_pFile, kStreamCount ) ||
	     !WriteU32( m_pFile, m_nVideoFrameSizeBytes ) ||
	     !WriteU32( m_pFile, static_cast<uint32>( m_nWidth ) ) ||
	     !WriteU32( m_pFile, static_cast<uint32>( m_nHeight ) ) ||
	     !WriteZeros( m_pFile, 16 ) ) // dwReserved[4]
		return false;

	// Video stream LIST 'strl'
	uint64 videoStrlOffset = static_cast<uint64>( ftello( m_pFile ) );
	if ( !WriteU32( m_pFile, MakeFourCC( 'L', 'I', 'S', 'T' ) ) ||
	     !WriteU32( m_pFile, 0u ) ||
	     !WriteU32( m_pFile, MakeFourCC( 's', 't', 'r', 'l' ) ) )
		return false;

	// Video 'strh' (56 bytes)
	if ( !WriteU32( m_pFile, MakeFourCC( 's', 't', 'r', 'h' ) ) ||
	     !WriteU32( m_pFile, 56u ) ||
	     !WriteU32( m_pFile, MakeFourCC( 'v', 'i', 'd', 's' ) ) ||
	     !WriteU32( m_pFile, 0u ) || // fccHandler = BI_RGB uncompressed
	     !WriteU32( m_pFile, 0u ) || // dwFlags
	     !WriteU16( m_pFile, 0u ) || // wPriority
	     !WriteU16( m_pFile, 0u ) || // wLanguage
	     !WriteU32( m_pFile, 0u ) || // dwInitialFrames
	     !WriteU32( m_pFile, static_cast<uint32>( m_nFrameScale ) ) ||
	     !WriteU32( m_pFile, static_cast<uint32>( m_nFrameRate ) ) ||
	     !WriteU32( m_pFile, 0u ) )  // dwStart
		return false;
	m_nVideoStrhLengthOffset = static_cast<uint64>( ftello( m_pFile ) );
	if ( !WriteU32( m_pFile, 0u ) || // dwLength (patched)
	     !WriteU32( m_pFile, m_nVideoFrameSizeBytes ) ||
	     !WriteU32( m_pFile, 0xFFFFFFFFu ) || // dwQuality
	     !WriteU32( m_pFile, 0u ) || // dwSampleSize
	     !WriteU16( m_pFile, 0u ) || // rcFrame.left
	     !WriteU16( m_pFile, 0u ) || // rcFrame.top
	     !WriteU16( m_pFile, static_cast<uint16>( m_nWidth ) ) ||
	     !WriteU16( m_pFile, static_cast<uint16>( m_nHeight ) ) )
		return false;

	// Video 'strf' (BITMAPINFOHEADER, 40 bytes)
	if ( !WriteU32( m_pFile, MakeFourCC( 's', 't', 'r', 'f' ) ) ||
	     !WriteU32( m_pFile, 40u ) ||
	     !WriteU32( m_pFile, 40u ) || // biSize
	     !WriteU32( m_pFile, static_cast<uint32>( m_nWidth ) ) ||
	     !WriteU32( m_pFile, static_cast<uint32>( m_nHeight ) ) || // positive = bottom-up BGR24
	     !WriteU16( m_pFile, 1u ) ||  // biPlanes
	     !WriteU16( m_pFile, 24u ) || // biBitCount
	     !WriteU32( m_pFile, 0u ) ||  // biCompression = BI_RGB
	     !WriteU32( m_pFile, m_nVideoFrameSizeBytes ) ||
	     !WriteU32( m_pFile, 0u ) ||  // biXPelsPerMeter
	     !WriteU32( m_pFile, 0u ) ||  // biYPelsPerMeter
	     !WriteU32( m_pFile, 0u ) ||  // biClrUsed
	     !WriteU32( m_pFile, 0u ) )   // biClrImportant
		return false;

	// Reserved placeholder for OpenDML video super-index ('JUNK' unless OpenDML is activated)
	m_nVideoIndxChunkOffset = static_cast<uint64>( ftello( m_pFile ) );
	if ( !WriteU32( m_pFile, MakeFourCC( 'J', 'U', 'N', 'K' ) ) ||
	     !WriteU32( m_pFile, kSuperIndexPayloadSize ) ||
	     !WriteZeros( m_pFile, kSuperIndexPayloadSize ) )
		return false;

	uint64 videoStrlEnd = static_cast<uint64>( ftello( m_pFile ) );
	if ( !PatchU32( m_pFile, videoStrlOffset + 4, static_cast<uint32>( videoStrlEnd - videoStrlOffset - 8 ) ) ||
	     fseeko( m_pFile, static_cast<off_t>( videoStrlEnd ), SEEK_SET ) != 0 )
		return false;

	// Audio stream LIST 'strl'
	if ( m_bHasAudio )
	{
		uint64 audioStrlOffset = static_cast<uint64>( ftello( m_pFile ) );
		if ( !WriteU32( m_pFile, MakeFourCC( 'L', 'I', 'S', 'T' ) ) ||
		     !WriteU32( m_pFile, 0u ) ||
		     !WriteU32( m_pFile, MakeFourCC( 's', 't', 'r', 'l' ) ) )
			return false;

		// Audio 'strh' (56 bytes)
		if ( !WriteU32( m_pFile, MakeFourCC( 's', 't', 'r', 'h' ) ) ||
		     !WriteU32( m_pFile, 56u ) ||
		     !WriteU32( m_pFile, MakeFourCC( 'a', 'u', 'd', 's' ) ) ||
		     !WriteU32( m_pFile, 0u ) || // fccHandler
		     !WriteU32( m_pFile, 0u ) || // dwFlags
		     !WriteU16( m_pFile, 0u ) || // wPriority
		     !WriteU16( m_pFile, 0u ) || // wLanguage
		     !WriteU32( m_pFile, 0u ) || // dwInitialFrames
		     !WriteU32( m_pFile, m_nAudioBlockAlign ) ||
		     !WriteU32( m_pFile, static_cast<uint32>( m_nSampleRate ) * m_nAudioBlockAlign ) ||
		     !WriteU32( m_pFile, 0u ) )  // dwStart
			return false;
		m_nAudioStrhLengthOffset = static_cast<uint64>( ftello( m_pFile ) );
		if ( !WriteU32( m_pFile, 0u ) ) // dwLength (patched)
			return false;
		m_nAudioStrhSuggestedBufOffset = static_cast<uint64>( ftello( m_pFile ) );
		if ( !WriteU32( m_pFile, 0u ) || // dwSuggestedBufferSize (patched)
		     !WriteU32( m_pFile, 0xFFFFFFFFu ) ||
		     !WriteU32( m_pFile, m_nAudioBlockAlign ) ||
		     !WriteZeros( m_pFile, 8 ) ) // rcFrame
			return false;

		// Audio 'strf' (WAVEFORMATEX, 18 bytes)
		if ( !WriteU32( m_pFile, MakeFourCC( 's', 't', 'r', 'f' ) ) ||
		     !WriteU32( m_pFile, 18u ) ||
		     !WriteU16( m_pFile, 1u ) || // WAVE_FORMAT_PCM
		     !WriteU16( m_pFile, static_cast<uint16>( m_nNumChannels ) ) ||
		     !WriteU32( m_pFile, static_cast<uint32>( m_nSampleRate ) ) ||
		     !WriteU32( m_pFile, static_cast<uint32>( m_nSampleRate ) * m_nAudioBlockAlign ) ||
		     !WriteU16( m_pFile, static_cast<uint16>( m_nAudioBlockAlign ) ) ||
		     !WriteU16( m_pFile, static_cast<uint16>( m_nSampleBits ) ) ||
		     !WriteU16( m_pFile, 0u ) )  // cbSize
			return false;

		// Reserved placeholder for OpenDML audio super-index
		m_nAudioIndxChunkOffset = static_cast<uint64>( ftello( m_pFile ) );
		if ( !WriteU32( m_pFile, MakeFourCC( 'J', 'U', 'N', 'K' ) ) ||
		     !WriteU32( m_pFile, kSuperIndexPayloadSize ) ||
		     !WriteZeros( m_pFile, kSuperIndexPayloadSize ) )
			return false;

		uint64 audioStrlEnd = static_cast<uint64>( ftello( m_pFile ) );
		if ( !PatchU32( m_pFile, audioStrlOffset + 4, static_cast<uint32>( audioStrlEnd - audioStrlOffset - 8 ) ) ||
		     fseeko( m_pFile, static_cast<off_t>( audioStrlEnd ), SEEK_SET ) != 0 )
			return false;
	}

	// OpenDML LIST 'odml' -> 'dmlh'
	if ( !WriteU32( m_pFile, MakeFourCC( 'L', 'I', 'S', 'T' ) ) ||
	     !WriteU32( m_pFile, 4u + 8u + kDmlhPayloadSize ) ||
	     !WriteU32( m_pFile, MakeFourCC( 'o', 'd', 'm', 'l' ) ) ||
	     !WriteU32( m_pFile, MakeFourCC( 'd', 'm', 'l', 'h' ) ) ||
	     !WriteU32( m_pFile, kDmlhPayloadSize ) )
		return false;
	m_nDmlhTotalFramesOffset = static_cast<uint64>( ftello( m_pFile ) );
	if ( !WriteZeros( m_pFile, kDmlhPayloadSize ) )
		return false;

	// Patch LIST 'hdrl' size
	uint64 hdrlEnd = static_cast<uint64>( ftello( m_pFile ) );
	if ( !PatchU32( m_pFile, hdrlListOffset + 4, static_cast<uint32>( hdrlEnd - hdrlListOffset - 8 ) ) ||
	     fseeko( m_pFile, static_cast<off_t>( hdrlEnd ), SEEK_SET ) != 0 )
		return false;

	// Open first LIST 'movi'
	m_nCurrentMoviListOffset = static_cast<uint64>( ftello( m_pFile ) );
	if ( !WriteU32( m_pFile, MakeFourCC( 'L', 'I', 'S', 'T' ) ) ||
	     !WriteU32( m_pFile, 0u ) ||
	     !WriteU32( m_pFile, MakeFourCC( 'm', 'o', 'v', 'i' ) ) )
		return false;
	m_nCurrentMoviDataOffset = m_nCurrentMoviListOffset + 8;

	return true;
}


bool CAviFile::WriteStandardIndex(
	uint32 ixFourCC,
	uint32 chunkFourCC,
	const std::vector<StdIndexEntry_t> &entries,
	uint32 duration,
	std::vector<SuperIndexEntry_t> &superEntries )
{
	if ( entries.empty() || superEntries.size() >= kMaxSuperIndexEntries )
		return true;

	uint64 ixOffset = static_cast<uint64>( ftello( m_pFile ) );
	uint32 payloadSize = 24u + static_cast<uint32>( entries.size() ) * 8u;

	if ( !WriteU32( m_pFile, ixFourCC ) ||
	     !WriteU32( m_pFile, payloadSize ) ||
	     !WriteU16( m_pFile, 2u ) || // wLongsPerEntry
	     !WriteU8( m_pFile, 0u ) ||  // bIndexSubType
	     !WriteU8( m_pFile, kAviIndexOfChunks ) ||
	     !WriteU32( m_pFile, static_cast<uint32>( entries.size() ) ) ||
	     !WriteU32( m_pFile, chunkFourCC ) ||
	     !WriteU64( m_pFile, m_nCurrentMoviDataOffset ) || // qwBaseOffset
	     !WriteU32( m_pFile, 0u ) )                        // dwReserved3
		return false;

	for ( size_t i = 0; i < entries.size(); ++i )
	{
		if ( !WriteU32( m_pFile, entries[i].m_DataOffset ) ||
		     !WriteU32( m_pFile, entries[i].m_Size ) )
			return false;
	}

	SuperIndexEntry_t sup;
	sup.m_Offset = ixOffset;
	sup.m_Size = 8u + payloadSize;
	sup.m_Duration = duration;
	superEntries.push_back( sup );
	return true;
}


bool CAviFile::CloseCurrentSegment( bool bWriteOpenDMLIndex )
{
	if ( bWriteOpenDMLIndex )
	{
		if ( !WriteStandardIndex(
				MakeFourCC( 'i', 'x', '0', '0' ),
				MakeFourCC( '0', '0', 'd', 'b' ),
				m_SegmentVideoEntries,
				m_nSegmentVideoFrames,
				m_VideoSuperEntries ) )
			return false;

		if ( m_bHasAudio )
		{
			if ( !WriteStandardIndex(
					MakeFourCC( 'i', 'x', '0', '1' ),
					MakeFourCC( '0', '1', 'w', 'b' ),
					m_SegmentAudioEntries,
					m_nSegmentAudioFrames,
					m_AudioSuperEntries ) )
				return false;
		}
	}

	uint64 moviEnd = static_cast<uint64>( ftello( m_pFile ) );
	if ( !PatchU32( m_pFile, m_nCurrentMoviListOffset + 4, static_cast<uint32>( moviEnd - m_nCurrentMoviListOffset - 8 ) ) ||
	     fseeko( m_pFile, static_cast<off_t>( moviEnd ), SEEK_SET ) != 0 )
		return false;

	// Write legacy 'idx1' index for the first RIFF 'AVI ' segment only.
	if ( m_nCurrentRiffOffset == 0 )
	{
		uint32 idx1Size = static_cast<uint32>( m_Idx1Entries.size() ) * 16u;
		if ( !WriteU32( m_pFile, MakeFourCC( 'i', 'd', 'x', '1' ) ) ||
		     !WriteU32( m_pFile, idx1Size ) )
			return false;

		for ( size_t i = 0; i < m_Idx1Entries.size(); ++i )
		{
			if ( !WriteU32( m_pFile, m_Idx1Entries[i].m_ChunkId ) ||
			     !WriteU32( m_pFile, m_Idx1Entries[i].m_Flags ) ||
			     !WriteU32( m_pFile, m_Idx1Entries[i].m_Offset ) ||
			     !WriteU32( m_pFile, m_Idx1Entries[i].m_Size ) )
				return false;
		}
	}

	uint64 riffEnd = static_cast<uint64>( ftello( m_pFile ) );
	if ( !PatchU32( m_pFile, m_nCurrentRiffOffset + 4, static_cast<uint32>( riffEnd - m_nCurrentRiffOffset - 8 ) ) ||
	     fseeko( m_pFile, static_cast<off_t>( riffEnd ), SEEK_SET ) != 0 )
		return false;

	m_SegmentVideoEntries.clear();
	m_SegmentAudioEntries.clear();
	m_nSegmentVideoFrames = 0;
	m_nSegmentAudioFrames = 0;
	return true;
}


bool CAviFile::RotateRiffSegment()
{
	// Need at least one remaining slot in the super-index for the new segment.
	if ( m_VideoSuperEntries.size() + 1 >= kMaxSuperIndexEntries ||
	     ( m_bHasAudio && m_AudioSuperEntries.size() + 1 >= kMaxSuperIndexEntries ) )
	{
		return false;
	}

	m_bOpenDML = true;
	if ( !CloseCurrentSegment( true ) )
		return false;

	// Open a new RIFF 'AVIX' -> LIST 'movi' segment.
	m_nCurrentRiffOffset = static_cast<uint64>( ftello( m_pFile ) );
	if ( !WriteU32( m_pFile, MakeFourCC( 'R', 'I', 'F', 'F' ) ) ||
	     !WriteU32( m_pFile, 0u ) ||
	     !WriteU32( m_pFile, MakeFourCC( 'A', 'V', 'I', 'X' ) ) )
		return false;

	m_nCurrentMoviListOffset = static_cast<uint64>( ftello( m_pFile ) );
	if ( !WriteU32( m_pFile, MakeFourCC( 'L', 'I', 'S', 'T' ) ) ||
	     !WriteU32( m_pFile, 0u ) ||
	     !WriteU32( m_pFile, MakeFourCC( 'm', 'o', 'v', 'i' ) ) )
		return false;
	m_nCurrentMoviDataOffset = m_nCurrentMoviListOffset + 8;

	return true;
}


bool CAviFile::PatchSuperIndex( uint64 chunkOffset, uint32 chunkFourCC, const std::vector<SuperIndexEntry_t> &entries )
{
	if ( fseeko( m_pFile, static_cast<off_t>( chunkOffset ), SEEK_SET ) != 0 )
		return false;

	if ( !WriteU32( m_pFile, MakeFourCC( 'i', 'n', 'd', 'x' ) ) ||
	     !WriteU32( m_pFile, kSuperIndexPayloadSize ) ||
	     !WriteU16( m_pFile, 4u ) || // wLongsPerEntry
	     !WriteU8( m_pFile, 0u ) ||  // bIndexSubType
	     !WriteU8( m_pFile, kAviIndexOfIndexes ) ||
	     !WriteU32( m_pFile, static_cast<uint32>( entries.size() ) ) ||
	     !WriteU32( m_pFile, chunkFourCC ) ||
	     !WriteZeros( m_pFile, 12 ) ) // dwReserved[3]
		return false;

	for ( size_t i = 0; i < entries.size(); ++i )
	{
		if ( !WriteU64( m_pFile, entries[i].m_Offset ) ||
		     !WriteU32( m_pFile, entries[i].m_Size ) ||
		     !WriteU32( m_pFile, entries[i].m_Duration ) )
			return false;
	}

	return true;
}


bool CAviFile::FinalizeFile()
{
	if ( !m_pFile )
		return true;

	if ( !CloseCurrentSegment( m_bOpenDML ) )
		return false;

	// Patch global counts in hdrl.
	if ( !PatchU32( m_pFile, m_nAvihTotalFramesOffset, m_nFirstRiffFrames ) )
		return false;
	if ( !PatchU32( m_pFile, m_nVideoStrhLengthOffset, m_nFrame ) )
		return false;
	if ( !PatchU32( m_pFile, m_nDmlhTotalFramesOffset, m_nFrame ) )
		return false;

	if ( m_bHasAudio )
	{
		uint64 totalAudioFrames = ( m_nAudioBlockAlign > 0 ) ? ( m_nTotalAudioBytes / m_nAudioBlockAlign ) : 0ULL;
		uint32 clampedAudioFrames = ( totalAudioFrames > 0xFFFFFFFFULL ) ? 0xFFFFFFFFu : static_cast<uint32>( totalAudioFrames );
		if ( !PatchU32( m_pFile, m_nAudioStrhLengthOffset, clampedAudioFrames ) )
			return false;
		if ( !PatchU32( m_pFile, m_nAudioStrhSuggestedBufOffset, m_nMaxAudioChunkBytes ) )
			return false;
	}

	if ( m_bOpenDML )
	{
		if ( !PatchSuperIndex( m_nVideoIndxChunkOffset, MakeFourCC( '0', '0', 'd', 'b' ), m_VideoSuperEntries ) )
			return false;
		if ( m_bHasAudio && !m_AudioSuperEntries.empty() )
		{
			if ( !PatchSuperIndex( m_nAudioIndxChunkOffset, MakeFourCC( '0', '1', 'w', 'b' ), m_AudioSuperEntries ) )
				return false;
		}
	}

	return fflush( m_pFile ) == 0;
}


void CAviFile::Shutdown()
{
	if ( m_pFile )
	{
		if ( !FinalizeFile() )
		{
			Warning( "CAviFile::Shutdown: failed to finalize AVI file\n" );
		}
	}
	Reset();
}


void CAviFile::AppendMovieSound( short *buf, size_t bufsize )
{
	if ( !m_bValid || !m_pFile || !m_bHasAudio || !buf || bufsize == 0 )
		return;

	if ( bufsize > 0x7FFFFFFFu )
	{
		m_bValid = false;
		return;
	}

	const uint32 chunkBytes = static_cast<uint32>( bufsize );
	const uint64 curPos = static_cast<uint64>( ftello( m_pFile ) );
	const uint64 projectedSegmentSize = ( curPos - m_nCurrentRiffOffset ) + 8ULL + chunkBytes + ( chunkBytes & 1u );
	if ( projectedSegmentSize > m_nMaxRiffBytes )
	{
		if ( !RotateRiffSegment() )
		{
			Warning( "CAviFile::AppendMovieSound: maximum AVI size reached\n" );
			m_bValid = false;
			return;
		}
	}

	const uint64 chunkOffset = static_cast<uint64>( ftello( m_pFile ) );
	const uint32 chunkId = MakeFourCC( '0', '1', 'w', 'b' );

	if ( !WriteU32( m_pFile, chunkId ) ||
	     !WriteU32( m_pFile, chunkBytes ) ||
	     !WriteBytes( m_pFile, buf, chunkBytes ) ||
	     ( ( chunkBytes & 1u ) && !WriteU8( m_pFile, 0u ) ) )
	{
		Warning( "CAviFile::AppendMovieSound: disk write error\n" );
		m_bValid = false;
		return;
	}

	if ( m_nCurrentRiffOffset == 0 )
	{
		Idx1Entry_t idx;
		idx.m_ChunkId = chunkId;
		idx.m_Flags = kAviIdxKeyframe;
		idx.m_Offset = static_cast<uint32>( chunkOffset - m_nCurrentMoviDataOffset );
		idx.m_Size = chunkBytes;
		m_Idx1Entries.push_back( idx );
	}

	StdIndexEntry_t stdEntry;
	stdEntry.m_DataOffset = static_cast<uint32>( ( chunkOffset + 8 ) - m_nCurrentMoviDataOffset );
	stdEntry.m_Size = chunkBytes;
	m_SegmentAudioEntries.push_back( stdEntry );

	if ( chunkBytes > m_nMaxAudioChunkBytes )
	{
		m_nMaxAudioChunkBytes = chunkBytes;
	}

	m_nTotalAudioBytes += chunkBytes;
	if ( m_nAudioBlockAlign > 0 )
	{
		m_nSegmentAudioFrames += chunkBytes / m_nAudioBlockAlign;
	}
	m_nSample += bufsize / sizeof( short );
}


//-----------------------------------------------------------------------------
// Adds a frame of the movie to the AVI
//-----------------------------------------------------------------------------
void CAviFile::AppendMovieFrame( const BGR888_t *pRGBData )
{
	if ( !m_bValid || !m_pFile || !pRGBData )
		return;

	// Convert top-down BGR888_t pixels to bottom-up 4-byte-padded BI_RGB DIB rows.
	const size_t rowBytes = static_cast<size_t>( m_nWidth ) * 3u;
	const size_t padBytes = static_cast<size_t>( m_nRowStride ) - rowBytes;
	for ( int y = 0; y < m_nHeight; ++y )
	{
		const uint8 *pSrc = reinterpret_cast<const uint8 *>( pRGBData + static_cast<size_t>( m_nHeight - 1 - y ) * static_cast<size_t>( m_nWidth ) );
		uint8 *pDst = m_FrameBuffer.data() + static_cast<size_t>( y ) * static_cast<size_t>( m_nRowStride );
		memcpy( pDst, pSrc, rowBytes );
		if ( padBytes > 0 )
		{
			memset( pDst + rowBytes, 0, padBytes );
		}
	}

	const uint64 curPos = static_cast<uint64>( ftello( m_pFile ) );
	const uint64 projectedSegmentSize = ( curPos - m_nCurrentRiffOffset ) + 8ULL + m_nVideoFrameSizeBytes;
	if ( projectedSegmentSize > m_nMaxRiffBytes )
	{
		if ( !RotateRiffSegment() )
		{
			Warning( "CAviFile::AppendMovieFrame: maximum AVI size reached\n" );
			m_bValid = false;
			return;
		}
	}

	const uint64 chunkOffset = static_cast<uint64>( ftello( m_pFile ) );
	const uint32 chunkId = MakeFourCC( '0', '0', 'd', 'b' );

	if ( !WriteU32( m_pFile, chunkId ) ||
	     !WriteU32( m_pFile, m_nVideoFrameSizeBytes ) ||
	     !WriteBytes( m_pFile, m_FrameBuffer.data(), m_nVideoFrameSizeBytes ) ||
	     ( ( m_nVideoFrameSizeBytes & 1u ) && !WriteU8( m_pFile, 0u ) ) )
	{
		Warning( "CAviFile::AppendMovieFrame: disk write error\n" );
		m_bValid = false;
		return;
	}

	if ( m_nCurrentRiffOffset == 0 )
	{
		Idx1Entry_t idx;
		idx.m_ChunkId = chunkId;
		idx.m_Flags = kAviIdxKeyframe;
		idx.m_Offset = static_cast<uint32>( chunkOffset - m_nCurrentMoviDataOffset );
		idx.m_Size = m_nVideoFrameSizeBytes;
		m_Idx1Entries.push_back( idx );
		++m_nFirstRiffFrames;
	}

	StdIndexEntry_t stdEntry;
	stdEntry.m_DataOffset = static_cast<uint32>( ( chunkOffset + 8 ) - m_nCurrentMoviDataOffset );
	stdEntry.m_Size = m_nVideoFrameSizeBytes;
	m_SegmentVideoEntries.push_back( stdEntry );

	++m_nSegmentVideoFrames;
	++m_nFrame;
}


//-----------------------------------------------------------------------------
//
// Class used to associate AVI files with IMaterials
//
//-----------------------------------------------------------------------------
class CAVIMaterial : public ITextureRegenerator
{
public:
	CAVIMaterial();

	// Initializes, shuts down the material
	bool Init( const char *pMaterialName, const char *pFileName, const char *pPathID );
	void Shutdown();

	// Inherited from ITextureRegenerator
	virtual void RegenerateTextureBits( ITexture *pTexture, IVTFTexture *pVTFTexture, Rect_t *pRect );
	virtual void Release();

	// Returns the material
	IMaterial *GetMaterial();

	// Returns the texcoord range
	void GetTexCoordRange( float *pMaxU, float *pMaxV );

	// Returns the frame size of the AVI (stored in a subrect of the material itself)
	void GetFrameSize( int *pWidth, int *pHeight );

	// Sets the current time
	void SetTime( float flTime );

	// Returns the frame rate/count of the AVI
	int GetFrameRate();
	int GetFrameCount();

	// Sets the frame for an AVI material (use instead of SetTime)
	void SetFrame( float flFrame );

private:
	// Initializes, shuts down the procedural texture
	void CreateProceduralTexture( const char *pTextureName );
	void DestroyProceduralTexture();

	// Initializes, shuts down the procedural material
	void CreateProceduralMaterial( const char *pMaterialName );
	void DestroyProceduralMaterial();

	// Initializes, shuts down the video stream
	bool CreateVideoStream( const char *pFullAVIFileName );
	void DestroyVideoStream();

	CMaterialReference m_Material;
	CTextureReference m_Texture;
#if defined( PLATFORM_64BITS )
	FFmpegMovie m_Decoder;
#endif
	int m_nAVIWidth;
	int m_nAVIHeight;
	int m_nFrameRate;
	int m_nFrameCount;
	int m_nCurrentSample;
};


//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CAVIMaterial::CAVIMaterial()
	: m_nAVIWidth( 1 )
	, m_nAVIHeight( 1 )
	, m_nFrameRate( 1 )
	, m_nFrameCount( 0 )
	, m_nCurrentSample( -1 )
{
}


//-----------------------------------------------------------------------------
// Initializes the material
//-----------------------------------------------------------------------------
bool CAVIMaterial::Init( const char *pMaterialName, const char *pFileName, const char *pPathID )
{
	// Determine the full path name of the AVI
	char pAVIFileName[512];
	char pFullAVIFileName[512];
	Q_snprintf( pAVIFileName, sizeof( pAVIFileName ), "%s", pFileName );
	Q_DefaultExtension( pAVIFileName, ".avi", sizeof( pAVIFileName ) );
	g_pFullFileSystem->RelativePathToFullPath( pAVIFileName, pPathID, pFullAVIFileName, sizeof( pFullAVIFileName ) );

	if ( !CreateVideoStream( pFullAVIFileName ) )
		return false;

	CreateProceduralTexture( pMaterialName );
	CreateProceduralMaterial( pMaterialName );

	if ( m_Texture )
	{
		m_Texture->Download();
	}

	return true;
}

void CAVIMaterial::Shutdown()
{
	DestroyProceduralMaterial();
	DestroyProceduralTexture();
	DestroyVideoStream();
}


//-----------------------------------------------------------------------------
// Returns the material
//-----------------------------------------------------------------------------
IMaterial *CAVIMaterial::GetMaterial()
{
	return m_Material;
}


//-----------------------------------------------------------------------------
// Returns the texcoord range
//-----------------------------------------------------------------------------
void CAVIMaterial::GetTexCoordRange( float *pMaxU, float *pMaxV )
{
	if ( !m_Texture )
	{
		*pMaxU = *pMaxV = 1.0f;
		return;
	}

	int nTextureWidth = m_Texture->GetActualWidth();
	int nTextureHeight = m_Texture->GetActualHeight();
	*pMaxU = (float)m_nAVIWidth / (float)nTextureWidth;
	*pMaxV = (float)m_nAVIHeight / (float)nTextureHeight;
}


//-----------------------------------------------------------------------------
// Returns the frame size of the AVI (stored in a subrect of the material itself)
//-----------------------------------------------------------------------------
void CAVIMaterial::GetFrameSize( int *pWidth, int *pHeight )
{
	*pWidth = m_nAVIWidth;
	*pHeight = m_nAVIHeight;
}


//-----------------------------------------------------------------------------
// Computes a power of two at least as big as the passed-in number
//-----------------------------------------------------------------------------
static inline int ComputeGreaterPowerOfTwo( int n )
{
	int i = 1;
	while ( i < n )
	{
		i <<= 1;
	}
	return i;
}


//-----------------------------------------------------------------------------
// Initializes, shuts down the procedural texture
//-----------------------------------------------------------------------------
void CAVIMaterial::CreateProceduralTexture( const char *pTextureName )
{
	int nWidth = ComputeGreaterPowerOfTwo( m_nAVIWidth );
	int nHeight = ComputeGreaterPowerOfTwo( m_nAVIHeight );
	m_Texture.InitProceduralTexture( pTextureName, "avi", nWidth, nHeight,
		IMAGE_FORMAT_RGBA8888, TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT | TEXTUREFLAGS_NOMIP |
		TEXTUREFLAGS_PROCEDURAL | TEXTUREFLAGS_SINGLECOPY );
	if ( m_Texture )
	{
		m_Texture->SetTextureRegenerator( this );
	}
}

void CAVIMaterial::DestroyProceduralTexture()
{
	if ( m_Texture )
	{
		m_Texture->SetTextureRegenerator( NULL );
		m_Texture.Shutdown();
	}
}


//-----------------------------------------------------------------------------
// Initializes, shuts down the procedural material
//-----------------------------------------------------------------------------
void CAVIMaterial::CreateProceduralMaterial( const char *pMaterialName )
{
	char vmtfilename[512];
	Q_strcpy( vmtfilename, pMaterialName );
	Q_SetExtension( vmtfilename, ".vmt", sizeof( vmtfilename ) );

	KeyValues *pVMTKeyValues = new KeyValues( "UnlitGeneric" );
	if ( !pVMTKeyValues->LoadFromFile( g_pFullFileSystem, vmtfilename, "GAME" ) )
	{
		pVMTKeyValues->SetString( "$basetexture", m_Texture->GetName() );
		pVMTKeyValues->SetInt( "$nofog", 1 );
		pVMTKeyValues->SetInt( "$spriteorientation", 3 );
		pVMTKeyValues->SetInt( "$translucent", 1 );
	}

	m_Material.Init( pMaterialName, pVMTKeyValues );
	m_Material->Refresh();
}

void CAVIMaterial::DestroyProceduralMaterial()
{
	m_Material.Shutdown();
}


//-----------------------------------------------------------------------------
// Sets the current time
//-----------------------------------------------------------------------------
void CAVIMaterial::SetTime( float flTime )
{
	SetFrame( flTime * static_cast<float>( m_nFrameRate ) );
}


//-----------------------------------------------------------------------------
// Returns the frame rate/count of the AVI
//-----------------------------------------------------------------------------
int CAVIMaterial::GetFrameRate()
{
	return m_nFrameRate;
}

int CAVIMaterial::GetFrameCount()
{
	return m_nFrameCount;
}


//-----------------------------------------------------------------------------
// Sets the frame for an AVI material (use instead of SetTime)
//-----------------------------------------------------------------------------
void CAVIMaterial::SetFrame( float flFrame )
{
#if defined( PLATFORM_64BITS )
	if ( m_nFrameCount <= 0 )
		return;

	int nTargetFrame = static_cast<int>( flFrame );
	if ( nTargetFrame < 0 )
		nTargetFrame = 0;
	if ( nTargetFrame >= m_nFrameCount )
		nTargetFrame = m_nFrameCount - 1;

	if ( nTargetFrame == m_nCurrentSample )
		return;

	if ( m_Decoder.SeekFrame( nTargetFrame ) )
	{
		m_nCurrentSample = nTargetFrame;
		if ( m_Texture )
		{
			m_Texture->Download();
		}
	}
#else
	(void)flFrame;
#endif
}


//-----------------------------------------------------------------------------
// Initializes, shuts down the video stream
//-----------------------------------------------------------------------------
bool CAVIMaterial::CreateVideoStream( const char *pFullAVIFileName )
{
#if defined( PLATFORM_64BITS )
	if ( !m_Decoder.Open( pFullAVIFileName ) )
		return false;

	m_nAVIWidth = ( m_Decoder.Width() > 0 ) ? m_Decoder.Width() : 1;
	m_nAVIHeight = ( m_Decoder.Height() > 0 ) ? m_Decoder.Height() : 1;
	m_nFrameRate = ( m_Decoder.FrameRate() > 0.5 ) ? static_cast<int>( llround( m_Decoder.FrameRate() ) ) : 1;
	m_nFrameCount = m_Decoder.FrameCount();
	m_nCurrentSample = 0;
	return true;
#else
	(void)pFullAVIFileName;
	return true;
#endif
}

void CAVIMaterial::DestroyVideoStream()
{
#if defined( PLATFORM_64BITS )
	m_Decoder.Close();
#endif
	m_nCurrentSample = -1;
}


//-----------------------------------------------------------------------------
// Inherited from ITextureRegenerator
//-----------------------------------------------------------------------------
void CAVIMaterial::RegenerateTextureBits( ITexture *pTexture, IVTFTexture *pVTFTexture, Rect_t *pRect )
{
	(void)pTexture;
	(void)pRect;
#if defined( PLATFORM_64BITS )
	if ( !pVTFTexture || m_Decoder.Pixels().empty() )
		return;

	if ( pVTFTexture->Width() < m_nAVIWidth || pVTFTexture->Height() < m_nAVIHeight )
		return;

	const unsigned char *pPixels = m_Decoder.Pixels().data();
	CPixelWriter pixelWriter;
	pixelWriter.SetPixelMemory( pVTFTexture->Format(), pVTFTexture->ImageData(), pVTFTexture->RowSizeInBytes( 0 ) );

	for ( int y = 0; y < m_nAVIHeight; ++y )
	{
		pixelWriter.Seek( 0, y );
		const unsigned char *pRow = pPixels + static_cast<size_t>( y ) * static_cast<size_t>( m_nAVIWidth ) * 4u;
		for ( int x = 0; x < m_nAVIWidth; ++x, pRow += 4 )
		{
			pixelWriter.WritePixel( pRow[0], pRow[1], pRow[2], pRow[3] );
		}
	}
#else
	(void)pVTFTexture;
#endif
}

void CAVIMaterial::Release()
{
}


//-----------------------------------------------------------------------------
//
// Implementation of IAvi
//
//-----------------------------------------------------------------------------
class CAvi : public CTier3AppSystem< IAvi >
{
	typedef CTier3AppSystem< IAvi > BaseClass;

public:
	CAvi();

	// Inherited from IAppSystem
	virtual bool Connect( CreateInterfaceFn factory );
	virtual void *QueryInterface( const char *pInterfaceName );
	virtual InitReturnVal_t Init();
	virtual void Shutdown();

	// Inherited from IAvi
	virtual void	SetMainWindow( void* hWnd );
	virtual AVIHandle_t	StartAVI( const AVIParams_t& params );
	virtual void	FinishAVI( AVIHandle_t h );
	virtual void	AppendMovieSound( AVIHandle_t h, short *buf, size_t bufsize );
	virtual void	AppendMovieFrame( AVIHandle_t h, const BGR888_t *pRGBData );
	virtual AVIMaterial_t CreateAVIMaterial( const char *pMaterialName, const char *pFileName, const char *pPathID );
	virtual void DestroyAVIMaterial( AVIMaterial_t hMaterial );
	virtual void SetTime( AVIMaterial_t hMaterial, float flTime );
	virtual IMaterial* GetMaterial( AVIMaterial_t hMaterial );
	virtual void GetTexCoordRange( AVIMaterial_t hMaterial, float *pMaxU, float *pMaxV );
	virtual void GetFrameSize( AVIMaterial_t hMaterial, int *pWidth, int *pHeight );
	virtual int GetFrameRate( AVIMaterial_t hMaterial );
	virtual void SetFrame( AVIMaterial_t hMaterial, float flFrame );
	virtual int GetFrameCount( AVIMaterial_t hMaterial );

private:
	void *m_hWnd;

	CUtlLinkedList< CAviFile*, AVIHandle_t > m_AVIFiles;

	// NOTE: Have to use pointers here since AVIMaterials inherit from ITextureRegenerator
	// The realloc screws up the pointers held to ITextureRegenerators in the material system.
	CUtlLinkedList< CAVIMaterial*, AVIMaterial_t > m_AVIMaterials;
};


//-----------------------------------------------------------------------------
// Singleton
//-----------------------------------------------------------------------------
static CAvi g_AVI;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CAvi, IAvi, AVI_INTERFACE_VERSION, g_AVI );


//-----------------------------------------------------------------------------
// Constructor/destructor
//-----------------------------------------------------------------------------
CAvi::CAvi()
	: m_hWnd( NULL )
{
}


//-----------------------------------------------------------------------------
// Connect/disconnect
//-----------------------------------------------------------------------------
bool CAvi::Connect( CreateInterfaceFn factory )
{
	if ( !BaseClass::Connect( factory ) )
		return false;
	if ( !( g_pFullFileSystem && materials ) )
	{
		Msg( "Avi failed to connect to a required system\n" );
	}
	return ( g_pFullFileSystem && materials );
}


//-----------------------------------------------------------------------------
// Query Interface
//-----------------------------------------------------------------------------
void *CAvi::QueryInterface( const char *pInterfaceName )
{
	if ( !Q_strncmp( pInterfaceName, AVI_INTERFACE_VERSION, Q_strlen( AVI_INTERFACE_VERSION ) + 1 ) )
		return (IAvi *)this;

	return NULL;
}


//-----------------------------------------------------------------------------
// Init/shutdown
//-----------------------------------------------------------------------------
InitReturnVal_t CAvi::Init()
{
	InitReturnVal_t nRetVal = BaseClass::Init();
	if ( nRetVal != INIT_OK )
		return nRetVal;

	return INIT_OK;
}

void CAvi::Shutdown()
{
	FOR_EACH_LL( m_AVIFiles, i )
	{
		if ( m_AVIFiles[i] )
		{
			m_AVIFiles[i]->Shutdown();
			delete m_AVIFiles[i];
		}
	}
	m_AVIFiles.RemoveAll();

	FOR_EACH_LL( m_AVIMaterials, i )
	{
		if ( m_AVIMaterials[i] )
		{
			m_AVIMaterials[i]->Shutdown();
			delete m_AVIMaterials[i];
		}
	}
	m_AVIMaterials.RemoveAll();

	BaseClass::Shutdown();
}


//-----------------------------------------------------------------------------
// Sets the main window
//-----------------------------------------------------------------------------
void CAvi::SetMainWindow( void* hWnd )
{
	m_hWnd = hWnd;
}


//-----------------------------------------------------------------------------
// Start, finish recording an AVI
//-----------------------------------------------------------------------------
AVIHandle_t CAvi::StartAVI( const AVIParams_t& params )
{
	CAviFile *pAviFile = new CAviFile();
	if ( !pAviFile->Init( params, m_hWnd ) )
	{
		delete pAviFile;
		return AVIHANDLE_INVALID;
	}

	AVIHandle_t h = m_AVIFiles.AddToTail( pAviFile );
	return h;
}

void CAvi::FinishAVI( AVIHandle_t h )
{
	if ( h != AVIHANDLE_INVALID && m_AVIFiles.IsValidIndex( h ) )
	{
		if ( m_AVIFiles[h] )
		{
			m_AVIFiles[h]->Shutdown();
			delete m_AVIFiles[h];
		}
		m_AVIFiles.Remove( h );
	}
}


//-----------------------------------------------------------------------------
// Add sound buffer
//-----------------------------------------------------------------------------
void CAvi::AppendMovieSound( AVIHandle_t h, short *buf, size_t bufsize )
{
	if ( h != AVIHANDLE_INVALID && m_AVIFiles.IsValidIndex( h ) && m_AVIFiles[h] )
	{
		m_AVIFiles[h]->AppendMovieSound( buf, bufsize );
	}
}


//-----------------------------------------------------------------------------
// Add movie frame
//-----------------------------------------------------------------------------
void CAvi::AppendMovieFrame( AVIHandle_t h, const BGR888_t *pRGBData )
{
	if ( h != AVIHANDLE_INVALID && m_AVIFiles.IsValidIndex( h ) && m_AVIFiles[h] )
	{
		m_AVIFiles[h]->AppendMovieFrame( pRGBData );
	}
}


//-----------------------------------------------------------------------------
// Create/destroy an AVI material
//-----------------------------------------------------------------------------
AVIMaterial_t CAvi::CreateAVIMaterial( const char *pMaterialName, const char *pFileName, const char *pPathID )
{
	CAVIMaterial *pMaterial = new CAVIMaterial();
	if ( !pMaterial->Init( pMaterialName, pFileName, pPathID ) )
	{
		pMaterial->Shutdown();
		delete pMaterial;
		return AVIMATERIAL_INVALID;
	}

	AVIMaterial_t h = m_AVIMaterials.AddToTail( pMaterial );
	return h;
}

void CAvi::DestroyAVIMaterial( AVIMaterial_t h )
{
	if ( h != AVIMATERIAL_INVALID && m_AVIMaterials.IsValidIndex( h ) )
	{
		if ( m_AVIMaterials[h] )
		{
			m_AVIMaterials[h]->Shutdown();
			delete m_AVIMaterials[h];
		}
		m_AVIMaterials.Remove( h );
	}
}


//-----------------------------------------------------------------------------
// Sets the time for an AVI material
//-----------------------------------------------------------------------------
void CAvi::SetTime( AVIMaterial_t h, float flTime )
{
	if ( h != AVIMATERIAL_INVALID && m_AVIMaterials.IsValidIndex( h ) && m_AVIMaterials[h] )
	{
		m_AVIMaterials[h]->SetTime( flTime );
	}
}


//-----------------------------------------------------------------------------
// Gets the IMaterial associated with an AVI material
//-----------------------------------------------------------------------------
IMaterial* CAvi::GetMaterial( AVIMaterial_t h )
{
	if ( h != AVIMATERIAL_INVALID && m_AVIMaterials.IsValidIndex( h ) && m_AVIMaterials[h] )
		return m_AVIMaterials[h]->GetMaterial();
	return NULL;
}


//-----------------------------------------------------------------------------
// Returns the max texture coordinate of the AVI
//-----------------------------------------------------------------------------
void CAvi::GetTexCoordRange( AVIMaterial_t h, float *pMaxU, float *pMaxV )
{
	if ( h != AVIMATERIAL_INVALID && m_AVIMaterials.IsValidIndex( h ) && m_AVIMaterials[h] )
	{
		m_AVIMaterials[h]->GetTexCoordRange( pMaxU, pMaxV );
	}
	else
	{
		*pMaxU = *pMaxV = 1.0f;
	}
}


//-----------------------------------------------------------------------------
// Returns the frame size of the AVI (is a subrect of the material itself)
//-----------------------------------------------------------------------------
void CAvi::GetFrameSize( AVIMaterial_t h, int *pWidth, int *pHeight )
{
	if ( h != AVIMATERIAL_INVALID && m_AVIMaterials.IsValidIndex( h ) && m_AVIMaterials[h] )
	{
		m_AVIMaterials[h]->GetFrameSize( pWidth, pHeight );
	}
	else
	{
		*pWidth = *pHeight = 1;
	}
}


//-----------------------------------------------------------------------------
// Returns the frame rate of the AVI
//-----------------------------------------------------------------------------
int CAvi::GetFrameRate( AVIMaterial_t h )
{
	if ( h != AVIMATERIAL_INVALID && m_AVIMaterials.IsValidIndex( h ) && m_AVIMaterials[h] )
		return m_AVIMaterials[h]->GetFrameRate();
	return 1;
}

int CAvi::GetFrameCount( AVIMaterial_t h )
{
	if ( h != AVIMATERIAL_INVALID && m_AVIMaterials.IsValidIndex( h ) && m_AVIMaterials[h] )
		return m_AVIMaterials[h]->GetFrameCount();
	return 1;
}


//-----------------------------------------------------------------------------
// Sets the frame for an AVI material (use instead of SetTime)
//-----------------------------------------------------------------------------
void CAvi::SetFrame( AVIMaterial_t h, float flFrame )
{
	if ( h != AVIMATERIAL_INVALID && m_AVIMaterials.IsValidIndex( h ) && m_AVIMaterials[h] )
	{
		m_AVIMaterials[h]->SetFrame( flFrame );
	}
}
