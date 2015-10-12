#ifndef _DEFINED_ASW_ALIEN_JUMPER_H
#define _DEFINED_ASW_ALIEN_JUMPER_H
#ifdef _WIN32
#pragma once
#endif

#include "c_asw_alien.h"

class C_ASW_Antlion_Guard : public C_ASW_Alien
{
public:
	C_ASW_Antlion_Guard() {}

	DECLARE_CLASS( C_ASW_Antlion_Guard, C_ASW_Alien );
	DECLARE_CLIENTCLASS();
	DECLARE_DATADESC();

	virtual void OnDataChanged( DataUpdateType_t type );
	virtual void ClientThink();
	Class_T		Classify( void ) { return (Class_T) CLASS_ASW_ANTLION_GUARD; }

private:

	bool m_bCavernBreed;
	bool m_bInCavern;
	dlight_t *m_dlight;

	unsigned char m_iBleedingLevel; //< the version coming from the server
	unsigned char m_iPerformingBleedingLevel; //< the version we're currently performing (for comparison to one above)
	CUtlReference<CNewParticleEffect> m_pBleedingFX;

	/// update the hemorrhage particle effect
	virtual void UpdateBleedingPerformance( void );

	C_ASW_Antlion_Guard( const C_ASW_Antlion_Guard & );
};

#endif // _DEFINED_ASW_ALIEN_JUMPER_H
