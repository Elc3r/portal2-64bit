//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Responsible for drawing the scene
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "asw_view_scene.h"
#include "view_scene.h"
#include "precache_register.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "c_asw_render_targets.h"
#include "materialsystem/IMaterialVar.h"
#include "c_asw_marine.h"
#include "asw_hud_minimap.h"
#include "asw_hud_objective.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

float g_fMarinePoisonDuration = 0;
bool g_bBlurredLastTime = false;
ConVar asw_motionblur("asw_motionblur", "0", 0, "Motion Blur");			// motion blur on/off
ConVar asw_motionblur_addalpha("asw_motionblur_addalpha", "0.1", 0, "Motion Blur Alpha");	// The amount of alpha to use when adding the FB to our custom buffer
ConVar asw_motionblur_drawalpha("asw_motionblur_drawalpha", "1", 0, "Motion Blur Draw Alpha");		// The amount of alpha to use when adding our custom buffer to the FB
ConVar asw_motionblur_time("asw_motionblur_time", "0.05", 0, "The amount of time to wait until updating the FB");	// Delay to add between capturing the FB

ConVar asw_ao("asw_ao", "0", 0, "Ambient occlusion");
ConVar asw_ao_buffer("asw_ao_buffer", "0", 0, "Show ambient occlusion buffer");
ConVar asw_ao_noise( "asw_ao_noise", "0", 0, "Ambient occlusion noise" );
ConVar asw_ao_gamma( "asw_ao_gamma", "1.6", 0, "Ambient occlusion gamma" );
extern ConVar asw_fog_of_war;

PRECACHE_REGISTER_BEGIN( GLOBAL, ASWPrecacheViewRender )
	PRECACHE( MATERIAL, "swarm/effects/frontbuffer" )
	PRECACHE( MATERIAL, "vgui/swarm/hud/fog_of_war_clear" )
PRECACHE_REGISTER_END()

static CASWViewRender g_ViewRender;

IViewRender *GetViewRenderInstance()
{
	return &g_ViewRender;
}

CASWViewRender::CASWViewRender()
{
	m_LastMarinePos.Init();
}

ConVar asw_generate_overview( "asw_generate_overview", "0", FCVAR_NONE, "Causes overview to be generated" );

//-----------------------------------------------------------------------------
// Purpose: Renders extra 2D effects in derived classes while the 2D view is on the stack
//-----------------------------------------------------------------------------
void CASWViewRender::Render2DEffectsPreHUD( const CViewSetup &view )
{
	ApplyAmbientOcclusion( asw_ao_noise.GetFloat(), view, asw_ao_gamma.GetFloat() );
	DoMotionBlur( view );
	if ( asw_fog_of_war.GetBool() )
	{
		UpdateFogOfWar();
	}
	
	if ( asw_generate_overview.GetBool() )
	{
		m_OverviewGenerator.GenerateOverview();
		asw_generate_overview.SetValue( 0 );
	}
}


void CASWViewRender::DoMotionBlur( const CViewSetup &view )
{	
	if ( asw_motionblur.GetInt() == 0 && g_fMarinePoisonDuration <= 0)
	{
		g_bBlurredLastTime = false;
		return;
	}

	static float fNextDrawTime = 0.0f;

	bool found;
	IMaterialVar* mv = NULL;
	IMaterial *pMatScreen = NULL;
	ITexture *pMotionBlur = NULL;
	ITexture *pOriginalTexture = NULL; 

	// Get the front buffer material
	pMatScreen = materials->FindMaterial( "swarm/effects/frontbuffer", TEXTURE_GROUP_OTHER, true );
	// Get our custom render target
	pMotionBlur = g_pASWRenderTargets->GetASWMotionBlurTexture();
	// Store the current render target
	CMatRenderContextPtr pRenderContext( materials );
	ITexture *pOriginalRenderTarget = pRenderContext->GetRenderTarget();

	// Set the camera up so we can draw the overlay
	int oldX, oldY, oldW, oldH;
	pRenderContext->GetViewport( oldX, oldY, oldW, oldH );

	pRenderContext->MatrixMode( MATERIAL_PROJECTION );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity();

	pRenderContext->MatrixMode( MATERIAL_VIEW );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity();

	// set our blur parameters, based on convars or the poison duration
	float add_alpha = asw_motionblur_addalpha.GetFloat();
	float blur_time = asw_motionblur_time.GetFloat();
	float draw_alpha = asw_motionblur_drawalpha.GetFloat();
	if (g_fMarinePoisonDuration > 0)
	{		
		if (g_fMarinePoisonDuration < 1.0f)
		{
			draw_alpha = g_fMarinePoisonDuration;
			add_alpha = 0.3f;
		}
		else
		{
			draw_alpha = 1.0f;
			float over_time = g_fMarinePoisonDuration - 1.0f;
			over_time = -MIN(4.0f, over_time);
			// map 0 to -4, to 0.3 to 0.05
			add_alpha = (over_time + 4) * 0.0625 + 0.05f;
		}
		blur_time = 0.05f;
	}
	if (!g_bBlurredLastTime)
		add_alpha = 1.0f;	// add the whole buffer if this is the first time we're blurring after a while, so we don't end up with images from ages ago

	if ( fNextDrawTime - gpGlobals->curtime > 1.0f)
	{
		fNextDrawTime = 0.0f;
	}

	if( gpGlobals->curtime >= fNextDrawTime ) 
	{
		UpdateScreenEffectTexture( 0, view.x, view.y, view.width, view.height );

		// Set the alpha to whatever our console variable is
		mv = pMatScreen->FindVar( "$alpha", &found, false );
		if (found)
		{
			if ( fNextDrawTime == 0 )
			{
				mv->SetFloatValue( 1.0f );
			}
			else
			{
				mv->SetFloatValue( add_alpha );
			}
		}

		pRenderContext->SetRenderTarget( pMotionBlur );
		pRenderContext->DrawScreenSpaceQuad( pMatScreen );

		// Set the next draw time according to the convar
		fNextDrawTime = gpGlobals->curtime + blur_time;
	}

	// Set the alpha
	mv = pMatScreen->FindVar( "$alpha", &found, false );
	if (found)
	{
		mv->SetFloatValue( draw_alpha );
	}

	// Set the texture to our buffer
	mv = pMatScreen->FindVar( "$basetexture", &found, false );
	if (found)
	{
		pOriginalTexture = mv->GetTextureValue();
		mv->SetTextureValue( pMotionBlur );
	}

	// Pretend we were never here, set everything back
	pRenderContext->SetRenderTarget( pOriginalRenderTarget );
	pRenderContext->DrawScreenSpaceQuad( pMatScreen );

	// Set our texture back to _rt_FullFrameFB
	if (found)
	{
		mv->SetTextureValue( pOriginalTexture );
	}

	pRenderContext->DepthRange( 0.0f, 1.0f );
	pRenderContext->MatrixMode( MATERIAL_PROJECTION );
	pRenderContext->PopMatrix();
	pRenderContext->MatrixMode( MATERIAL_VIEW );
	pRenderContext->PopMatrix();

	g_bBlurredLastTime = true;
}


inline bool ASW_SetMaterialVarFloat( IMaterial* pMat, const char* pVarName, float flValue )
{
	Assert( pMat != NULL );
	Assert( pVarName != NULL );
	if ( pMat == NULL || pVarName == NULL )
	{
		return false;
	}

	bool bFound = false;
	IMaterialVar* pVar = pMat->FindVar( pVarName, &bFound );
	if ( bFound )
	{
		pVar->SetFloatValue( flValue );
	}

	return bFound;
}

inline bool ASW_SetMaterialVarInt( IMaterial* pMat, const char* pVarName, int iValue )
{
	Assert( pMat != NULL );
	Assert( pVarName != NULL );
	if ( pMat == NULL || pVarName == NULL )
	{
		return false;
	}

	bool bFound = false;
	IMaterialVar* pVar = pMat->FindVar( pVarName, &bFound );
	if ( bFound )
	{
		pVar->SetIntValue( iValue );
	}

	return bFound;
}

inline bool ASW_SetMaterialVarVector4D( IMaterial* pMat, const char* pVarName, const Vector4D &vValue )
{
	Assert( pMat != NULL );
	Assert( pVarName != NULL );
	if ( pMat == NULL || pVarName == NULL )
	{
		return false;
	}

	bool bFound = false;
	IMaterialVar* pVar = pMat->FindVar( pVarName, &bFound );
	if ( bFound )
	{
		pVar->SetVecValue( vValue.Base(), 4 );
	}

	return bFound;
}

void CASWViewRender::ApplyAmbientOcclusion( float fNoiseOffset, CViewSetup view, float fGamma )
{
	if ( !asw_ao.GetBool() )
		return;

	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );

	Vector4D vEyePosZnear( view.origin.x, view.origin.y, view.origin.z, view.zNear );

	Vector vForward, vRight, vUp;
	AngleVectors( view.angles, &vForward, &vRight, &vUp );
	vForward *= view.zFar;
	vRight *= view.zFar * tan( DEG2RAD( 0.5f * view.fov ) );
	vUp *= view.zFar * tan( DEG2RAD( 0.5f * view.fov / view.m_flAspectRatio ) );

	Vector4D vFarUL, vFarUR, vFarLL, vFarLR;
	Vector vFarUL3 = view.origin + vForward + vUp - vRight;
	Vector vFarUR3 = view.origin + vForward + vUp + vRight;
	Vector vFarLL3 = view.origin + vForward - vUp - vRight;
	Vector vFarLR3 = view.origin + vForward - vUp + vRight;
	vFarUL.Init( vFarUL3.x, vFarUL3.y, vFarUL3.z );
	vFarUR.Init( vFarUR3.x, vFarUR3.y, vFarUR3.z );
	vFarLL.Init( vFarLL3.x, vFarLL3.y, vFarLL3.z );
	vFarLR.Init( vFarLR3.x, vFarLR3.y, vFarLR3.z );

	if ( asw_ao_buffer.GetInt() == 1 )
	{
		IMaterial *pMatScreen = materials->FindMaterial( "swarm/effects/aobuffer", TEXTURE_GROUP_OTHER, true );
		ASW_SetMaterialVarInt( pMatScreen, "$ShowAlpha", 0 );
		pRenderContext->DrawScreenSpaceQuad( pMatScreen );
	}
	else if ( asw_ao_buffer.GetInt() == 2 )
	{
		IMaterial *pMatScreen = materials->FindMaterial( "swarm/effects/depth", TEXTURE_GROUP_OTHER, true );
		pRenderContext->DrawScreenSpaceQuad( pMatScreen );
	}
	else if ( asw_ao_buffer.GetInt() == 3 )
	{
		IMaterial *pMatScreen = materials->FindMaterial( "swarm/effects/aobuffer", TEXTURE_GROUP_OTHER, true );
		ASW_SetMaterialVarInt( pMatScreen, "$ShowAlpha", 1 );
		pRenderContext->DrawScreenSpaceQuad( pMatScreen );
	}
	else
	{
		IMaterial *pMatScreen = materials->FindMaterial( "swarm/effects/ambientocclusion", TEXTURE_GROUP_OTHER, true );
		ASW_SetMaterialVarFloat( pMatScreen, "$JITTERSEED", fNoiseOffset );
		ASW_SetMaterialVarVector4D( pMatScreen, "$EYEPOSZNEAR", vEyePosZnear );
		ASW_SetMaterialVarFloat( pMatScreen, "$AOGAMMA", fGamma );
		ASW_SetMaterialVarVector4D( pMatScreen, "$FARUL", vFarUL );
		ASW_SetMaterialVarVector4D( pMatScreen, "$FARUR", vFarUR );
		ASW_SetMaterialVarVector4D( pMatScreen, "$FARLL", vFarLL );
		ASW_SetMaterialVarVector4D( pMatScreen, "$FARLR", vFarLR );
		ASW_SetMaterialVarFloat( pMatScreen, "$FOV", view.fov );

		pRenderContext->DrawScreenSpaceQuad( pMatScreen );
	}
}

// how far we clear the fog in world units
#define ASW_FOG_CLEAR 800.0f

void CASWViewRender::UpdateFogOfWar()
{
	C_ASW_Marine *pMarine = C_ASW_Marine::GetLocalMarine();
	if ( !pMarine )
		return;

	CASWHudMinimap* pMap = GET_HUDELEMENT( CASWHudObjective )->GetMinimap();
	if ( !pMap )
		return;

	Vector2D pos = pMap->WorldPosToNormalized( pMarine->GetAbsOrigin() );
	if ( pos.DistToSqr( m_LastMarinePos ) < 0.00003f )	// don't overdraw if we didn't move
		return;

	m_LastMarinePos = pos;	

	ITexture *pFog = g_pASWRenderTargets->GetASWFogOfWarBuffer();
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->PushRenderTargetAndViewport( pFog );

	// scale position by size of fog-of-war buffer compared to the 1024 overview texture
	int nScreenWidth, nScreenHeight;
	pRenderContext->GetRenderTargetDimensions( nScreenWidth, nScreenHeight );

	pos.y *= -1.0f;	// invert the Y

	pos = ( pos + Vector2D( 1.0f, 1.0f ) ) * 0.5f;

	pos.x *= nScreenWidth;
	pos.y *= nScreenHeight;

	Vector vShiftedPos;
	vShiftedPos.x = pos.x - ( nScreenWidth / 2 );
	vShiftedPos.y = pos.y - ( nScreenHeight / 2 );
	vShiftedPos.z = 0.0f;

	Vector vRotatedPos;
	VectorRotate( vShiftedPos, pMap->m_angGlobalView, vRotatedPos );

	vRotatedPos.x += ( nScreenWidth / 2 );
	vRotatedPos.y += ( nScreenHeight / 2 );
	
	// this is how much fog is cleared
	Vector2D vScale = pMap->WorldScaleToNormalized( Vector( ASW_FOG_CLEAR, ASW_FOG_CLEAR, ASW_FOG_CLEAR ) );

	int w = vScale.x * nScreenWidth;
	int h = vScale.y * nScreenHeight;

	vRotatedPos.x -= w * 0.5f;
	vRotatedPos.y -= h * 0.5f;
	
	IMaterial *pClear = materials->FindMaterial( "VGUI/swarm/HUD/fog_of_war_clear", TEXTURE_GROUP_VGUI, true );
	int nSrcWidth = 128;
	int nSrcHeight = 128;
	pRenderContext->DrawScreenSpaceRectangle( pClear, vRotatedPos.x, vRotatedPos.y, w, h,
		0, 0, nSrcWidth, nSrcHeight,
		nSrcWidth, nSrcHeight );

	pRenderContext->PopRenderTargetAndViewport();
}

void CASWViewRender::LevelInit()
{
	BaseClass::LevelInit();

	// clear fog of war to be all solid
	ITexture *pFog = g_pASWRenderTargets->GetASWFogOfWarBuffer();
	CMatRenderContextPtr pRenderContext( materials );
	ITexture *pOriginalRenderTarget = pRenderContext->GetRenderTarget();		// Store the current render target
	pRenderContext->SetRenderTarget( pFog );
	pRenderContext->ClearColor4ub( 255, 255, 255, 255 );
	pRenderContext->ClearBuffers( true, false, false );
	pRenderContext->SetRenderTarget( pOriginalRenderTarget );
	pRenderContext->ClearColor4ub( 0, 0, 0, 255 );
}