//========= Copyright (c) Valve Corporation, All rights reserved. ============//

#include "cbase.h"
#include "dota_modifier_manager.h"

#include "dota_soundenvelope_manager.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
static C_DOTA_SoundEnvelopeManager g_DOTASoundEnvelopeManager;

C_DOTA_SoundEnvelopeManager *DOTASoundEnvelopeManager()
{
	g_DOTASoundEnvelopeManager.Init();

	return &g_DOTASoundEnvelopeManager;
}

//-----------------------------------------------------------------------------

C_DOTA_SoundEnvelopeManager::C_DOTA_SoundEnvelopeManager()
{
	m_bInitialized = false;
}

//-----------------------------------------------------------------------------

void C_DOTA_SoundEnvelopeManager::Init()
{
	if ( m_bInitialized ) 
		return;

	V_memset( m_SoundPatches, 0, sizeof( CSoundPatch * ) * MAX_SOUNDPATCHES );

	m_pController = &CSoundEnvelopeController::GetController();
	m_bInitialized = true;
}

//-----------------------------------------------------------------------------

void C_DOTA_SoundEnvelopeManager::Shutdown()
{
	m_bInitialized = false;
}

//-----------------------------------------------------------------------------

int C_DOTA_SoundEnvelopeManager::CreateSound( HSCRIPT hEntity, const char *pSoundName )
{
	C_BaseEntity *pEntity = ToEnt( hEntity );
	if ( pEntity )
	{
		CLocalPlayerFilter filter;
		CSoundPatch *pPatch = m_pController->SoundCreate( filter, pEntity->entindex(), pSoundName );

		m_pController->Play( pPatch, 1.0, 100 );

		return AddSoundPatch( pPatch );
	}

	return -1;
}

//-----------------------------------------------------------------------------

void C_DOTA_SoundEnvelopeManager::DestroySound( int iSoundHandle )
{
	CSoundEnvelopeController::GetController().SoundDestroy( GetSoundPatch( iSoundHandle ) );

	RemoveSoundPatch( iSoundHandle );
}

//-----------------------------------------------------------------------------

void C_DOTA_SoundEnvelopeManager::EmitSound( HSCRIPT hEntity, const char *pSoundName )
{
	C_BaseEntity *pEntity = ToEnt( hEntity );
	if ( pEntity )
	{
		CLocalPlayerFilter filter;
		pEntity->EmitSound( filter, pEntity->entindex(), pSoundName );
	}
}

//-----------------------------------------------------------------------------

int C_DOTA_SoundEnvelopeManager::AddSoundPatch( CSoundPatch *pSoundPatch )
{
	for ( int i = 0; i < MAX_SOUNDPATCHES; i++ )
	{
		if ( m_SoundPatches[ i ] == NULL )
		{
			m_SoundPatches[ i ] = pSoundPatch;
			return i;
		}
	}

	Warning( "No available sound patch slots!\n" );
	return -1;
}

//-----------------------------------------------------------------------------

void C_DOTA_SoundEnvelopeManager::RemoveSoundPatch( int iSoundHandle )
{
	m_SoundPatches[ iSoundHandle ] = NULL;

}

//-----------------------------------------------------------------------------
