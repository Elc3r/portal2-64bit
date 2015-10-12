//====== Copyright ©, Valve Corporation, All rights reserved. =================
//
// Purpose: Provides quick accessors to the Steam stats and achievements schema
//
//=============================================================================

#include "cbase.h"
#include "stats_schema.h"
#include "gcgamebase.h"
#include "convar.h"
#include "tier1/kvpacker.h"
using namespace GCSDK;


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

void RecursiveDumpKV( KeyValues *pKV, int level /* = 0 */ )
{
	CFmtStr sTabs;
	for( int i=0; i<level; i++ )
	{
		sTabs.Append( "\t" );
	}

	if ( pKV->GetDataType() == KeyValues::TYPE_NONE )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "%s\"%s\"\n", sTabs.Access(), pKV->GetName() );
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "%s{\n", sTabs.Access() );

		FOR_EACH_SUBKEY( pKV, pKVSub )
		{
			RecursiveDumpKV( pKVSub, level + 1 );
		}

		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "%s}\n", sTabs.Access() );
	}
	else
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "%s\"%s\"\t\t\"%s\"\n", sTabs.Access(), pKV->GetName(), pKV->GetString() );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CGCStatsSchema::CGCStatsSchema() 
: 	m_mapAchievementNames( DefLessFunc( uint32 ) ),
	m_mapAchievements( DefLessFunc( UtlSymId_t ) ),
	m_mapStats( DefLessFunc( UtlSymId_t ) ),
	m_unAppID( 0 ),
	m_symTableStrings( 0, 32, true )
{
}


//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CGCStatsSchema::~CGCStatsSchema()
{
	Clear();
}


//-----------------------------------------------------------------------------
// Purpose: Clears out all data held by the class
//-----------------------------------------------------------------------------
void CGCStatsSchema::Clear()
{
	m_vecAchievementStatIDs.RemoveAll();
	m_getAchievementMsg.Clear();
	if( m_unAppID )
	{
		m_getAchievementMsg.set_game_id( CGameID( m_unAppID ).ToUint64() );
	}
	m_mapAchievementNames.RemoveAll();
	m_mapAchievements.RemoveAll();
	m_mapStats.RemoveAll();

	// Don't empty the symbol table. Those strings almost never change
}


//-----------------------------------------------------------------------------
// Purpose: Convenience function to make the key to the achievement names map
//	out of a statID and bitID
//-----------------------------------------------------------------------------
uint32 CGCStatsSchema::MakeKey( uint32 unStatID, uint32 unBitID )
{
	return ( unStatID << 16 ) + ( unBitID & 0xFFFF );
}


//-----------------------------------------------------------------------------
// Purpose: Convenience function to turn a key to a statID and bitID
//-----------------------------------------------------------------------------
void CGCStatsSchema::SplitKey( uint32 unKey, uint16 *pusStatID, uint16 *pusBitID )
{
	*pusStatID = (uint16) (unKey>>16);
	*pusBitID = (uint16) (0xFFFF & unKey);
}


//-----------------------------------------------------------------------------
// Purpose: Initializes from a schema KV obtained from Steam
// Inputs:	pKVSchema - The stats schema to use
//-----------------------------------------------------------------------------
bool CGCStatsSchema::BYieldingInit( AppId_t unAppID )
{
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Loading stats schema for %d\n", unAppID );
	CGCMsg< GCSDK::MsgGCEmpty_t > msgGetSchema( k_EGCMsgGetUserGameStatsSchema );
	if( unAppID )
	{
		msgGetSchema.AddUintData( unAppID );
		m_unAppID = unAppID;
		m_getAchievementMsg.set_game_id( CGameID( unAppID ).ToUint64() );
	}
	CGCMsg< MsgGetUserGameStatsSchemaResponse_t > msgGetSchemaReply;
	
	CGCJob *pJobCur = dynamic_cast<CGCJob*>( &GJobCur() );
	if ( !pJobCur || !pJobCur->BYldSendMessageAndGetReply( CSteamID(), msgGetSchema, 20, &msgGetSchemaReply, k_EGCMsgGetUserGameStatsSchemaResponse ) ||
		!msgGetSchemaReply.Body().m_bSuccess )
	{
		EmitWarning( SPEW_GC, SPEW_ALWAYS, "Did not receive stats schema reply for %d\n", m_unAppID );
		return false;
	}

	KeyValuesAD kvSchema( "schema" );
	CUtlBuffer bufBinData( msgGetSchemaReply.PubVarData(), msgGetSchemaReply.CubVarData(), CUtlBuffer::READ_ONLY );
	KVPacker packer;
	packer.ReadAsBinary( kvSchema, bufBinData );

	return BInitFromKV( kvSchema );
}

static void GCDumpKV( KeyValues *pkv )
{
	CUtlBuffer buf;
	pkv->RecursiveSaveToFile( buf, 0 );
	buf.PutChar( '\0' );
	EmitInfo( SPEW_GC, 1, 1, "%s", reinterpret_cast< char* >( buf.Base() ) );
}

//-----------------------------------------------------------------------------
// Purpose: Initializes from a schema KV obtained from Steam
// Inputs:	pKVSchema - The stats schema to use
//-----------------------------------------------------------------------------
bool CGCStatsSchema::BInitFromKV( KeyValues *pKVSchema )
{
	Clear();

	KeyValues *pKVStats = pKVSchema->FindKey( "stats" );
	if ( !pKVStats )
	{
		EmitError( SPEW_GC, "Malformed stats schema, no stats node found\n" );
		return false;
	}
	
	//EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "BInitFromKV for %d\n", m_unAppID );
	//RecursiveDumpKV( pKVStats );

	FOR_EACH_TRUE_SUBKEY( pKVStats, pKVStat )
	{
		uint16 usStatID = (uint16)Q_atoi( pKVStat->GetName() );
		//EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "\tReading stat %d\n", usStatID  );

		// ACHIEVEMENTS and 4 both mean that this is an achievement stat
		const char *pchType = pKVStat->GetString( "type" );
		if ( Q_strcmp( pchType, "ACHIEVEMENTS" ) == 0 || Q_strcmp( pchType, "4" ) == 0)
		{
			//EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "\t\twhich is an achievement stat\n" );
			m_vecAchievementStatIDs.AddToTail( usStatID );
			m_getAchievementMsg.add_stats( usStatID );

			KeyValues *pKVBits = pKVStat->FindKey( "bits" );
			if ( !pKVBits )
			{
				EmitError( SPEW_GC, "Malformed stats schema, no bits node found on stat %hu\n", usStatID );
				continue;
			}

			FOR_EACH_TRUE_SUBKEY( pKVBits, pKVBit )
			{
				uint32 nBit = (uint16)Q_atoi( pKVBit->GetName() );
				const char *pchName = pKVBit->GetString( "name" );
				uint32 unKey = MakeKey( usStatID, nBit );

				CUtlSymbol sym = m_symTableStrings.AddString( pchName );
				m_mapAchievementNames.Insert( unKey, sym );
				m_mapAchievements.Insert( sym, unKey );
				//EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Parsed achievement %d.%s\n", m_unAppID, pchName );
			}
		}
		else
		{
			m_mapStats.Insert( m_symTableStrings.AddString( pKVStat->GetString("name") ), usStatID );
		}
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Provides access to a vector of all the achievement statIDs
//			in the stats and achievements schema
//-----------------------------------------------------------------------------
const CUtlVector<uint16> &CGCStatsSchema::GetAchievementStatIDs() const
{
	return m_vecAchievementStatIDs;
}


//-----------------------------------------------------------------------------
// Purpose: Gets the achievement name for a given statID and bit
// Input:	usStatID - StatID of the achievement
//			nBitID - bit (in range of 0-31) of the achievement
// Output:	The name of the achievement, or NULL if it is not found
//-----------------------------------------------------------------------------
const char *CGCStatsSchema::PchAchievementName( uint16 usStatID, uint32 nBitID ) const
{
	Assert( nBitID < 32 );
	if ( nBitID >= 32 )
		return NULL;

	int nIndex = m_mapAchievementNames.Find( MakeKey( usStatID, nBitID ) );

	if ( !m_mapAchievementNames.IsValidIndex( nIndex ) )
		return NULL;

	return m_symTableStrings.String( m_mapAchievementNames[nIndex] );
}


//-----------------------------------------------------------------------------
// Purpose: Finds a stat ID for the specified stat name
//-----------------------------------------------------------------------------
int32 CGCStatsSchema::GetStatByName( const char *pszName ) const
{
	int nIndex = m_mapStats.Find( m_symTableStrings.Find( pszName ) );

	if ( !m_mapStats.IsValidIndex( nIndex ) )
		return -1;

	return m_mapStats[nIndex];
}


//-----------------------------------------------------------------------------
// Purpose: Returns stat and bit ID for an achievement name
//-----------------------------------------------------------------------------
bool CGCStatsSchema::BGetAchievementBit( const char *pchName, uint16 *pusStatID, uint16 *pusBitID ) const
{
	int nIndex = m_mapAchievements.Find( m_symTableStrings.Find( pchName ) );
	if( m_mapAchievements.IsValidIndex( nIndex ) )
	{
		SplitKey( m_mapAchievements[nIndex], pusStatID, pusBitID );
		return true;
	}
	else
	{
		return false;
	}
}


//-----------------------------------------------------------------------------
// Purpose: Prints the state of this object to the console
//-----------------------------------------------------------------------------
void CGCStatsSchema::Dump( ) const
{
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "CGCStatsSchema Contents:\n" );
	CFmtStr strIDs( "Achievement StatIDs: " );
	FOR_EACH_VEC( m_vecAchievementStatIDs, i )
	{
		if ( i > 0 )
		{
			strIDs.Append( ", " );
		}
		strIDs.AppendFormat( "%hu", m_vecAchievementStatIDs[i] );
	}

	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\t%s\n", strIDs.Access() );

	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\tAchievement Names:\n", strIDs.Access() );
	FOR_EACH_MAP( m_mapAchievementNames, i )
	{
		uint32 unStatID = m_mapAchievementNames.Key( i ) >> 16;
		uint32 unBitID = m_mapAchievementNames.Key( i ) & 0xFFFF;
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\t\t%u/%u: %s\n", unStatID, unBitID, m_mapAchievementNames[i] );
	}
}

GC_CON_COMMAND( gc_dump_stats_schema, "Dumps the gc's internal stats schema" )
{
	AppId_t unAppID = GGCGameBase()->GetAppID();
	if( args.ArgC() == 2 )
	{
		unAppID = Q_atoi( args[ 1 ] );
	}

	const CGCStatsSchema *pSchema = GGCGameBase()->GetStatsSchema( unAppID );
	if( pSchema )
		pSchema->Dump();
	else
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Stats schema for %d is not loaded\n", unAppID );
}
