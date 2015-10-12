#ifndef _INCLUDED_C_ASW_GHOST_H
#define _INCLUDED_C_ASW_GHOST_H
#ifdef _WIN32
#pragma once
#endif

class C_ASW_Ghost : public C_BaseAnimatingOverlay
{
	typedef C_BaseAnimating BaseClass;
public:
	
	static C_ASW_Ghost* CreateGhostEntity( C_BaseAnimatingOverlay *pSource, float flDieTime );
	
	void InitFor( C_BaseAnimatingOverlay *pSource );
	void SetDieTime( float flDieTime ) { m_flDieTime = flDieTime; }

	virtual void ClientThink();

private:
	float m_flCreatedTime;
	float m_flDieTime;
	float m_flStartScale;
	float m_flEndScale;

	CHandle<C_BaseAnimating> m_hSource;
};

#endif // _INCLUDED_C_ASW_GHOST_H