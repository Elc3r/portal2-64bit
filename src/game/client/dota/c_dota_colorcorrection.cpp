//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: Color correction entity with simple radial falloff
//
// $NoKeywords: $
//===========================================================================//
#include "cbase.h"

#include "dota_camera.h"
#include "dota_gamerules.h"
#include "c_dota_colorcorrection.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_DOTAColorCorrection, DT_DOTAColorCorrection, CDOTAColorCorrection)
END_RECV_TABLE()

extern ConVar dota_camera_pitch;
extern ConVar dota_camera_distance;

C_ColorCorrection *g_ColorCorrectionDusk = NULL;
C_ColorCorrection *g_ColorCorrectionNight = NULL;
C_ColorCorrection *g_ColorCorrectionDawn = NULL;

ConVar dota_cc_dusk_start( "dota_cc_dusk_start", "0.20", FCVAR_CHEAT | FCVAR_CLIENTDLL );
ConVar dota_cc_dusk_end( "dota_cc_dusk_end", "0.40", FCVAR_CHEAT | FCVAR_CLIENTDLL );

ConVar dota_cc_night_start( "dota_cc_night_start", "0.20", FCVAR_CHEAT | FCVAR_CLIENTDLL );
ConVar dota_cc_night_end( "dota_cc_night_end", "0.80", FCVAR_CHEAT | FCVAR_CLIENTDLL );

ConVar dota_cc_dawn_start( "dota_cc_dawn_start", "0.60", FCVAR_CHEAT | FCVAR_CLIENTDLL );
ConVar dota_cc_dawn_end( "dota_cc_dawn_end", "0.80", FCVAR_CHEAT | FCVAR_CLIENTDLL );

#define CC_SUNSET "materials/correction/cc_sunset.raw"
#define CC_NIGHT  "materials/correction/cc_nighttime.raw"
#define CC_DAWN   "materials/correction/cc_dawn.raw"

C_DOTAColorCorrection::C_DOTAColorCorrection()
{
}

C_DOTAColorCorrection::C_DOTAColorCorrection( const char * pszFilename )
{
	Q_strncpy( m_netLookupFilename, pszFilename, MAX_PATH );

	m_minFalloff = 0.0f;
	m_maxFalloff = 0.0f;

	// forming a unique name without extension
	char cleanName[MAX_PATH];
	V_StripExtension( m_netLookupFilename, cleanName, sizeof( cleanName ) );
	char name[MAX_PATH];
	Q_snprintf( name, MAX_PATH, "%s_%d", cleanName, entindex() );

	m_CCHandle = g_pColorCorrectionMgr->AddColorCorrectionEntity( this, name, m_netLookupFilename );
}


void UpdateColorCorrectionEntities( C_BasePlayer *pPlayer, float ccScale, C_ColorCorrection **pList, int listCount )
{
	if ( g_ColorCorrectionDusk == NULL )
	{
		g_ColorCorrectionDusk = new C_DOTAColorCorrection( CC_SUNSET );
		g_ColorCorrectionDusk->SetWeight( 0.0f );
	}

	if ( g_ColorCorrectionNight == NULL )
	{
		g_ColorCorrectionNight = new C_DOTAColorCorrection( CC_NIGHT );
		g_ColorCorrectionNight->SetWeight( 0.0f );
	}

	if ( g_ColorCorrectionDawn == NULL )
	{
		g_ColorCorrectionDawn = new C_DOTAColorCorrection( CC_DAWN );
		g_ColorCorrectionDawn->SetWeight( 0.0f );
	}

	float fDayCycle = DOTAGameRules()->GetTimeOfDay();

	float fDuskStart = dota_cc_dusk_start.GetFloat();
	float fDuskEnd = dota_cc_dusk_end.GetFloat();
	float fDuskLength = ( fDuskEnd - fDuskStart ) / 2.0f;
	float fDuskMid = ( fDuskStart + fDuskEnd ) / 2.0f;

	float fNightStart = dota_cc_night_start.GetFloat();
	float fNightEnd = dota_cc_night_end.GetFloat();
	float fNightLength = ( fNightEnd - fNightStart ) / 2.0f;
	float fNightMid = ( fNightStart + fNightEnd ) / 2.0f;

	float fDawnStart = dota_cc_dawn_start.GetFloat();
	float fDawnEnd = dota_cc_dawn_end.GetFloat();
	float fDawnLength = ( fDawnEnd - fDawnStart ) / 2.0f;
	float fDawnMid = ( fDawnStart + fDawnEnd ) / 2.0f;

	g_ColorCorrectionDusk->SetWeight( 0.0f );
	g_ColorCorrectionNight->SetWeight( 0.0f );
	g_ColorCorrectionDawn->SetWeight( 0.0f );

	if ( ( fDayCycle > fDuskStart ) && ( fDayCycle < fDuskEnd ) )
	{
		float fDuskWeight = ( fDuskLength - fabsf( fDayCycle - fDuskMid ) ) / fDuskLength;
		g_ColorCorrectionDusk->SetWeight( fDuskWeight );
		//Msg( "Dusk: %2.2f\n", fDuskWeight );
	}

	if ( ( fDayCycle > fNightStart ) && ( fDayCycle < fNightEnd ) )
	{
		float fNightWeight = ( fNightLength - fabsf( fDayCycle - fNightMid ) ) / fNightLength;
		g_ColorCorrectionNight->SetWeight( fNightWeight );
		//Msg( "Night: %2.2f\n", fNightWeight );
	}

	if ( ( fDayCycle > fDawnStart ) && ( fDayCycle < fDawnEnd ) )
	{
		float fDawnWeight = ( fDawnLength - fabsf( fDayCycle - fDawnMid ) ) / fDawnLength;
		g_ColorCorrectionDawn->SetWeight( fDawnWeight );
		//Msg( "Dawn: %2.2f\n", fDawnWeight );
	}

	Vector cameraLoc = g_DOTACamera.GetCameraPosition() + Vector( 0, cosf( DEG2RAD( dota_camera_pitch.GetFloat() ) ) * dota_camera_distance.GetFloat(), 0 );

	CUtlVector< C_ColorCorrection * > allList;
	CUtlVector< C_ColorCorrection * > penumbraList;

	// First pass bucket up the entities
	for ( int i = 0; i < listCount; i++ )
	{
		float fRange = (cameraLoc - pList[i]->GetOrigin() ).Length2D();

		if ( fRange > pList[i]->GetMaxFalloff() )
		{
			pList[i]->SetWeight( 0.0f );
		}
		else if ( fRange < pList[i]->GetMinFalloff() )
		{
			allList.AddToTail( pList[i] );
		}
		else
		{
			penumbraList.AddToTail( pList[i] );

			//float fWeight = 1.0f - ( ( fRange - pList[i]->GetMinFalloff() ) / ( pList[i]->GetMaxFalloff() - pList[i]->GetMinFalloff() ) );
			//pList[i]->SetWeight( fWeight );
		}
	}

	if ( allList.Count() > 0 )
	{
		// Warn if we have more than one full-strength CC
		if ( allList.Count() > 1 )
		{
			Warning( "More than one overlapping full-strength color correction entities!\n" );
			for ( int i = 0; i < allList.Count(); i++ )
			{
				Warning(" - %2.2f %2.2f %2.2f\n", allList[i]->GetOrigin().x, allList[i]->GetOrigin().y, allList[i]->GetOrigin().z );
			}
		}

		// Set all the other weights to 0, and ours to 1
		for ( int i = 0; i < listCount; i++ )
		{
			pList[i]->SetWeight( ( pList[i] == allList[0] ) ? 1.0f : 0.0f );
		}
	}
	else if ( penumbraList.Count() > 0 )
	{
		CUtlVector< float > weights;
		CUtlVector< float > initialweights;

		float fTotalInitialWeight = 0.0f;
		for ( int i = 0; i < penumbraList.Count(); i++ )
		{
			float fRange = (cameraLoc - penumbraList[i]->GetOrigin() ).Length2D();
			float fWeight = 1.0f - ( ( fRange - penumbraList[i]->GetMinFalloff() ) / ( penumbraList[i]->GetMaxFalloff() - penumbraList[i]->GetMinFalloff() ) );

			weights.AddToTail( fWeight );
			initialweights.AddToTail( fWeight );

			fTotalInitialWeight += fWeight;
		}

		fTotalInitialWeight = MIN( fTotalInitialWeight, 1.0f );

		for ( int i = 0; i < weights.Count(); i++ )
		{
			for ( int j = 0; j < weights.Count(); j++ )
			{
				if ( i == j )
					continue;

				weights[i] *= ( 1.0f - initialweights[j] );
			}
		}

		float fTotalWeight = 0.0f;
		for ( int i = 0; i < weights.Count(); i++ )
		{
			fTotalWeight += weights[i];
		}

		for ( int i = 0; i < penumbraList.Count(); i++ )
		{
			penumbraList[i]->SetWeight( weights[i] * fTotalInitialWeight / fTotalWeight );
		}
	}

	


}
