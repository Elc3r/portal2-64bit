//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "gcgamebase.h"
#include "tier1/interface.h"
#include "gcsdk/sqlaccess/schemaupdate.h"
#include "appframework/IAppSystemGroup.h"
#include "filesystem.h"
#include "gcsdk/accountdetails.h"
#include "base_gcmessages.h"
#include "partymanager.h"
#include "lobbymanager.h"

#include "tier1/tier1.h"
#include "tier2/tier2.h"
#include "vstdlib/cvar.h"
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

extern void InitGCBaseMessageTypes();

GCConVar cv_writeback_delay( "writeback_delay", "30" );
GCConVar cv_max_cache_count( "max_cache_count", "600000" );
GCConVar cv_min_cache_unload_count( "min_cache_unload_count", "100" );
GCConVar cv_mem_dump_interval( "mem_dump_interval", "0" );

class CGCAppSystemGroup : public CAppSystemGroup
{
	typedef CAppSystemGroup BaseClass;

public:
	CGCAppSystemGroup( ) {}

	// Implementation of IAppSystemGroup
	virtual bool Create( );
	virtual bool PreInit( );
	virtual void PostShutdown();
	virtual void Destroy() {}

	// this should never be called
	virtual int Main( ) { return -1; }

	void SetAppInfo( const char *sPath, AppId_t unAppID, bool bDevMode )  
	{ 
		m_sBinaryPath = sPath; 
		m_unAppID = unAppID; 
		m_bDevMode = bDevMode;
	}
private:
	CUtlString m_sBinaryPath;
	AppId_t m_unAppID;
	bool m_bDevMode;
};


bool CGCAppSystemGroup::Create()
{
	AppModule_t cvarModule = LoadModule( VStdLib_GetICVarFactory() );
	AddSystem( cvarModule, CVAR_INTERFACE_VERSION );

	//SpewOutputFunc( SceneManagerSpewFunc );
	AppSystemInfo_t appSystems[] = 
	{
		{ "filesystem_stdio.dll",				FILESYSTEM_INTERFACE_VERSION },
		{ "localize.dll",						LOCALIZE_INTERFACE_VERSION },

		{ "", "" }	// Required to terminate the list
	};

	AppSystemInfo_t *pSystem = appSystems;
	while( pSystem->m_pModuleName[0] != '\0' )
	{
		size_t unNewPathLen = m_sBinaryPath.Length() + strlen( pSystem->m_pModuleName ) + 2;
		char *pNewPath = (char *)stackalloc( unNewPathLen );
		Q_snprintf( pNewPath, unNewPathLen, "%s\\%s", m_sBinaryPath.Get(), pSystem->m_pModuleName );
		pSystem->m_pModuleName = pNewPath;

		pSystem++;
	}

	return AddSystems( appSystems );
}


bool CGCAppSystemGroup::PreInit()
{
	CreateInterfaceFn factory = GetFactory();
	ConnectTier1Libraries( &factory, 1 );
	ConnectTier2Libraries( &factory, 1 );

	if( !g_pFullFileSystem )
		return false;

	if ( !g_pCVar )
		return false;

	ConVar_Register( );

	return true;
}


void CGCAppSystemGroup::PostShutdown()
{
	ConVar_Unregister();

	DisconnectTier2Libraries();
	DisconnectTier1Libraries();
}

CGCAppSystemGroup g_gcAppSystemGroup;

CGCGameBase *g_pGCGameBase = NULL;

CGCGameBase *GGCGameBase()
{
	return g_pGCGameBase;
}


CGCGameBase::CGCGameBase( )
: m_bDevMode( false ),
m_mapChangeCount( DefLessFunc( CSteamID ) ),
m_kvConfig( "GCConfig" ),
m_mapMessagesToBroadcast( DefLessFunc(uint64) ),
m_ulBroadcastedMessageCounter( 0 ),
m_kvWebAPIKeys( "SteamWebAPIKeys" ),
m_mapStatsSchema( DefLessFunc( AppId_t ) ),
m_rtLastMemoryDump( 0 ),
m_LocSymbolTableTokens( 0, 32, true ),
m_pConVarsMsg( NULL )
{
	Assert( g_pGCGameBase == NULL );
	g_pGCGameBase = this;

	for ( int iLang = 0; iLang < k_Lang_MAX; iLang++ )
	{
		m_rgmapLocTokens[iLang].SetLessFunc( DefLessFunc( UtlSymId_t ) );
	}
}


CGCGameBase::~CGCGameBase()
{
	Assert( g_pGCGameBase == this );
	g_pGCGameBase = NULL;
	m_mapStatsSchema.PurgeAndDeleteElements();
	delete m_pConVarsMsg;
}


//-----------------------------------------------------------------------------
// Purpose: Performs initialization of stuff that the game-specific GC needs to
//			init
//-----------------------------------------------------------------------------
bool CGCGameBase::OnInit()
{
	if( !CGCBase::OnInit() )
		return false;

#ifdef _DEBUG
	if ( GGCHost()->GetUniverse() != k_EUniverseDev )
	{
		GGCHost()->EmitMessage( SPEW_GC, SPEW_ERROR, SPEW_ALWAYS, LOG_ALWAYS, 
			CFmtStr( "The GC for App %u is a debug binary. Shutting down.\n", GetAppID() ) );
		return false;
	}
#endif

	CFmtStr sContentPath = GetPath();
	CFmtStr sBinaryPath = GetPath();
	if( Q_stristr( GetPath(), "bin\\gc" ) != NULL )
	{
		Q_MakeAbsolutePath( sContentPath.Access(), FMTSTR_STD_LEN, "..\\..", GetPath() );
		Q_MakeAbsolutePath( sBinaryPath.Access(), FMTSTR_STD_LEN, "..\\..\\..\\bin", GetPath() );
		m_bDevMode = true;
	}

	g_gcAppSystemGroup.SetAppInfo( sBinaryPath, GetAppID(), BIsDevMode() );
	if( g_gcAppSystemGroup.Startup() < 0 )
		return false;

	g_pFullFileSystem->AddSearchPath( sContentPath, "GAME" );
	g_pFullFileSystem->AddSearchPath( GetPath(), "CONFIG" ); // config files go with gc.dll

	// load the config file first thing so that we can use it for all the other startup code
	if( !BReadConfig() )
	{
		// we're actually ok with no config file. Just use the defaults in all the convars
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Unable to read config file. Continuing with defaults.\n" );
	}

	if ( !m_kvWebAPIKeys->LoadFromFile( g_pFullFileSystem, "steamwebapikeys.vdf", "CONFIG" ) )
	{
		EmitError( SPEW_GC, "Unable to read the Steam WebAPI keys. Steam WebAPIs will not be accessible.\n" );
	}

	RandomSeed( CRTime::RTime32TimeCur() );

	InitGCBaseMessageTypes();

	REG_SHARED_OBJECT_SUBCLASS( CPartyInvite, k_ESOFlag_SendToOwningUser );
	REG_SHARED_OBJECT_SUBCLASS( CLobbyInvite, k_ESOFlag_SendToOwningUser );

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Final step before the DLL is unloaded
//-----------------------------------------------------------------------------
void CGCGameBase::OnUninit( )
{
	CGCBase::OnUninit();
	g_gcAppSystemGroup.Shutdown();

	FOR_EACH_MAP( m_mapMessagesToBroadcast, nIndex )
	{
		delete m_mapMessagesToBroadcast[nIndex].m_pMessage;
	}
	m_mapMessagesToBroadcast.RemoveAll();
}

CJob *g_pWritebackJob = NULL;

class CWritebackJob : public CGCGameBaseJob
{
public:
	CWritebackJob( CGCGameBase *pGC )
		: CGCGameBaseJob( pGC ),
		m_unIterationsRemaining( 20 )
	{
		Assert( !g_pWritebackJob );
		g_pWritebackJob = this;
	}

	virtual ~CWritebackJob()
	{
		g_pWritebackJob = NULL;
	}

	virtual bool BYieldingRunGCJob() 
	{
		while( m_unIterationsRemaining > 0 && !m_pGC->GetIsShuttingDown() )
		{
			if( !m_pGCGameBase->YieldingWritebackDirtyCaches( (uint32)cv_writeback_delay.GetInt() ) )
				return false;

			BYieldingWaitOneFrame();
			m_unIterationsRemaining--;
		}

		return true;
	}

private:
	uint32 m_unIterationsRemaining;
};


//-----------------------------------------------------------------------------
// Purpose: Performs post-SQL init work
//-----------------------------------------------------------------------------
bool CGCGameBase::BYieldingFinishStartup()
{
	return m_ScheduledMessages.BYieldingInit();
}

//-----------------------------------------------------------------------------
// Purpose: Tom Bui: lifted this out of KeyValues::LoadFromFile() because that was improperly
// assuming the file was UTF8, which is wrong for localization files.  Did not want
// to change keyvalues.cpp so late, so we are doing this here instead.
//-----------------------------------------------------------------------------
static bool LoadLocalizationFile( KeyValues *pKeyValues, IBaseFileSystem *filesystem, const char *resourceName, const char *pathID = NULL, GetSymbolProc_t pfnEvaluateSymbolProc = NULL )
{
	FileHandle_t f = filesystem->Open(resourceName, "rb", pathID);
	if ( !f )
		return false;

	// load file into a null-terminated buffer
	int fileSize = filesystem->Size( f );
	unsigned bufSize = ((IFileSystem *)filesystem)->GetOptimalReadSize( f, fileSize + 2 );

	char *buffer = (char*)((IFileSystem *)filesystem)->AllocOptimalReadBuffer( f, bufSize );
	Assert( buffer );

	// read into local buffer
	bool bRetOK = ( ((IFileSystem *)filesystem)->ReadEx( buffer, bufSize, fileSize, f ) != 0 );

	filesystem->Close( f );	// close file after reading

	if ( bRetOK )
	{
		buffer[fileSize] = 0; // null terminate file as EOF
		buffer[fileSize+1] = 0; // double NULL terminating in case this is a unicode file
		bRetOK = pKeyValues->LoadFromBuffer( resourceName, buffer, filesystem, pathID, pfnEvaluateSymbolProc );
	}

	((IFileSystem *)filesystem)->FreeOptimalReadBuffer( buffer );

	return bRetOK;
}

//-----------------------------------------------------------------------------
// Purpose: Loads a localization file for every language into the GC
// Input:	pchPathPrefix - The start of the path to the localization file.
//	"%language%.txt" will be appended.
//			pPathID - The directory group the patch is relative to
//			bIncludeFallbackSearchPaths - Should other directories be searched
//-----------------------------------------------------------------------------
bool CGCGameBase::BYieldingInitLocalization( const char *pchPathPrefix, const char *pPathID )
{
	AssertRunningJob();

	for ( int iLang = 0; iLang < k_Lang_MAX; iLang++ )
	{
		KeyValuesAD kvTemp( "temp" );
		kvTemp->UsesEscapeSequences( true );
		//kvTemp->UsesConditionals( false );
		
		/* @note Tom Bui: see note above for LoadLocalizationFile()
		if ( !kvTemp->LoadFromFile( g_pFullFileSystem, CFmtStr( "%s%s.txt", pchPathPrefix, GetLanguageShortName( (ELanguage)iLang ) ), pPathID ) )
			continue;
		*/
		if ( !LoadLocalizationFile( kvTemp, g_pFullFileSystem, CFmtStr( "%s%s.txt", pchPathPrefix, GetLanguageShortName( (ELanguage)iLang ) ), pPathID ) )
			continue;

		KeyValues *pKVTokens = kvTemp->FindKey( "tokens" );
		if ( !pKVTokens )
		{
			EmitError( SPEW_GC, "Tokens node missing from localization file %s%s.txt\n", pchPathPrefix, GetLanguageShortName( (ELanguage)iLang ) );
			return false;
		}

		FOR_EACH_VALUE( pKVTokens, pKVToken )
		{
			m_rgmapLocTokens[iLang].InsertOrReplace( m_LocSymbolTableTokens.AddString( pKVToken->GetName() ), m_LocSymbolTableValues.AddString( pKVToken->GetString() ) );
			GJobCur().BYieldIfNeeded();
		}
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Localizes a token into the target language
// Input:	pchToken - The token to get the language appropriate string for
//			eLanguage - The language to translate into.
// Output: The localized string in UTF-8. If the string does not exist in the
//	target language, then English will be used as a fallback. If the token is
//	not found in English either, then the token itself will be returned.
//-----------------------------------------------------------------------------
const char *CGCGameBase::LocalizeToken( const char *pchToken, ELanguage eLanguage, bool bReturnTokenIfNotFound )
{
	// Don't crash, even if somebody passes in NULL
	if( !pchToken )
		return "NULL";

	// Advance past the token marker
	if ( *pchToken == '#' )
		pchToken++;

	UtlSymId_t symTokenID = m_LocSymbolTableTokens.Find( pchToken );
	if ( UTL_INVAL_SYMBOL != symTokenID )
	{
		// Try looking it up in the target language
		Assert( eLanguage > k_Lang_None && eLanguage < k_Lang_MAX );
		if ( eLanguage > k_Lang_None && eLanguage < k_Lang_MAX )
		{
			int iIndex = m_rgmapLocTokens[ eLanguage ].Find( symTokenID );
			if ( m_rgmapLocTokens[ eLanguage ].IsValidIndex( iIndex ) )
				return CUtlSymbolLarge( m_rgmapLocTokens[ eLanguage ][ iIndex ] ).String();
		}

		// Didn't find it in the target language, so look it up in English, but
		// don't bother doing English twice
		if ( eLanguage != k_Lang_English )
		{
			int iIndex = m_rgmapLocTokens[ k_Lang_English ].Find( symTokenID );
			if ( m_rgmapLocTokens[ k_Lang_English ].IsValidIndex( iIndex ) )
				return CUtlSymbolLarge( m_rgmapLocTokens[ k_Lang_English ][ iIndex ] ).String();
		}
	}

	// Completely not found. Just return the token so the caller has something
	return bReturnTokenIfNotFound ? pchToken : "";
}


//-----------------------------------------------------------------------------
// Purpose: Perform any work that needs to happen every frame
//-----------------------------------------------------------------------------
bool CGCGameBase::OnMainLoopOncePerFrame( CLimitTimer &limitTimer )
{
	bool bRet = CGCBase::OnMainLoopOncePerFrame( limitTimer );

	if( !g_pWritebackJob && !GetIsShuttingDown() )
	{

		CJob *pJob = new CWritebackJob( this );
		pJob->StartJob( NULL );
	}

	// expire broadcasted messages
	{
		VPROF_BUDGET( "Expire Broadcast Messages", VPROF_BUDGETGROUP_STEAM );
		RTime32 nowTime = CRTime::RTime32TimeCur();
		int i = m_mapMessagesToBroadcast.FirstInorder();
		while ( m_mapMessagesToBroadcast.IsValidIndex( i ) )
		{
			int idx = i;
			i = m_mapMessagesToBroadcast.NextInorder( i );
			GCMsgToBroadcast& msg = m_mapMessagesToBroadcast[idx];
			if ( msg.m_rtExpireTime != 0 && msg.m_rtExpireTime < nowTime )
			{
				delete m_mapMessagesToBroadcast[idx].m_pMessage;
				m_mapMessagesToBroadcast.RemoveAt( idx );
			}			
		}
	}

	// broadcast new scheduled messages
	m_ScheduledMessages.OnMainLoopOncePerFrame();

	// if we're dumping memory, maybe we should dump it now
	if( cv_mem_dump_interval.GetInt() > 0 )
	{
		VPROF_BUDGET( "Memory Dump", VPROF_BUDGETGROUP_STEAM );
		if( m_rtLastMemoryDump + cv_mem_dump_interval.GetInt() < CRTime::RTime32TimeCur() )
		{
			m_rtLastMemoryDump = CRTime::RTime32TimeCur();
			g_pMemAlloc->DumpStatsFileBase( "gcmem" );
		}
	}

	return bRet;
}


//-----------------------------------------------------------------------------
// Purpose: Perform any work that needs to happen whenever there's a spare cycle
//-----------------------------------------------------------------------------
bool CGCGameBase::OnMainLoopUntilFrameCompletion( CLimitTimer &limitTimer )
{
	bool bRet = CGCBase::OnMainLoopUntilFrameCompletion( limitTimer );
	bRet |= UnloadUnusedCaches( (uint32)cv_max_cache_count.GetInt(), &limitTimer );

	return bRet;
}


//-----------------------------------------------------------------------------
// Purpose: Performs all required work for a graceful shutdown
//-----------------------------------------------------------------------------
void CGCGameBase::YieldingGracefulShutdown()
{
	if( !BWriteConfig() )
	{
		EmitError( SPEW_GC, "Unable to write gcconfig.vdf" );
	}

	// write all the caches out
	YieldingWritebackDirtyCaches( 0 );
}


//-----------------------------------------------------------------------------
// Purpose: Load the stats schema for the specified app
//-----------------------------------------------------------------------------
bool CGCGameBase::BYieldingLoadStats( AppId_t unAppID, bool bForceReload )
{
	int nIndex = m_mapStatsSchema.Find( unAppID );
	if( m_mapStatsSchema.IsValidIndex( nIndex ) )
	{
		if( bForceReload )	
			return m_mapStatsSchema[nIndex]->BYieldingInit( unAppID );
		else
			return true;
	}

	CGCStatsSchema *pSchema = new CGCStatsSchema();
	if( pSchema->BYieldingInit( unAppID ) )
	{
		m_mapStatsSchema.Insert( unAppID, pSchema );
		return true;
	}
	else
	{
		delete pSchema;
		return false;
	}
}


//-----------------------------------------------------------------------------
// Purpose: Gets the already-loaded stats schema for the specified app or 
//			returns NULL if that app isn't loaded.
//-----------------------------------------------------------------------------
const CGCStatsSchema *CGCGameBase::GetStatsSchema( AppId_t unAppID ) const
{
	int nIndex = m_mapStatsSchema.Find( unAppID );
	if( m_mapStatsSchema.IsValidIndex( nIndex ) )
		return m_mapStatsSchema[nIndex];
	else
		return NULL;
}


//-----------------------------------------------------------------------------
// Purpose: Retrieves all achievement stats for all apps we've loaded a stats
//			schema for. Returns a list of all achievements earned for those apps.
//-----------------------------------------------------------------------------
void CGCGameBase::YieldingGetAllAchievements( const CSteamID & steamID, CUtlVector< AchievementEarned_t > & vecAchievements )
{
	AssertRunningJob();

	FOR_EACH_MAP_FAST( m_mapStatsSchema, nSchema )
	{
		CGCStatsSchema *pSchema = m_mapStatsSchema[nSchema];
		CProtoBufMsg< CMsgAMGetUserGameStats > msg( k_EGCMsgGetUserStats );
		msg.Body() = pSchema->GetAchievementMsg();
		msg.Body().set_steam_id( steamID.ConvertToUint64() );
		msg.ExpectingReply( GJobCur().GetJobID() );

		//EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Requesting %s's achievements for %d\n", steamID.Render(), pSchema->GetAppID() );

		if( !BSendSystemMessage( msg ) )
		{
			//EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "\tcould not send system message\n" );
			continue;
		}

		CProtoBufMsg< CMsgAMGetUserGameStatsResponse > msgReply;
		if( !GJobCur().BYieldingWaitForMsg( &msgReply, k_EGCMsgGetUserStatsResponse ) )
		{
			//EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "No reply to request for %s's achievements for %d\n", steamID.Render(), pSchema->GetAppID() );
			continue;
		}

		if( k_EResultOK != msgReply.Body().eresult() )
		{
			//EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Bad result %d to request for %s's achievements for %d\n", msgReply.Body().eresult(), steamID.Render(), pSchema->GetAppID() );
			continue;
		}

		for( int i=0; i<msgReply.Body().stats_size(); i++ )
		{
			const CMsgAMGetUserGameStatsResponse_Stats & stat = msgReply.Body().stats( i );
			
			uint16 usStatID = (uint16)stat.stat_id();
			for( uint32 unBit = 0; unBit < 32; unBit++ )
			{
				if( 0 == ( (1<<unBit) & stat.stat_value() ) )
					continue;

				const char *pchAchievementName = pSchema->PchAchievementName( usStatID, unBit );
				if( !pchAchievementName )
					continue;

				AchievementEarned_t achEarned;
				achEarned.m_sNativeName = pchAchievementName;
				achEarned.m_unSourceAppId = pSchema->GetAppID();
				achEarned.m_usStatID = usStatID;
				achEarned.m_unBitID = unBit;
				vecAchievements.AddToTail( achEarned );

				//EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "%s has earned %d.%s (%d:%d) %X\n", steamID.Render(), pSchema->GetAppID(), pchAchievementName, stat.stat_id(), unBit, stat.stat_value() );
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Returns the number of changes that have been made to the user's 
//			inventory since the GC started. This is used by the WG to prevent
//			stale pages from letting support folks edit old item lists.
// Input  : steamID - the steam ID of the user in question
//-----------------------------------------------------------------------------
uint32 CGCGameBase::GetChangeCount( const CSteamID & steamID )
{
	int nIndex = m_mapChangeCount.Find( steamID );
	if( m_mapChangeCount.IsValidIndex( nIndex ) )
	{
		return m_mapChangeCount[nIndex];
	}
	else
	{
		m_mapChangeCount.Insert( steamID, 1 );
		return 1;
	}
}


//-----------------------------------------------------------------------------
// Purpose: If this steam ID has ever reported a change count, this will add one
//			to that count and return the result.  If a user isn't in the map, it
//			means the only changes for that user have been via the client, so there
//			is no need to track the change count
// Input  : steamID - the steam ID of the user in question
//-----------------------------------------------------------------------------
uint32 CGCGameBase::IncrementChangeCount( const CSteamID & steamID )
{
	int nIndex = m_mapChangeCount.Find( steamID );
	if( m_mapChangeCount.IsValidIndex( nIndex ) )
	{
		return ++m_mapChangeCount[nIndex];
	}
	else
	{
		return 0;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CGCGameBase::ConVarUpdated( ConVar *pConVar )
{
	if ( pConVar->IsFlagSet( FCVAR_REPLICATED ) )
	{
		GCConVar *pGCConVar = static_cast< GCConVar* >( pConVar );

		CProtoBufMsg< CMsgConVarValue > *pMsg = new CProtoBufMsg< CMsgConVarValue >( k_EMsgGCConVarUpdated );
		pMsg->Body().set_name( pGCConVar->GetBaseName() );
		pMsg->Body().set_value( pGCConVar->GetString() );
		BroadcastMsgToAllUserClients( pMsg, 30 );

		BuildConVarMessage();
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CGCGameBase::BuildConVarMessage()
{
	CProtoBufMsg< CMsgReplicateConVars > *pMsg = new CProtoBufMsg< CMsgReplicateConVars >( k_EMsgGCReplicateConVars );

	ICvar::Iterator iter( g_pCVar );
	for( iter.SetFirst(); iter.IsValid(); iter.Next() )
	{
		ConCommandBase *pCommand = iter.Get();
		if( pCommand->IsCommand() )
			continue;

		bool replicated = pCommand->IsFlagSet( FCVAR_REPLICATED );
		if ( !replicated )
			continue;

		const GCConVar *pVar = (const GCConVar *)pCommand;
		if( 0 != Q_strcmp( pVar->GetString(), pVar->GetDefault() ) )
		{
			CMsgConVarValue *pValue = pMsg->Body().add_convars();
			pValue->set_name( pVar->GetBaseName() );
			pValue->set_value( pVar->GetString() );
		}
	}

	delete m_pConVarsMsg;
	if ( pMsg->Body().convars_size() > 0 )
	{
		m_pConVarsMsg = pMsg;
	}
	else
	{
		delete pMsg;
		m_pConVarsMsg = NULL;		
	}
}

//-----------------------------------------------------------------------------
// Purpose: Writes the current config KV back out to disk
// Returns: True if the write was successful
//-----------------------------------------------------------------------------
bool CGCGameBase::BWriteConfig()
{
	// copy all the non-default convars to the config
	KeyValues *pkvConvars = m_kvConfig->FindKey( "convars", true );
	pkvConvars->Clear();
	ICvar::Iterator iter( g_pCVar );
	for( iter.SetFirst(); iter.IsValid(); iter.Next() )
	{
		ConCommandBase *pCommand = iter.Get();
		if( pCommand->IsCommand() )
			continue;

		const GCConVar *pVar = (const GCConVar *)pCommand;
		if( 0 != Q_strcmp( pVar->GetString(), pVar->GetDefault() ) )
		{
			KeyValues *pkvVar = pkvConvars->FindKey( pVar->GetBaseName(), true );
			pkvVar->SetStringValue( pVar->GetString() );
		}
	}

	return m_kvConfig->SaveToFile( g_pFullFileSystem, "gcconfig.vdf", "CONFIG" );
}


//-----------------------------------------------------------------------------
// Purpose: Reads the config KV from the disk
// Returns: True if the read was successful
//-----------------------------------------------------------------------------
bool CGCGameBase::BReadConfig()
{

	bool bSuccess = m_kvConfig->LoadFromFile( g_pFullFileSystem, "gcconfig.vdf", "CONFIG" );
	if ( !bSuccess )
	{
		// if we don't have a config file, read the base config
		const char *pchBaseConfigName = NULL;
		switch( GGCHost()->GetUniverse() )
		{
			case k_EUniversePublic:		pchBaseConfigName = "gcconfig_public.vdf"; break;
			case k_EUniverseBeta:		pchBaseConfigName = "gcconfig_beta.vdf"; break;
			case k_EUniverseInternal:	pchBaseConfigName = "gcconfig_internal.vdf"; break;
			case k_EUniverseDev:		pchBaseConfigName = "gcconfig_dev.vdf"; break;
		}

		if( pchBaseConfigName )
		{
			bSuccess = m_kvConfig->LoadFromFile( g_pFullFileSystem, pchBaseConfigName, "CONFIG" );
		}
	}

	if( !bSuccess )
		return false;

	// init all the convars
	KeyValues *pkvConvars = m_kvConfig->FindKey( "convars" );
	if( pkvConvars )
	{
		FOR_EACH_SUBKEY( pkvConvars, pkvVar )
		{
			if ( !pkvVar->GetString() )
			{
				EmitWarning( SPEW_CONSOLE, 1, "variable %s missing value, skipping\n", pkvVar->GetName() );
			}

			ConVar *pVar = NULL;
			const char *pchSuffix = V_strrchr( pkvVar->GetName(), '_' );
			if ( NULL != pchSuffix && 0 == V_strcmp( pchSuffix, CFmtStr( "_%u", GGCBase()->GetAppID() ) ) )
			{
				pVar = g_pCVar->FindVar( pkvVar->GetName() );
			}
			else
			{
				pVar = g_pCVar->FindVar( CFmtStr( "%s_%u", pkvVar->GetName(), GGCBase()->GetAppID() ) );
			}

			if ( !pVar )
			{
				EmitWarning( SPEW_CONSOLE, 1, "config file references unknown variable %s\n", pkvVar->GetName() );
			}
			else
			{
				pVar->SetValue( pkvVar->GetString() );
			}
		}
	}

	BuildConVarMessage();

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Returns the publisher access key for Steam Web APIs
//-----------------------------------------------------------------------------
const char *CGCGameBase::GetSteamAPIKey()
{
	const char *pchKey = m_kvWebAPIKeys->GetString( PchNameFromEUniverse( GGCHost()->GetUniverse() ) );
	if ( !pchKey || !pchKey[0] )
	{
		EmitError( SPEW_GC, "No WebAPIKey loaded for the %d universe. Steam WebAPIs will fail\n" );
		return "InvalidKey";
	}

	return pchKey;
}


//-----------------------------------------------------------------------------
// Purpose: Queues up a message to be broadcasted to all user clients
//-----------------------------------------------------------------------------
void CGCGameBase::BroadcastMsgToAllUserClients( IProtoBufMsg* pMessage, int secondsLifetime )
{
	tMessagesToBroadcast::IndexType_t idx = m_mapMessagesToBroadcast.Insert( ++m_ulBroadcastedMessageCounter );
	GCMsgToBroadcast& msg = m_mapMessagesToBroadcast[idx];
	// expire the message in 10 seconds	by default
	msg.m_rtExpireTime = secondsLifetime > 0 ? CRTime::RTime32DateAdd( CRTime::RTime32TimeCur(), secondsLifetime, k_ETimeUnitSecond ) : 0;
	msg.m_pMessage = pMessage;
}


//-----------------------------------------------------------------------------
// Purpose: send a system message to all logged in players
//-----------------------------------------------------------------------------
void CGCGameBase::SendSystemMessage( const char *pchMessage )
{
	CProtoBufMsg<CMsgSystemBroadcast> *pMsg = new CProtoBufMsg<CMsgSystemBroadcast>( k_EMsgGCSystemMessage );
	pMsg->Body().set_message( pchMessage );
	BroadcastMsgToAllUserClients( pMsg );
}


//-----------------------------------------------------------------------------
// Purpose: Dumps a summary of the GC's status
//-----------------------------------------------------------------------------
void CGCGameBase::Dump() const
{
	CGCBase::Dump();

	if( BIsDevMode() )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\tGame Coordinator is in DEV mode.\n" );
	}
}

//-----------------------------------------------------------------------------
void CGCGameBase::YieldingSessionStartPlaying( CGCUserSession *pSession )
{
	if ( PartyManager() )
	{
		MEM_ALLOC_CREDIT_( "StartPlaying - PartyManager" );
		PartyManager()->YieldingSessionStartPlaying( pSession );
	}
	if ( LobbyManager() )
	{
		MEM_ALLOC_CREDIT_( "StartPlaying - LobbyManager" );
		LobbyManager()->YieldingSessionStartPlaying( pSession );
	}

	// send client updated convars
	if ( m_pConVarsMsg )
	{
		MEM_ALLOC_CREDIT_( "StartPlaying - ConVarsMsg" );
		BSendGCMsgToClient( pSession->GetSteamID(), *m_pConVarsMsg );
	}
}

//-----------------------------------------------------------------------------
void CGCGameBase::YieldingSessionStopPlaying( CGCUserSession *pSession )
{
	if ( pSession && pSession->GetSOCache() )
	{
		pSession->GetSOCache()->ClearCachedSubscriptionMessage();
	}
}

//-----------------------------------------------------------------------------
void CGCGameBase::YieldingSessionStartServer( CGCGSSession *pSession )
{

	// send client updated convars
	if ( m_pConVarsMsg )
	{
		BSendGCMsgToClient( pSession->GetSteamID(), *m_pConVarsMsg );
	}
}

void CGCGameBase::YieldingSessionStopServer( CGCGSSession *pSession )
{
}

//-----------------------------------------------------------------------------
// Purpose: Processes a con command message.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobConCommand : public CGCGameBaseJob
{
public:
	CGCJobConCommand( CGCGameBase *pGC ) : CGCGameBaseJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobConCommand::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	if ( !g_pCVar )
		return false;

	CGCMsg<MsgGCConCommand_t> msg( pNetPacket );

	CUtlString strCommand;
	msg.BReadStr( &strCommand );

	// make sure this is coming in as a system message
	CSteamID senderId( msg.Hdr().m_ulSteamID );
	if( senderId.IsValid() )
	{
		EmitError( SPEW_GC, "User attempted to send the ConCommand message \"%s\" to a GC: %s\n", strCommand.Get(), senderId.Render() );
		return true;
	}

	CCommand command;
	command.Tokenize( strCommand.Get() );

	if ( command.ArgC() == 0 )
		return true;

	ConCommand *pCommand = g_pCVar->FindCommand( CFmtStr( "%s_%u", command[ 0 ], GGCBase()->GetAppID() ) );
	if ( pCommand )
	{
		VPROF_BUDGET( pCommand->GetName(), VPROF_BUDGETGROUP_JOBS_COROUTINES );
		pCommand->Dispatch( command );
	}
	else
	{
		// if it isn't a command maybe it's a var
		ConVar *pVar = g_pCVar->FindVar( CFmtStr( "%s_%u", command[ 0 ], GGCBase()->GetAppID() ) );
		if( !pVar )
		{
			EmitError( SPEW_CONSOLE, "Error: Unknown command '%s'\n", command[ 0 ] );
		}
		else
		{
			if( command.ArgC() >= 2 )
			{
				pVar->SetValue( command[ 1 ] );
				m_pGCGameBase->ConVarUpdated( pVar );
				m_pGCGameBase->BWriteConfig();
			}
			else
			{
				EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_NEVER, "\"%s\" \"%s\"\n", pVar->ConVar::GetName(), pVar->GetString() );
			}
		}
	}

	return true;
}

GC_REG_JOB( CGCGameBase, CGCJobConCommand, "CGCJobConCommand", k_EGCMsgConCommand, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Returns a list of the valid console commands for the GC console to
//			use in autocomplete.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobGetCommandList : public CGCGameBaseJob
{
public:
	CGCJobGetCommandList( CGCGameBase *pGC ) : CGCGameBaseJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobGetCommandList::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	if ( !g_pCVar )
		return false;

	CProtoBufMsg< CMsgGCGetCommandList > msg( pNetPacket );
	CProtoBufMsg< CMsgGCGetCommandListResponse > msgReply( k_EGCMsgGetCommandsResponse, msg  );

	CUtlString sSuffix;
	sSuffix.Format( "_%d", m_pGCGameBase->GetAppID() );

	const char *pchPrefix = NULL;
	int nPrefixLen = 0;

	if( msg.Body().has_command_prefix() )
	{
		pchPrefix = msg.Body().command_prefix().c_str();
		nPrefixLen = Q_strlen( pchPrefix );
	}

	ICvar::Iterator iter( g_pCVar );
	for( iter.SetFirst(); iter.IsValid(); iter.Next() )
	{
		ConCommandBase *pCommand = iter.Get();
		const char *pchName = pCommand->GetName();

		// don't show the non-GCConCommands. They won't work
		// if you actually try to run them.
		if( !Q_strstr( pchName, sSuffix.Get() ) )
			continue;

		// if the name has the app ID suffix, strip that off
		// before returning the name to the user
		if( pCommand->IsCommand() )
		{
			const GCConCommand *pGCCommand = (const GCConCommand *)pCommand;
			pchName = pGCCommand->GetBaseName();
		}
		else
		{
			const GCConVar *pGCVar = (const GCConVar *)pCommand;
			pchName = pGCVar->GetBaseName();
		}

		if( pchPrefix && 0 != Q_strnicmp( pchName, pchPrefix, nPrefixLen ) )
			continue;

		msgReply.Body().add_command_name( pchName );
	}

	m_pGCGameBase->BReplyToMessage( msgReply, msg );
	return true;
}

GC_REG_JOB( CGCGameBase, CGCJobGetCommandList, "CGCJobGetCommandList", k_EGCMsgGetCommands, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: Checks a command to see if it got enough arguments
// Input  : nArgs - The minimum required args on the command
//			args - The arguments passed to the command
//			command - The command being executed
//-----------------------------------------------------------------------------
bool BCheckArgs( int nArgs, const CCommand &args, const ConCommandBase &command )
{
	if ( args.ArgC() <= nArgs )
	{
		EmitError( SPEW_CONSOLE, "Incorrect number of arguments. %d arguments required, %d were given.\n", nArgs, args.ArgC() - 1 );
		EmitError( SPEW_CONSOLE, "\t%s\n", command.GetHelpText() );
		return false;
	}

	return true;
}


GC_CON_COMMAND( unload_unused_caches, "Unloads the LRU SO caches (optional argument: max {default:0})" )
{
	int nMax = 0;
	if ( args.ArgC() > 1 ) 
	{
		nMax = V_atoi( args[1] );
	}
	GGCGameBase()->UnloadUnusedCaches( nMax );
}

GC_CON_COMMAND( dump_sessions, "Dumps information about all active sessions in the GC" )
{
	if( GGCHost()->GetUniverse() == k_EUniversePublic )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_NEVER, "dump_sessions is disabled on public because there are too many sessions. Try another command (once those exist.)\n");
		return;
	}

	uint32 unCount = 0;
	CGCGSSession **ppGSSession = GGCGameBase()->GetFirstGSSession();
	while( ppGSSession )
	{
		(*ppGSSession)->Dump( false );
		ppGSSession = GGCGameBase()->GetNextGSSession( ppGSSession );
		unCount++;
	}
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Dumped %d GS Sessions\n", unCount );

	unCount = 0;
	CGCUserSession **ppUserSession = GGCGameBase()->GetFirstUserSession();
	while( ppUserSession )
	{
		(*ppUserSession)->Dump( false );
		ppUserSession = GGCGameBase()->GetNextUserSession( ppUserSession );
		unCount++;
	}
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Dumped %d user Sessions\n", unCount );
}


GC_CON_COMMAND( dump_session, "<steam user> Dumps information about a single user's session" )
{
	if ( args.ArgC() != 2 )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Usage: dump_session <username>|<steamid>|<accountid>\n" );
		return;
	}

	const char *pchInput = args[ 1 ];
	CSteamID steamID = GGCGameBase()->YieldingGuessSteamIDFromInput( pchInput );
	if( !steamID.IsValid() )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Unable to find user %s\n", pchInput );
		return;
	}

	CGCUserSession *pSession = GGCGameBase()->FindUserSession( steamID );
	if( !pSession )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Unable to get session for user %s (%s). They do not appear to be online.\n", pchInput, steamID.Render() );
		return;
	}

	pSession->Dump();
}


GC_CON_COMMAND( dump_licenses, "<steam user> Dumps licenses on a single user's account" )
{
	if ( args.ArgC() != 2 )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Usage: dump_licenses <username>|<steamid>|<accountid>\n" );
		return;
	}

	const char *pchInput = args[ 1 ];
	CSteamID steamID = GGCGameBase()->YieldingGuessSteamIDFromInput( pchInput );
	if( !steamID.IsValid() )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Unable to find user %s\n", pchInput );
		return;
	}

	CUtlVector<PackageLicense_t> vecLicenses;
	if( !GGCBase()->BYieldingGetAccountLicenses( steamID, vecLicenses ) )
	{
		EmitError( SPEW_CONSOLE, "Unable to read account licenses for %s\n", steamID.Render() );
		return;
	}

	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_NEVER, "%d licenses:\n", vecLicenses.Count() );
	FOR_EACH_VEC( vecLicenses, nLicense )
	{
		const PackageLicense_t & lic = vecLicenses[ nLicense ];
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_NEVER, "\t%d created on %s\n", lic.m_unPackageID, CRTime::RTime32ToString( lic.m_rtimeCreated ) );
	}
}


GC_CON_COMMAND( dump_details, "<steam user> Dumps information about a single user's account" )
{
	if ( args.ArgC() != 2 )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Usage: dump_details <username>|<steamid>|<accountid>\n" );
		return;
	}

	const char *pchInput = args[ 1 ];
	CSteamID steamID = GGCGameBase()->YieldingGuessSteamIDFromInput( pchInput );
	if( !steamID.IsValid() )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Unable to find user %s\n", pchInput );
		return;
	}

	CAccountDetails *pDetails = GGCBase()->YieldingGetAccountDetails( steamID );
	if( !pDetails  )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Unable to get account details for user %s (%s).\n", pchInput, steamID.Render() );
		return;
	}

	CFmtStrMax sOutput( "Acct: %s; Persona: %s; Flags: ", pDetails->GetAccountName(), pDetails->GetPersonaName() );
	if( pDetails->BIsVacBanned() )
		sOutput.Append( "VACBANNED" );
	if( pDetails->BIsCyberCafe() )
		sOutput.Append( "  CYBERCAFE" );
	if( pDetails->BIsSchoolAccount() )
		sOutput.Append( "  SCHOOLACCOUNT" );
	if( !pDetails->BHasPublicProfile() )
		sOutput.Append( "  PRIVATEPROFILE" );
	if( !pDetails->BHasPublicInventory() )
		sOutput.Append( "  PRIVATEINVENTORY" );
	if( !pDetails->BIsSubscribed() )
		sOutput.Append( "  NOTSUBSCRIBED" );
	if( pDetails->BIsFreeTrialAccount() )
		sOutput.Append( "  FREETRIALACCOUNT" );
	if( pDetails->BIsLowViolence() )
		sOutput.Append( "  LOWVIOLENCE" );
	sOutput.Append( "\n" );

	if( pDetails->BIsFreeTrialAccount() )
		sOutput.Append( "Free Account\n" );

	sOutput.AppendFormat( "Package: %d\n", pDetails->GetPackage() );

	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, sOutput );
}

#ifdef DEBUG
GC_CON_COMMAND( test_addfreelicense, "<steam user> <package ID> Dumps information about a single user's account" )
{
	if ( args.ArgC() != 3 )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Usage: dump_details <username>|<steamid>|<accountid> <package ID>\n" );
		return;
	}

	const char *pchInput = args[ 1 ];
	CSteamID steamID = GGCGameBase()->YieldingGuessSteamIDFromInput( pchInput );
	if( !steamID.IsValid() )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Unable to find user %s\n", pchInput );
		return;
	}

	uint32 unPackageID = Q_atoi( args[2] );
	if( GGCGameBase()->BYieldingAddFreeLicense( steamID, unPackageID ) )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Added package %d to %s\n", unPackageID, steamID.Render() );
	}
	else
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "FAILED adding package %d to %s\n", unPackageID, steamID.Render() );
	}
}
#endif

class PureCallBase
{
public:
	virtual void PureFunction() = 0;

	PureCallBase()
	{
		NonPureFunction();
	}

	void NonPureFunction()
	{
		PureFunction();
	}
};

class PureCallDerived : public PureCallBase
{
public:
	void PureFunction() OVERRIDE
	{
	}
};

GC_CON_COMMAND( crash_purecall, "Crashes the GC with a pure call violation" )
{
	if ( args.ArgC() != 2 )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_NEVER, "Usage: crash_purecall <universe>\n" );
		return;
	}

	const char *pchInput = args[ 1 ];
	if( 0 != Q_stricmp( pchInput, PchNameFromEUniverse( GGCHost()->GetUniverse() ) ) )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_NEVER, "Universe param %s did not match actual universe %s\n", pchInput, PchNameFromEUniverse( GGCHost()->GetUniverse() ) );
		return;
	}

	PureCallDerived derived;
}


GC_CON_COMMAND( crash_invalidparam, "Crashes the GC with an invalid param" )
{
	if ( args.ArgC() != 2 )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_NEVER, "Usage: crash_invalidparam <universe>\n" );
		return;
	}

	const char *pchInput = args[ 1 ];
	if( 0 != Q_stricmp( pchInput, PchNameFromEUniverse( GGCHost()->GetUniverse() ) ) )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_NEVER, "Universe param %s did not match actual universe %s\n", pchInput, PchNameFromEUniverse( GGCHost()->GetUniverse() ) );
		return;
	}

	printf( NULL );
}


GC_CON_COMMAND( dump_cache, "<steam user> Dumps information about a single user's cache" )
{
	if ( args.ArgC() != 2 )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Usage: dump_cache <username>|<steamid>|<accountid>\n" );
		return;
	}

	const char *pchInput = args[ 1 ];
	CSteamID steamID = GGCGameBase()->YieldingGuessSteamIDFromInput( pchInput );
	if( !steamID.IsValid() )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Unable to find user %s\n", pchInput );
		return;
	}

	CGCSharedObjectCache *pCache = GGCGameBase()->YieldingGetLockedSOCache( steamID );
	if( !pCache )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Unable to get a locked cache for user %s (%s\n", pchInput, steamID.Render() );
		return;
	}

	pCache->Dump();
}


GC_CON_COMMAND( dump_lock, "<steamid> Dumps information on a specifc lock" )
{
	if ( !BCheckArgs( 1, args, dump_lock_command ) )
		return;

	CSteamID steamIDLock;
	steamIDLock.SetFromString( args.ArgS(), GGCHost()->GetUniverse() );
	const CLock *pLock = GGCBase()->FindLock( steamIDLock ); 

	if ( !pLock )
	{
		EmitError( SPEW_CONSOLE, "No lock found for steamID %s\n", steamIDLock.Render() );
		return;
	}

	pLock->Dump();
}


GC_CON_COMMAND( dump_locks, "Dumps information about all gc locks" )
{
	int nMax = 10;
	if ( args.ArgC() > 1 ) 
	{
		nMax = V_atoi( args[1] );
	}
	GGCGameBase()->DumpLocks( false, nMax );
}


GC_CON_COMMAND( dump_jobs, "Dumps summary information about GC jobs" )
{
	GGCGameBase()->GetJobMgr().ListJobs( SPEW_ALWAYS );
}


GC_CON_COMMAND( dump_jobs_full, "Dumps information about all GC jobs" )
{
	int nMax = 10;
	if ( args.ArgC() > 1 ) 
	{
		nMax = V_atoi( args[1] );
	}

	GGCGameBase()->DumpJobs( nMax );
}

GC_CON_COMMAND( verify_so_cache_lru, "Verifies the integrity of the SO cache LRU" )
{
	GGCGameBase()->VerifySOCacheLRU();
}

GC_CON_COMMAND( status, "Dumps the high level status of the GC" )
{
	GGCGameBase()->Dump();
}

GC_CON_COMMAND( vprof_on, "Turns on VProf profiling" )
{
	GGCGameBase()->SetProfilingEnabled( true );
}

GC_CON_COMMAND( vprof_off, "Turns off VProf profiling" )
{
	GGCGameBase()->SetProfilingEnabled( false );
}

GC_CON_COMMAND( vprof_dump, "Dumps the result of the latest profile" )
{
#ifdef VPROF_ENABLED
	if ( NULL != args.FindArg( "tree" ) )
	{
		g_VProfCurrentProfile.OutputReport( VPRT_HIERARCHY );
	}
	else
	{
		g_VProfCurrentProfile.OutputReport( VPRT_SUMMARY | VPRT_LIST_BY_TIME_LESS_CHILDREN );
	}
#endif
}

GC_CON_COMMAND( vprof_spew_imbalances, "Gets/Sets whether to spew about vprof imbalances" )
{
	if ( args.ArgC() > 1 ) 
	{
		bool bOn = V_atoi( args[1] ) > 0 ? true : false;
		GGCGameBase()->SetDumpVprofImbalances( bOn );
	}

	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\"vprof_spew_imbalances\" \"%d\"\n", (int)GGCGameBase()->GetVprofImbalances() );
}


GC_CON_COMMAND( msg_profile_on, "Turns on message profiling" )
{
	g_theMessageList.EnableProfiling( true );
}

GC_CON_COMMAND( msg_profile_off, "Turns off message profiling" )
{
	g_theMessageList.EnableProfiling( false );
}

GC_CON_COMMAND( msg_profile_dump, "[all] [frequency|bytes (default)] Dumps the result of the latest message profile" )
{
	bool bShowAll = false;
	bool bSortFrequency = false;

	for ( int i = 1; i < args.ArgC(); i++ )
	{
		if ( !Q_stricmp( "all", args[i] ) )
			bShowAll = true;
		else if ( !Q_stricmp( "frequency", args[i] ) )
			bSortFrequency = true;
		else if ( !Q_stricmp( "bytes", args[i] ) )
			bSortFrequency = false;
	}

	g_theMessageList.PrintStats( bShowAll, bSortFrequency, true );
}

GC_CON_COMMAND( mem, "Renders our current memory usage" )
{
	// SBH will only dump to disk. So do that, read the file, and reformat the data
	Assert( g_pMemAlloc );
	if ( g_pMemAlloc )
	{
		CFmtStr strPath( "%s\\sbhstats", GGCGameBase()->GetPath() );
		Q_FixSlashes( strPath.Access() );
		V_FixDoubleSlashes( strPath.Access() );
		g_pMemAlloc->DumpStatsFileBase( strPath );
		FileHandle_t pFile = g_pFullFileSystem->Open( "sbhstats.txt", "r", "CONFIG" );
		while ( g_pFullFileSystem->IsOk( pFile ) && !g_pFullFileSystem->EndOfFile( pFile ) )
		{
			char pchLine[256];
			g_pFullFileSystem->ReadLine( pchLine, sizeof( pchLine ), pFile );
			
			uint32 unPool, unSize, unAllocated, unFree, unCommitted, unCommittedBytes;
			if ( 6 == sscanf( pchLine, "Pool %u : Size: %u Allocated: %u Free: %u Committed: %u CommittedSize: %u", 
				&unPool,
				&unSize,
				&unAllocated,
				&unFree,
				&unCommitted,
				&unCommittedBytes ) )
			{
				EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Pool %4u: allocated:%8u free:%7u committed:%8u (size:%8s)\n",
					unSize, unAllocated, unFree, unCommitted, Q_pretifymem( unCommittedBytes, 0, true ) );
			}
			else
			{
				EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "%s", pchLine );
			}
		}
		g_pFullFileSystem->Close( pFile );
		g_pFullFileSystem->RemoveFile( "sbhstats.txt", "CONFIG" );
		
	}

	// Network pools
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\n" );
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Msg/TCP/UDP memory pool: \n" );
	g_MemPoolMsg.PrintStats();

	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\n" );
	g_ProtoBufMsgMemoryPoolMgr.DumpPoolInfo();

	// Class memory pools
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\n" );
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Class memory pools:\n" );
	for( CDumpMemFnReg *pCur = CDumpMemFnReg::sm_Head; pCur != NULL; pCur = pCur->m_pNext )
	{
		pCur->m_fn();
	}
}

class CGCGameBaseJunkJob : public CGCGameBaseJob
{
public:
	CGCGameBaseJunkJob( const CSteamID & steamID )
		: CGCGameBaseJob( GGCGameBase() ), m_steamID( steamID )
	{

	}

	virtual bool BYieldingRunGCJob()
	{
		m_pGCGameBase->BYieldingLockSteamID( m_steamID );
		BYieldingWaitTime( 3 * k_nMillion );
		return true;
	}

private:
	CSteamID m_steamID;
};

GC_CON_COMMAND( junkjobs, "Creates a bunch of garbage jobs that lock the specified steam ID" )
{
	if( GGCHost()->GetUniverse() != k_EUniverseDev )
	{
		EmitError( SPEW_CONSOLE, "junkjobs only runs on Dev universes. We don't want endless jobs in other placesn\n");
		return;
	}
	if ( !BCheckArgs( 1, args, junkjobs_command ) )
		return;

	int nAccountID = V_atoi( args[1] );
	if ( 0 == nAccountID )
	{
		EmitError( SPEW_CONSOLE, "Invalid AccountID %s\n", args[1] );
		return;
	}

	CSteamID ownerID( nAccountID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	for( int i=0; i<5; i++ )
	{
		CJob *pJob = new CGCGameBaseJunkJob( ownerID );
		pJob->StartJob( NULL );
	}
}

GC_CON_COMMAND( send_test_alert, "Sends two test alerts to Steam, one critical and one non-critical" )
{
	GGCBase()->PostAlert( k_EAlertTypeInfo, true, "Test critical alert - no action");
	GGCBase()->PostAlert( k_EAlertTypeInfo, false, "Test alert - no action");
}

GC_CON_COMMAND( send_test_assert, "Generates an assert in the GC, to test minidump creation" )
{
	EmitAssertError( SPEW_GC, "Received send_test_assert console command\n" );
}

const char *k_pchSystemMessageHelpText = "<message> Sends the message to everyone currently playing TF. Use #Token to send a localized message.";
GC_CON_COMMAND( system_message, k_pchSystemMessageHelpText )
{
	if ( args.ArgC() != 2 )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Usage: system_message %s\n", k_pchSystemMessageHelpText );
		return;
	}

	GGCGameBase()->SendSystemMessage( args[1] );
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Message sent to %d players\n", GGCGameBase()->GetUserSessionCount() );
}

GC_CON_COMMAND( gc_send_error, "Sends an error message to someone" )
{
	if ( args.ArgC() != 3 )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Usage: send_error <32bit accountid> <error>\n" );
		return;
	}
	//args[0];
	uint32 unAccountID = atoi( args[1] );
	CSteamID steamID( unAccountID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "SteamID: %s\n", steamID.Render() );
	if ( !steamID.IsValid() )
		return;

	CProtoBufMsg<CMsgGCError> msg( k_EMsgGCError );
	msg.Body().set_error_text( args[2] );
	GGCGameBase()->BSendGCMsgToClient( steamID, msg );
}

GC_CON_COMMAND( job_assert, "<jobID> Generates an assert (minidump) in the specified job" )
{

	// Check usage, parse the job ID
	if ( args.ArgC() != 2 )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Usage: job_assert <jobID>\n" );
		return;
	}

	JobID_t jobID = Q_atoui64( args[1] );
	if ( jobID == 0 )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "job_assert: Invalid job ID '%s'\n", args[1] );
		return;
	}

	// Generate an assertion message
	char cchMsg[256];
	Q_snprintf( cchMsg, sizeof(cchMsg), "Assert requested from app %d GC console", GGCBase()->GetAppID() );

	// Locate the job by ID
	CJobMgr &mgr = GGCBase()->GetJobMgr();
	CJob *pJob = mgr.GetPJob( jobID );
	if ( pJob == NULL )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "job_assert: No such job %s\n", args[1] );
		return;
	}

	// Ask the job to assert itself.
	pJob->GenerateAssert( cchMsg );
}


GC_CON_COMMAND( load_caches, "<cachecount> Scans the GameAccount tables and loads a bunch of caches" )
{

	// Check usage, parse the job ID
	if ( args.ArgC() != 2 )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Usage: load_caches <cachecount>\n" );
		return;
	}

	uint32 cCaches = Q_atoi( args[ 1 ] );
	if( cCaches > 100000 )
	{
		EmitError( SPEW_CONSOLE, "Please limit your cache loading to 100k.\n" );
		return;
	}

	CSQLAccess sqlAccess;
	if( !sqlAccess.BYieldingExecute( "loading caches", CFmtStr( "SELECT TOP %d AccountID FROM GameAccount", cCaches ) ) )
	{
		EmitError( SPEW_CONSOLE, "Query to load account IDs failed.\n" );
		return;
	}

	FOR_EACH_SQL_RESULT( sqlAccess, 0, record )
	{
		uint32 unAccountID;
		record.BGetUint32Value( 0, &unAccountID );

		CSteamID steamId( unAccountID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
		GGCBase()->YieldingFindOrLoadSOCache( steamId );
	}
}

GC_CON_COMMAND( test_lock_alot, "Tests lock performance" )
{
	if( GGCHost()->GetUniverse() != k_EUniverseDev )
	{
		EmitError( SPEW_CONSOLE, "test_lock_alot only runs on Dev universes. We don't want endless jobs in other places\n");
		return;
	}

	int nMax = 2000000;
	if ( args.ArgC() > 1 ) 
	{
		nMax = V_atoi( args[1] );
	}

	CFastTimer timer;

	timer.Start();
	for ( int i = 0; i < nMax; i++ )
	{
		CSteamID steamID( i, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
		GGCGameBase()->BYieldingLockSteamID( steamID );
		GGCGameBase()->UnlockSteamID( steamID );

		if ( 0 == i % 200000 )
			GJobCur().BYieldIfNeeded();
	}
	timer.End();
	EmitInfo( SPEW_GC, 1, 1, "Total:    %.3fms\n", timer.GetDuration().GetMillisecondsF() );
}
