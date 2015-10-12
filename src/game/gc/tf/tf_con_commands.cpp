//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: TF specific GC console commands.
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "tf_gc.h"

using namespace GCSDK;

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

struct communityitem_awards_t
{
	const char *pszStatName;
	const char *pszDefaultDefName;
	int		   iStatIndex;
};
communityitem_awards_t g_CommunityItemAwards[] =
{
	{
		"Scout.accum.iPlayTime",
			"Upgradeable TF_WEAPON_SCATTERGUN",
			-1,
	},
	{
		"Sniper.accum.iPlayTime",
			"Upgradeable TF_WEAPON_SNIPERRIFLE",
			-1,
		},
		{
			"Soldier.accum.iPlayTime",
				"Upgradeable TF_WEAPON_ROCKETLAUNCHER",
				-1,
		},
		{
			"Demoman.accum.iPlayTime",
				"Upgradeable TF_WEAPON_PIPEBOMBLAUNCHER",
				-1,
			},
			{
				"Heavy.accum.iPlayTime",
					"Upgradeable TF_WEAPON_MINIGUN",
					-1,
			},
			{
				"Medic.accum.iPlayTime",
					"Upgradeable TF_WEAPON_MEDIGUN",
					-1,
				},
				{
					"Pyro.accum.iPlayTime",
						"Upgradeable TF_WEAPON_FLAMETHROWER",
						-1,
				},
				{
					"Engineer.accum.iPlayTime",
						"Upgradeable TF_WEAPON_WRENCH",
						-1,
					},
					{
						"Spy.accum.iPlayTime",
							"Upgradeable TF_WEAPON_KNIFE",
							-1,
					},
};


GC_CON_COMMAND( gc_award_communityitem, "<accountID>\n\t - Gives the specific account a community item. Will award a community version of the primary weapon of their most-played TF class." )
{
	if ( !BCheckArgs( 1, args, gc_award_communityitem_command ) )
		return;

	CSteamID playerID = GGCGameBase()->YieldingGuessSteamIDFromInput( args[1] );
	if( !playerID.IsValid() )
	{
		EmitError( SPEW_CONSOLE, "Invalid AccountID %s\n", args[1] );
		return;
	}

	if ( playerID.GetEUniverse() != GGCHost()->GetUniverse() )
	{
		EmitError( SPEW_GC, "Wrong universe for Steam ID.\n" );
		return;
	}
	CGCSharedObjectCache *pSOCache = GGCTF()->YieldingFindOrLoadSOCache( playerID );
	if( !pSOCache )
	{
		EmitError( SPEW_GC, "Could not load inventory for %s.\n", playerID.Render() );
		return;
	}

	// Find the indices of the two attributes we'll need, if we haven't found them previously
	static int iCommunityDescIndex = -1;
	static int iCommunitySparkleIndex = -1;
	if ( iCommunityDescIndex == -1 )
	{
		const char *pszAttribName = "community description";
		const CEconItemAttributeDefinition *pCommunityDescAttrib = GEconManager()->GetItemSchema()->GetAttributeDefinitionByName( pszAttribName );
		if ( !pCommunityDescAttrib )
		{
			EmitError( SPEW_GC, "Failed to find the '%s' attribute.\n", pszAttribName );
			return;
		}

		iCommunityDescIndex = pCommunityDescAttrib->GetDefinitionIndex();
	}
	if ( iCommunitySparkleIndex == -1 )
	{
		const char *pszAttribName = "attach particle effect";
		const CEconItemAttributeDefinition *pCommunitySparkleAttrib = GEconManager()->GetItemSchema()->GetAttributeDefinitionByName( pszAttribName );
		if ( !pCommunitySparkleAttrib )
		{
			EmitError( SPEW_GC, "Failed to find the '%s' attribute.\n", pszAttribName );
			return;
		}

		iCommunitySparkleIndex = pCommunitySparkleAttrib->GetDefinitionIndex();
	}

	// Now that we've got the account, we need to find out what their most-played TF2 class is.
	// Request the appropriate stats from the stat database.
	CUtlVector<uint16> vecStatIDs;

	const CGCStatsSchema *pStatsSchema = GGCTF()->GetStatsSchema( GGCTF()->GetAppID() );
	if( !pStatsSchema )
	{
		EmitError( SPEW_GC, "Stats schema for %s is not loaded. That's bad.\n", GGCTF()->GetAppID());
		return;
	}

	for ( int i = 0; i < ARRAYSIZE(g_CommunityItemAwards); i++ )
	{
		// If we haven't got the stat index yet, get it from the schema and cache it.
		if ( g_CommunityItemAwards[i].iStatIndex == -1 )
		{
			g_CommunityItemAwards[i].iStatIndex = pStatsSchema->GetStatByName( g_CommunityItemAwards[i].pszStatName );
			if ( g_CommunityItemAwards[i].iStatIndex == -1 )
			{
				EmitError( SPEW_GC, "CommunityItemAwards array has an invalid stat in it: %s\n", g_CommunityItemAwards[i].pszStatName );
				continue;
			}
		}

		vecStatIDs.AddToTail( g_CommunityItemAwards[i].iStatIndex );
	}

	CGCMsg<MsgGetUserStats_t> msg( k_EGCMsgGetUserStats );
	msg.ExpectingReply( GJobCur().GetJobID() );
	msg.Body().m_ulSteamID = playerID.ConvertToUint64();
	msg.Body().m_cStatIDs = vecStatIDs.Count();
	msg.AddVariableLenData( vecStatIDs.Base(), sizeof(uint16) * vecStatIDs.Count() );

	CGCMsg<MsgGetUserStatsResponse_t> msgReply;
	if ( !( (CGCJob&)GJobCur() ).BYldSendMessageAndGetReply( CSteamID(), msg, 30, &msgReply, k_EGCMsgGetUserStatsResponse ) ||
		!msgReply.Body().m_bSuccess )
		RETURN_WITH_ERROR( NULL, "Failed requesting stats data.", k_EResultFail );

	int32 iHighestValue = 0;
	int iHighestIndex = -1;

	// Now go through the returned player's stats, and find the highest one.
	for ( int i = 0; i < msgReply.Body().m_cStats; i++ )
	{
		int16 u16StatID;
		int32 u32Data;
		bool bRet = msgReply.BReadInt16Data( &u16StatID );
		bRet &= msgReply.BReadIntData( &u32Data );

		if ( !bRet )
			RETURN_WITH_ERROR( NULL, "Got corrupt stats data from steam", k_EResultFail );

		if ( u32Data >= iHighestValue )
		{
			iHighestIndex = u16StatID;
			iHighestValue = u32Data;
		}
	}

	for ( int i = 0; i < ARRAYSIZE(g_CommunityItemAwards); i++ )
	{
		if ( g_CommunityItemAwards[i].iStatIndex == iHighestIndex )
		{
			// Generate the item, and attach the community attributes to it.
			CItemSelectionCriteria criteria;
			criteria.BAddCondition( "name", k_EOperator_String_EQ, g_CommunityItemAwards[i].pszDefaultDefName, true );
			criteria.SetIgnoreEnabledFlag( true );

			CEconItem *pItem = GEconManager()->GetItemFactory().CreateRandomItem( pSOCache, criteria );
			if ( pItem )
			{
				// Change it to the Community quality
				pItem->SetQuality( AE_COMMUNITY );

				// All community items are level 50
				pItem->SetItemLevel( 50 );

				// Add the Community Description attribute
				pItem->AddOrSetCustomAttribute( iCommunityDescIndex, 0 );
				pItem->AddOrSetCustomAttribute( iCommunitySparkleIndex, 4 );		// Community sparkle particle effect index

				// record that this item came from the support tool
				pItem->SetInventoryToken( GetUnacknowledgedPositionFor( UNACK_ITEM_SUPPORT ) );
				pItem->SetOrigin( kEconItemOrigin_SupportGranted );

				// add it to the DB
				if( !YieldingAddItemToDatabase( pItem, playerID, k_EItemActionManualCreate, 0 ) )
				{
					delete pItem;
					EmitError( SPEW_GC, "Could not add community item '%s' to the database.\n", g_CommunityItemAwards[i].pszDefaultDefName );
				}
				else
				{
					ADDOBJECT( pSOCache, pItem );

					EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_NEVER, " -> Created community item: '%s'.\n", g_CommunityItemAwards[i].pszDefaultDefName );
				}
			}
			else
			{
				EmitError( SPEW_GC, "Failed to generate community item: %s\n", g_CommunityItemAwards[i].pszDefaultDefName );
			}

			break;
		}
	}
}
