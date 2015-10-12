#include "cbase.h"
#include "asw_hud_money.h"
#include "hud.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include <KeyValues.h>
#include <vgui/ISurface.h>
#include <vgui/ISystem.h>
#include <vgui_controls/AnimationController.h>
#include <vgui/ILocalize.h>
#include "asw_hudelement.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "c_asw_marine.h"
#include "hud_numericdisplay.h"
#include "hudelement.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/EditablePanel.h>
#include "asw_hud_floating_number.h"
#include "engine/IEngineSound.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "asw_persistent_marines.h"
#include "asw_input.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define HUD_MONEY_DELAY_TILL_DRAIN 1.0f

extern ConVar asw_draw_hud;
extern ConVar asw_money;
	
DECLARE_HUDELEMENT( CASWHudMoney );

CASWHudMoney::CASWHudMoney( const char *pElementName ) : 
	CASW_HudElement( pElementName ), vgui::EditablePanel(NULL, "ASWHudMoney"), m_fontLargeFloatingText( NULL )
{
	SetParent( GetClientMode()->GetViewport() );
	SetHiddenBits( HIDEHUD_HEALTH | HIDEHUD_PLAYERDEAD );
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);
	m_pMoneyLabel = new vgui::Label(this, "MoneyLabel", "");
	m_pMoneyBonusLabel = new vgui::Label(this, "MoneyBonusLabel", "");
	m_pIncrementLabel = new vgui::Label(this, "IncrementLabel", "");

	m_pPrevMarine = NULL;
	m_iMoneyCounter = 0;
	m_iPrevMoney = 0;
	m_iLastFloatingNumberX = 0;

	m_fDelayTillNextPing = 0.0f;

	m_fDelayTillMoneyDraining = 0.0f;
	m_bMoneyDraining = false;
	m_fMoneyDrainEndTime = 0.0f;
}

void CASWHudMoney::Init()
{
	Reset();
}

void CASWHudMoney::Reset()
{
	m_iMoneyCounter = 0;
}

void CASWHudMoney::VidInit()
{
	Reset();
}

void CASWHudMoney::OnThink()
{
	C_ASW_Game_Resource *pGameResource = ASWGameResource();

	if ( !pGameResource )
		return;

	int iWide = m_pMoneyLabel->GetWide();

	m_fDelayTillNextPing += gpGlobals->frametime;

	int iMoney = pGameResource->GetTeamMoney();

	bool bMoneyChanged = ( iMoney != m_iMoneyCounter );

	if ( ( bMoneyChanged && m_fDelayTillNextPing > 0.1f ) )
	{
		if ( m_bMoneyDraining )
		{
			// Slowly count up to the new value
			if ( m_iMoneyCounter < iMoney )
			{
				CountUp( iMoney );
			}
		}

		int iSurvivors = 0;

		for ( int i = 0; i < pGameResource->GetMaxMarineResources(); i++ )
		{
			CASW_Marine_Resource *pMR = pGameResource->GetMarineResource( i );

			if ( !pMR )
				continue;

			C_ASW_Marine *pMarine = pMR->GetMarineEntity();

			if ( pMarine && !pMarine->m_bKnockedOut && pMarine->IsAlive() )
			{
				iSurvivors++;
			}
		}

		int iMoneyPosX, iMoneyPosY;
		m_pMoneyLabel->GetPos( iMoneyPosX, iMoneyPosY );
		m_pMoneyLabel->SetText( VarArgs( "%d ", m_iMoneyCounter ) );

		wchar_t wszMoneyText[ 32 ];
		m_pMoneyLabel->GetText( wszMoneyText, sizeof( wszMoneyText ) );

		int iTextWide, iTextTall;
		surface()->GetTextSize( m_pMoneyLabel->GetFont(), wszMoneyText, iTextWide, iTextTall );

		m_pMoneyBonusLabel->SetPos( iMoneyPosX + iTextWide, iMoneyPosY );
		m_pMoneyBonusLabel->SetText( VarArgs( "x %d survivors", iSurvivors ) );
	}

	if ( bMoneyChanged )
	{
		// Update remaining money to drain display
		int iRemainingMoney = 0;

		if ( m_iMoneyCounter < iMoney )
		{
			iRemainingMoney = iMoney - m_iMoneyCounter;
		}

		if ( iRemainingMoney > 0 )
		{
			char szIncrementLabel[ 64 ];
			Q_snprintf( szIncrementLabel, sizeof(szIncrementLabel), "+%i", iRemainingMoney );
			m_pIncrementLabel->SetText( szIncrementLabel );

			float fColorInterp = 1.0f - ( m_fDelayTillMoneyDraining / HUD_MONEY_DELAY_TILL_DRAIN );
			m_pIncrementLabel->SetFgColor( Color( 255, 255, 255.0f * fColorInterp, 255 ) );
		}
		else
		{
			m_pIncrementLabel->SetText( "" );
		}
	}

	if ( iMoney != m_iPrevMoney )
	{
		// Show a big floating number that tells the change
		int iRandMax = iWide - 20;
		int iRandX = RandomInt( 0, iRandMax );

		// Prevent overlapping with recent floating number
		if ( abs( iRandX - m_iLastFloatingNumberX ) < 20 )
		{
			if ( iRandX > iRandMax - 20 )
			{
				// It's near the right edge, so scoot left
				iRandX = m_iLastFloatingNumberX - 20;
			}
			else
			{
				// Scoot right
				iRandX = m_iLastFloatingNumberX + 20;
			}
		}

		int iProgress = iMoney - m_iPrevMoney;

		int px, py;
		GetPos( px, py );

		floating_number_params_t params;
		params.x = px + iRandX;
		params.y = py;

		new CFloatingNumber( iProgress, params, GetParent() );

		// Remember this position so we can avoid it with the next floating number
		m_iLastFloatingNumberX = iRandX;

		if ( !m_bMoneyDraining )
		{
			// Reset the timer till we start draining
			m_fDelayTillMoneyDraining = HUD_MONEY_DELAY_TILL_DRAIN;
		}

		m_iPrevMoney = iMoney;
	}
	else if ( !m_bMoneyDraining )
	{
		// We haven't picked up more money, so count down till when we start draining
		m_fDelayTillMoneyDraining = Approach( 0.0f, m_fDelayTillMoneyDraining, gpGlobals->frametime );

		if ( m_fDelayTillMoneyDraining <= 0.0f && bMoneyChanged )
		{
			// Start draining
			m_bMoneyDraining = true;
		}
	}

	if ( m_bMoneyDraining && !bMoneyChanged )
	{
		// We're done draining
		m_bMoneyDraining = false;
		m_fMoneyDrainEndTime = gpGlobals->curtime;
	}
}

void CASWHudMoney::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/HudMoney.res" );

	m_fontLargeFloatingText = pScheme->GetFont( "DefaultExtraLarge" );
}

bool CASWHudMoney::ShouldDraw()
{
	C_ASW_Game_Resource *pGameResource = ASWGameResource();
	if ( !pGameResource )
		return false;

	//m_fMoneyDrainEndTime

	bool bShowMoney = ( pGameResource->GetTeamMoney() != m_iMoneyCounter ) || m_bMoneyDraining || m_fMoneyDrainEndTime > gpGlobals->curtime - 3.0f;

	return asw_money.GetBool() && CASW_HudElement::ShouldDraw() && ( bShowMoney || ASWInput()->InventoryModeActive() );
}

void CASWHudMoney::CountUp( float flGoal, bool bPitchUp )
{
	// Find the most significant digit in the difference to rubber band the counting
	int iDiff = flGoal - m_iMoneyCounter;
	int iExponent = 10;
	float fDigit = 0.0f;

	iDiff /= 10;

	while ( iDiff > 10 )
	{
		iDiff /= 10;
		iExponent *= 10;
		fDigit += 1.0f;
	}

	if ( iDiff == 10 )
	{
		fDigit += 1.0f;
	}

	float flExponent = iExponent;

	// Increment the counter
	m_iMoneyCounter = MIN( m_iMoneyCounter + iExponent, flGoal );

	// Play a sound effect that ramps up in pitch as the target value is approached
	float flInterp = fpmin( 1.0f, ( fDigit + ( static_cast<float>( flGoal - m_iMoneyCounter ) / flExponent ) * 0.1f ) * 0.3f );

	if ( bPitchUp )
	{
		flInterp = 1.0f - flInterp;
	}

	CLocalPlayerFilter filter;
	EmitSound_t params;
	params.m_pSoundName = "ASW_XP.IncrementBlip";
	params.m_nPitch = ( 95 ) * ( 1.0f - flInterp ) + ( 165 ) * flInterp;
	params.m_nFlags |= SND_CHANGE_PITCH;
	C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, params );

	m_fDelayTillNextPing = 0.0f;
}