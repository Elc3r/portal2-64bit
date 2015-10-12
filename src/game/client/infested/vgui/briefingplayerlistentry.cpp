#include "cbase.h"
#include "BriefingPlayerListEntry.h"
#include "ClassIcon.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "asw_portrait_model_panel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_portrait_3D_face;

BriefingPlayerListEntry::BriefingPlayerListEntry( vgui::Panel *parent, const char *name ) : vgui::EditablePanel( parent, name )
{
	m_MarineClass = MARINE_CLASS_UNDEFINED;
	m_pClassLabel = new vgui::Label( this, "ClassLabel", "" );
	m_pPlayerLabel = new vgui::Label( this, "PlayerLabel", "" );
	m_pRankLabel = new vgui::Label( this, "RankLabel", "" );
	m_pMoneyLabel = new vgui::Label( this, "MoneyLabel", "" );
	m_pFaceModelPanel = new CASW_Portrait_Model_Panel( this, "FaceModelPanel" );
	m_pFaceModelPanel->SetZPos( 2 );
	m_pClassIcon = new ClassIcon( this, "ClassIcon" );
	m_pPlusImage = new vgui::ImagePanel( this, "PlusImage" );
	m_pCheckImage = new vgui::ImagePanel( this, "ReadyCheckImage" );
}

BriefingPlayerListEntry::~BriefingPlayerListEntry()
{

}

void BriefingPlayerListEntry::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/BriefingPlayerListEntry.res" );
}

void BriefingPlayerListEntry::PerformLayout()
{
	BaseClass::PerformLayout();
}

void BriefingPlayerListEntry::OnThink()
{
	if ( !ASWGameResource() )
		return;

	CASW_Marine_Resource *pMR = ASWGameResource()->GetMarineResource( m_iPlayerSlot );
	if ( !pMR || !pMR->GetProfile() || !pMR->GetCommander() )
	{
		m_pPlayerLabel->SetVisible( false );
		m_pMoneyLabel->SetVisible( false );
		m_pRankLabel->SetVisible( false );
		m_pFaceModelPanel->SetVisible( false );
		m_pPlusImage->SetVisible( false );
		m_pCheckImage->SetVisible( false );
		return;
	}
	CASW_Marine_Profile *pProfile = pMR->GetProfile();

	m_pClassLabel->SetText( GetMarineClassString( pProfile->GetMarineClass() ) );
	m_pClassIcon->SetClass( pProfile->GetMarineClass() );		

	m_pPlayerLabel->SetText( pMR->GetCommander()->GetPlayerName() );
	m_pPlayerLabel->SetVisible( true );

	m_pRankLabel->SetText( VarArgs( "Rank %d", pProfile->GetLevel() ) );	// TODO: Change to show rank/level and localize
	m_pMoneyLabel->SetText( VarArgs( "$%d", pProfile->GetMoney() ) );
	m_pFaceModelPanel->InitFromProfile( pProfile );
	m_pRankLabel->SetVisible( true );
	m_pFaceModelPanel->SetVisible( asw_portrait_3D_face.GetBool() );
	m_pMoneyLabel->SetVisible( true );
	int iSpare = pProfile->GetSpareSkillPoints();
	m_pPlusImage->SetVisible( iSpare > 0 );
	UpdateCheck( pMR );
}

void BriefingPlayerListEntry::UpdateCheck( C_ASW_Marine_Resource *pMR )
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