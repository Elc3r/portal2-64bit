// Unsupported Bink playback fallback for Windows x64 builds without a 64-bit Bink/FFmpeg decoder.
#include "avi/ibik.h"
#include "tier3/tier3.h"
#include "tier0/dbg.h"
#include <string.h>

class CBikStubWin64 : public CTier3AppSystem<IBik>
{
	typedef CTier3AppSystem<IBik> BaseClass;
	bool m_bWarned;
	int m_nAllocations;

	void WarnUnavailable( const char *pFileName )
	{
		if ( !m_bWarned )
		{
			m_bWarned = true;
			Warning( "VALVE_AVI: Bink movie playback is unavailable in this Windows x64 build (requested '%s')\n",
				pFileName ? pFileName : "" );
		}
	}

public:
	CBikStubWin64() : m_bWarned( false ), m_nAllocations( 0 ) {}

	void *QueryInterface( const char *pInterfaceName ) override
	{
		if ( !strcmp( pInterfaceName, BIK_INTERFACE_VERSION ) )
			return static_cast<IBik *>( this );
		return BaseClass::QueryInterface( pInterfaceName );
	}

	BIKMaterial_t CreateMaterial( const char *pMaterialName, const char *pFileName, const char *pPathID, int flags ) override
	{
		WarnUnavailable( pFileName );
		return BIKMATERIAL_INVALID;
	}

	void DestroyMaterial( BIKMaterial_t hMaterial ) override {}
	bool Update( BIKMaterial_t hMaterial ) override { return false; }
	bool ReadyForSwap( BIKMaterial_t hMaterial ) override { return false; }
	IMaterial *GetMaterial( BIKMaterial_t hMaterial ) override { return NULL; }
	void GetTexCoordRange( BIKMaterial_t hMaterial, float *pMaxU, float *pMaxV ) override
	{
		if ( pMaxU ) *pMaxU = 0.0f;
		if ( pMaxV ) *pMaxV = 0.0f;
	}
	void GetFrameSize( BIKMaterial_t hMaterial, int *pWidth, int *pHeight ) override
	{
		if ( pWidth ) *pWidth = 0;
		if ( pHeight ) *pHeight = 0;
	}
	int GetFrameRate( BIKMaterial_t hMaterial ) override { return 0; }
	int GetFrameCount( BIKMaterial_t hMaterial ) override { return 0; }
	int GetFrame( BIKMaterial_t hMaterial ) override { return 0; }
	void SetFrame( BIKMaterial_t hMaterial, float flFrame ) override {}
	bool SetDirectSoundDevice( void *pDevice ) override { return false; }
	bool SetMilesSoundDevice( void *pDevice ) override { return false; }
	void Pause( BIKMaterial_t hMaterial ) override {}
	void Unpause( BIKMaterial_t hMaterial ) override {}
	int GetGlobalMaterialAllocationNumber( void ) override { return ++m_nAllocations; }
	bool PrecacheMovie( const char *pFileName, const char *pPathID ) override { return false; }
	void *GetPrecachedMovie( const char *pFileName ) override { return NULL; }
	void EvictPrecachedMovie( const char *pFileName ) override {}
	void EvictAllPrecachedMovies() override {}
	void UpdateVolume( BIKMaterial_t hMaterial ) override {}
	bool IsMovieResidentInMemory( BIKMaterial_t hMaterial ) override { return false; }
};

static CBikStubWin64 g_BikStubWin64;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CBikStubWin64, IBik, BIK_INTERFACE_VERSION, g_BikStubWin64 );
