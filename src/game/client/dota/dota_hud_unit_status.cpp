//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================

#include "cbase.h"
#include "fmtstr.h"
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


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;


DECLARE_HUDELEMENT( CHudDOTAUnitStatus );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudDOTAUnitStatus::CHudDOTAUnitStatus( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudUnitStatus" )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	vgui::SETUP_PANEL( this );

//	vgui::ivgui()->AddTickSignal( GetVPanel(), 50 );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );

	m_pUnitPortrait = new CDOTA_Model_Panel( this, "UnitPortraitModel" );

	m_pHealthBar = new CDOTAFilledImage( this, "UnitHealth" );
	m_pHealthBarGlow = new CDOTAFilledImage( this, "UnitHealthAdditive" );
	m_pHealthBarGlowCapLeft = new CDOTAFilledImage( this, "UnitHealthAdditiveCapLeft" );
	m_pHealthBarGlowCapRight = new CDOTAFilledImage( this, "UnitHealthAdditiveCapRight" );
	m_pManaBar = new CDOTAFilledImage( this, "UnitMana" );
	m_pManaBarGlow = new CDOTAFilledImage( this, "UnitManaAdditive" );
	m_pManaBarGlowCapLeft = new CDOTAFilledImage( this, "UnitManaAdditiveCapLeft" );
	m_pManaBarGlowCapRight = new CDOTAFilledImage( this, "UnitManaAdditiveCapRight" );
	m_pXPBar = new CDOTAFilledImage( this, "UnitXPBar" );
	m_pXPBarGlow = new CDOTAFilledImage( this, "UnitXPBarAdditive" );
	m_pXPBarGlowCap = new CDOTAFilledImage( this, "UnitXPBarAdditiveCapLeft" );

	m_pHealthRegenLabel = new Label( this, "UnitHealthRegenLabel", "" );
	m_pManaRegenLabel = new Label( this, "UnitManaRegenLabel", "" );

	ListenForGameEvent( "dota_player_update_selected_unit" );
}

void CHudDOTAUnitStatus::FireGameEvent( IGameEvent * event )
{
	const char *eventname = event->GetName();

	if ( Q_strcmp( "dota_player_update_selected_unit", eventname ) == 0 )
	{
		UpdatePortrait();
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDOTAUnitStatus::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( GetControlFileName() );

	m_HealthRegenColor = m_pHealthRegenLabel ? m_pHealthRegenLabel->GetFgColor() : Color(0,0,0);
	m_ManaRegenColor = m_pManaRegenLabel ? m_pManaRegenLabel->GetFgColor() : Color(0,0,0);

	m_HealthBarWidth = m_pHealthBar ? m_pHealthBar->GetWide() : 0;
	m_ManaBarWidth = m_pManaBar ? m_pManaBar->GetWide() : 0;

	UpdatePortrait();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CHudDOTAUnitStatus::ShouldDraw( void )
{
	if ( C_DOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return false;

	if ( !C_DOTAPlayer::GetLocalDOTAPlayer()->GetAssignedHero() )
		return false;

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : nValue - 
//			**pszText - 
//			nLength - 
// Output : Returns true if we need to print, otherwise return false
//-----------------------------------------------------------------------------
void CHudDOTAUnitStatus::CreateBonusOrPenaltyString( int nValue, wchar_t *pszText, size_t nLength )
{
	// Do we need to print anything?
	if ( nValue == 0 )
	{
		pszText[0] = '\0';
		return;
	}

	wchar_t szValue[64];
	_snwprintf( szValue, sizeof( szValue ) / sizeof( wchar_t ), L"%d", nValue );
	if ( nValue < 0 )
	{
		g_pVGuiLocalize->ConstructString( pszText, nLength, g_pVGuiLocalize->Find( "#DOTA_PENALTY" ), 2, szValue );
	}
	else
	{
		g_pVGuiLocalize->ConstructString( pszText, nLength, g_pVGuiLocalize->Find( "#DOTA_BONUS" ), 2, szValue );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDOTAUnitStatus::Paint( void )
{
	// fill the screen
	int iWidth, iTall;
	GetSize(iWidth, iTall);
	SetSize( iWidth, iTall );

	SetBgColor( Color( 0, 0, 0, 0 ) );
	SetFgColor( Color( 0, 0, 0, 0 ) );

	static float fPulse = 0.0f;
	fPulse += gpGlobals->frametime * 4;

	C_DOTAPlayer *pDotaPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();

	if ( pDotaPlayer == NULL )
		return;

	C_DOTA_BaseNPC *pBaseNPC = ToDOTABaseNPC( GetUnit() );

	if ( pBaseNPC == NULL )
		return;

	if ( m_pHealthBar )
	{
		if ( pBaseNPC->IsAlive() )
		{
			int iHealthWidth = m_pHealthBar->GetWide() * pBaseNPC->HealthFraction();

			m_pHealthBar->SetFraction( pBaseNPC->HealthFraction() );
			m_pHealthBarGlow->SetFraction( pBaseNPC->HealthFraction() );

			int iGlowX, iGlowY, iGlowWide, iGlowTall;
			m_pHealthBarGlow->GetBounds( iGlowX, iGlowY, iGlowWide, iGlowTall );

			int iGlowCapX, iGlowCapY, iGlowCapWide, iGlowCapTall;
			m_pHealthBarGlowCapLeft->GetBounds( iGlowCapX, iGlowCapY, iGlowCapWide, iGlowCapTall );

			m_pHealthBarGlowCapLeft->SetPos( iGlowX - iGlowCapWide, iGlowY );
			m_pHealthBarGlowCapRight->SetPos( iGlowX + iHealthWidth, iGlowY );

			m_pHealthBar->SetVisible( true );
			m_pHealthBarGlow->SetVisible( true );
			m_pHealthBarGlowCapLeft->SetVisible( true );
			m_pHealthBarGlowCapRight->SetVisible( true );

			SetDialogVariable( "healthlabel", CFmtStr( "%d / %d", (int)pBaseNPC->GetHealth(), (int)pBaseNPC->GetMaxHealth() ) );
			SetDialogVariable( "healthregenlabel", pBaseNPC->GetHealth() != pBaseNPC->GetMaxHealth() ? CFmtStr( " %01.01f health / sec", pBaseNPC->GetHealthThinkRegen() ) : "" );

			Color baseColor = m_pHealthRegenLabel->GetFgColor();
			if ( pBaseNPC->GetModifierManager()->GetModifier_Constant_Additive( MODIFIER_PROPERTY_HEALTH_REGEN_CONSTANT ) || 
				 pBaseNPC->GetModifierManager()->GetModifier_Constant_Additive( MODIFIER_PROPERTY_HEALTH_REGEN_PERCENTAGE ) )
			{
				baseColor[0] = m_HealthRegenColor[0] + ( ( 255 - m_HealthRegenColor[0] ) * abs( sin( fPulse ) ) );
				baseColor[1] = m_HealthRegenColor[1] + ( ( 255 - m_HealthRegenColor[1] ) * abs( sin( fPulse ) ) );
				baseColor[2] = m_HealthRegenColor[2] + ( ( 255 - m_HealthRegenColor[2] ) * abs( sin( fPulse ) ) );
			}
			else
			{
				baseColor = m_HealthRegenColor;
			}
			m_pHealthRegenLabel->SetFgColor( baseColor );
		}
		else
		{
			m_pHealthBar->SetVisible( false );
			m_pHealthBarGlow->SetVisible( false );
			m_pHealthBarGlowCapLeft->SetVisible( false );
			m_pHealthBarGlowCapRight->SetVisible( false );

			if ( pBaseNPC->IsHero() )
			{
				C_DOTA_BaseNPC_Hero *pHero = dynamic_cast<C_DOTA_BaseNPC_Hero *> ( pBaseNPC );

				if ( pHero )
				{
					m_pHealthBar->SetFraction( 0 );

					wchar_t string[1024];
					wchar_t time[64];

					int iSeconds = ceil(pHero->GetRespawnTime() - gpGlobals->curtime );

					_snwprintf( time, sizeof( time ) / sizeof( wchar_t ), L"%d", iSeconds );
					g_pVGuiLocalize->ConstructString( string, sizeof( string ), g_pVGuiLocalize->Find("#DOTA_RespawnTime"), 2, time );

					SetDialogVariable( "healthlabel", CFmtStr( "0 / %d", (int)pBaseNPC->GetMaxHealth() ) );
					SetDialogVariable( "healthregenlabel", string );
				}
			}
		}
	}

	if ( m_pManaBar )
	{
		if ( pBaseNPC->GetMaxMana() == 0 )
		{
			SetDialogVariable( "manalabel", " " );
			SetDialogVariable( "manaregenlabel", "" );

			if ( m_pManaBar->IsVisible() )
			{
				m_pManaBar->SetVisible( false );
			}
		}
		else
		{
			float flFraction = pBaseNPC->ManaFraction();

			m_pManaBar->SetFraction( flFraction );

			SetDialogVariable( "manalabel", CFmtStr( "%d / %d", (int)pBaseNPC->GetMana(), (int)pBaseNPC->GetMaxMana() ) );
			SetDialogVariable( "manaregenlabel", pBaseNPC->GetMana() != pBaseNPC->GetMaxMana() ? CFmtStr( "%01.01f mana / sec", pBaseNPC->GetManaThinkRegen() ) : "" );

			Color baseColor = m_pManaRegenLabel->GetFgColor();
			if ( pBaseNPC->GetModifierManager()->GetModifier_Constant_Additive( MODIFIER_PROPERTY_MANA_REGEN_CONSTANT ) )
			{
				baseColor[0] = m_ManaRegenColor[0] + ( ( 255 - m_ManaRegenColor[0] ) * abs( sin( fPulse ) ) );
				baseColor[1] = m_ManaRegenColor[1] + ( ( 255 - m_ManaRegenColor[1] ) * abs( sin( fPulse ) ) );
				baseColor[2] = m_ManaRegenColor[2] + ( ( 255 - m_ManaRegenColor[2] ) * abs( sin( fPulse ) ) );
			}
			else
			{
				baseColor = m_ManaRegenColor;
			}
			m_pManaRegenLabel->SetFgColor( baseColor );

			if ( m_pManaBar->IsVisible() == false)
			{
				m_pManaBar->SetVisible( true );
			}
		}

		m_pManaBarGlow->SetFraction( m_pManaBar->GetFraction() );

		int iGlowX, iGlowY, iGlowWide, iGlowTall;
		m_pManaBarGlow->GetBounds( iGlowX, iGlowY, iGlowWide, iGlowTall );

		int iGlowCapX, iGlowCapY, iGlowCapWide, iGlowCapTall;
		m_pManaBarGlowCapLeft->GetBounds( iGlowCapX, iGlowCapY, iGlowCapWide, iGlowCapTall );

		m_pManaBarGlowCapLeft->SetPos( iGlowX - iGlowCapWide, iGlowY );
		m_pManaBarGlowCapRight->SetPos( iGlowX + (iGlowWide * m_pManaBar->GetFraction()), iGlowY );
	}
	
	wchar_t string[1024];
	wchar_t value[64];

	SetDialogVariable( "UnitName", g_pVGuiLocalize->Find( pBaseNPC->GetUnitName() ) );

	int iDamageAverage = floor( (pBaseNPC->GetDamageMin() + pBaseNPC->GetDamageMax()) * 0.5 );
	SetDialogVariable( "unitdamage", iDamageAverage );

	CreateBonusOrPenaltyString( pBaseNPC->GetDamageBonus(), &string[0], sizeof( string ) );
	SetDialogVariable( "unitdamagebonus", string );

	g_pVGuiLocalize->ConstructString( string, sizeof( string ), g_pVGuiLocalize->Find("#DOTA_DAMAGE"), 1, value );
	SetDialogVariable( "unitdamagelabel", string );

	// Armor.
	SetDialogVariable( "unitarmor", (int)pBaseNPC->GetFinalArmorValue() );
	g_pVGuiLocalize->ConstructString( string, sizeof( string ), g_pVGuiLocalize->Find("#DOTA_ARMOR"), 1, value );
	SetDialogVariable( "unitarmorlabel", string );

	if ( pBaseNPC->IsHero() )
	{
		C_DOTA_BaseNPC_Hero *pHero = dynamic_cast<C_DOTA_BaseNPC_Hero *> ( pBaseNPC );

		// Damage.
		if ( pHero )
		{
			if ( m_pXPBar )
			{
				if ( pHero->GetLevel() == DOTA_DEFAULT_MAX_LEVEL )
				{
					m_pXPBar->SetFraction( 1.0f );
				}
				else
				{
					float flFraction = pHero->GetCurrentXP() / pHero->GetNeededXPToLevel();
					m_pXPBar->SetFraction( flFraction );
				}

				m_pXPBarGlow->SetFraction( m_pXPBar->GetFraction() );

				int iGlowX, iGlowY, iGlowWide, iGlowTall;
				m_pXPBarGlow->GetBounds( iGlowX, iGlowY, iGlowWide, iGlowTall );

				bool bGlow = (m_pXPBarGlow->GetFraction() * iGlowTall) < m_pXPBarGlowCap->GetTall();

				if ( m_pXPBarGlowCap->IsVisible() == bGlow )
				{
					m_pXPBarGlowCap->SetVisible( !bGlow  );
				}
			
				m_pXPBarGlowCap->SetPos( iGlowX, (iGlowY - m_pXPBarGlowCap->GetTall() + 1) + (iGlowTall * (1.0 - m_pXPBar->GetFraction())));
			}

			// Level.
			SetDialogVariable( "unitlevel", pHero->GetLevel() );

			// Strength.
			SetDialogVariable( "unitstrength", (int)pHero->GetStrength() );
			g_pVGuiLocalize->ConstructString( string, sizeof( string ), g_pVGuiLocalize->Find("#DOTA_STR"), 1, value );
			SetDialogVariable( "unitstrengthlabel", string );

			// Agility.
			SetDialogVariable( "unitagility", (int)pHero->GetAgility() );
			g_pVGuiLocalize->ConstructString( string, sizeof( string ), g_pVGuiLocalize->Find("#DOTA_AGI"), 1, value );
			SetDialogVariable( "unitagilitylabel", string );

			// Intellect.
			SetDialogVariable( "unitintellect", (int)pHero->GetIntellect() );
			g_pVGuiLocalize->ConstructString( string, sizeof( string ), g_pVGuiLocalize->Find("#DOTA_INT"), 1, value );
			SetDialogVariable( "unitintellectlabel", string );
		}
	}
	else
	{
		SetDialogVariable( "unitlevel", "" );
		SetDialogVariable( "unitstrength", "" );
		SetDialogVariable( "unitstrengthlabel", "" );
		SetDialogVariable( "unitagility", "" );
		SetDialogVariable( "unitagilitylabel", "" );
		SetDialogVariable( "unitintellect", "" );
		SetDialogVariable( "unitintellectlabel", "" );
	}
}

void CHudDOTAUnitStatus::UpdatePortrait( void )
{
	if ( m_pUnitPortrait )
	{
		C_DOTAPlayer *pDotaPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();

		if ( pDotaPlayer == NULL )
			return;

		C_DOTA_BaseNPC *pBaseNPC = ToDOTABaseNPC( GetUnit() );

		if ( pBaseNPC )
		{
			const model_t *model = pBaseNPC->GetModel();
			const char *pModelName = modelinfo->GetModelName( model );
			m_pUnitPortrait->SetModel( pModelName );
		}

		Color color = g_pDOTAPlayerResource->GetPlayerColor( C_DOTAPlayer::GetLocalDOTAPlayer() );

		m_pUnitPortrait->SetModelAnim( "ACT_DOTA_IDLE" );
		m_pUnitPortrait->SetBgColor( color );
	}
}

CBaseEntity * CHudDOTAUnitStatus::GetUnit( void )
{
	return GetLocalPlayerSelectedUnit();
}