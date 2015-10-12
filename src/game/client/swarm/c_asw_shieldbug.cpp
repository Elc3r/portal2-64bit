#include "cbase.h"
#include "C_ASW_Shieldbug.h"
#include "engine/IVDebugOverlay.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Shieldbug, DT_ASW_Shieldbug, CASW_Shieldbug)
	
END_RECV_TABLE()

BEGIN_PREDICTION_DATA( C_ASW_Shieldbug )

END_PREDICTION_DATA()

C_ASW_Shieldbug::C_ASW_Shieldbug()
{
}

C_ASW_Shieldbug::~C_ASW_Shieldbug()
{
}

// plays alien type specific footstep sound
void C_ASW_Shieldbug::DoAlienFootstep(Vector &vecOrigin, float fvol)
{
	CSoundParameters params;
	if ( !CBaseEntity::GetParametersForSound( "ASW_ShieldBug.StepLight", params, NULL ) )
		return;

	CLocalPlayerFilter filter;

	// do the alienfleshy foot sound
	EmitSound_t ep2;
	ep2.m_nChannel = CHAN_AUTO;
	ep2.m_pSoundName = params.soundname;
	ep2.m_flVolume = fvol * 0.2f;
	ep2.m_SoundLevel = params.soundlevel;
	ep2.m_nFlags = 0;
	ep2.m_nPitch = params.pitch;
	ep2.m_pOrigin = &vecOrigin;

	EmitSound( filter, entindex(), ep2 );
}