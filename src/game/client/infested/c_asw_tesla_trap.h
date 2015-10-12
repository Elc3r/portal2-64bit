//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef C_ASW_TESLATRAP_H
#define C_ASW_TESLATRAP_H

#ifdef _WIN32
#pragma once
#endif

//---------------------------------------------------------
//---------------------------------------------------------

class C_ASW_TeslaTrap : public C_BaseCombatCharacter
{
	DECLARE_CLASS( C_ASW_TeslaTrap, C_BaseCombatCharacter );

public:
	DECLARE_CLIENTCLASS();
	C_ASW_TeslaTrap();
	virtual			~C_ASW_TeslaTrap();

	virtual void Precache() {}
	virtual void OnDataChanged( DataUpdateType_t type );

	void SetRadius( float flRadius ) { m_flRadius = flRadius; }
	void SetDamage( float flDamage ) { m_flDamage = flDamage; }
	void SetNextFullChargeTime( float flNextFullChargeTime ) { m_flNextFullChargeTime = flNextFullChargeTime; }
	int GetTrapState() { return m_iTrapState; }

	//void UpdateLight( bool bTurnOn, unsigned int r, unsigned int g, unsigned int b, unsigned int a );
	virtual void ClientThink();
	void UpdateEffects( void );

	DECLARE_DATADESC();

private:
	int m_iTrapState;
	float m_flRadius;
	float m_flDamage;
	float m_flNextFullChargeTime;

	CUtlReference<CNewParticleEffect> m_hEffects;
};



#endif // C_ASW_TESLATRAP_H
