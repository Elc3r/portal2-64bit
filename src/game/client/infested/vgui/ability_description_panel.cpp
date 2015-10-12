#include "cbase.h"
#include "ability_description_panel.h"
#include "c_asw_player.h"
#include "asw_marine_profile.h"
#include "c_asw_marine.h"
#include "asw_persistent_marines.h"
#include "vgui/ILocalize.h"
#include "vprof.h"

#include <vgui/IVGui.h>
#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define ASW_MAX_ABILITY_STAT_LINES 5

CAbilityStatsLineLabel::CAbilityStatsLineLabel(vgui::Panel *pParent, const char *szPanelName ) : BaseClass( pParent, szPanelName )
{
	SetMouseInputEnabled( false );

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);	

	m_pLeftLabel = new vgui::Label( this, "LeftLabel", "" );
	m_pLeftImage = new vgui::ImagePanel( this, "LeftImage" );
	m_pLeftImage->SetShouldScaleImage( true );
	m_pRightLabel = new vgui::Label( this, "RightLabel", "" );
	m_pRightImage = new vgui::ImagePanel( this, "RightImage" );
	m_pRightImage->SetShouldScaleImage( true );

	m_pBgImage = new vgui::ImagePanel( this, "BGImage" );
	m_pBgImage->SetShouldScaleImage( true );

	m_pLeftLabel->SetMouseInputEnabled( false );
	m_pLeftImage->SetMouseInputEnabled( false );
	m_pRightLabel->SetMouseInputEnabled( false );
	m_pRightImage->SetMouseInputEnabled( false );
	m_pBgImage->SetMouseInputEnabled( false );
}

void CAbilityStatsLineLabel::PerformLayout()
{
	BaseClass::PerformLayout();

	m_pLeftLabel->SizeToContents();
	m_pLeftLabel->InvalidateLayout(true);
	m_pRightLabel->SizeToContents();
	m_pRightLabel->InvalidateLayout(true);
}

void CAbilityStatsLineLabel::ApplySchemeSettings( vgui::IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );
	SetPaintBackgroundEnabled( true );
	SetPaintBackgroundType( 2 );
}

void CAbilityStatsLineLabel::SetupAbilityStatsLineLayout( void )
{
	int iconheight = m_pLeftLabel->GetTall();
	m_pLeftImage->SetSize( iconheight, iconheight );
	m_pRightImage->SetSize( iconheight, iconheight );
	
	int iBuffer = YRES(2); 
	m_pLeftImage->SetPos( 0, 0 );
	m_pLeftLabel->SetPos( iconheight + iBuffer, 0 );

	m_pRightImage->SetPos( 0, 0 );
	m_pRightLabel->SetPos( iconheight + iBuffer, 0 );

	int extraheight = YRES(2);

	SetSize( (iconheight+iBuffer)*2 + m_pLeftLabel->GetWide() + YRES(16) + m_pRightLabel->GetWide(), iconheight + extraheight );

	InvalidateLayout(true);
}

void CAbilityStatsLineLabel::SetupAbilityStatsLineLayoutPost( int max_wide )
{
	int iBuffer = YRES(2); 
	int iconsize = GetTall();
	
	m_pRightImage->SetPos( max_wide - iconsize, 0 );
	m_pRightLabel->SetPos( max_wide - iconsize - iBuffer - m_pRightLabel->GetWide(), 0 );

	SetWide( max_wide );

	InvalidateLayout(true);
}


CAbilityDetailLabel::CAbilityDetailLabel(vgui::Panel *pParent, const char *szPanelName ) : BaseClass( pParent, szPanelName )
{
	SetMouseInputEnabled( false );

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);	

	m_pLeftLabel = new vgui::Label( this, "LeftLabel", "" );
	m_pDetailProgressBG = new vgui::Panel( this, "DetailProgressBG" );
	m_pDetailProgressNext = new vgui::Panel( this, "DetailProgressNext" );
	m_pDetailProgressCurrent = new vgui::Panel( this, "DetailProgressCurrent" );
	m_pMinLabel = new vgui::Label( this, "MinLabel", "" );
	m_pMaxLabel = new vgui::Label( this, "MaxLabel", "" );
	m_pCurrentLabel = new vgui::Label( this, "CurrentLabel", "" );
	m_pNextLabel = new vgui::Label( this, "NextLabel", "" );

	m_pLeftLabel->SetMouseInputEnabled( false );
	m_pDetailProgressBG->SetMouseInputEnabled( false );
	m_pDetailProgressNext->SetMouseInputEnabled( false );
	m_pDetailProgressCurrent->SetMouseInputEnabled( false );
	m_pMinLabel->SetMouseInputEnabled( false );
	m_pMaxLabel->SetMouseInputEnabled( false );
	m_pCurrentLabel->SetMouseInputEnabled( false );
	m_pNextLabel->SetMouseInputEnabled( false );

	m_flCurrentPercent = 0.0f;
	m_flNextPercent = 0.0f;
	m_bBlink = true;

	vgui::ivgui()->AddTickSignal( GetVPanel() );
}

void CAbilityDetailLabel::PerformLayout()
{
	BaseClass::PerformLayout();

	m_pLeftLabel->SetPos( 0, 0 );

	int nHalfTall = m_pLeftLabel->GetTall() / 2;
	int nThirdTall = m_pLeftLabel->GetTall() / 3;

	m_pDetailProgressBG->SetPos( 0, m_pLeftLabel->GetTall() );
	m_pDetailProgressBG->SetWide( GetWide() );
	m_pDetailProgressBG->SetTall( nThirdTall );

	m_pDetailProgressNext->SetPos( 0, m_pLeftLabel->GetTall() );
	m_pDetailProgressNext->SetWide( GetWide() * m_flNextPercent );
	m_pDetailProgressNext->SetTall( nThirdTall );

	m_pDetailProgressCurrent->SetPos( 0, m_pLeftLabel->GetTall() );
	m_pDetailProgressCurrent->SetWide( GetWide() * MAX( m_flCurrentPercent, 0.04f ) );
	m_pDetailProgressCurrent->SetTall( nThirdTall );

	m_pMinLabel->SetPos( 0, m_pLeftLabel->GetTall() + nHalfTall );
	m_pMinLabel->SetWide( GetWide() );
	m_pMinLabel->SetTall( nHalfTall );

	m_pMaxLabel->SetPos( 0, m_pLeftLabel->GetTall() + nHalfTall );
	m_pMaxLabel->SetWide( GetWide() );
	m_pMaxLabel->SetTall( nHalfTall );

	m_pCurrentLabel->SetPos( GetWide() * m_flCurrentPercent, m_pLeftLabel->GetTall() + nHalfTall );
	m_pCurrentLabel->SetWide( GetWide() - GetWide() * m_flCurrentPercent );
	m_pCurrentLabel->SetTall( nHalfTall );

	m_pNextLabel->SetPos( GetWide() * m_flNextPercent, m_pLeftLabel->GetTall() + nHalfTall );
	m_pNextLabel->SetWide( GetWide() - GetWide() * m_flNextPercent );
	m_pNextLabel->SetTall( nHalfTall );

	SetTall( m_pLeftLabel->GetTall() * 2 );
}

void CAbilityDetailLabel::ApplySchemeSettings( vgui::IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );
	SetPaintBackgroundEnabled( false );

	m_pDetailProgressBG->SetBgColor( Color( 50, 50, 50, 255 ) );
	m_pDetailProgressNext->SetBgColor( Color( 160, 160, 0, 255 ) );
	m_pDetailProgressCurrent->SetBgColor( Color( 160, 160, 160, 255 ) );

	m_pMinLabel->SetFont( scheme->GetFont("ItemDescriptionFont", IsProportional()) );
	m_pMinLabel->SetContentAlignment( vgui::Label::a_southwest );

	m_pMaxLabel->SetFont( scheme->GetFont("ItemDescriptionFont", IsProportional()) );
	m_pMaxLabel->SetContentAlignment( vgui::Label::a_southeast );

	m_pCurrentLabel->SetFont( scheme->GetFont("ItemDescriptionFont", IsProportional()) );
	m_pCurrentLabel->SetContentAlignment( vgui::Label::a_southwest );

	m_pNextLabel->SetFont( scheme->GetFont("ItemDescriptionFont", IsProportional()) );
	m_pNextLabel->SetContentAlignment( vgui::Label::a_southwest );
}

void CAbilityDetailLabel::OnTick()
{
	int nAlpha = 20.0f;

	if ( m_bBlink )
	{
		nAlpha += ( sinf( gpGlobals->curtime * 3.0f ) + 1.0f ) * 80.0f;
	}

	m_pDetailProgressNext->SetBgColor( Color( 160, 160, 0, nAlpha ) );
}

void CAbilityDetailLabel::SetDetials( const wchar *pwchName, float flMin, float flMax, float flCurrent, float flNext )
{
	m_pLeftLabel->SetText( pwchName );
	m_pLeftLabel->SizeToContents();

	float flDiff = flMax - flMin;

	if ( flDiff == 0.0f )
	{
		m_flCurrentPercent = 1.0f;
		m_flNextPercent = 1.0f;
	}
	else
	{
		m_flCurrentPercent = ( flCurrent - flMin ) / flDiff;
		m_flNextPercent = ( flNext - flMin ) / flDiff;
	}
	
	InvalidateLayout( true );
}

void CAbilityDetailLabel::SetMinText( const wchar *pwchText )
{
	m_pMinLabel->SetText( pwchText );
}

void CAbilityDetailLabel::SetMaxText( const wchar *pwchText )
{
	m_pMaxLabel->SetText( pwchText );
}

void CAbilityDetailLabel::SetCurrentText( const wchar *pwchText )
{
	m_pCurrentLabel->SetText( pwchText );
}

void CAbilityDetailLabel::SetNextText( const wchar *pwchText )
{
	m_pNextLabel->SetText( pwchText );
}

//////////////////////////////////////////////////////////////
// CAbilityDescriptionPanel
//////////////////////////////////////////////////////////////
vgui::DHANDLE<CAbilityDescriptionPanel> g_hBriefingAbilityTooltip;

CAbilityDescriptionPanel::CAbilityDescriptionPanel(vgui::Panel *pParent, const char *szPanelName ) : BaseClass( pParent, szPanelName )
{
	VPROF("CAbilityDescriptionPanel ctor");

	SetWorldPositionCurrentFrame( true );
	SetMouseInputEnabled( false );

	m_bGrowUpwards = true;
	m_iGlobalSkillIndex = -1;
	m_iGlobalPointsInSkill = -1;
	m_bIsInSkillTree = false;
	m_bCanSpendPoint = false;
	m_bAtMaxPoints = false;
	m_bRequiresPoints = true;
	m_bFirstPoint = false;

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);	


	m_pInfoLabel = new vgui::Label( this, "InfoLabel", "" );
	m_pTitleLabelGlow = new vgui::Label( this, "TitleLabelGlow", "" );
	m_pTitleLabel = new vgui::Label( this, "TitleLabel", "" );
	m_pLevelLabel = new vgui::Label( this, "LevelLabel", "" );
	m_pLevelImage = new vgui::ImagePanel( this, "LevelImage" );
	m_pLevelImage->SetShouldScaleImage( true );

	m_pDataPanelBase = new CAbilityDataPanel( this, "DataPanelBase" );

	m_iAnchorX = m_iAnchorY = 0;

	m_hTooltipPanel = NULL;

	SetZPos( 2 );
}

CAbilityDescriptionPanel::~CAbilityDescriptionPanel()
{
	if (g_hBriefingAbilityTooltip.Get() == this)
		g_hBriefingAbilityTooltip = NULL;
}

void CAbilityDescriptionPanel::UpdateLabels( ASW_Marine_Class iMarineClass, int iSkillIndex )
{
	m_pTitleLabel->SetVisible( false );
	m_pTitleLabelGlow->SetVisible( false );
	m_pLevelLabel->SetVisible( false );
	m_pDataPanelBase->SetVisible( false );
	m_pInfoLabel->SetVisible( false );

	m_bCanSpendPoint = false;
	m_bAtMaxPoints = false;
	m_bRequiresPoints = false;

	if ( iMarineClass == -1 || iSkillIndex == -1 )
	{
		m_pInfoLabel->SetText("");
		m_pTitleLabel->SetText("");
		m_pTitleLabelGlow->SetText("");
		m_pLevelLabel->SetText("");
		InvalidateLayout();
		return;
	}

	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	CASW_Marine_Profile *pProfile = ASWPersistentMarines()->GetCurrentPersistentMarine();
	if ( !pProfile )
		return;

	CASW_Skill_Details *pDetails = MarineSkills()->GetSkillDetails( iMarineClass, iSkillIndex );
	if ( !pDetails )
		return;

	int iSparePoints = pProfile->GetSpareSkillPoints();
	int iSkillPoints = pProfile->GetMarineSkill( iSkillIndex );
	int iMaxSkillPoints = pDetails->m_iMaxPoints;
	m_bFirstPoint = iSkillPoints <= 0;

	m_pTitleLabel->SetText( pDetails->m_szDisplayName );
	m_pTitleLabel->SetVisible( true );
	m_pTitleLabelGlow->SetText( pDetails->m_szDisplayName );
	m_pTitleLabelGlow->SetVisible( true );

	static wchar_t wszLevel_buffer[512];
	if ( m_bIsInSkillTree )
		_snwprintf( wszLevel_buffer, sizeof( wszLevel_buffer ), L"Rank %d / %d", iSkillPoints, iMaxSkillPoints );
	else
		_snwprintf( wszLevel_buffer, sizeof( wszLevel_buffer ), L"Rank %d", iSkillPoints );

	m_pLevelLabel->SetText( wszLevel_buffer );
	m_pLevelLabel->SetVisible( true );
	m_pLevelImage->SetVisible( false );

	m_pDataPanelBase->IsFirstSkillPoint( m_bFirstPoint );
	m_pDataPanelBase->UpdateLabels( iMarineClass, iSkillIndex );
	m_pDataPanelBase->SetVisible( true );
	m_pDataPanelBase->SetSparePoints( iSparePoints );

	//INVALID_SKILL_INDEX

	if ( iSkillPoints == iMaxSkillPoints )
		m_bAtMaxPoints = true;
	
	if ( m_bIsInSkillTree && !m_bAtMaxPoints )//iSparePoints > 0 &&
	{
		if ( iSparePoints > 0 )
		{
			if ( ASWPersistentMarines() && ASWPersistentMarines()->CanSpendPoint( pProfile, iSkillIndex ) )
			{
				m_bCanSpendPoint = true;
				m_pInfoLabel->SetText( "#asw_left_click_to_increase" );
			}
			else
			{
				m_bRequiresPoints = true;
				// check point requirements
				int iTree = iSkillIndex / ASW_MAX_SKILLS_PER_TREE;

				static wchar_t title_buffer[512];
				title_buffer[0] = NULL;

				wchar_t wszPointsRequired[256];
				wszPointsRequired[0] = NULL;

				if ( pDetails->m_iPreReqOverallPoints > pProfile->GetSkillPointsSpentInTree( iTree ) )
				{
					wchar_t wszPoints[16];
					_snwprintf( wszPoints, sizeof( wszPoints ), L"%d", pDetails->m_iPreReqOverallPoints );

					g_pVGuiLocalize->ConstructString( wszPointsRequired, sizeof( wszPointsRequired ), g_pVGuiLocalize->Find( "#asw_points_required" ), 2,
						wszPoints,
						g_pVGuiLocalize->FindSafe( MarineSkills()->GetTreeName( iMarineClass, iTree ) ) );
				}

				wchar_t wszSkillRequired[4][256];
				for ( int i = 0; i < 4; i++ )
				{
					wszSkillRequired[i][0] = NULL;
				}
				int iReqCount = 0;
				for ( int r = 0; r < pDetails->m_PreReqSkills.Count() && r < 4; r++ )
				{
					if ( !pDetails->m_PreReqSkills[r].m_pSkill )
						continue;

					int iOtherSkillIndex = pDetails->m_PreReqSkills[r].m_pSkill->m_iSkillIndex;
					if ( pProfile->GetMarineSkill( iOtherSkillIndex ) < pDetails->m_PreReqSkills[r].m_iPointsNeeded )
					{
						g_pVGuiLocalize->ConstructString( wszSkillRequired[ iReqCount ], sizeof( wszSkillRequired[ iReqCount ] ),
							g_pVGuiLocalize->Find( "#asw_skill_required" ), 1,
							g_pVGuiLocalize->FindSafe( pDetails->m_PreReqSkills[r].m_pSkill->m_szDisplayName ) );
						iReqCount++;
					}
				}

				//_snwprintf( title_buffer, sizeof( title_buffer ), L"%s", title );

				if ( wszPointsRequired[0] )
				{
					//wchar_t title_buffer_copy[256];
					//_snwprintf( title_buffer_copy, sizeof( title_buffer_copy ), L"%s\n", title_buffer );
					_snwprintf( title_buffer, sizeof( title_buffer ), L"%s", wszPointsRequired );
				}
				for ( int i = 0; i < iReqCount; i++ )
				{
					wchar_t title_buffer_copy[256];
					if ( wszPointsRequired[0] )
					{
						_snwprintf( title_buffer_copy, sizeof( title_buffer_copy ), L"%s", title_buffer );
					}
					else
					{
						_snwprintf( title_buffer_copy, sizeof( title_buffer_copy ), L"%s\n", title_buffer );
					}
					_snwprintf( title_buffer, sizeof( title_buffer ), L"%s\n%s", title_buffer_copy, wszSkillRequired[i] );
				}

				m_pInfoLabel->SetText( title_buffer );
			}
		}
	}

	m_pInfoLabel->SetVisible( (m_bCanSpendPoint || m_bRequiresPoints) && m_bIsInSkillTree );

	InvalidateLayout(true, true);
}

void CAbilityDescriptionPanel::PerformLayout()
{
	BaseClass::PerformLayout();

	int iMinWidth = YRES( 112 );

	/////////////////////////////////////////////////////////////////////////
	// now we size everything on the X and get the max width
	/////////////////////////////////////////////////////////////////////////
	int indent_x = YRES(5);
	int max_wide = MAX( m_pTitleLabel->GetWide(), iMinWidth );

	if ( (m_bCanSpendPoint || m_bRequiresPoints) && m_bIsInSkillTree )
	{
		m_pInfoLabel->SizeToContents();
		m_pInfoLabel->InvalidateLayout(true);
		max_wide = MAX( max_wide,  m_pInfoLabel->GetWide()+indent_x );
	}

	// size children to their contents
	m_pTitleLabel->SizeToContents();
	m_pTitleLabel->InvalidateLayout(true);
	m_pTitleLabelGlow->SizeToContents();
	// extend the width of the glow label so the glow doesn't get cut off at the end
	int x, y;
	m_pTitleLabelGlow->GetSize( x, y );
	m_pTitleLabelGlow->SetSize( x + m_iTextInset, y );
	m_pTitleLabelGlow->InvalidateLayout(true);
	max_wide = MAX( max_wide,  m_pTitleLabel->GetWide() + YRES(16) +  m_pLevelLabel->GetWide() );
	
	int iTall = m_pTitleLabelGlow->GetTall();
	//m_pLevelLabel->SetSize( iTall, iTall );
	m_pLevelLabel->SizeToContents();
	m_pLevelLabel->InvalidateLayout(true);
	m_pLevelImage->SetImage( "hud/tooltip/icon_level_bg.vmt" );

	m_pDataPanelBase->SetupLayout();
	m_pDataPanelBase->InvalidateLayout();
	max_wide = MAX( max_wide,  m_pDataPanelBase->GetWide()+indent_x );

	// now that we have our max width, realign any lines that need to have their icons right-justified
	int iLevelPosX, iLevelPosY;
	m_pTitleLabelGlow->GetPos( iLevelPosX, iLevelPosY );
	m_pLevelLabel->SetPos( max_wide - m_pLevelLabel->GetWide(), iLevelPosY );
	m_pLevelImage->SetPos( max_wide - iTall, iLevelPosY );
	m_pLevelImage->SetSize( iTall, iTall );

	// based on the max width, set our description panels so they size properly to the contents within
	// the "Tall" is set in here which is picked up below so our panels are laid out at the proper vertical position
	m_pDataPanelBase->SetupLayoutPost( max_wide );

	/////////////////////////////////////////////////////////////////////////
	// then we position everything based on the Y size of all of the panels
	/////////////////////////////////////////////////////////////////////////
	int cursor_y = m_iBorder;
	if ( (m_bCanSpendPoint || m_bRequiresPoints) && m_bIsInSkillTree )
	{
		m_pInfoLabel->SetPos( m_iBorder, cursor_y );
		cursor_y += m_pInfoLabel->GetTall()+YRES(1.5);
	}

	m_pTitleLabel->SetPos( m_iBorder, cursor_y );
	m_pTitleLabelGlow->SetPos( m_iBorder, cursor_y );
	cursor_y += m_pTitleLabel->GetTall()+YRES(1.5);

	m_pDataPanelBase->SetPos( m_iBorder, cursor_y );
	cursor_y += m_pDataPanelBase->GetTall()+YRES(1.5);

	SetSize( ( m_iBorder * 2 ) + max_wide,  cursor_y + m_iBorder );	
	if ( m_bGrowUpwards )
	{
		SetPos( m_iAnchorX, m_iAnchorY - GetTall() );
	}
	else
	{
		SetPos( m_iAnchorX, m_iAnchorY );
	}
}

void CAbilityDescriptionPanel::ApplySchemeSettings( vgui::IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );

	m_pInfoLabel->SetFgColor(Color(240,170,64,255));
	m_pInfoLabel->SetFont( scheme->GetFont("ItemDescriptionFont_Title", IsProportional()) );
	m_pInfoLabel->SetContentAlignment( vgui::Label::a_northwest );

	m_pTitleLabel->SetTextInset( m_iTextInset, 0 );
	m_pTitleLabel->SetFgColor(Color(255,255,255,255));
	m_pTitleLabel->SetFont( scheme->GetFont("ItemDescriptionFont_Title", IsProportional()) );
	m_pTitleLabel->SetContentAlignment( vgui::Label::a_northwest );

	m_pTitleLabelGlow->SetTextInset( m_iTextInset, 0 );
	//m_pTitleLabelGlow->SetFgColor(Color(35,214,250,255));
	m_pTitleLabelGlow->SetFgColor( Color( 255, 215, 74, 255 ) );
	m_pTitleLabelGlow->SetFont( scheme->GetFont("ItemDescriptionFont_TitleBlur", IsProportional()) );
	m_pTitleLabelGlow->SetContentAlignment( vgui::Label::a_northwest );

	m_pLevelLabel->SetFont( scheme->GetFont("ItemDescriptionFont", IsProportional()) );
	m_pLevelLabel->SetContentAlignment( vgui::Label::a_northeast );

	SetBgColor( Color( 0, 0, 0, 255 ) );

	SetPaintBackgroundEnabled( true );
	SetPaintBackgroundType( 2 );
}

void CAbilityDescriptionPanel::OnThink()
{
	BaseClass::OnThink();

	if ( m_hTooltipPanel.Get() )
	{
		if ( !m_hTooltipPanel->IsCursorOver() || !m_hTooltipPanel->IsFullyVisible() )
		{
			SetVisible(false);
			m_hTooltipPanel = NULL;
		}
	}
}

void CAbilityDescriptionPanel::SetAbility( ASW_Marine_Class iMarineClass, int iSkillIndex, bool bIsInSkillTree, bool bGrowDown )
{
	if ( iMarineClass == -1 || iSkillIndex == -1 )
		return;

	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	CASW_Marine_Profile *pProfile = ASWPersistentMarines()->GetCurrentPersistentMarine();
	if ( !pProfile )
		return;

	CASW_Skill_Details *pDetails = MarineSkills()->GetSkillDetails( iMarineClass, iSkillIndex );
	if ( !pDetails )
		return;

	int iSkillPoints = pProfile->GetMarineSkill( iSkillIndex );

	if ( iSkillIndex != m_iGlobalSkillIndex || iSkillPoints != m_iGlobalPointsInSkill || m_bIsInSkillTree != bIsInSkillTree )
	{
		m_bIsInSkillTree = bIsInSkillTree;

		m_iGlobalSkillIndex = iSkillIndex;
		m_iGlobalPointsInSkill = iSkillPoints;

		UpdateLabels( iMarineClass, iSkillIndex );
	}
}

void CAbilityDescriptionPanel::SetAnchor( int x, int y, bool bGrowUpwards )
{
	m_iAnchorX = x;
	m_iAnchorY = y;
	m_bGrowUpwards = bGrowUpwards;

	InvalidateLayout();
}

void CAbilityDescriptionPanel::SetBriefingTooltip( vgui::Panel* pPanel, ASW_Marine_Class iMarineClass, int iSkillIndex,
						int iTooltipX, int iTooltipY, bool bShowNextLevel, bool bGrowUp )
{
	m_hTooltipPanel = pPanel;

	if ( iMarineClass > -1 )
	{
		SetAbility( iMarineClass, iSkillIndex, bShowNextLevel, !bGrowUp );
		SetVisible( true );
	}
	SetAnchor( iTooltipX, iTooltipY, false );
}

void CAbilityDescriptionPanel::ClearTooltip( void )
{
	m_hTooltipPanel = NULL;
	SetVisible( false );
}

// DATA PANEL
CAbilityDataPanel::CAbilityDataPanel(vgui::Panel *pParent, const char *szPanelName ) : BaseClass( pParent, szPanelName )
{
	SetWorldPositionCurrentFrame( true );
	SetMouseInputEnabled( false );

	m_bNextPanel = false;
	m_bFirstPoint = false;
	m_iMaxStatLines = 0;

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);	

	for ( int i = 0; i < ASW_MAX_ABILITY_STAT_LINES; i++ )
	{
		m_StatLines.AddToTail(new CAbilityStatsLineLabel( this, "StatLineLabel" ) );
	}

	m_pDescriptionLabel = new vgui::Label( this, "DescriptionLabel", "" );
	m_pDescriptionLabel->SetWrap( true );

	m_pPreviewImage = new vgui::ImagePanel( this, "PreviewImage" );
	m_pPreviewImage->SetShouldScaleImage( true );
	m_pPreviewImage->SetMouseInputEnabled( false );

	SetZPos( 1 );
}

void CAbilityDataPanel::UpdateLabels( ASW_Marine_Class iMarineClass, int iSkillIndex )
{
	if ( iMarineClass == -1 || iSkillIndex == -1 )
	{
		m_pDescriptionLabel->SetText("");
		InvalidateLayout();
		return;
	}

	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	CASW_Marine_Profile *pProfile = ASWPersistentMarines()->GetCurrentPersistentMarine();
	if ( !pProfile )
		return;

	CASW_Skill_Details *pDetails = MarineSkills()->GetSkillDetails( iMarineClass, iSkillIndex );
	if ( !pDetails )
		return;

	int iSkillPoints = pProfile->GetMarineSkill( iSkillIndex );
	//int iMaxSkillPoints = pDetails->m_iMaxPoints;
	if ( m_bNextPanel )
	{
		iSkillPoints += 1;
	}

	// go down the left side first, then the right
	// Should look like this:
	// --------------------------------------------
	// | NAME OF ABILITY				  (level) |
	// | (power) 5					20 (cooldown) |
	// | (damage/health) 80			 128 (radius) |
	// | (interval)	0.5				    4 (delay) |
	// | (amount) 10				 128 (length) |	
	// |										  |

	// CHANGE OF PLANS
	// just show the first line (power and cooldown) for now
	int iStatLine = 0;
	// LEFT SIDE
	int iPowerCost = -1;
	iPowerCost = pDetails->GetValue( CASW_Skill_Details::PowerCost, iSkillPoints );
	if ( iPowerCost > -1 )
	{
		GetStatLine( iStatLine )->SetVisible( true );
		GetStatLine( iStatLine )->GetLeftImage()->SetImage( "hud/attributes/attrib_icon_electrical.vmt" );
		GetStatLine( iStatLine )->GetLeftLabel()->SetText( VarArgs( "%d", iPowerCost ) );
		GetStatLine( iStatLine )->GetLeftImage()->SetDrawColor( Color( 255, 215, 74, 255 ) );
		bool bShowPanel = m_bNextPanel ? ( m_bFirstPoint || iPowerCost != pDetails->GetValue( CASW_Skill_Details::PowerCost, iSkillPoints-1 ) ) : true;
		GetStatLine( iStatLine )->GetLeftImage()->SetVisible( bShowPanel );
		GetStatLine( iStatLine )->GetLeftLabel()->SetVisible( bShowPanel );
		
		if ( bShowPanel )
			iStatLine++;
	}
	/*if ( pDetails->Damage > 0 )
	{
	GetStatLine( iStatLine )->GetLeftImage()->SetImage( "hud/attributes/attrib_icon_damage.vmt" );
	GetStatLine( iStatLine )->GetLeftLabel()->SetText( pDetails->Damage );
	GetStatLine( iStatLine )->SetVisible( true );
	iStatLine++;
	}
	if ( pDetails->Health > 0 )
	{
	GetStatLine( iStatLine )->GetLeftImage()->SetImage( "hud/attributes/attrib_icon_healamount.vmt" );
	GetStatLine( iStatLine )->GetLeftLabel()->SetText( pDetails->Health );
	GetStatLine( iStatLine )->SetVisible( true );
	iStatLine++;
	}
	if ( pDetails->Interval > 0 )
	{
	GetStatLine( iStatLine )->GetLeftImage()->SetImage( "hud/attributes/attrib_icon_quickreload.vmt" );
	GetStatLine( iStatLine )->GetLeftLabel()->SetText( pDetails->Interval );
	GetStatLine( iStatLine )->SetVisible( true );
	iStatLine++;
	}
	if ( pDetails->Amount > 0 )
	{
	GetStatLine( iStatLine )->GetLeftImage()->SetImage( "hud/attributes/attrib_icon_reloadspeed.vmt" );
	GetStatLine( iStatLine )->GetLeftLabel()->SetText( pDetails->Amount );
	GetStatLine( iStatLine )->SetVisible( true );
	iStatLine++;
	}*/

	int iStatLine2 = 0;
	// RIGHT SIDE
	float flCooldown = -1;
	flCooldown = pDetails->GetValue( CASW_Skill_Details::Cooldown, iSkillPoints );
	if ( flCooldown > -1 )
	{
		GetStatLine( iStatLine2 )->SetVisible( true );
		GetStatLine( iStatLine2 )->GetRightImage()->SetImage( "hud/attributes/attrib_icon_duration.vmt" );
		GetStatLine( iStatLine2 )->GetRightLabel()->SetText( VarArgs( "%.1f", flCooldown ) );
		GetStatLine( iStatLine2 )->GetRightImage()->SetDrawColor( Color( 128, 225, 255, 255 ) );
		bool bShowPanel = m_bNextPanel ? ( m_bFirstPoint || flCooldown != pDetails->GetValue( CASW_Skill_Details::Cooldown, iSkillPoints-1 ) ) : true;
		GetStatLine( iStatLine2 )->GetRightImage()->SetVisible( bShowPanel );
		GetStatLine( iStatLine2 )->GetRightLabel()->SetVisible( bShowPanel );
		
		if ( bShowPanel )
			iStatLine2++;
	}
	/*if ( pDetails->Radius > 0 )
	{
	GetStatLine( iStatLine )->GetRightImage()->SetImage( "hud/attributes/attrib_icon_explosive.vmt" );
	GetStatLine( iStatLine )->GetRightLabel()->SetText( pDetails->Radius );
	GetStatLine( iStatLine )->SetVisible( true );
	iStatLine2++;
	}
	if ( pDetails->Delay > 0 )
	{
	GetStatLine( iStatLine )->GetRightImage()->SetImage( "hud/attributes/attrib_icon_quickreload.vmt" );
	GetStatLine( iStatLine )->GetRightLabel()->SetText( pDetails->Delay );
	GetStatLine( iStatLine )->SetVisible( true );
	iStatLine2++;
	}
	if ( pDetails->Length > 0 )
	{
	GetStatLine( iStatLine )->GetRightImage()->SetImage( "hud/attributes/attrib_icon_doordamage.vmt" );
	GetStatLine( iStatLine )->GetRightLabel()->SetText( pDetails->Length );
	GetStatLine( iStatLine )->SetVisible( true );
	iStatLine2++;
	}*/

	m_iMaxStatLines = MAX( iStatLine, iStatLine2 );
	for ( int i=m_iMaxStatLines; i<ASW_MAX_ABILITY_STAT_LINES; i++ )
	{
		GetStatLine( i )->SetVisible( false );
	}

	wchar_t wszDescription[512];
	
	wchar_t wszDesc[ 512 ];
	wszDesc[0] = NULL;
	if ( !m_bNextPanel || m_bFirstPoint )
	{
		_snwprintf( wszDesc, sizeof( wszDesc ), L"%s", g_pVGuiLocalize->Find( pDetails->m_szDescription ) );
	}

	wchar_t wszData[ 512 ];
	pDetails->ConstructSkillDescription( wszData, sizeof( wszData ), pDetails->m_szDescriptionData, iSkillPoints, this, &m_DetailLines );

	//if ( bFirstPoint )
	//{
		_snwprintf( wszDescription, sizeof( wszDescription ), L"%s", wszDesc );
	//}
	//else
	//{
	//	_snwprintf( wszDescription, sizeof( wszDescription ), L"%s\n\n%s", wszDesc, wszData );
	//}
	
	m_pDescriptionLabel->SetText( wszDescription );
	m_pDescriptionLabel->SetVisible( true );

	m_pPreviewImage->SetImage( pDetails->m_szTexturePreviewName );

	InvalidateLayout(true, true);
}

void CAbilityDataPanel::PerformLayout()
{
	BaseClass::PerformLayout();
}

void CAbilityDataPanel::SetupLayout()
{
	for ( int i=0; i<m_iMaxStatLines; i++ )
	{
		GetStatLine( i )->SetupAbilityStatsLineLayout();
	}

	// have to reset the width here or it will keep growing
	SetWide( 10 );
}

void CAbilityDataPanel::SetupLayoutPost( int max_wide )
{
	int cursor_y = 0;
	for ( int i = 0; i < m_iMaxStatLines; i++ )
	{
		GetStatLine(i)->SetPos( 0, cursor_y );
		cursor_y += GetStatLine(i)->GetTall()+YRES(1.5);
	}

	char pszDescText[128];
	m_pDescriptionLabel->GetText( pszDescText, 128 );
	if ( pszDescText[ 0 ] != '\0' )	
	{
		m_pDescriptionLabel->SetPos( 0, cursor_y );
		cursor_y += m_pDescriptionLabel->GetTall();
		
		m_pDescriptionLabel->SetWide( max_wide );
		int iDescX, iDescY;
		m_pDescriptionLabel->GetContentSize( iDescX, iDescY );
		// we have to manually set the height here
		m_pDescriptionLabel->SetTall( iDescY );
		m_pDescriptionLabel->InvalidateLayout(true);
	}

	if ( m_pPreviewImage && m_pPreviewImage->IsVisible() )
	{
		m_pPreviewImage->SetSize( m_pDescriptionLabel->GetWide(), m_pDescriptionLabel->GetWide() / 2 );
		m_pPreviewImage->SetPos( 0, cursor_y );
		cursor_y += m_pPreviewImage->GetTall();
	}

	for ( int i = 0; i < m_DetailLines.Count(); ++i )
	{
		CAbilityDetailLabel *pAbilityDetailLabel = m_DetailLines[ i ];

		if ( m_bFirstPoint )
		{
			pAbilityDetailLabel->SetVisible( false );
			continue;
		}

		cursor_y += m_iBorder;

		pAbilityDetailLabel->SetVisible( true );
		pAbilityDetailLabel->SetPos( 0, cursor_y );
		cursor_y += pAbilityDetailLabel->GetTall();

		pAbilityDetailLabel->SetWide( max_wide );
		pAbilityDetailLabel->InvalidateLayout(true);
	}

	for ( int i = 0; i < m_iMaxStatLines; ++i )
	{
		GetStatLine( i )->SetupAbilityStatsLineLayoutPost( max_wide );
	}

	SetSize( max_wide, cursor_y + m_iBorder );	
	InvalidateLayout( true );
}

void CAbilityDataPanel::ApplySchemeSettings( vgui::IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );

	for ( int i=0; i<ASW_MAX_ABILITY_STAT_LINES; i++ )
	{
		GetStatLine( i )->GetLeftLabel()->SetFgColor(Color(255,255,255,255));
		GetStatLine( i )->GetLeftLabel()->SetFont( scheme->GetFont("ItemDescriptionFont", IsProportional()) );
		GetStatLine( i )->GetLeftLabel()->SetContentAlignment( vgui::Label::a_west );

		GetStatLine( i )->GetRightLabel()->SetFgColor(Color(255,255,255,255));
		GetStatLine( i )->GetRightLabel()->SetFont( scheme->GetFont("ItemDescriptionFont", IsProportional()) );
		GetStatLine( i )->GetRightLabel()->SetContentAlignment( vgui::Label::a_east );
	}

	m_pDescriptionLabel->SetFgColor(Color(255,255,255,255));
	m_pDescriptionLabel->SetFont( scheme->GetFont("ItemDescriptionFont", IsProportional()) );
	m_pDescriptionLabel->SetContentAlignment( vgui::Label::a_northwest );

	SetPaintBackgroundEnabled( false );
}

CAbilityStatsLineLabel* CAbilityDataPanel::GetStatLine( int nLine )
{
	if ( nLine < 0 || nLine >= m_StatLines.Count() )
		return NULL;

	return m_StatLines[ nLine ];
}

void CAbilityDataPanel::SetSparePoints( int nSparePoints )
{
	m_nSparePoints = nSparePoints;

	for ( int i = 0; i < m_DetailLines.Count(); ++i )
	{
		CAbilityDetailLabel *pAbilityDetailLabel = m_DetailLines[ i ];
		pAbilityDetailLabel->m_bBlink = ( m_nSparePoints > 0 );
	}
}