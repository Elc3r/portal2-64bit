//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================

#include "cbase.h"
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
#include "in_buttons.h"
#include "c_dota_player.h"
#include "clientmode_dota.h"
#include "c_dota_base_ability.h"
#include "c_dota_npc_base.h"
#include "c_dota_npc_hero.h"
#include "dota_button.h"
#include "c_dota_player_resource.h"
#include "dota_filled_image.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudDOTAHeroActions : public CHudElement, public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudDOTAHeroActions, vgui::EditablePanel );

public:
	CHudDOTAHeroActions( const char *pElementName );

	virtual bool ShouldDraw( void );
	//	virtual void FireGameEvent( IGameEvent * event );
	virtual void Paint( void );

	virtual void OnTick( void );

	virtual void LevelInit( void );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	virtual void OnCommand( const char* command );

	void	SetupAbilityButtons( void );

	CDOTAButton *GetButton( int iIndex ) { return m_pAbilityButton[iIndex]; }
		
private:

	CDOTAButton *m_pAbilityButton[DOTA_DEFAULT_MAX_NUMBER_ABILITIES];
	vgui::ImagePanel *m_pAbilityImageCover[DOTA_DEFAULT_MAX_NUMBER_ABILITIES];
	CDOTAFilledImage *m_pAbilityImageCoverMana[DOTA_DEFAULT_MAX_NUMBER_ABILITIES];

	int m_nAbilityMaterial[DOTA_DEFAULT_MAX_NUMBER_ABILITIES];

	CDOTAButton *m_pAbilityLearnModeButton;
	vgui::ImagePanel *m_pBackground;
	CDOTAFilledImage *m_pAbilityLearnModeCover;

	bool m_bLearnMode;
};

DECLARE_HUDELEMENT( CHudDOTAHeroActions );


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudDOTAHeroActions::CHudDOTAHeroActions( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudDOTAHeroActions" )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	vgui::SETUP_PANEL( this );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 100 );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );

	for ( int i = 0 ; i < DOTA_DEFAULT_MAX_NUMBER_ABILITIES ; i++ )
	{
		m_pAbilityButton[i] = new CDOTAButton( this, VarArgs( "AbilityButton_%d", i ) );

		m_pAbilityImageCover[i] = new vgui::ImagePanel( this, VarArgs( "AbilityUnlearned_%d", i ) );
		m_pAbilityImageCoverMana[i] = new CDOTAFilledImage( this, VarArgs( "AbilityMana_%d", i ) );

		m_pAbilityButton[i]->AddActionSignalTarget( this );
		m_pAbilityButton[i]->SetCommand( "castability" );
	}

	m_pBackground = new vgui::ImagePanel( this, "AbilityBackground" );

	m_pAbilityLearnModeButton = new CDOTAButton( this, "AbilityLearnModeButton" );
	m_pAbilityLearnModeButton->AddActionSignalTarget( this );
	m_pAbilityLearnModeButton->SetCommand( "learn" );

	m_pAbilityLearnModeCover = new CDOTAFilledImage( this, "AbilityLearnModeButtonCover" );
}


void CHudDOTAHeroActions::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/HUD_ActionPanel.res" );
	
	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );

	m_bLearnMode = false;

	if( m_pBackground )
	{
		m_pBackground->SetMouseInputEnabled( false );
	}

	if( m_pAbilityLearnModeCover )
	{
		m_pAbilityLearnModeCover->SetMouseInputEnabled( false );
	}
}

void CHudDOTAHeroActions::LevelInit( void )
{
	CHudElement::LevelInit();

	m_bLearnMode = false;

	Q_memset( m_nAbilityMaterial, 0, sizeof( m_nAbilityMaterial ) );

	for ( int i = 0 ; i < DOTA_DEFAULT_MAX_NUMBER_ABILITIES ; i++ )
	{
		if ( m_pAbilityButton[i] )
		{
			m_pAbilityButton[i]->Reset();
			m_pAbilityButton[i]->SetUsesMana( true );
			m_pAbilityButton[i]->SetUsesCooldown( true );
		}

		if ( m_pAbilityImageCover[i] )
		{
			m_pAbilityImageCover[i]->SetImage( "hud/ui_skill_notlearned" );
			m_pAbilityImageCover[i]->SetMouseInputEnabled( false );
		}
	}
}

void CHudDOTAHeroActions::SetupAbilityButtons( void )
{
	if ( C_DOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return;

	if ( IsVisible() == false )
		return;

	C_DOTA_BaseNPC *pControlledUnit = ToDOTABaseNPC( GetLocalPlayerSelectedUnit() );

	if ( pControlledUnit && pControlledUnit->IsControllableByPlayer( GetLocalPlayerIndex() ) )
	{
		for ( int i = 0; i < DOTA_DEFAULT_MAX_NUMBER_ABILITIES; i++ )
		{
			C_DOTABaseAbility *pAbility = pControlledUnit->GetAbility( i );

			if ( pAbility == NULL )
				continue;

			pAbility->SetButton( m_pAbilityButton[i] );
			pAbility->PrepareButton( m_bLearnMode, i );

			if ( m_pAbilityImageCover[i] )
			{
				if( m_bLearnMode )
				{
					C_DOTA_BaseNPC_Hero *pHero = (C_DOTA_BaseNPC_Hero*)pControlledUnit;

					if ( pAbility->CanAbilityBeUpgraded() && pHero->GetAbilityPoints() > 0 )
					{
						m_pAbilityImageCover[i]->SetImage( "hud/ui_skill_ready" );
					}
					else
					{
						m_pAbilityImageCover[i]->SetImage( "hud/ui_skill_notready" );
					}
				}
				else
				{
					if ( pAbility->GetLevel() > 0 && !pAbility->IsItem() )
					{
						if( pAbility->AbilityReady() )
						{
							m_pAbilityImageCover[i]->SetImage( "hud/ui_skill_ready" );
						}
						else
						{
							m_pAbilityImageCover[i]->SetImage( "hud/ui_skill_notready" );
						}
					}
					else
					{
						m_pAbilityImageCover[i]->SetImage( "hud/ui_skill_notlearned" );
					}
				}
			}

			if ( m_pAbilityImageCoverMana[i] )
			{
				float flFraction = RemapValClamped( pControlledUnit->GetMana(), 0, pAbility->GetManaCost(), 0, 1.0f );

				if ( pAbility->IsOwnersManaEnough() )
				{
					flFraction = 0.0f;
				}

				m_pAbilityImageCoverMana[i]->SetFraction( flFraction );
			}
			
		}

		if ( pControlledUnit->IsHero() )
		{
			C_DOTA_BaseNPC_Hero *pHero = dynamic_cast<C_DOTA_BaseNPC_Hero*>( pControlledUnit );

			if ( pHero )
			{
				char szStatStatus[512];
				wchar_t szStatus[512];
				szStatus[0] = '\0';

				if ( pHero->GetAbilityPoints() )
				{
					Q_snprintf( szStatStatus, sizeof( szStatStatus ), "%d", pHero->GetAbilityPoints() );
				}
				else
				{
					Q_snprintf( szStatStatus, sizeof( szStatStatus ), " ", pHero->GetAbilityPoints() );
				}

				g_pVGuiLocalize->ConvertANSIToUnicode( szStatStatus, szStatus, sizeof( szStatus ) );

				m_pAbilityLearnModeButton->SetTooltipText( "#DOTA_LearnAbilities" );
				m_pAbilityLearnModeButton->SetText( szStatus );
				m_pAbilityLearnModeButton->SetVisible( true );

				if ( m_bLearnMode )
				{
					m_pAbilityLearnModeButton->SetTexture( "vgui/hud/ui_skill_learn");
					m_pAbilityLearnModeCover->SetFraction( 0.0f );
				}
				else
				{
					m_pAbilityLearnModeButton->SetTexture( "vgui/hud/ui_skill_closedbook");

					if( pHero->GetAbilityPoints() )
					{
						m_pAbilityLearnModeCover->SetTexture( "vgui/hud/ui_skill_ready" );
					}
					else
					{
						m_pAbilityLearnModeCover->SetTexture( "vgui/hud/ui_skill_notready" );
					}
					
					m_pAbilityLearnModeCover->SetFraction( 1.0f );
				}
				
				m_pAbilityLearnModeButton->SetDefaultColor( Color( 255, 255, 255, 255 ), Color( 0, 0, 0, 0 ) );
				m_pAbilityLearnModeButton->SetArmedColor( Color( 255, 255, 255, 255 ), Color( 0, 0, 0, 75 ) );
			}
		}
		else
		{
			m_pAbilityLearnModeButton->SetVisible( false );
		}
	}
}


void CHudDOTAHeroActions::OnTick( void )
{
	for ( int i = 0 ; i < DOTA_DEFAULT_MAX_NUMBER_ABILITIES ; i++ )
	{
		if ( m_pAbilityButton[i] )
		{
			m_pAbilityButton[i]->SetVisible( false );
			m_pAbilityButton[i]->SetMouseClickEnabled( MOUSE_RIGHT, false );
			m_pAbilityButton[i]->SetMouseClickEnabled( MOUSE_LEFT, true );
			m_pAbilityButton[i]->SetDefaultColor( Color( 255, 255, 255, 255 ), Color( 0, 0, 0, 0 ) );
			m_pAbilityButton[i]->SetArmedColor( Color( 255, 255, 255, 255 ), Color( 0, 0, 0, 75 ) );
		}
	}

	SetupAbilityButtons();
}

void CHudDOTAHeroActions::OnCommand( const char* command )
{
	if ( C_DOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return;

//	C_DOTAPlayer::GetLocalDOTAPlayer()->EmitSound( "General.SelectUI" );

	if ( FStrEq( command, "learn" ) )
	{
		m_bLearnMode = !m_bLearnMode;
	}
	else
	{
		C_DOTA_BaseNPC *pControlledUnit = ToDOTABaseNPC( GetLocalPlayerSelectedUnit() );

		if ( pControlledUnit == NULL || pControlledUnit->IsControllableByPlayer( GetLocalPlayerIndex() ) == false )
			return;

		int iIndex = atoi(command);
	
		if ( m_bLearnMode && pControlledUnit && pControlledUnit->GetAbility( iIndex ) )
		{
			C_DOTAPlayer::GetLocalDOTAPlayer()->PrepareUnitOrders( DOTA_UNIT_ORDER_TRAIN_ABILITY, 0, vec3_origin, pControlledUnit->GetAbility( iIndex )->entindex() );
			C_DOTAPlayer::GetLocalDOTAPlayer()->EmitSound( "General.AbilityLearned" );
			C_DOTA_BaseNPC_Hero *pHero = dynamic_cast<C_DOTA_BaseNPC_Hero*>(  pControlledUnit );

			if ( pHero && pHero->GetAbilityPoints() == 1 )
			{
				m_bLearnMode = false;
			}
		}
		else if ( m_bLearnMode == false )
		{
			if ( pControlledUnit && pControlledUnit->GetAbility( iIndex ) && pControlledUnit->GetAbility( iIndex )->AbilityReady() == true && pControlledUnit->GetAbility( iIndex )->CanBeExecuted() == true )
			{
				//Don't need a target for this ability to work, so just let it be cast.
				if ( pControlledUnit->GetAbility( iIndex )->GetBehavior() & DOTA_ABILITY_BEHAVIOR_NO_TARGET )
				{
					C_DOTAPlayer::GetLocalDOTAPlayer()->PrepareUnitOrders( DOTA_UNIT_ORDER_CAST_NO_TARGET, 0, vec3_origin, pControlledUnit->GetAbility( iIndex )->entindex() );
				}
				else
				{
					C_DOTAPlayer::GetLocalDOTAPlayer()->SetClickBehavior( DOTA_CLICK_BEHAVIOR_CAST );
					C_DOTAPlayer::GetLocalDOTAPlayer()->SetActiveAbility( pControlledUnit->GetAbility( iIndex ) );
				}
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CHudDOTAHeroActions::ShouldDraw( void )
{
	if ( C_DOTAPlayer::GetLocalDOTAPlayer() && g_pDOTAPlayerResource->HasPickedHero( GetLocalPlayerIndex() ) == false )
		return false;

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDOTAHeroActions::Paint( void )
{
	// fill the screen
	int iWidth, iTall;
	GetSize(iWidth, iTall);
	SetSize( iWidth, iTall );
}

void ABILITY_Execute( const CCommand &args )
{
	if ( args.ArgC() != 2 )
		return;

	CHudDOTAHeroActions *pActionPanel = (CHudDOTAHeroActions*)GET_HUDELEMENT( CHudDOTAHeroActions );

	if ( pActionPanel )
	{
		int iIndex = atoi( args[1] );	

		if ( pActionPanel->GetButton( iIndex ) )
		{
			pActionPanel->GetButton( iIndex )->DoClick();
		}
	}
}

static ConCommand ability_execute( "dota_ability_execute", ABILITY_Execute );


void UNIT_HoldPosition( const CCommand &args )
{
	if ( C_DOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return;

	C_DOTAPlayer::GetLocalDOTAPlayer()->PrepareUnitOrders( DOTA_UNIT_ORDER_HOLD_POSITION );
}

static ConCommand HoldPosition( "dota_hold", UNIT_HoldPosition );