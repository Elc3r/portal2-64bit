#include "cbase.h"
#include "nb_skill_panel.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/ImagePanel.h"
#include "StatsBar.h"
#include "vgui_bitmapbutton.h"
#include "asw_marine_skills.h"
#include "asw_gamerules.h"
#include "c_asw_player.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CNB_Skill_Panel::CNB_Skill_Panel( vgui::Panel *parent, const char *name ) : BaseClass( parent, name )
{
	// == MANAGED_MEMBER_CREATION_START: Do not edit by hand ==
	m_pSkillLabel = new vgui::Label( this, "SkillLabel", "" );
	m_pSkillNumberLabel = new vgui::Label( this, "SkillNumberLabel", "" );	
	m_pSkillBar = new StatsBar( this, "SkillBar" );
	// == MANAGED_MEMBER_CREATION_END ==
	m_pSkillButton = new CBitmapButton( this, "SkillImage", "" );
	m_pSkillButton->AddActionSignalTarget( this );
	m_pSkillButton->SetCommand( "SpendPoint" );
	m_pSkillBar->SetShowMaxOnCounter( true );
	m_pSkillBar->SetColors( Color( 255, 255, 255, 0 ), Color(66,142,192,255), Color( 255, 255, 255, 255), Color(65,74,96,255) );
	m_pSkillBar->m_flBorder = 0.0f;
	m_bSpendPointsMode = false;
	m_szLastSkillImage[0] = 0;
	m_nProfileIndex = -1;
}

CNB_Skill_Panel::~CNB_Skill_Panel()
{

}

void CNB_Skill_Panel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	m_szLastSkillImage[0] = 0;

	BaseClass::ApplySchemeSettings( pScheme );
	
	LoadControlSettings( "resource/ui/nb_skill_panel.res" );
}

void CNB_Skill_Panel::PerformLayout()
{
	BaseClass::PerformLayout();
}

void CNB_Skill_Panel::OnThink()
{
	BaseClass::OnThink();

	if ( !MarineSkills() )
		return;

	int nMaxSkillPoints = MarineSkills()->GetMaxSkillPoints( m_MarineClass, m_nSkillIndex );
	const char *szImageName = MarineSkills()->GetSkillImage( m_MarineClass, m_nSkillIndex );
	if ( Q_strcmp( m_szLastSkillImage, szImageName ) )
	{
		Q_snprintf( m_szLastSkillImage, sizeof( m_szLastSkillImage ), "%s", szImageName );
		char buffer[ 256 ];
		Q_snprintf( buffer, sizeof( buffer ), "vgui/%s", szImageName );
		
		color32 white;
		white.r = 255;
		white.g = 255;
		white.b = 255;
		white.a = 255;

		color32 dull;
		dull.r = 192;
		dull.g = 192;
		dull.b = 192;
		dull.a = 255;

		m_pSkillButton->SetImage( CBitmapButton::BUTTON_ENABLED, buffer, dull );
		m_pSkillButton->SetImage( CBitmapButton::BUTTON_DISABLED, buffer, dull );
		m_pSkillButton->SetImage( CBitmapButton::BUTTON_PRESSED, buffer, white );		
		m_pSkillButton->SetImage( CBitmapButton::BUTTON_ENABLED_MOUSE_OVER, buffer, white );		
	}
	m_pSkillButton->SetEnabled( m_bSpendPointsMode && CanSpendPoint() );

	m_pSkillLabel->SetText( MarineSkills()->GetSkillName( m_MarineClass, m_nSkillIndex ) );

	wchar_t wszPointsBuffer[ 24 ];
	_snwprintf( wszPointsBuffer, sizeof( wszPointsBuffer ), L"%d / %d", m_nSkillPoints, nMaxSkillPoints );
	m_pSkillNumberLabel->SetText( wszPointsBuffer );

	m_pSkillBar->ClearMinMax();
	m_pSkillBar->AddMinMax( 0, nMaxSkillPoints );
	m_pSkillBar->Init( m_nSkillPoints, m_nSkillPoints, 0.1f, true, false );

		
}

void CNB_Skill_Panel::SetSkillDetails( ASW_Marine_Class marineClass, int nSkillIndex, int nSkillPoints )
{
	m_MarineClass = marineClass;
	m_nSkillIndex = nSkillIndex;
	m_nSkillPoints = nSkillPoints;
}

// NOTE: This function breaks IBriefing abstraction
bool CNB_Skill_Panel::CanSpendPoint()
{
	if ( !ASWGameRules() || m_nProfileIndex == -1 )
		return false;

	return ASWGameRules()->CanSpendPoint( C_ASW_Player::GetLocalASWPlayer(), m_nProfileIndex, m_nSkillIndex );
}

// NOTE: This function breaks IBriefing abstraction
void CNB_Skill_Panel::OnCommand( const char *command )
{
	if ( !Q_stricmp( command, "SpendPoint" ) )
	{
		if ( CanSpendPoint() )
		{
			// request spend a point in our skill
			C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
			pPlayer->RosterSpendSkillPoint( m_nProfileIndex, m_nSkillIndex );			
		}
		return;
	}
	BaseClass::OnCommand( command );
}