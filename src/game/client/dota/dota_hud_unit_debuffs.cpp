//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================

#include "cbase.h"
#include "dota_hud_unit_status.h"
#include "iclientmode.h"
#include "dota_in_main.h"
#include "in_buttons.h"
#include "c_dota_player.h"
#include "clientmode_dota.h"
#include "c_dota_npc_base.h"
#include "c_dota_npc_hero.h"
#include "filesystem.h"
#include "c_dota_player_resource.h"
#include "dota_hud_unit_multi.h"
#include "vgui_controls/Tooltip.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;




//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudDOTAUnitSingleDebuff : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudDOTAUnitSingleDebuff, vgui::EditablePanel );

public:
	CHudDOTAUnitSingleDebuff( Panel *parent, CDOTA_Buff *pBuff );

	virtual bool ShouldDraw( void );
	//	virtual void FireGameEvent( IGameEvent * event );
	virtual void Paint( void );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	CDOTA_Buff *m_pBuff;
	CDOTAFilledImage *m_pImage;
	CDOTAFilledImage *m_pBackgroundImage;
};


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudDOTAUnitDebuffs : public CHudElement, public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudDOTAUnitDebuffs, vgui::EditablePanel );

public:
	CHudDOTAUnitDebuffs( const char *pElementName );
	~CHudDOTAUnitDebuffs();

	virtual bool ShouldDraw( void );
	//	virtual void FireGameEvent( IGameEvent * event );
	virtual void Paint( void );
	virtual void OnTick( void );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	
	virtual void SetVisible(bool state);
	
	int IsBuffMissingPanel( CDOTA_Buff *pBuff );

	void ResetBuffs( void );

	void AddBuff( CDOTA_Buff *pBuff );
	void RemoveBuff( CDOTA_Buff *pBuff );

	CHudDOTAUnitSingleDebuff *GetBuffPanel( CDOTA_Buff *pBuff );

private:

	CUtlVector<CHudDOTAUnitSingleDebuff*> m_debuffs;

	CBaseEntity *m_pUnit;
};



//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudDOTAUnitDebuffs::CHudDOTAUnitDebuffs( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudUnitDebuffs" )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	vgui::SETUP_PANEL( this );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 50 );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );

	m_pUnit = NULL;
	ResetBuffs();
}

CHudDOTAUnitDebuffs::~CHudDOTAUnitDebuffs()
{

}

DECLARE_HUDELEMENT( CHudDOTAUnitDebuffs );

void CHudDOTAUnitDebuffs::ResetBuffs( void )
{
	m_debuffs.PurgeAndDeleteElements();
}

void DebuffPanel_AddBuff( CDOTA_Buff *pBuff )
{
	if ( pBuff->GetParent() != GetLocalPlayerSelectedUnit() )
		return;

	CHudDOTAUnitDebuffs *pDebuffPanel = static_cast<CHudDOTAUnitDebuffs*>( GET_HUDELEMENT( CHudDOTAUnitDebuffs ) );

	if ( pDebuffPanel )
	{
		pDebuffPanel->AddBuff( pBuff );
	}
}

void DebuffPanel_RemoveBuff( CDOTA_Buff *pBuff )
{
	if ( pBuff->GetParent() != GetLocalPlayerSelectedUnit() )
		return;

	CHudDOTAUnitDebuffs *pDebuffPanel = static_cast<CHudDOTAUnitDebuffs*>( GET_HUDELEMENT( CHudDOTAUnitDebuffs ) );

	if ( pDebuffPanel )
	{
		pDebuffPanel->RemoveBuff( pBuff );
	}
}

void CHudDOTAUnitDebuffs::AddBuff( CDOTA_Buff *pBuff )
{
	if ( IsBuffMissingPanel( pBuff ) == -1 && (pBuff->IsHidden() == false || pBuff->IsDebuff() == true) )
	{
		CHudDOTAUnitSingleDebuff *pNewPanel = new CHudDOTAUnitSingleDebuff( this, pBuff );

		if ( pNewPanel )
		{
			pNewPanel->InvalidateLayout( true, true );

			if ( pBuff->IsDebuff() )
				m_debuffs.AddToTail( pNewPanel );
			else
				m_debuffs.AddToHead( pNewPanel );
		}

		PlayUISound( "HUD.DebuffAlert" );
	}
}

CHudDOTAUnitSingleDebuff *CHudDOTAUnitDebuffs::GetBuffPanel( CDOTA_Buff *pBuff )
{
	int idx = IsBuffMissingPanel( pBuff );

	if ( idx != -1 )
		return m_debuffs[idx];

	return NULL;
}

void CHudDOTAUnitDebuffs::RemoveBuff( CDOTA_Buff *pBuff )
{
	int idx = IsBuffMissingPanel( pBuff );

	if ( idx != -1 )
	{
		delete m_debuffs[idx];
		m_debuffs.Remove( idx );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDOTAUnitDebuffs::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/HUD_UnitDebuffs.res" );

	//Restart
	ResetBuffs();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CHudDOTAUnitDebuffs::ShouldDraw( void )
{
	bool bShouldDraw = true;

	if ( C_DOTAPlayer::GetLocalDOTAPlayer() == NULL )
		bShouldDraw = false;

	if ( GetLocalPlayerSelectedUnit() == NULL )
		bShouldDraw = false;

	if ( m_pUnit != GetLocalPlayerSelectedUnit() )
	{
		ResetBuffs();
		m_pUnit = GetLocalPlayerSelectedUnit();
	}

	if ( m_debuffs.Count() == 0 )
		bShouldDraw = false;
	
	if ( IsVisible() != bShouldDraw )
	{
		SetVisible( bShouldDraw );
	}

	return bShouldDraw;
}

void CHudDOTAUnitDebuffs::SetVisible( bool state )
{
	BaseClass::SetVisible( state );

	//Restart
	if ( state == false )
	{
		ResetBuffs();
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CHudDOTAUnitDebuffs::IsBuffMissingPanel( CDOTA_Buff *pBuff )
{
	for ( int i = 0; i < m_debuffs.Count(); i++ )
	{
		if ( pBuff == m_debuffs[i]->m_pBuff )
			return i;
	}

	return -1;
}

void CHudDOTAUnitDebuffs::OnTick( void )
{
	if ( GetLocalPlayerSelectedUnit() )
	{
		C_DOTA_BaseNPC *pUnit = static_cast<C_DOTA_BaseNPC*>( GetLocalPlayerSelectedUnit() );

		if ( pUnit )
		{
			for ( int i = 0; i < pUnit->GetModifierManager()->GetBuffCount(); i++ )
			{
				CDOTA_Buff *pBuff = pUnit->GetModifierManager()->GetBuffByIndex( i );

				if ( pBuff && IsBuffMissingPanel( pBuff ) == -1 )
				{
					AddBuff( pBuff );
				}
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDOTAUnitDebuffs::Paint( void )
{
	int sizeX, sizeY;
	GetSize( sizeX, sizeY );

	sizeX = 1;

	for ( int i = 0; i < m_debuffs.Count(); i++ )
	{
		CDOTA_Buff *pBuff = m_debuffs[i]->m_pBuff;

		if ( pBuff && m_debuffs[i]->m_pImage )
		{
			float flDuration = pBuff->GetDuration();
			if ( flDuration == -1 )
			{
				m_debuffs[i]->m_pBackgroundImage->SetFraction( 1.0f );
			}
			else
			{
				float flDieTime = pBuff->GetDieTime();

				float flFraction = 1.0 - ((flDieTime - gpGlobals->curtime) / flDuration);

				m_debuffs[i]->m_pBackgroundImage->SetFraction( flFraction);
			}

			if ( pBuff->IsDebuff() )
				m_debuffs[i]->m_pBackgroundImage->SetBackgroundColor( Color( 255, 0, 0, 255 ) );
			else
				m_debuffs[i]->m_pBackgroundImage->SetBackgroundColor( Color( 0, 175, 0, 255 ) );
		}

		int x, y, wide, tall;
		m_debuffs[i]->GetBounds( x, y, wide, tall );
		m_debuffs[i]->SetPos( wide * ( i * 1.1), y );

		sizeX = wide * ( (i + 1) * 1.1 );
	}

	SetSize( sizeX, sizeY );

	CHudDOTAUnitMulti *pSelectionPanel = static_cast<CHudDOTAUnitMulti*>( GET_HUDELEMENT( CHudDOTAUnitMulti ) );
	
	if ( pSelectionPanel )
	{
		int x, y, wide, tall;
		pSelectionPanel->GetBounds( x, y, wide, tall );
		int myx, myy;
		GetPos( myx, myy );

		SetPos( x + wide, myy );
	}
	
	SetBgColor( Color( 0, 0, 0, 0 ) );
	SetFgColor( Color( 0, 0, 0, 0 ) );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudDOTAUnitSingleDebuff::CHudDOTAUnitSingleDebuff( Panel *parent, CDOTA_Buff *pBuff ) : BaseClass( parent, "HudDOTAUnitSingleDebuff" )
{
	SetParent( parent );

	vgui::SETUP_PANEL( this );

	//	vgui::ivgui()->AddTickSignal( GetVPanel(), 50 );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );

	m_pBuff = pBuff;

	m_pImage = new CDOTAFilledImage( this, "DebuffImage" );
	m_pBackgroundImage = new CDOTAFilledImage( this, "BackgroundImage" );

	if ( m_pBuff )
	{
		m_pImage->SetTexture( m_pBuff->GetTexture() );
	}
	
	if ( GetTooltip() )
	{
		GetTooltip()->SetTooltipDelay(100);
		GetTooltip()->SetText(m_pBuff->GetTooltip() );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDOTAUnitSingleDebuff::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/HUD_UnitSingleDebuff.res" );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CHudDOTAUnitSingleDebuff::ShouldDraw( void )
{
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDOTAUnitSingleDebuff::Paint( void )
{
	// fill the screen
	int iWidth, iTall;
	GetSize( iWidth, iTall);
	SetSize( iWidth, iTall );

	SetBgColor( Color( 36, 36, 36, 255 ) );
	SetFgColor( Color( 36, 36, 36, 255 ) );
}