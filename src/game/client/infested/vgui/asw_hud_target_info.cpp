#include "cbase.h"
#include "asw_hud_target_info.h"
#include "hud.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include <KeyValues.h>
#include <vgui/ISurface.h>
#include <vgui/ISystem.h>
#include <vgui_controls/AnimationController.h>
#include <vgui/ILocalize.h>
#include "asw_hudelement.h"
#include "c_asw_alien.h"
#include "c_asw_egg.h"
#include "asw_marine_profile.h"
#include "hud_numericdisplay.h"
#include "hudelement.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/EditablePanel.h>
#include "asw_input.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"
	

DECLARE_HUDELEMENT( CASWTargetInfo );


CASWTargetInfo::CASWTargetInfo( const char *pElementName ) : 
	CASW_HudElement( pElementName ), vgui::EditablePanel( NULL, "ASWHudTargetInfo" )
{
	SetParent( GetClientMode()->GetViewport() );
	SetHiddenBits( HIDEHUD_HEALTH | HIDEHUD_PLAYERDEAD );
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);

	m_pTargetImage = new vgui::ImagePanel( this, "TargetImage" );
	m_pTargetNameLabel = new vgui::Label( this, "TargetNameLabel", "" );
	
	m_pHealthBG = new vgui::Panel( this, "HealthBGPanel" );
	m_pHealth = new vgui::Panel( this, "HealthPanel" );

	m_pTargetLevelLabel = new vgui::Label( this, "TargetLevelLabel", "" );
	m_pTargetDescriptionLabel = new vgui::Label( this, "TargetDescriptionLabel", "" );
}

void CASWTargetInfo::OnThink()
{
	bool bNewTarget = true;

	C_BaseEntity *pTarget = ASWInput()->GetMouseOverEntity();

	IHealthTracked *pHealthTracked = dynamic_cast< IHealthTracked* >( pTarget );
	if ( pHealthTracked )
	{
		bool bTrack = false;

		if ( dynamic_cast< C_ASW_Alien* >( pTarget ) || dynamic_cast< C_ASW_Egg* >( pTarget ) )
		{
			bTrack = true;
		}

		if ( bTrack )
		{
			// New target
			bNewTarget = ( m_hTarget.Get() != pTarget );
			m_hTarget = pTarget;
			m_flTargetFadeTime = gpGlobals->curtime + 1.0f;
			SetAlpha( 255 );
		}
	}

	if ( gpGlobals->curtime >= m_flTargetFadeTime )
	{
		if ( GetAlpha() == 255 )
		{
			vgui::GetAnimationController()->RunAnimationCommand( this, "Alpha", 0, 0.0, 1.0f, AnimationController::INTERPOLATOR_LINEAR );
		}
	}

	const swarmopedia_data_t *pData = NULL;
	float flFraction = 0.0f;
	int nLevel = 0;

	C_ASW_Alien *pAlien = dynamic_cast< C_ASW_Alien* >( m_hTarget.Get() );
	if ( pAlien )
	{
		swarmopedia_entry_t entry;
		entry.nType = swarmopedia_entry_t::ENEMY;
		entry.nClass = pAlien->Classify();
		entry.nLevel = pAlien->GetLevel();
		entry.nQuality = pAlien->GetAlienQuality();
		entry.nCount = 0;
		entry.bNew = false;

		pData = GetSwarmopediaDataForEntry( &entry );
		nLevel = pAlien->GetLevel();

		if ( pAlien->GetMaxHealth() <= 0 )
		{
			flFraction = 0.0f;
		}
		else
		{
			flFraction = pAlien->GetHealth() / (float)pAlien->GetMaxHealth();
		}
	}
	else
	{
		C_ASW_Egg *pEgg = dynamic_cast< C_ASW_Egg* >( m_hTarget.Get() );
		if ( pEgg )
		{
			swarmopedia_entry_t entry;
			entry.nType = swarmopedia_entry_t::ENEMY;
			entry.nClass = pEgg->Classify();
			entry.nLevel = 1;
			entry.nQuality = NPC_QUALITY_ANY;
			entry.nCount = 0;
			entry.bNew = false;

			pData = GetSwarmopediaDataForEntry( &entry );

			if ( pEgg->GetMaxHealth() <= 0 )
			{
				flFraction = 0.0f;
			}
			else
			{
				flFraction = pEgg->GetHealth() / (float)pEgg->GetMaxHealth();
			}
		}
	}

	if ( pData )
	{
		m_pTargetNameLabel->SetText( pData->szName );
		m_pTargetLevelLabel->SetText( nLevel <= 0 ? "" : VarArgs( "Level %i", nLevel ) );
		m_pTargetDescriptionLabel->SetText( pData->szTip );
		m_pTargetImage->SetImage( pData->szImage );

		if ( bNewTarget )
		{
			m_flHealth = flFraction;
		}
		else
		{
			m_flHealth = Approach( flFraction, m_flHealth, gpGlobals->frametime * 2.0f );
		}

		m_pHealth->SetWide( m_pHealthBG->GetWide() * m_flHealth );
	}
}

void CASWTargetInfo::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/HudTargetInfo.res" );
}

bool CASWTargetInfo::ShouldDraw()
{
	return true;
}
