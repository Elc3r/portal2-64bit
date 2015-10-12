//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "c_AI_BaseNPC.h"
#include "c_dota_npc_base.h"
#include "c_dota_npc_hero.h"

#include "hud.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include "ienginevgui.h"
#include "hudelement.h"
#include <vgui/ILocalize.h>
#include <vgui/ISurface.h>
#include <vgui/IVGUI.h>
#include <vgui_controls/EditablePanel.h>
#include "iclientmode.h"
#include "dota_in_main.h"
#include "dota_minimap.h"
#include "c_dota_player.h"

#include "engine/IVDebugOverlay.h"


#include "death_pose.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

void CAM_CenterHero( const CCommand &args );

using namespace vgui;

IMPLEMENT_CLIENTCLASS_DT( C_DOTA_BaseNPC_Hero, DT_DOTA_BaseNPC_Hero, CDOTA_BaseNPC_Hero )
	RecvPropInt( RECVINFO( m_iCurrentLevel )  ),
	RecvPropFloat( RECVINFO( m_flCurrentXP ) ),
	RecvPropFloat( RECVINFO( m_flNeededXPToLevel ) ),	
	RecvPropTime( RECVINFO( m_flRespawnTime ) ),
	RecvPropInt( RECVINFO( m_iAbilityPoints )  ),
	RecvPropInt( RECVINFO(m_flStrengthTotal) ),
	RecvPropInt( RECVINFO(m_flAgilityTotal) ),
	RecvPropInt( RECVINFO(m_flIntellectTotal) ),
END_RECV_TABLE()

BEGIN_DATADESC( C_DOTA_BaseNPC_Hero )
	DEFINE_FIELD_NOT_SAVED( m_flStrengthTotal,		FIELD_FLOAT ),
	DEFINE_FIELD_NOT_SAVED( m_flAgilityTotal,		FIELD_FLOAT ),
	DEFINE_FIELD_NOT_SAVED( m_flIntellectTotal,		FIELD_FLOAT ),
END_DATADESC()


//-----------------------------------------------------------------------------
// Purpose: Constructor.
//-----------------------------------------------------------------------------
C_DOTA_BaseNPC_Hero::C_DOTA_BaseNPC_Hero()
{
}


//-----------------------------------------------------------------------------
// Purpose: Destructor.
//-----------------------------------------------------------------------------
C_DOTA_BaseNPC_Hero::~C_DOTA_BaseNPC_Hero()
{
}


//-----------------------------------------------------------------------------
// Purpose: Get the current total strength value.
// Output : float - strength value
//-----------------------------------------------------------------------------
float C_DOTA_BaseNPC_Hero::GetStrength( void )
{ 
	return m_flStrengthTotal; 
}


//-----------------------------------------------------------------------------
// Purpose: Get the current total agility value.
// Output : float - agility value
//-----------------------------------------------------------------------------
float C_DOTA_BaseNPC_Hero::GetAgility( void )	
{ 
	return m_flAgilityTotal; 
}


//-----------------------------------------------------------------------------
// Purpose: Get the current total intelligence value.
// Output : float - intelligence value
//-----------------------------------------------------------------------------
float C_DOTA_BaseNPC_Hero::GetIntellect( void ) 
{ 
	return m_flIntellectTotal; 
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : updateType - 
//-----------------------------------------------------------------------------
void C_DOTA_BaseNPC_Hero::OnPreDataChanged( DataUpdateType_t updateType )
{
	BaseClass::OnPreDataChanged( updateType );

	m_bLifeState = IsAlive();
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : type - 
//-----------------------------------------------------------------------------
void C_DOTA_BaseNPC_Hero::OnDataChanged( DataUpdateType_t type )
{
	BaseClass::OnDataChanged( type );

	if ( IsAlive() && m_bLifeState != IsAlive() && C_DOTAPlayer::GetLocalDOTAPlayer() && C_DOTAPlayer::GetLocalDOTAPlayer()->GetAssignedHero() == this )
	{
		m_bLifeState = IsAlive();

		CCommand args;
		args.Tokenize( "hero reset");
		CAM_CenterHero( args );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : bDormant - 
//-----------------------------------------------------------------------------
void C_DOTA_BaseNPC_Hero::OnSetDormant( bool bDormant )
{
	BaseClass::OnSetDormant( bDormant );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool C_DOTA_BaseNPC_Hero::CreateDictionaries()
{
	char szTempName[256];

	// Trait dictionary.
	V_snprintf( szTempName, sizeof( szTempName ), "%s_Traits", GetUnitName() );
	m_pDicts[DOTA_DICT_TRAITS] = DotaDictMgr()->CreateDictionary( szTempName );
	if ( !m_pDicts[DOTA_DICT_TRAITS] )
		return false;

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
void C_DOTA_BaseNPC_Hero::PopulateDictionaries()
{
	// Create entries for the trait dictionary.
	PopulateTraitsDictionary();
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
void C_DOTA_BaseNPC_Hero::PopulateTraitsDictionary()
{
	// Populate the hero trait dictionary on the client side.
	CDotaDict *pDict = m_pDicts[DOTA_DICT_TRAITS];
	if ( !pDict )
		return;

	// Attributes.
	pDict->CreateEntry( this, "m_flStrengthTotal", "Strength" );
	pDict->CreateEntry( this, "m_flAgilityTotal", "Agility" );
	pDict->CreateEntry( this, "m_flIntellectTotal", "Intellect" );
}
