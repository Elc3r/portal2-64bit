//========= Copyright (c) Valve Corporation, All rights reserved. ============//
#ifndef DOTA_SOUNDENVELOPE_MANAGER_H
#define DOTA_SOUNDENVELOPE_MANAGER_H
#ifdef _WIN32
#pragma once
#endif

#include "cbase.h"
#include "vscript/ivscript.h"
#include "vscript_shared.h"

#include "dota_modifier_manager.h"
#include "soundenvelope.h"

#define MAX_SOUNDPATCHES 32

//-----------------------------------------------------------------------------

class C_DOTA_SoundEnvelopeManager
{
public:
	DECLARE_CLASS_NOBASE( C_DOTA_SoundEnvelopeManager );

	C_DOTA_SoundEnvelopeManager();

	void Init();
	void Shutdown();

	virtual char const *Name() { return "DOTA_SoundEnvelopeManager"; }

	int  CreateSound( HSCRIPT hEntity, const char *pSoundName );
	void DestroySound( int iSoundHandle );

	void EmitSound( HSCRIPT hEntity, const char *pSoundName );

private:

	bool m_bInitialized;

	CSoundEnvelopeController *m_pController;

	int  AddSoundPatch( CSoundPatch *pSoundPatch );
	void RemoveSoundPatch( int iSoundHandle );

	CSoundPatch *GetSoundPatch( int iSoundHandle ) { return m_SoundPatches[ iSoundHandle ]; }

	CSoundPatch *m_SoundPatches[MAX_SOUNDPATCHES];

};

C_DOTA_SoundEnvelopeManager *DOTASoundEnvelopeManager();

//-----------------------------------------------------------------------------


#endif //DOTA_SOUNDENVELOPE_MANAGER_H
