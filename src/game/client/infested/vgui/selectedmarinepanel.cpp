#include "cbase.h"
#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/TextImage.h"
#include "WrappedLabel.h"
#include "asw_marine_profile.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "SelectedMarinePanel.h"
#include "c_asw_player.h"
#include <vgui/ISurface.h>
#include "asw_persistent_marines.h"
#include "ClassIcon.h"
#include "asw_portrait_model_panel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

using namespace vgui;

extern ConVar asw_debug_roster_selected;
extern ConVar asw_portrait_3D_face;

SelectedMarinePanel::SelectedMarinePanel( vgui::Panel *parent, const char *name ) : vgui::EditablePanel( parent, name )
{	
	// create a blank imagepanel for the marine pic
	m_pFaceModelPanel = new CASW_Portrait_Model_Panel( this, "FaceModelPanel" );
	m_pFaceModelPanel->SetZPos( 2 );

	m_pPlusImage = new vgui::ImagePanel( this, "PlusImage" );

	m_pMoneyLabel = new vgui::Label( this, "MoneyLabel", "" );

	m_MarineNameLabel = new vgui::Label( this, "MarineNameLabel", "Marine" );

	m_pRankLabel = new vgui::Label( this, "RankLabel", "" );
	m_pRankLabel->SetMouseInputEnabled( false );

	m_pClassLabel = new vgui::Label( this, "ClassLabel", "" );
	m_pClassLabel->SetMouseInputEnabled(false);

	m_pClassIcon = new ClassIcon( this, "ClassIcon" );
	m_pClassIcon->SetZPos( 23 );

	m_pCheckImage = new vgui::ImagePanel( this, "ReadyCheckImage" );

	m_fPlusAlpha = 0;
}
	
SelectedMarinePanel::~SelectedMarinePanel()
{

}

// a single panel showing objectives, should take up the width of the screen, and some portion of the height
void SelectedMarinePanel::PerformLayout()
{	
	BaseClass::PerformLayout();
}

void SelectedMarinePanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/BriefingMarineListEntry.res" );
}

// sets this roster entry to show the picture/name of the specified profile
void SelectedMarinePanel::InitFor(CASW_Marine_Profile* profile)
{
	if ( profile == NULL )
		return;

	m_MarineNameLabel->SetText( profile->GetShortName() );

	SetVisible(true);

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource || !profile)
		return;

	int iSpare = profile->GetSpareSkillPoints();
	if (iSpare > 0)
	{
		m_fPlusAlpha = 1.0f;
		m_pPlusImage->SetVisible(true);
		m_pPlusImage->SetAlpha(m_fPlusAlpha * 255.0f);
	}
	else
	{
		m_fPlusAlpha = 0;
		m_pPlusImage->SetVisible(true);
		m_pPlusImage->SetAlpha(m_fPlusAlpha * 255.0f);
	}
	
	if ( profile->GetMarineClass() == MARINE_CLASS_TECH )
	{
		m_pClassLabel->SetText( "#asw_short_tech" );
	}
	else if ( profile->GetMarineClass() == MARINE_CLASS_MEDIC )
	{
		m_pClassLabel->SetText( "#asw_short_medic" );
	}
	else if ( profile->GetMarineClass() == MARINE_CLASS_NCO )
	{
		m_pClassLabel->SetText( "#asw_short_officer" );
	}
	else if ( profile->GetMarineClass() == MARINE_CLASS_SPECIAL_WEAPONS )
	{
		m_pClassLabel->SetText( "#asw_short_weaponspecialist" );
	}
	if ( m_pFaceModelPanel )
	{
		m_pFaceModelPanel->SetVisible( asw_portrait_3D_face.GetBool() );
		m_pFaceModelPanel->InitFromProfile( profile );
	}
	m_pRankLabel->SetText( VarArgs( "Rank %d", profile->GetLevel() ) );	// TODO: Change to show rank/level and localize
	m_pMoneyLabel->SetText( VarArgs( "$%d", profile->GetMoney() ) );
	m_pClassIcon->SetClass( profile->GetMarineClass() );
}

void SelectedMarinePanel::UpdateReadyCheck( C_ASW_Marine_Resource *pMR )
{
	if ( !pMR )
		return;

	C_ASW_Player* player = pMR->GetCommander();
	if (!player)
		return;

	C_ASW_Game_Resource *pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	bool bLeader = (player == pGameResource->GetLeader());
	if ( bLeader )
	{
		m_pCheckImage->SetVisible( false );
	}
	else
	{
		bool bReady = pGameResource->IsPlayerReady( player );
		if ( bReady )
		{
			m_pCheckImage->SetImage( "swarm/HUD/TickBoxTicked" );
		}
		else
		{
			m_pCheckImage->SetImage( "swarm/HUD/TickBoxEmpty" );
		}
		m_pCheckImage->SetVisible( true );
	}	
}