#ifndef __PS3_HELPERS__
#define __PS3_HELPERS__

#ifndef SN_TARGET_PS3
#error
#endif


#include <cellstatus.h>
#include <sys/paths.h>
#include <sys/prx.h>
#include <sys/tty.h>

// Forward declarations

#ifndef _CERT
#define PS3PRXLOADDIAGNOSTIC printf
#else
#define PS3PRXLOADDIAGNOSTIC( ... ) ((void)0)
#endif

struct TLSGlobals;

// PS3 PRX load parameters structures

struct PS3_PrxLoadParametersBase_t
{
	int32_t cbSize;
	sys_prx_id_t sysPrxId;
	uint64_t uiFlags;
	uint64_t reserved[7];
};

struct PS3_PrxModuleEntry_t
{
	PS3_PrxModuleEntry_t *pNextModule;
	char chName[256];
	uint32_t uiRefCount;
	PS3_PrxLoadParametersBase_t prxParams[0];
};
extern "C" PS3_PrxModuleEntry_t ** PS3_PrxGetModulesList();


struct PS3_GcmSharedData
{
	void *m_pIoMemory;
	uint32_t m_nIoMemorySize;
	PS3_GcmSharedData():m_pIoMemory( NULL ) {}
};

// exported from tier0
extern "C" PS3_GcmSharedData *g_pGcmSharedData;



class CPs3ContentPathInfo;
struct PS3_LoadTier0_Parameters_t : public PS3_PrxLoadParametersBase_t
{
	typedef TLSGlobals * ( *PFNGETTLSGLOBALS )();
	PFNGETTLSGLOBALS pfnGetTlsGlobals; // [IN] [ from launcher_main to tier0 ]

	PS3_PrxModuleEntry_t **ppPrxModulesList; // [IN] [ from launcher_main: head of the list of loaded PRX modules ]
	
	CPs3ContentPathInfo *pPS3PathInfo; // [IN] [ from launcher_main to tier0 ]

	uint64_t fiosLaunchTime; // [IN] [ from launcher_main: the time when the launcher was launched, the baseline time ]

	uint32_t nCLNumber; // [IN] [ from launcher_main to tier0: the changelist number for this image (0 if unknown) ]
	
	void(*pfnPushMarker)( const char * pName );
	void(*pfnPopMarker)();
	void(*pfnSwapBufferMarker)();

	struct PS3_GcmSharedData *m_pGcmSharedData;

	typedef void ( *PFNSHUTDOWN )();
	PFNSHUTDOWN pfnTier0Shutdown; // [OUT] [ tier0 shutdown procedure to be invoked ]
};

struct PS3_LoadLauncher_Parameters_t : public PS3_PrxLoadParametersBase_t
{
	typedef int ( *PFNLAUNCHERMAIN )( int argc, char **argv );
	PFNLAUNCHERMAIN pfnLauncherMain; // [OUT] [ launcher entry point ]

	typedef void ( *PFNSHUTDOWN )();
	PFNSHUTDOWN pfnLauncherShutdown; // [OUT] [ launcher shutdown procedure to be invoked ]
};

struct PS3_LoadAppSystemInterface_Parameters_t : public PS3_PrxLoadParametersBase_t
{
	typedef void* ( *PFNCREATEINTERFACE )( const char *pName, int *pReturnCode );
	
	PFNCREATEINTERFACE pfnCreateInterface; // [OUT] [ app system module create interface entry point ]
	uint64_t reserved[8];
};

inline int PS3_PrxLoad( const char *path, PS3_PrxLoadParametersBase_t *params )
{
	int			res;
	int			modres;
	sys_prx_id_t	id;

	if ( !params )
		return -1;

	PS3_PrxModuleEntry_t ** ppPrxModulesList = PS3_PrxGetModulesList();

	//
	// Walk the loaded list
	//

	for ( PS3_PrxModuleEntry_t *pEntry = *ppPrxModulesList; pEntry; pEntry = pEntry->pNextModule )
	{
		if ( strcmp( pEntry->chName, path ) )
			continue;

		++ pEntry->uiRefCount;
		memcpy( params, pEntry->prxParams, ( pEntry->prxParams->cbSize <= params->cbSize ) ? pEntry->prxParams->cbSize : params->cbSize );
		PS3PRXLOADDIAGNOSTIC("PRX MODULE ADDREF: %s [0x%08X] (refs=%u)\n", path, params->sysPrxId, pEntry->uiRefCount);
		return 0;
	}

	//
	// Load a new instance of PRX
	//

#if 0
	{
		unsigned wrote;
		sys_tty_write( SYS_TTYP6, "PRX:`", 5, &wrote );
		sys_tty_write( SYS_TTYP6, path, strlen(path), &wrote );
		sys_tty_write( SYS_TTYP6, "`\n", 2, &wrote );
	}
#endif
	params->sysPrxId = -1;
	id = sys_prx_load_module(path, 0, NULL);
	if (id < CELL_OK)
	{
		PS3PRXLOADDIAGNOSTIC("sys_prx_load_module failed: %s [0x%08x]\n", path, id);
		return id;
	}
	PS3PRXLOADDIAGNOSTIC("PRX MODULE LOADED: %s [0x%08X]\n", path, id);
	
	params->sysPrxId = id;
	res = sys_prx_start_module(id, params->cbSize, params, &modres, 0, NULL);
	if (res < CELL_OK)
	{
		PS3PRXLOADDIAGNOSTIC("sys_prx_start_module failed: %s [0x%08x]\n", path, res);
		return res;
	}
	PS3PRXLOADDIAGNOSTIC("PRX MODULE STARTED: %s [0x%08X 0x%08X]\n", path, id, res);
#if 0
	{
		unsigned wrote;
		sys_tty_write( SYS_TTYP6, "OK  `", 5, &wrote );
		sys_tty_write( SYS_TTYP6, path, strlen(path), &wrote );
		sys_tty_write( SYS_TTYP6, "`\n", 2, &wrote );
	}
#endif

	//
	// Add to the loaded list
	//

	if ( void *pvEntry = malloc( sizeof( PS3_PrxModuleEntry_t ) + params->cbSize ) )
	{
		PS3_PrxModuleEntry_t *pPrxEntry = ( PS3_PrxModuleEntry_t * ) pvEntry;
		pPrxEntry->pNextModule = *ppPrxModulesList;
		*ppPrxModulesList = pPrxEntry;
		strncpy( pPrxEntry->chName, path, sizeof( pPrxEntry->chName ) );
		pPrxEntry->uiRefCount = 1;
		memcpy( pPrxEntry->prxParams, params, params->cbSize );
	}

	return modres;
}

inline int PS3_PrxUnload( sys_prx_id_t id )
{
	PS3_PrxModuleEntry_t ** ppPrxModulesList = PS3_PrxGetModulesList();

	//
	// Walk the loaded list
	//

	for ( PS3_PrxModuleEntry_t *pEntry = *ppPrxModulesList, **ppFromPrevEntry = ppPrxModulesList;
		  pEntry; ppFromPrevEntry = &pEntry->pNextModule, pEntry = pEntry->pNextModule )
	{
		if ( pEntry->prxParams->sysPrxId != id )
			continue;

		if ( -- pEntry->uiRefCount )
		{
			PS3PRXLOADDIAGNOSTIC("PRX MODULE RELREF: %s [0x%08X] (refs=%u)\n", pEntry->chName, pEntry->prxParams->sysPrxId, pEntry->uiRefCount);
			return 0;
		}
		else
		{
			PS3PRXLOADDIAGNOSTIC("PRX MODULE UNLOAD: %s [0x%08X]\n", pEntry->chName, pEntry->prxParams->sysPrxId, pEntry->uiRefCount);
			*ppFromPrevEntry = pEntry->pNextModule;
			free( pEntry );
			break;
		}
	}

	//
	// Perform the system unload process
	//

	int			modres;
	int			res;

	res = sys_prx_stop_module(id, 0, NULL, &modres, 0, NULL);
	if (res < CELL_OK)
	{
		PS3PRXLOADDIAGNOSTIC("sys_prx_stop_module failed: id=0x%08x, 0x%08x\n", id, res);
		return res;
	}
	PS3PRXLOADDIAGNOSTIC("PRX MODULE STOPPED: id=0x%08x, 0x%08x\n", id, res);
	
	res = sys_prx_unload_module(id, 0, NULL);
	if (res < CELL_OK)
	{
		PS3PRXLOADDIAGNOSTIC("sys_prx_unload_module failed: id=0x%08X, 0x%08x\n", id, res);
		return res;
	}
	PS3PRXLOADDIAGNOSTIC("PRX MODULE UNLOADED: id=0x%08x, 0x%08x\n", id, res);

	return modres;
}

//////////////////////////////////////////////////////////////////////////
//
// DEFINITION OF BASIC APPSYSTEM PRX IMPLEMENTATION
//
//
#include "ps3_changelistver.h"
#ifndef PS3CLVERMAJOR
#define PS3CLVERMAJOR ((APPCHANGELISTVERSION / 256) % 256)
#define PS3CLVERMINOR  (APPCHANGELISTVERSION % 256)
#endif

#ifdef _DEBUG
#define PS3_PRX_SYS_MODULE_INFO_FULLMACROREPLACEMENTHELPER(ps3modulename) SYS_MODULE_INFO( ps3modulename##_dbg, 0, PS3CLVERMAJOR, PS3CLVERMINOR)
#else
#define PS3_PRX_SYS_MODULE_INFO_FULLMACROREPLACEMENTHELPER(ps3modulename) SYS_MODULE_INFO( ps3modulename##_rel, 0, PS3CLVERMAJOR, PS3CLVERMINOR)
#endif

#define PS3_PRX_SYS_MODULE_START_NAME_FULLMACROREPLACEMENTHELPER(ps3modulename)  _##ps3modulename##_ps3_prx_entry

#define PS3_PRX_APPSYSTEM_MODULE( ps3modulename ) \
 \
PS3_PRX_SYS_MODULE_INFO_FULLMACROREPLACEMENTHELPER( ps3modulename ); \
SYS_MODULE_START( PS3_PRX_SYS_MODULE_START_NAME_FULLMACROREPLACEMENTHELPER( ps3modulename ) ); \
 \
extern "C" int PS3_PRX_SYS_MODULE_START_NAME_FULLMACROREPLACEMENTHELPER( ps3modulename )( unsigned int args, void *pArg ) \
{ \
	Assert( args >= sizeof( PS3_LoadAppSystemInterface_Parameters_t ) ); \
	PS3_LoadAppSystemInterface_Parameters_t *pParams = reinterpret_cast< PS3_LoadAppSystemInterface_Parameters_t * >( pArg ); \
	Assert( pParams->cbSize >= sizeof( PS3_LoadAppSystemInterface_Parameters_t ) ); \
	pParams->pfnCreateInterface = CreateInterface; \
	return SYS_PRX_RESIDENT; \
} \

//
//
// END DEFINITION OF BASIC APPSYSTEM PRX IMPLEMENTATION
//
//
//////////////////////////////////////////////////////////////////////////


#endif // __PS3_HELPERS__
