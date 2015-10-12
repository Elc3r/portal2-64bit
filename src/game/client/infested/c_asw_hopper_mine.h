//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef C_ASW_HOPMINE_H
#define C_ASW_HOPMINE_H

#ifdef _WIN32
#pragma once
#endif

#include "c_asw_prop_physics.h"

//---------------------------------------------------------
//---------------------------------------------------------

class C_ASW_HopperMine : public C_ASW_Prop_Physics
{
	DECLARE_CLASS( C_ASW_HopperMine, C_ASW_Prop_Physics );

public:
	DECLARE_CLIENTCLASS();
	C_ASW_HopperMine();
	virtual			~C_ASW_HopperMine();

	virtual void Precache() {}
	virtual void OnDataChanged( DataUpdateType_t type );

	void SetRadius( float flRadius ) { m_flRadius = flRadius; }
	void SetDamage( float flDamage ) { m_flDamage = flDamage; }
	int GetMineState() { return m_iMineState; }

	//void UpdateLight( bool bTurnOn, unsigned int r, unsigned int g, unsigned int b, unsigned int a );
	void UpdateEffects( void );

	DECLARE_DATADESC();

private:
	int m_iMineState;
	float m_flRadius;
	float m_flDamage;

	CUtlReference<CNewParticleEffect> m_hEffects;
};



#endif // C_ASW_HOPMINE_H
