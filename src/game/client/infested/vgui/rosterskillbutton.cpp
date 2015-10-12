#include "cbase.h"
#include <KeyValues.h>
#include "RosterSkillButton.h"
#include "RosterSkillTreePanel.h"
#include "C_ASW_Player.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "asw_marine_profile.h"
#include "asw_gamerules.h"
#include <vgui_controls/ImagePanel.h>
#include "BriefingTooltip.h"
#include "vgui/ILocalize.h"
#include "SkillAnimPanel.h"
#include "controller_focus.h"
#include "clientmode_shared.h"
#include "c_user_message_register.h"
#include "vgui_controls\PanelListPanel.h"
#include "SelectedMarineListPanel.h"
#include "SelectedMarinePanel.h"
#include "asw_persistent_marines.h"
#include "asw_marine_skills.h"
#include <vgui/IInput.h>

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_debug_tooltips;

using namespace vgui;

RosterSkillButton::RosterSkillButton(vgui::Panel *parent, const char *panelName) :
	vgui::Panel(parent, panelName)
{
	m_pMarineProfile = NULL;
	m_bMouseOver = false;
	m_bPositionSelf = false;
	m_iMaxSkillPoints = 5;
	m_szButtonImageText[0] = '\0';
	m_flScale = 1.0f;

	m_pIcon = new vgui::ImagePanel(this, "SkillButtonImage");
	m_pIcon->SetMouseInputEnabled(false);
	m_pIconHighlight = new vgui::Panel( this, "IconHighlight" );
	m_pIconHighlight->SetMouseInputEnabled( false );
	m_pIconHighlight->SetZPos( 1 );
	m_pIconHighlight->SetVisible( false );
	m_pHeader = new vgui::Label(this, "SkillButtonLabel", " ");	
	m_pHeader->SetMouseInputEnabled(false);
	for (int i=0;i<5;i++)
	{
		m_pPoints[i] = new vgui::ImagePanel(this, "SkillButtonImage");
		m_pPoints[i]->SetImage("swarm/SkillButtons/SkillPoint");
		m_pPoints[i]->SetMouseInputEnabled(false);
		m_pPoints[i]->SetShouldScaleImage(true);
	}
	m_pPlusIcon = new vgui::ImagePanel(this, "SkillPlusImage");
	m_pPlusIcon->SetMouseInputEnabled(false);
	m_pPlusIcon->SetShouldScaleImage(true);
	m_pPlusIcon->SetImage("swarm/SkillButtons/SkillPlus");
	m_pPlusIcon->SetVisible(false);
	m_pPlusIcon->SetZPos( 2 );
	SetMouseInputEnabled(true);
	if (GetControllerFocus())
		GetControllerFocus()->AddToFocusList(this);	
}


RosterSkillButton::~RosterSkillButton()
{
	if (GetControllerFocus())
		GetControllerFocus()->RemoveFromFocusList(this);

	if ( g_hBriefingTooltip.Get() && g_hBriefingTooltip->GetTooltipPanel() == this )
	{
		g_hBriefingTooltip->ClearTooltip();
	}

	if ( g_hBriefingAbilityTooltip.Get() )
	{
		g_hBriefingAbilityTooltip->ClearTooltip();
	}
}


void RosterSkillButton::OnMouseReleased(vgui::MouseCode code)
{
	BaseClass::OnMouseReleased(code);
	
	if ( code != MOUSE_LEFT )
		return;

	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if (!player || !m_pMarineProfile)
	{
		return;
	}

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
	{
		return;
	}

	if (!CanSpendPoint())
		return;

	// request spend a point in our skill
	if ( m_pMarineProfile->GetPersistentMarineID() != -1 )
	{
		if ( !ASWPersistentMarines() )
			return;

		if ( ASWPersistentMarines()->SpendSkill( m_pMarineProfile, m_iSkillButtonIndex ) )
		{
			DoSpendPointAnimation();
			CLocalPlayerFilter filter;
			C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASW.SpendSkillPoint" );
		}
	}
}

void RosterSkillButton::SetMarineProfile( CASW_Marine_Profile* pProfile )
{
	if (!pProfile)
		return;
	m_pMarineProfile = pProfile;

	CASW_Skill_Details *pDetails = MarineSkills()->GetSkillDetails( m_pMarineProfile->GetMarineClass(), m_iSkillButtonIndex );
	if ( pDetails )
	{
		SetButtonImage( pDetails->m_szTextureName );
		m_iMaxSkillPoints = pDetails->m_iMaxPoints;
		ShowSkillButton( true );
	}
	else
	{
		ShowSkillButton( false );
	}
	
	UpdateSkillPointLabel();
}

void RosterSkillButton::ShowSkillButton( bool bVisible )
{
	SetVisible( bVisible );
}

bool ParentsFullVisible( vgui::Panel *pPanel )
{
	while (pPanel->IsVisible() && pPanel->GetAlpha() >= 255)
	{	
		pPanel = pPanel->GetParent();
		if (!pPanel)
			return true;		// got to the top without hitting something that wasn't visible
	}
	return false;
}

void RosterSkillButton::UpdateSkillPointLabel()
{
	if ( m_iSkillButtonIndex == INVALID_SKILL_INDEX )
	{
		m_pHeader->SetVisible( false );
		return;
	}
	// update our skill point count
	if ( m_pHeader && ASWGameResource() && m_pMarineProfile )
	{
		char buffer[128];		
		char cbuffer[128];
		Q_snprintf(buffer, sizeof(buffer), "%d", m_pMarineProfile->GetMarineSkill( m_iSkillButtonIndex ) );
		m_pHeader->GetText(cbuffer, 128);
		if (strcmp(buffer, cbuffer))
		{			
			m_pHeader->SetText(buffer);
			m_pHeader->SetVisible( true );
			if ( IsCursorOver() && IsFullyVisible() && ParentsFullVisible( this ) )
				SetTooltip();
		}
	}
}

void RosterSkillButton::SetButtonImage(const char *szImage)
{
	if (Q_strcmp(szImage, m_szButtonImageText) || m_bMouseOver != (IsCursorOver() && CanSpendPoint()))
	{
		Q_snprintf(m_szButtonImageText, sizeof(m_szButtonImageText), "%s", szImage);
		//char buffer[64];
		m_bMouseOver = (IsCursorOver() && CanSpendPoint());
		m_pIconHighlight->SetVisible( m_bMouseOver );
		//Q_snprintf(buffer, sizeof(buffer), "%s%s", szImage, m_bMouseOver ? "_over" : "");
		
		if ( !ShouldHighlight() )
		{
			m_pPlusIcon->SetVisible(false);
			m_pPlusIcon->SetImage("swarm/SkillButtons/SkillPlus");
		}
		else
		{
			m_pPlusIcon->SetVisible(true);
			if (m_bMouseOver)
			{
				m_pPlusIcon->SetImage("swarm/SkillButtons/SkillPlus_over");
			}
			else
			{
				m_pPlusIcon->SetImage("swarm/SkillButtons/SkillPlus");
			}
		}
		
		
		m_pIcon->SetImage(szImage);
	}
}

bool RosterSkillButton::ShouldHighlight()
{
	return CanSpendPoint();
}

void RosterSkillButton::OnThink()
{
	BaseClass::OnThink();

	UpdateSkillPoints();
	UpdateSkillPointLabel();

	if ( m_iSkillButtonIndex == INVALID_SKILL_INDEX )
	{
		if (IsCursorOver() && IsFullyVisible()
			&& GetAlpha() > 0 && ParentsFullVisible( this ) )
		{
			SetTooltip();
		}
		return;
	}

	// hide or show the plus
	if (!CanSpendPoint())
	{
		m_pPlusIcon->SetVisible(false);		
	}
	else
	{
		m_pPlusIcon->SetVisible(true);
	}

	if ( ShouldHighlight() || ( m_pMarineProfile && m_pMarineProfile->GetMarineSkill( m_iSkillButtonIndex ) > 0 ) )		// icons lit up if you can spend a point in them, or if you have points in them already
	{
		m_pIcon->SetDrawColor( Color( 255, 255, 255, 255 ) );
	}
	else
	{
		m_pIcon->SetDrawColor( Color( 128, 128, 128, 255 ) );
	}

	// light us up if the mouse is over and we have points to spend and this skill doesn't have prereqs
	if (IsCursorOver() && IsFullyVisible()
		&& GetAlpha() > 0 && ParentsFullVisible( this ) )
	{
		SetTooltip();

		// do update of buttonimage
		if (!m_bMouseOver)
			SetMarineProfile(m_pMarineProfile);
	}
	else if (m_bMouseOver)
	{
		// do update of image now we're not over anymore
		SetMarineProfile(m_pMarineProfile);
	}
}

void RosterSkillButton::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	HFont sfont = pScheme->GetFont("DefaultSmall");
	m_pIcon->SetShouldScaleImage(true);
	m_pPlusIcon->SetShouldScaleImage(true);	
	m_pHeader->SetFont(sfont);
	m_pIconHighlight->SetPaintBackgroundEnabled( true );
	m_pIconHighlight->SetBgColor( Color( 255, 255, 255, 64 ) );
	m_pIconHighlight->SetPaintBackgroundType( 0 );
}

void RosterSkillButton::SetTooltip()
{
	if (asw_debug_tooltips.GetBool())
		Msg("skill button setting tooltip");
	int tx, ty, w, h;
	tx = ty = 0;
	LocalToScreen(tx, ty);
	GetSize(w, h);
	//tx += w * 0.5f;
	//ty -= h * 0.01f;
	ty += h;

	//if (g_hBriefingTooltip.Get())
	//	g_hBriefingTooltip->SetTooltip( this, m_pMarineProfile->GetMarineClass(), m_iSkillButtonIndex,
	//		tx, ty, true, false );

	if ( g_hBriefingAbilityTooltip.Get() )
		g_hBriefingAbilityTooltip->SetBriefingTooltip( this, m_pMarineProfile->GetMarineClass(), m_iSkillButtonIndex,
				tx, ty, true, false );
}

void RosterSkillButton::PerformLayout()
{
	int skill_width = YRES( 30 ) * m_flScale;
	int skill_height = YRES( 35 ) * m_flScale;
	SetSize( skill_width, skill_height );
	if ( m_pMarineProfile )
	{
		CASW_Skill_Details *pDetails = MarineSkills()->GetSkillDetails( m_pMarineProfile->GetMarineClass(), m_iSkillButtonIndex );
		if ( pDetails && m_bPositionSelf )
		{
			SetPos( YRES( pDetails->m_iXPos ), YRES( pDetails->m_iYPos ) );
		}
	}
	
	m_pIcon->SetSize(GetWide(), GetWide());
	m_pIcon->SetPos(0,0);
	m_pIconHighlight->SetBounds( 0, 0, GetWide(), GetWide() );
	
	int point_width = GetWide() * 0.15f;
	float point_height = GetWide() * 0.13f;
	int points_left = 0; //GetWide() * 0.1f;
	for (int i=0;i<5;i++)
	{		
		m_pPoints[i]->SetSize(point_width, point_height);
		m_pPoints[i]->SetPos(i * point_width + points_left, GetTall() - point_height);
	}
	int plus_width = GetWide() * 0.2f;
	m_pPlusIcon->SetSize(plus_width, plus_width);
	m_pPlusIcon->SetPos(GetWide() - plus_width * 1.1f, GetWide() - plus_width * 1.1f);
	//m_pPlusIcon->SetPos(plus_width * 0.5f, GetWide() - plus_width * 1.5f);
	m_pHeader->SetPos(GetWide() - point_width * 2.0f ,GetTall() - point_height * 1.5f);
	m_pHeader->SetSize(point_width * 2.0f, GetTall() * 0.2f);
	m_pHeader->SetContentAlignment(vgui::Label::a_east);
}

const wchar_t* RosterSkillButton::GetSkillTooltipTitle()
{
	static wchar_t title_buffer[512];
	const wchar_t* title = g_pVGuiLocalize->FindSafe( GetSkillTooltipTitle_name() );

	_snwprintf( title_buffer, sizeof( title_buffer ), L"%s %d/%d", title, GetNumSkillPoints(), GetMaxSkillPoints() );

	return title_buffer;
}

const char * RosterSkillButton::GetSkillTooltipTitle_name()
{	
	if (!m_pMarineProfile)
		return " ";

	CASW_Skill_Details *pDetails = MarineSkills()->GetSkillDetails( m_pMarineProfile->GetMarineClass(), m_iSkillButtonIndex );
	if ( !pDetails )
		return " ";

	return pDetails->m_szDisplayName;
}

const wchar_t* RosterSkillButton::GetSkillTooltipSubtext()
{
	if ( !m_pMarineProfile )
		return L"No marine profile";
	static wchar_t title_buffer[512];
	title_buffer[0] = 0;
	const wchar_t* title = g_pVGuiLocalize->FindSafe( GetSkillTooltipSubtext_desc() );

	if ( CanSpendPoint() )
	{
		_snwprintf( title_buffer, sizeof( title_buffer ), L"%s\n\n%s", title, g_pVGuiLocalize->FindSafe( "#asw_left_click_to_increase" ) );
	}
	else
	{
		// check point requirements
		CASW_Skill_Details *pDetails = MarineSkills()->GetSkillDetails( m_pMarineProfile->GetMarineClass(), m_iSkillButtonIndex );
		if ( !pDetails )
		{
			return L"Error finding skill details";
		}
		int iTree = m_iSkillButtonIndex / ASW_MAX_SKILLS_PER_TREE;

		wchar_t wszPointsRequired[256];
		wszPointsRequired[0] = NULL;

		if ( pDetails->m_iPreReqOverallPoints > m_pMarineProfile->GetSkillPointsSpentInTree( iTree ) )
		{
			wchar_t wszPoints[16];
			_snwprintf( wszPoints, sizeof( wszPoints ), L"%d", pDetails->m_iPreReqOverallPoints );
			
			g_pVGuiLocalize->ConstructString( wszPointsRequired, sizeof( wszPointsRequired ), g_pVGuiLocalize->Find( "#asw_points_required" ), 2,
				wszPoints,
				g_pVGuiLocalize->FindSafe( MarineSkills()->GetTreeName( m_pMarineProfile->GetMarineClass(), iTree ) ) );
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
			if ( m_pMarineProfile->GetMarineSkill( iOtherSkillIndex ) < pDetails->m_PreReqSkills[r].m_iPointsNeeded )
			{
				g_pVGuiLocalize->ConstructString( wszSkillRequired[ iReqCount ], sizeof( wszSkillRequired[ iReqCount ] ),
					g_pVGuiLocalize->Find( "#asw_skill_required" ), 1,
					g_pVGuiLocalize->FindSafe( pDetails->m_PreReqSkills[r].m_pSkill->m_szDisplayName ) );
				iReqCount++;
			}
		}

		_snwprintf( title_buffer, sizeof( title_buffer ), L"%s", title );

		if ( wszPointsRequired[0] )
		{
			wchar_t title_buffer_copy[256];
			_snwprintf( title_buffer_copy, sizeof( title_buffer_copy ), L"%s\n", title_buffer );
			_snwprintf( title_buffer, sizeof( title_buffer ), L"%s\n%s", title_buffer, wszPointsRequired );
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
	}

	return title_buffer;
}

const char * RosterSkillButton::GetSkillTooltipSubtext_desc()
{
	if (!m_pMarineProfile)
		return " ";

	CASW_Skill_Details *pDetails = MarineSkills()->GetSkillDetails( m_pMarineProfile->GetMarineClass(), m_iSkillButtonIndex );
	if ( !pDetails )
		return " ";

	return pDetails->m_szDescription;
}

bool RosterSkillButton::CanSpendPoint()
{
	if ( !ASWGameRules() || !m_pMarineProfile )
		return false;

	if ( m_pMarineProfile->GetPersistentMarineID() != -1 )
	{
		return ASWPersistentMarines() && ASWPersistentMarines()->CanSpendPoint( m_pMarineProfile, m_iSkillButtonIndex );
	}

	return false;
}

bool RosterSkillButton::HasSpareSkillPoints()
{
	if ( !ASWGameResource() || !m_pMarineProfile )
		return false;

	return m_pMarineProfile->GetSpareSkillPoints() > 0;
}

int RosterSkillButton::GetNumSkillPoints()
{
	if ( !ASWGameResource() || !m_pMarineProfile )
		return false;

	return m_pMarineProfile->GetMarineSkill( m_iSkillButtonIndex );
}

int RosterSkillButton::GetMaxSkillPoints()
{
	return m_iMaxSkillPoints;
}

void RosterSkillButton::UpdateSkillPoints()
{
	if ( !ASWGameResource() || !m_pMarineProfile )
		return;

	if ( m_iSkillButtonIndex == INVALID_SKILL_INDEX )
	{
		for ( int i = 0 ; i < 5; i++ )
		{
			m_pPoints[i]->SetVisible( false );
		}
		return;
	}

	int points = GetNumSkillPoints();
	Color LitColor(255,255,255,255);
	Color UnlitColor(64,64,64,255);
	for (int i=0;i<5;i++)
	{
		if (i>=GetMaxSkillPoints())
		{
			if (m_pPoints[i]->IsVisible())
				m_pPoints[i]->SetVisible(false);
		}
		else
		{
			if (!m_pPoints[i]->IsVisible())
				m_pPoints[i]->SetVisible(true);
			if (i < points)
				m_pPoints[i]->SetDrawColor(LitColor);
			else
				m_pPoints[i]->SetDrawColor(UnlitColor);
		}
	}
}

// make joypad cursor focus on the just the icon
void RosterSkillButton::GetJoypadCursorBounds(int &x, int &y, int &wide, int &tall)
{
	GetBounds(x, y, wide, tall);
	if (m_pIcon)
	{
		int ix, iy;
		m_pIcon->GetBounds(ix, iy, wide, tall);
		x += ix;
		y += iy;
	}		
}

void RosterSkillButton::DoSpendPointAnimation()
{
	SkillAnimPanel *pSkillAnim = dynamic_cast<SkillAnimPanel*>(GetClientMode()->GetViewport()->FindChildByName("SkillAnimPanel", true));
	if (pSkillAnim)
		pSkillAnim->AddParticlesAroundPanel(this);
	else
		Msg("Unable to find SkillAnimPanel panel\n");
}

// ==================================================================

SkillLoadoutButton::SkillLoadoutButton( vgui::Panel *parent, const char *panelName ) : BaseClass( parent, panelName )
{
	m_flScale = 0.9f;
}

SkillLoadoutButton::~SkillLoadoutButton()
{

}

void SkillLoadoutButton::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );

	SetPaintBackgroundEnabled( true );
	SetPaintBackgroundType( 2 );
	SetBgColor( Color( 0, 0, 0, 128 ) );
}

void SkillLoadoutButton::OnMouseReleased( vgui::MouseCode code )
{
	SkillLoadoutPanel *pLoadoutPanel = dynamic_cast<SkillLoadoutPanel*>( GetParent() );
	if ( pLoadoutPanel )
	{
		pLoadoutPanel->OnSkillButtonPressed( this );
	}
}

void SkillLoadoutButton::ShowSkillButton( bool bVisible )
{
	m_pIcon->SetVisible( bVisible );
}

void SkillLoadoutButton::SetTooltip()
{
	if ( m_iSkillButtonIndex == INVALID_SKILL_INDEX )
	{
		if (asw_debug_tooltips.GetBool())
			Msg("skill button setting empty tooltip");
		int tx, ty, w, h;
		tx = ty = 0;
		LocalToScreen(tx, ty);
		GetSize(w, h);
		tx += w * 0.5f;
		ty -= h * 0.01f;

		if (g_hBriefingTooltip.Get())
			g_hBriefingTooltip->SetTooltip(this, "Skill slot", "LEFT CLICK TO SELECT A SKILL FOR THIS SLOT",	// TODO: Localize
			tx, ty);
		return;
	}
	else
	{
		if (asw_debug_tooltips.GetBool())
			Msg("skill button setting tooltip");
		int tx, ty, w, h;
		tx = ty = 0;
		LocalToScreen(tx, ty);
		GetSize(w, h);
		//tx += w * 0.5f;
		//ty -= h * 0.01f;
		ty += h;

		//if (g_hBriefingTooltip.Get())
		//	g_hBriefingTooltip->SetTooltip( this, m_pMarineProfile->GetMarineClass(), m_iSkillButtonIndex,
		//	tx, ty );
		if ( g_hBriefingAbilityTooltip.Get() )
			g_hBriefingAbilityTooltip->SetBriefingTooltip( this, m_pMarineProfile->GetMarineClass(), m_iSkillButtonIndex,
				tx, ty );
	}
}

// ==================================================================

SkillLoadoutPanel::SkillLoadoutPanel( vgui::Panel *parent, const char *panelName ) : BaseClass( parent, panelName )
{
	m_iNumSlotsPerRow = ASW_MAX_SELECTED_SKILLS;
	m_iNumSlots = 0;
}

SkillLoadoutPanel::~SkillLoadoutPanel()
{

}

void SkillLoadoutPanel::PerformLayout()
{
	BaseClass::PerformLayout();

	// layout children first
	int w = m_iBorder;
	int h = m_iBorder;
	int padding = YRES( 2 );
	for ( int i = 0 ; i < m_pSkillButtons.Count() ; i++ )
	{
		m_pSkillButtons[i]->InvalidateLayout( true );
		m_pSkillButtons[i]->GetSize( w, h );
		int row = i / m_iNumSlotsPerRow;
		int column = i - row * m_iNumSlotsPerRow;
		m_pSkillButtons[i]->SetPos( column * ( w + padding ) + m_iBorder, row * ( h + padding ) + m_iBorder );
	}
	int rows = ceil( (float) m_iNumSlots / (float) m_iNumSlotsPerRow );
	SetSize( m_iBorder + MIN( m_iNumSlots, m_iNumSlotsPerRow ) * ( w + padding ) - padding + m_iBorder, m_iBorder + ( h + padding ) * rows - padding + m_iBorder );
}

SkillLoadoutButton* SkillLoadoutPanel::AddSkillButton()
{
	SkillLoadoutButton *pButton = new SkillLoadoutButton( this, "SkillLoadoutButton" );
	return pButton;
}

void SkillLoadoutPanel::UpdateSkillButtons()
{
	CASW_Marine_Profile *pProfile = GetMarineProfile();
	if ( !pProfile )
		return;

	m_iNumSlots = pProfile->GetNumSkillSlots();
	for ( int i = 0; i < pProfile->GetNumSkillSlots(); i++ )
	{
		if ( i >= m_pSkillButtons.Count() )
		{
			SkillLoadoutButton *pButton = AddSkillButton();
			pButton->m_iSkillSlot = i;
			m_pSkillButtons.AddToTail( pButton );
			InvalidateLayout( true );
		}

		m_pSkillButtons[i]->SetSkillIndex( pProfile->GetSelectedSkill( i ) );
		m_pSkillButtons[i]->SetVisible( true );
		m_pSkillButtons[i]->SetMarineProfile( pProfile );
	}

	for ( int i = pProfile->GetNumSkillSlots(); i < m_pSkillButtons.Count(); i++ )
	{
		m_pSkillButtons[i]->SetVisible( false );
	}
}

CASW_Marine_Profile* SkillLoadoutPanel::GetMarineProfile()
{
	return ASWPersistentMarines() ? ASWPersistentMarines()->GetCurrentPersistentMarine() : NULL;
}

void SkillLoadoutPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );

	SetPaintBackgroundEnabled( true );
	SetPaintBackgroundType( 2 );
	SetBgColor( GetSchemeColor( "LoadoutGrid.BgColor", Color( 55, 54, 52, 255 ) , pScheme ) );
}

void SkillLoadoutPanel::OnThink()
{
	UpdateSkillButtons();
}

void SkillLoadoutPanel::OnSkillButtonPressed( SkillLoadoutButton *pButton )
{
	// don't allow changing the last skill slot (healing slot)
	if ( pButton == m_pSkillButtons[ 4 ] )
		return;

	if ( m_hSkillSelectionMenu.Get() )
	{
		m_hSkillSelectionMenu->SetVisible( false );
		m_hSkillSelectionMenu->MarkForDeletion();
		m_hSkillSelectionMenu = NULL;
	}

	vgui::Panel *pParent = GetParent();

	// Show pop up menu to select skill for this slot
	m_hSkillSelectionMenu = new SkillSelectionMenu( pParent->GetParent(), "SkillSelectionMenu", pButton );
	m_hSkillSelectionMenu->SetZPos( 250 );
	m_hSkillSelectionMenu->m_iSkillSlot = pButton->m_iSkillSlot;
	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, -1, "ASWInterface.Button3" );

	if ( pParent )
	{
		pParent->OnCommand( "SkillLoadoutPanelInteraction" );
	}
}

// ==================================================================

vgui::DHANDLE< SkillSelectionMenu > g_hSkillSelectionMenu;

SkillSelectionMenu::SkillSelectionMenu( vgui::Panel *parent, const char *panelName, vgui::Panel *pAlignPanel ) : BaseClass( parent, panelName )
{
	m_iNumSlotsPerRow = 1;
	m_iNumSlots = 0;
	m_hAlignPanel = pAlignPanel;
	m_iSkillSlot = 0;
	g_hSkillSelectionMenu = this;
	m_bMouseWasReleased = false;
}

SkillSelectionMenu::~SkillSelectionMenu()
{

}

SkillLoadoutButton* SkillSelectionMenu::AddSkillButton()
{
	SkillLoadoutButton *pButton = new SkillLoadoutButton( this, "SkillLoadoutButton" );
	return pButton;
}

void SkillSelectionMenu::UpdateSkillButtons()
{
	if ( !vgui::input()->IsMouseDown( MOUSE_LEFT ) )
	{
		m_bMouseWasReleased = true;
	}
	if ( m_bMouseWasReleased && vgui::input()->IsMouseDown( MOUSE_LEFT ) && !IsCursorOver() )
	{
		// Close menu
		SetVisible( false );
		MarkForDeletion();
		return;
	}

	CASW_Marine_Profile *pProfile = GetMarineProfile();
	if ( !pProfile )
		return;

	m_iNumSlots = 0;
	bool bAdded = false;
	for ( int i = 0; i < ASW_MAX_MARINE_SKILLS; i++ )
	{
		CASW_Skill_Details *pDetails = MarineSkills()->GetSkillDetails( pProfile->GetMarineClass(), i );
		if ( !pDetails || pDetails->m_bHidden )
			continue;

		if ( pProfile->GetMarineSkill( i ) <= 0 )
			continue;		

		if ( m_iNumSlots >= m_pSkillButtons.Count() )
		{
			SkillLoadoutButton *pButton = AddSkillButton();
			pButton->m_iSkillSlot = m_iNumSlots;
			m_pSkillButtons.AddToTail( pButton );
			bAdded = true;
		}


		m_pSkillButtons[m_iNumSlots]->SetSkillIndex( i );
		m_pSkillButtons[m_iNumSlots]->SetVisible( true );
		m_pSkillButtons[m_iNumSlots]->SetMarineProfile( pProfile );		
		m_iNumSlots++;
	}
	if ( bAdded )
	{
		InvalidateLayout( true );
	}

	for ( int i = m_iNumSlots; i < m_pSkillButtons.Count(); i++ )
	{
		m_pSkillButtons[i]->SetVisible( false );
	}
}

void SkillSelectionMenu::OnSkillButtonPressed( SkillLoadoutButton *pButton )
{
	CASW_Marine_Profile *pProfile = GetMarineProfile();
	if ( !pProfile )
		return;

	ASWPersistentMarines()->SetSelectedSkill( pProfile->GetPersistentMarineID(), m_iSkillSlot, pButton->GetSkillIndex() );

	vgui::Panel *pParent = GetParent();
	if ( pParent )
	{
		pParent->OnCommand( "SkillLoadoutPanelInteraction" );
	}

	// Close menu
	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, -1, "ASWInterface.teletype3" );
	SetVisible( false );
	MarkForDeletion();
}

void SkillSelectionMenu::PerformLayout()
{
	BaseClass::PerformLayout();

	if ( m_hAlignPanel.Get() )
	{
		int x, y, w, t;
		x = y = 0;
		m_hAlignPanel->GetSize( w, t );
		m_hAlignPanel->LocalToScreen( x, y );

		GetParent()->ScreenToLocal( x, y );
		SetPos( x, y + t );
	}
}
