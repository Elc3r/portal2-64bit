#ifndef DOTA_IN_MAIN_H
#define DOTA_IN_MAIN_H
#ifdef _WIN32
#pragma once
#endif

#include "input.h"
#include "glow_outline_effect.h"
#include "dota_shareddefs.h"

//-----------------------------------------------------------------------------
// Purpose: DOTA Input interface
//-----------------------------------------------------------------------------
class CDOTAInput : public CInput, public IClientEntityListener
{
public:

	CDOTAInput();
	virtual ~CDOTAInput();


	virtual void CalculateMouse3DPosition( int iUnitTargetType = DOTA_UNIT_TARGET_ALL );
	virtual void ActivateMouse (void);
	virtual		void		AccumulateMouse( int nSlot );

	// This is the world position of the floor/wall directly beneath the cursor (i.e. a ray traced from the camera through the crosshair into the world)
	const Vector& GetCrosshairTracePos() { return m_vecCrosshairTracePos; }
	const EHANDLE GetCrosshairEntity() { return m_iCrosshairEntity; }

	void	SetCrosshairEntity( EHANDLE entity ) { m_iCrosshairEntity = entity; }
	void	SetCrosshairPos( Vector vPos ) { m_vecCrosshairTracePos = vPos; }

	const Vector& GetMiniMapMovePos() { return m_vecMiniMapMovePos; }
	void	SetMiniMapMovePos( Vector vPos ) { m_vecMiniMapMovePos = vPos; }

	void	GetDelta( int nSlot, float inmousex, float inmousey, float *pOutMouseX, float *pOutMouseY );

	void	GetFullscreenMousePos( int *mx, int *my, int *unclampedx /*=NULL*/, int *unclampedy /*=NULL*/ );

	virtual void OnEntityCreated( C_BaseEntity *pEntity ) {};
	virtual void OnEntityDeleted( C_BaseEntity *pEntity );
	void SetMouseOverEntity( C_BaseEntity* pEnt );

private:

	Vector m_vecCrosshairTracePos;
	EHANDLE m_iCrosshairEntity;
	Vector m_vecMiniMapMovePos;

	EHANDLE m_hMouseOverEntity;
	CGlowObject m_MouseOverGlowObject;

	float m_fLastEntitySelectionTime;

	int m_iPreviousMouseXPosition;
	int m_iPreviousMouseYPosition;
};

extern CDOTAInput *DOTAInput();

#endif // DOTA_IN_MAIN_H

