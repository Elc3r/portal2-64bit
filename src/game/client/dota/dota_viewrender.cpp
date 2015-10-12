//========= Copyright © 1996-2001, Valve LLC, All rights reserved. ============
//
// Purpose: Responsible for drawing the scene
//
// $NoKeywords: $
//=============================================================================

#include "cbase.h"
#include "iviewrender.h"
#include "view_shared.h"
#include "dota_viewrender.h"
#include "viewpostprocess.h"
#include <game/client/iviewport.h>
#include "view.h"
#include "dota_render_targets.h"
#include "c_dota_npc_base.h"
#include "cdll_util.h"
#include "c_dota_fog_of_war.h"
#include "renderparm.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


static CDOTAViewRender g_ViewRender;


IViewRender *GetViewRenderInstance()
{
	return &g_ViewRender;
}


CDOTAViewRender::CDOTAViewRender()
{
}


CDOTAViewRender::~CDOTAViewRender()
{
}


void CDOTAViewRender::Init( void )
{
	m_FoWSingleColor.Init( "fow/fow", TEXTURE_GROUP_OTHER );
//	m_FoWSingleColor.Init( "debug/debugtranslucentsinglecolor", TEXTURE_GROUP_OTHER );
}


void CDOTAViewRender::Shutdown( void )
{
	m_FoWSingleColor.Shutdown();
}


const float		nUnseenFoW = 0.0f;
const float		flSeenFoW = 0.0f;
const float		flVisibilityRangeFoW = 1.0f - flSeenFoW;

extern ConVar fow_client_visibility;
ConVar dota_light_dir( "dota_light_origin", "-1000 1000 700", FCVAR_CHEAT, "Global lighting origin for specular" );
ConVar dota_specular_power( "dota_specular_power", "16", FCVAR_CHEAT, "Global specular power" );

void CDOTAViewRender::RenderPreScene( const CViewSetup &view ) 
{ 
	CMatRenderContextPtr	pRenderContext( materials );
	CFoW					*pFoW = g_DOTAFogOfWarSystem.GetFoW();

	// hard code a location for now.  need to get a parm from the world spawn
	Vector  vLightOrigin;
	if ( sscanf(dota_light_dir.GetString(), "%g %g %g", &vLightOrigin.x, &vLightOrigin.y, &vLightOrigin.z) != 3 )
	{
		vLightOrigin = vec3_origin;
	}
	Vector	vLightDir = vec3_origin - vLightOrigin;
	vLightDir.NormalizeInPlace();
	pRenderContext->SetVectorRenderingParameter( VECTOR_RENDERPARM_GLOBAL_LIGHT_DIRECTION, vLightDir );
	pRenderContext->SetFloatRenderingParameter( FLOAT_RENDERPARM_SPECULAR_POWER, dota_specular_power.GetFloat() );

	Vector	vWorldMins, vWorldMaxs;

	pFoW->GetSize( vWorldMins, vWorldMaxs );
	pRenderContext->SetVectorRenderingParameter( VECTOR_RENDERPARM_GLOBAL_FOW_MINS, vWorldMins );
	pRenderContext->SetVectorRenderingParameter( VECTOR_RENDERPARM_GLOBAL_FOW_MAXS, vWorldMaxs );

//	float flStart = Plat_FloatTime();

	ITexture *pFog = g_pDOTARenderTargets->GetDOTAFogOfWarBuffer();
	pRenderContext->SetTextureRenderingParameter( TEXTURE_RENDERPARM_FOW, pFog );

//	pRenderContext->PushRenderTargetAndViewport();

//	pRenderContext->SetRenderTarget( pFog );
//	pRenderContext->Viewport( 0, 0, 1024, 1024 );
	pRenderContext->PushRenderTargetAndViewport( pFog, 0, 0, pFog->GetMappingWidth(), pFog->GetMappingHeight() );
	pRenderContext->ClearColor4ub( nUnseenFoW * 255, nUnseenFoW * 255, nUnseenFoW * 255, 255 );
	pRenderContext->ClearBuffers( true, false, false );
	m_FoWSingleColor->ColorModulate( 1.0f, 1.0f, 1.0f );


	int nGridXSize = pFoW->GetXGridUnits();
	int nGridYSize = pFoW->GetYGridUnits();
	float flTextureXSize = ( float )pFog->GetMappingWidth() / ( float )nGridXSize;
	float flTextureYSize = ( float )pFog->GetMappingWidth() / ( float )nGridYSize;
	float flTextureXOffset = flTextureXSize * 0.50f;
	float flTextureYOffset = flTextureYSize * 0.50f;
	float flTextureXOverSize = flTextureXSize + ( flTextureXOffset * 2.0f );
	float flTextureYOverSize = flTextureYSize + ( flTextureYOffset * 2.0f );

	int nHorizontalGridSize = pFoW->GetHorizontalGridSize();

	Frustum_t viewFrustum;
	GeneratePerspectiveFrustum( view.origin, view.angles, view.zNear, view.zFar, view.fov, view.m_flAspectRatio, viewFrustum );

	const int nMaxPoints = 8;
	Vector vPoints[ nMaxPoints ];
	Vector vPoints2[ nMaxPoints ];
	Vector *pvIn, *pvOut;

	vPoints[ 0 ] = Vector( vWorldMins.x, vWorldMins.y, 0.0f );
	vPoints[ 1 ] = Vector( vWorldMaxs.x, vWorldMins.y, 0.0f );
	vPoints[ 2 ] = Vector( vWorldMaxs.x, vWorldMaxs.y, 0.0f );
	vPoints[ 3 ] = Vector( vWorldMins.x, vWorldMaxs.y, 0.0f );

	pvIn = vPoints;
	pvOut = vPoints2;
	int nNumPoints = 4;

	for( int i = 0; i < FRUSTUM_NUMPLANES; i++ )
	{
		Vector vNormal;
		float flDistance;

		viewFrustum.GetPlane( i, &vNormal, &flDistance );

		nNumPoints = ClipPolyToPlane( pvIn, nNumPoints, pvOut, vNormal, flDistance );

		V_swap( pvIn, pvOut );
	}

	Vector	vMins, vMaxs;

	vMins = pvIn[ 0 ];
	vMaxs = pvIn[ 0 ];
	for( int i = 1; i < nNumPoints; i++ )
	{
		AddPointToBounds( pvIn[ i ], vMins, vMaxs );
	}

	int		bx, by, ex, ey;

	pFoW->GetGridUnits( vMins, 0.0f, 0.0f, true, bx, by );
	pFoW->GetGridUnits( vMaxs, 0.0f, 0.0f, false, ex, ey );

	if ( bx < 0 )
	{
		bx = 0;
	}
	if ( ex >= pFoW->GetXGridUnits() )
	{
		ex = pFoW->GetXGridUnits() - 1;
	}
	if ( by < 0 )
	{
		by = 0;
	}
	if ( ey >= pFoW->GetYGridUnits() )
	{
		ey = pFoW->GetYGridUnits() - 1;
	}

#if 0
	bx = 0;
	by = 0;
	ex = pFoW->GetXGridUnits() - 1;
	ey = pFoW->GetYGridUnits() - 1;
#endif

	for( int x = bx; x <= ex; x++ )
	{
		float flRealStartX = ( x * nHorizontalGridSize ) + vWorldMins.x;
		float flRealEndX = flRealStartX + nHorizontalGridSize - 1;
		float flCenterX = ( flRealStartX + flRealEndX ) / 2.0f;

		float flTextureX = ( x * flTextureXSize ) - flTextureXOffset;

		for( int y = by; y <= ey; y++ )
		{
			float flRealStartY = ( y * nHorizontalGridSize ) + vWorldMins.y;
			float flRealEndY = flRealStartY + nHorizontalGridSize - 1;
			float flCenterY = ( flRealStartY + flRealEndY ) / 2.0f;

			float flTextureY = ( y * flTextureYSize ) - flTextureYOffset;

			Vector vWorldPos( flCenterX, flCenterY, 0.0f );

			uint8 nInfo = pFoW->GetLocationInfo( 0, vWorldPos );

			if ( ( nInfo & ( FOW_VG_IS_VISIBLE | FOW_VG_WAS_VISIBLE ) ) == 0 )
			{
				continue;
			}

			float flDegree = pFoW->GetLocationVisibilityDegree( 0, vWorldPos );

			if ( ( nInfo & FOW_VG_IS_VISIBLE ) != 0 || flDegree > 0.0f )
			{
				flDegree = ( flDegree * flVisibilityRangeFoW ) + flSeenFoW;
			}
			else // if ( ( nInfo & FOW_VG_WAS_VISIBLE ) != 0 )
			{
				flDegree = flSeenFoW;
			}

			m_FoWSingleColor->AlphaModulate( flDegree );

			pRenderContext->DrawScreenSpaceRectangle( m_FoWSingleColor, flTextureX, flTextureY, flTextureXOverSize, flTextureYOverSize, 63, 63, 0, 0, 64, 64 );
		}
	}

#if 0
	// be sure switch the render target to use IMAGE_FORMAT_RGBA8888

	unsigned char *pData = ( unsigned char * )malloc( pFog->GetMappingWidth() * pFog->GetMappingHeight() * 4 );
	pRenderContext->ReadPixels( 0, 0, pFog->GetMappingWidth(), pFog->GetMappingHeight(), pData, IMAGE_FORMAT_RGBA8888 );
	FILE *FH = fopen( "c:\\test.raw", "wb" );
	fwrite( pData, 1, pFog->GetMappingWidth() * pFog->GetMappingHeight() * 4, FH );
	fclose( FH );
	free( pData );
#endif

	if ( fow_client_visibility.GetInt() != 0 )
	{
		switch( fow_client_visibility.GetInt() )
		{
			case 1:
				pRenderContext->ClearColor4ub( 255, 255, 255, 255 );
				break;
			case 2: 			
				pRenderContext->ClearColor4ub( nUnseenFoW * 255, nUnseenFoW * 255, nUnseenFoW * 255, 255 );
				break;

			case 3:
				{
//					float flAmount = flSeenFoW * 0.8f;
//					byte nValue = ( nUnseenFoW * flAmount ) + ( 255 * ( 1.0f - flAmount ) );
					pRenderContext->ClearColor4ub( flSeenFoW * 255, flSeenFoW * 255, flSeenFoW * 255, 255 );
				}
				break;
		}
		pRenderContext->ClearBuffers( true, false, false );
	}

	pRenderContext->PopRenderTargetAndViewport();

//	float flEnd = Plat_FloatTime();
//	Msg( "Time = %g\n", flEnd - flStart );
}

//-----------------------------------------------------------------------------
// Purpose: Renders extra 2D effects in derived classes while the 2D view is on the stack
//-----------------------------------------------------------------------------
void CDOTAViewRender::Render2DEffectsPostHUD( const CViewSetup &view )
{
	BaseClass::Render2DEffectsPostHUD( view );

	UpdateFogOfWar();
}

// how far we clear the fog in world units
#define ASW_FOG_CLEAR 800.0f

void CDOTAViewRender::UpdateFogOfWar()
{
#if 0
	ITexture *pFog = g_pDOTARenderTargets->GetDOTAFogOfWarBuffer();
	CMatRenderContextPtr pRenderContext( materials );

	ITexture *pOriginalRenderTarget = pRenderContext->GetRenderTarget();		// Store the current render target

	CFoW	*pFoW = g_DOTAFogOfWarSystem.GetFoW();

	Vector	vWorldMins, vWorldMaxs;

	pFoW->GetSize( vWorldMins, vWorldMaxs );

	Vector2D vLowerLeft( 0.0f, 1024.0f );
	Vector2D vUpperRight( 1024.0f, 0.0f );

	int		nWidth = vUpperRight.x - vLowerLeft.x;
	int		nHeight = vLowerLeft.y - vUpperRight.y;

	float	flAdjustX = ( vWorldMaxs.x - vWorldMins.x ) / ( float )nWidth;
	float	flAdjustY = ( vWorldMaxs.y - vWorldMins.y ) / ( float )nHeight;

	Vector2D vStartPos = vLowerLeft;

	for( int x = 0; x <= nWidth; x += 16 )
	{
		for( int y = 0; y <= nHeight; y += 16 )
		{
			Vector2D	vDrawPos = vStartPos;

			vDrawPos.x += x;
			vDrawPos.y -= y;

			Vector	WorldPos = vWorldMins;
			WorldPos.x += x * flAdjustX;
			WorldPos.y += y * flAdjustY;

			uint8 nInfo = pFoW->GetLocationInfo( 0, WorldPos );

			if ( nInfo & FOW_VG_IS_VISIBLE )
			{
				continue;
			}
			else if ( nInfo & FOW_VG_WAS_VISIBLE )
			{
				m_TranslucentSingleColor->AlphaModulate( 0.25f + ( pFoW->GetLocationVisibilityDegree( 0, WorldPos ) * 0.75f ) );
			}
			else
			{
				m_TranslucentSingleColor->AlphaModulate( 1.0f );
			}
			pRenderContext->DrawScreenSpaceRectangle( m_TranslucentSingleColor, vDrawPos.x, vDrawPos.y, 16, 16, 0, 0, 1024, 1024, 1024, 1024 );
		}
	}

/*	Vector2D vStartPos = vLowerLeft;

	pRenderContext->SetRenderTarget( pFog );
	pRenderContext->ClearColor4ub( 0, 0, 0, 255 );
	pRenderContext->ClearBuffers( true, false, false );
	pRenderContext->SetRenderTarget( pOriginalRenderTarget );
	pRenderContext->ClearColor4ub( 0, 0, 0, 255 );

	pRenderContext->PushRenderTargetAndViewport( pFog );

	m_TranslucentSingleColor->ColorModulate( 1.0f,	1.0f, 0.0f );

	for( int x = 0; x <= nWidth; x += 16 )
	{
		for( int y = 0; y <= nHeight; y += 16 )
		{
			Vector2D	vDrawPos = vStartPos;

			vDrawPos.x += x;
			vDrawPos.y -= y;

			Vector	WorldPos = vWorldMins;
			WorldPos.x += x * flAdjustX;
			WorldPos.y += y * flAdjustY;

			uint8 nInfo = pFoW->GetLocationInfo( 0, WorldPos );

			if ( nInfo & FOW_VG_IS_VISIBLE )
			{
				continue;
			}
			else if ( nInfo & FOW_VG_WAS_VISIBLE )
			{
				m_TranslucentSingleColor->AlphaModulate( 0.25f );
			}
			else
			{
				m_TranslucentSingleColor->AlphaModulate( 1.0f );
			}
			pRenderContext->DrawScreenSpaceRectangle( m_TranslucentSingleColor, vDrawPos.x, vDrawPos.y, 16, 16, 0, 0, 1024, 1024, 1024, 1024 );
		}
	}

	pRenderContext->PopRenderTargetAndViewport();

	IMaterial *pFoWMat = materials->FindMaterial( "VGUI/HUD/fogofwar", TEXTURE_GROUP_VGUI, true );

	CMeshBuilder meshBuilder;
	IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, pFoWMat );
	meshBuilder.Begin( pMesh, MATERIAL_QUADS, 1 );

	meshBuilder.Position3f( vWorldMins.x, vWorldMins.y, 512.0f );
	meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
	meshBuilder.Color4ub( 255, 255, 255, 255 );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( vWorldMaxs.x, vWorldMins.y, 512.0f );
	meshBuilder.TexCoord2f( 0, 1.0f, 0.0f );
	meshBuilder.Color4ub( 255, 255, 255, 255 );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( vWorldMaxs.x, vWorldMaxs.y, 512.0f );
	meshBuilder.TexCoord2f( 0, 1.0f, 1.0f );
	meshBuilder.Color4ub( 255, 255, 255, 255 );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( vWorldMins.x, vWorldMaxs.y, 512.0f );
	meshBuilder.TexCoord2f( 0, 0.0f, 1.0f );
	meshBuilder.Color4ub( 255, 255, 255, 255 );
	meshBuilder.AdvanceVertex();

	meshBuilder.End();

	pMesh->Draw();*/
#endif
}


void CDOTAViewRender::LevelInit()
{
	BaseClass::LevelInit();

#if 0
	// clear fog of war to be all solid
	ITexture *pFog = g_pDOTARenderTargets->GetDOTAFogOfWarBuffer();
	CMatRenderContextPtr pRenderContext( materials );
	ITexture *pOriginalRenderTarget = pRenderContext->GetRenderTarget();		// Store the current render target
	pRenderContext->SetRenderTarget( pFog );
	pRenderContext->ClearColor4ub( 175, 175, 175, 255 );
	pRenderContext->ClearBuffers( true, false, false );
	pRenderContext->SetRenderTarget( pOriginalRenderTarget );
	pRenderContext->ClearColor4ub( 0, 0, 0, 255 );
#endif
}

void CDOTAViewRender::PreViewDrawScene( const CViewSetup &view )
{
	m_CurrentView.m_nMotionBlurMode = MOTION_BLUR_DISABLE;
}