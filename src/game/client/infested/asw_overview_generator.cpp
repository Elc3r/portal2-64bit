#include "cbase.h"
#include "vgui/ISurface.h"
#include "asw_overview_generator.h"
#include "c_asw_render_targets.h"
#include "missionchooser/iasw_mission_chooser.h"
#include "missionchooser/iasw_random_missions.h"
#include "bitmap/TGALoader.h"
#include <vgui_controls/Controls.h>
#include "asw_hud_minimap.h"
#include "asw_hud_objective.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

ConVar asw_overview_generator_debug( "asw_overview_generator_debug", "0", FCVAR_CHEAT, "Prints debugging info about overview generation" );

#define ASW_ERROR_TGA	"tilegen/roomtemplates/unknownfloorplan.tga"

struct LoadedTGA_t
{
	// for in-game
	char szTGAName[MAX_PATH];
	int m_iWidth;
	int m_iHeight;
	int m_iTextureID;
};

CUtlVector<LoadedTGA_t*> g_LoadedTGAs;

bool LoadTGAOrError( char const *szTGAName, char const *errorTGA, CUtlMemory< byte >& tga, int& w, int& h )
{
	static char szPathToTGA[MAX_PATH];
	Q_snprintf( szPathToTGA, sizeof(szPathToTGA), "//MOD/%s", szTGAName );

	if ( TGALoader::LoadRGBA8888( szPathToTGA, tga, w, h ) )
	{
		return true;
	}

	if ( TGALoader::LoadRGBA8888( errorTGA, tga, w, h ) )
	{
		return true;
	}

	return false;
}

LoadedTGA_t* CASW_Overview_Generator::GetTGA( const char *szTGAName )
{
	// see if this tga is already loaded
	int iLoadedTextures = g_LoadedTGAs.Count();
	for ( int i=0;i<iLoadedTextures;i++ )
	{
		if ( !Q_stricmp( g_LoadedTGAs[i]->szTGAName, szTGAName ) )
		{
			return g_LoadedTGAs[i];
		}
	}

	int iTextureID = vgui::surface()->CreateNewTextureID( true );
	int iImageWidth = 0, iImageHeight = 0;

	// load the file
	CUtlMemory<unsigned char> tga;
	if ( LoadTGAOrError( szTGAName, ASW_ERROR_TGA, tga, iImageWidth, iImageHeight ) )
	{
		// set the textureID
		vgui::surface()->DrawSetTextureRGBA( iTextureID, tga.Base(), iImageWidth, iImageHeight );

		LoadedTGA_t *pLoadedTGA = new LoadedTGA_t;
		Q_snprintf( pLoadedTGA->szTGAName, sizeof( pLoadedTGA->szTGAName ), "%s", szTGAName );
		pLoadedTGA->m_iWidth = iImageWidth;
		pLoadedTGA->m_iHeight = iImageHeight;
		pLoadedTGA->m_iTextureID = iTextureID;
		g_LoadedTGAs.AddToTail( pLoadedTGA );
		return pLoadedTGA;
	}

	return NULL;
}

void CASW_Overview_Generator::GenerateOverview()
{
	if ( !missionchooser || !missionchooser->RandomMissions() )
	{
		Msg( "Failed to generate overview as couldn't find RandomMissions\n" );
		return;
	}

	IASW_Random_Missions *pRandomMissions = missionchooser->RandomMissions();

	// find world bounds
	Vector vecWorldMins, vecWorldMaxs;
	Vector vecRoomMins = vec3_origin, vecRoomMaxs = vec3_origin;
	int iNumRooms = pRandomMissions->GetNumRooms();
	/*
	vecWorldMins.x = 65535;
	vecWorldMins.y = 65535;
	vecWorldMins.z = 65535;
	vecWorldMaxs.x = -65535;
	vecWorldMaxs.y = -65535;
	vecWorldMaxs.z = -65535;

	Vector vecRoomMins = vec3_origin, vecRoomMaxs = vec3_origin;
	
	for ( int i = 0 ; i < iNumRooms ; i++ )
	{
		IASW_Room_Details* pRoom = missionchooser->RandomMissions()->GetRoomDetails( i );
		if ( !pRoom )
			continue;

		pRoom->GetWorldBounds( &vecRoomMins, &vecRoomMaxs );
		vecWorldMins.x = MIN( vecWorldMins.x, vecRoomMins.x );
		vecWorldMins.y = MIN( vecWorldMins.y, vecRoomMins.y );
		vecWorldMins.z = MIN( vecWorldMins.z, vecRoomMins.z );
		vecWorldMaxs.x = MAX( vecWorldMaxs.x, vecRoomMaxs.x );
		vecWorldMaxs.y = MAX( vecWorldMaxs.y, vecRoomMaxs.y );
		vecWorldMaxs.z = MAX( vecWorldMaxs.z, vecRoomMaxs.z );
	}
	*/
	pRandomMissions->GetMapBounds( &vecWorldMins, &vecWorldMaxs );

	// pad by 1 tile width
	vecWorldMins.x -= 256.0f;
	vecWorldMins.y -= 256.0f;
	vecWorldMaxs.x += 256.0f;
	vecWorldMaxs.y += 256.0f;

	Vector vecWorldSize = vecWorldMaxs - vecWorldMins;

	// make world bounds into a square so we keep aspect ratio
	if ( vecWorldSize.x < vecWorldSize.y )
	{
		float flGrowth = vecWorldSize.y - vecWorldSize.x;
		vecWorldSize.x = vecWorldSize.y;
		vecWorldMins.x -= flGrowth * 0.5f;
		vecWorldMaxs.x += flGrowth * 0.5f;
	}
	else if ( vecWorldSize.x > vecWorldSize.y )
	{
		float flGrowth = vecWorldSize.x - vecWorldSize.y;
		vecWorldSize.y = vecWorldSize.x;
		vecWorldMins.y -= flGrowth * 0.5f;
		vecWorldMaxs.y += flGrowth * 0.5f;
	}

	// clear the overview texture
	ITexture *pOverviewRT = g_pASWRenderTargets->GetASWOverviewTexture();
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->PushRenderTargetAndViewport( pOverviewRT );
	pRenderContext->ClearColor4ub( 0, 0, 0, 255 );
	pRenderContext->ClearBuffers( true, false, false );
	pRenderContext->ClearColor4ub( 0, 0, 0, 255 );

	// scale position by size of fog-of-war buffer compared to the 1024 overview texture
	int nRTWidth, nRTHeight;
	pRenderContext->GetRenderTargetDimensions( nRTWidth, nRTHeight );
	//float renderTargetScaleX = ( nRTWidth / 1024.0f );
	//float renderTargetScaleY = ( nRTHeight / 1024.0f );

	// draw each room into the overview texture
	for ( int i = 0 ; i < iNumRooms ; i++ )
	{
		IASW_Room_Details* pRoom = missionchooser->RandomMissions()->GetRoomDetails( i );
		if ( !pRoom )
			continue;

		pRoom->GetWorldBounds( &vecRoomMins, &vecRoomMaxs );

		// get my position in the texture
		Vector2D pos;
		pos.x = ( ( vecRoomMins.x - vecWorldMins.x ) / vecWorldSize.x ) * nRTWidth;
		pos.y = ( 1.0f - ( ( vecRoomMins.y - vecWorldMins.y ) / vecWorldSize.y ) ) * nRTHeight;		// have to flip the Y

		int w = ( ( vecRoomMaxs.x - vecRoomMins.x ) / vecWorldSize.x ) * nRTWidth;
		int h = ( ( vecRoomMaxs.y - vecRoomMins.y ) / vecWorldSize.y ) * nRTHeight;

		pos.y -= h;
		
		static char szThumbnailName[256];
		if ( !pRoom->GetThumbnailName( szThumbnailName, 256 ) )
		{
			Msg( "Error getting thumbnail name for room %d\n", i );
		}
		LoadedTGA_t *pTGA = GetTGA( szThumbnailName );
		if ( !pTGA )
		{
			Msg( "Error getting tga %s\n", szThumbnailName );
			continue;
		}

		
		// incredibly hacky way of getting an IMaterial from a texture ID
		// TODO: use a better method
		vgui::surface()->DrawSetColor( Color( 64, 64, 64, 255 ) );
		vgui::surface()->DrawSetTexture( pTGA->m_iTextureID );
		vgui::surface()->DrawTexturedSubRect( 0, 0, 0, 0, 0, 0, 0, 0 );		
		IMaterial *pMaterial = pRenderContext->GetCurrentMaterial();
		int nSrcWidth = pTGA->m_iWidth;
		int nSrcHeight = pTGA->m_iHeight;

		if ( asw_overview_generator_debug.GetBool() )
		{
			Msg( "Drawing room %d at %f %f size %d %d\n", i, pos.x, pos.y, w, h );
		}
		vgui::surface()->DrawSetColor( Color( 255,255,255,255 ) );
		pRenderContext->DrawScreenSpaceRectangle( pMaterial, pos.x, pos.y, w + 1, h + 1,
			0, 0, nSrcWidth - 1, nSrcHeight - 1, nSrcWidth, nSrcHeight );
	}

	// setup minimap scale
	CASWHudMinimap* pMap = GET_HUDELEMENT( CASWHudObjective )->GetMinimap();
	if ( pMap )
	{
		pMap->m_fMapScale = ( vecWorldSize.x / nRTWidth );
		pMap->m_vMapOrigin.x = vecWorldMins.x;
		pMap->m_vMapOrigin.x -= ( 128.0f * pMap->m_fMapScale );
		pMap->m_vMapOrigin.y = vecWorldMaxs.y;
	}

	pRenderContext->PopRenderTargetAndViewport();
}