//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef C_DOTA_NPC_HERO_H
#define C_DOTA_NPC_HERO_H
#ifdef _WIN32
#pragma once
#endif

#include "hud.h"
#include "hudelement.h"
#include <vgui_controls/Panel.h>
#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>
#include "vgui_controls/EditablePanel.h"

class C_DOTA_BaseNPC_Hero : public C_DOTA_BaseNPC
{
	DECLARE_CLASS( C_DOTA_BaseNPC_Hero, C_DOTA_BaseNPC );

public:

	DECLARE_CLIENTCLASS();
	DECLARE_DATADESC();

	C_DOTA_BaseNPC_Hero();
	~C_DOTA_BaseNPC_Hero();

	virtual void OnDataChanged( DataUpdateType_t type );
	virtual void OnPreDataChanged( DataUpdateType_t updateType );
	virtual void OnSetDormant( bool bDormant );
	
	int GetLevel( void ) { return m_iCurrentLevel; }
	float GetCurrentXP( void ) { return m_flCurrentXP; }
	float GetNeededXPToLevel( void ) { return m_flNeededXPToLevel; }
	float GetRespawnTime( void ) { return m_flRespawnTime; }
	int GetAbilityPoints( void ) { return m_iAbilityPoints; }

	float	GetStrength( void );
	float	GetAgility( void );
	float	GetIntellect( void );

	virtual bool IsInventoryEnabled( void ) { return true; } //TODO

protected:

	// Dictionary.
	virtual bool CreateDictionaries();
	virtual void PopulateDictionaries();

private:

	void PopulateTraitsDictionary();

private:

	C_DOTA_BaseNPC_Hero( const C_DOTA_BaseNPC_Hero & ); // not defined, not accessible

	CNetworkVar( float, m_flCurrentXP );
	CNetworkVar( float, m_flNeededXPToLevel );
	CNetworkVar( int,  m_iCurrentLevel );
	CNetworkVar ( int, m_iAbilityPoints ); 

	CNetworkVar( float, m_flRespawnTime );

	CNetworkVar( float, m_flStrengthTotal );
	CNetworkVar( float, m_flAgilityTotal );
	CNetworkVar( float, m_flIntellectTotal );

	bool m_bLifeState;
};



#endif // C_DOTA_NPC_HERO_H
