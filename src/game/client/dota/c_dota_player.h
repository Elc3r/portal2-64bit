//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef C_DOTA_PLAYER_H
#define C_DOTA_PLAYER_H
#ifdef _WIN32
#pragma once
#endif


#include "c_baseplayer.h"
#include "dota_shareddefs.h"
#include "baseparticleentity.h"
#include <vgui/Mousecode.h>

struct clickbehavior_t 
{
	vgui::HCursor cursor;
	vgui::MouseCode executeclick;
};

extern clickbehavior_t g_ClickBehaviors[DOTA_CLICK_BEHAVIOR_LAST];

class C_DOTA_BaseNPC;

enum cursortype_t
{
	//Idle
	DOTA_CURSOR_IDLE = 0,
	DOTA_CURSOR_IDLE_FRIENDLY,
	DOTA_CURSOR_IDLE_HOSTILE,

	//Attack action
	DOTA_CURSOR_ACTION_ATTACK,
	DOTA_CURSOR_ACTION_ATTACK_FRIENDLY,
	DOTA_CURSOR_ACTION_ATTACK_HOSTILE,

	//cast action
	DOTA_CURSOR_ACTION_CAST,
	DOTA_CURSOR_ACTION_CAST_FRIENDLY,
	DOTA_CURSOR_ACTION_CAST_HOSTILE,

	DOTA_CURSOR_LAST
};

class C_DOTAPlayer : public C_BasePlayer
{
public:
	DECLARE_CLASS( C_DOTAPlayer, C_BasePlayer );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();
	DECLARE_INTERPOLATION();

	C_DOTAPlayer();
	~C_DOTAPlayer();

	static C_DOTAPlayer* GetLocalDOTAPlayer();

	virtual const QAngle& GetRenderAngles();
	virtual void UpdateClientSideAnimation();
	virtual void PostDataUpdate( DataUpdateType_t updateType );
	virtual void OnDataChanged( DataUpdateType_t updateType );
	virtual bool CreateMove( float flInputSampleTime, CUserCmd *pCmd );
	
	//CAMERA
	virtual Vector		 EyePosition();
	virtual const QAngle &EyeAngles();
	virtual float		GetFOV( void ) const;	
	virtual int			GetDefaultFOV( void ) const;
	
	void	ProcessMouseClick( vgui::MouseCode code, bool bMiniMap );
	bool	ProcessCastClick( vgui::MouseCode code, bool bMiniMap );
	bool	ProcessItemDrop( vgui::MouseCode code );
	bool	ProcessItemSell( );

	void	SetClickBehavior( CLICK_BEHAVIORS ClickBehavior );
	CLICK_BEHAVIORS GetClickBehaviors( void ) { return m_ActiveClickBehavior; }

	CBaseEntity *GetQueryUnit( void ) { return m_hQueryUnit.Get(); }

	int			 GetNumSelectedUnits();
	CBaseEntity *GetSelectedUnit( int iPosition = 0 );
	int			 GetSelectedUnitEntIndex( int iPosition =  0 );
	void		 CycleSelectedUnits();
	void		 CycleToUnit( int iPosition );

	CBaseEntity *GetAssignedHero( void ) { return m_hAssignedHero.Get(); }
	void SetAssignedHero( CBaseEntity *pEnt ) { m_hAssignedHero = pEnt; }

	void	SetQueryUnit( CBaseEntity *pEnt );


	void	SetActiveAbility( CBaseEntity *pAbility ) { m_hActiveAbility = pAbility; }
	CBaseEntity *GetActiveAbility( void ) { return m_hActiveAbility; }


	void	SelectUnit( int entindex, bool bAddToGroup );
	void	DeselectUnit( int entindex );
	bool	IsUnitSelected( int entindex );

	void	CheckMouseMove( void );

	int		GetGoldInPurse( void ) { return m_iGoldPurse; }

	void	PrepareUnitOrders( int iOrderType, int iOrderTarget = 0, Vector vOrderPosition = vec3_origin, int iAbilityIndex = 0, bool bCurrentUnitOnly = false );
	void	PrepareUnitInvalidOrders( int iOrderType, int iUnitID, int iOrderTarget = 0, Vector vOrderPosition = vec3_origin, int iAbilityIndex = 0 );
	void	ConfirmOrder( void );

	vgui::HCursor GetValidCursor( void );

	virtual bool ShouldRegenerateOriginFromCellBits() const;
	
	CUtlReference<CNewParticleEffect> m_hClickEffect;
	CUtlReference<CNewParticleEffect> m_hSelectEffect;

// Called by shared code.
public:

	bool ShouldDraw();

	int m_iMinimapMove;

	CLICK_BEHAVIORS m_ActiveClickBehavior;

	float m_flCenterTime;
	int m_iConfirmationIndex;

	bool m_bCenterOnHero;

private:

	void CreateClickEffect( const Vector& vPosition, const Vector& vColor );
	void CreateSelectEffect( C_DOTA_BaseNPC *pSelectedNPC, const Vector& vColor );

	void PrepareUnitOrdersBase( int iOrderType, int iOrderTarget, Vector vOrderPosition, int iAbilityIndex );

	C_DOTAPlayer( const C_DOTAPlayer & );

	CNetworkVar( Vector, m_vecStartingPosition );

	CNetworkHandle( CBaseEntity, m_hAssignedHero );

	CNetworkVar( int, m_iGoldPurse );

	EHANDLE	m_hActiveAbility;

	CUnitOrders m_unitorders; 

	CUtlVector< int > m_nSelectedUnits;
	
	EHANDLE m_hQueryUnit;
};

#define CDOTAPlayer C_DOTAPlayer	//FIXME: Lovely naming job between server and client here...

inline C_DOTAPlayer* ToDOTAPlayer( CBaseEntity *pPlayer )
{
	if ( pPlayer == NULL )
		return NULL;

	Assert( dynamic_cast< C_DOTAPlayer* >( pPlayer ) != NULL );
	return static_cast< C_DOTAPlayer* >( pPlayer );
}

inline bool IsLocalPlayerInNoClip( void )
{
	C_DOTAPlayer *pPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();

	if ( pPlayer )
	{
		return pPlayer->GetMoveType() == MOVETYPE_NOCLIP;
	}

	return false;
}

inline CBaseEntity *GetLocalPlayerSelectedUnit( void )
{
	if ( CDOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return NULL;

	return CDOTAPlayer::GetLocalDOTAPlayer()->GetSelectedUnit();
}

inline CBaseEntity *GetLocalPlayerQueryUnit( void )
{
	if ( CDOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return NULL;

	return CDOTAPlayer::GetLocalDOTAPlayer()->GetQueryUnit();
}

inline void SetLocalPlayerQueryUnit( CBaseEntity *pEnt )
{
	if ( CDOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return;

	CDOTAPlayer::GetLocalDOTAPlayer()->SetQueryUnit( pEnt );
}

#endif // C_DOTA_PLAYER_H
