#include "cbase.h"
#include <KeyValues.h>
#include "RosterSkillButton.h"
#include "RosterSkillTreePanel.h"
#include "C_ASW_Player.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "asw_marine_profile.h"
#include "asw_gamerules.h"
#include "c_asw_campaign_save.h"
#include <vgui_controls/ImagePanel.h>
#include "BriefingTooltip.h"
#include "vgui/ILocalize.h"
#include "SkillAnimPanel.h"
#include "controller_focus.h"
#include "clientmode_shared.h"
#include "c_user_message_register.h"
#include "vgui_controls\PanelListPanel.h"
#include "RosterEntry.h"
#include "LoadoutPanel.h"
#include "LoadoutRow.h"
#include "SelectedMarineListPanel.h"
#include "SelectedMarinePanel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_debug_tooltips;

using namespace vgui;

RosterSkillButton::RosterSkillButton(vgui::Panel *parent, const char *panelName) :
	vgui::Panel(parent, panelName)
{
	m_iMarineIndex = 0;
	m_pMarineProfile = NULL;
	m_bMouseOver = false;
	m_iMaxSkillPoints = 5;
	m_szButtonImageText[0] = '\0';

	m_pIcon = new vgui::ImagePanel(this, "SkillButtonImage");
	m_pIcon->SetMouseInputEnabled(false);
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
	SetMouseInputEnabled(true);

	if (GetControllerFocus())
		GetControllerFocus()->AddToFocusList(this);
}


RosterSkillButton::~RosterSkillButton()
{
	if (GetControllerFocus())
		GetControllerFocus()->RemoveFromFocusList(this);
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

	if (m_iMarineIndex == -1)
	{
		return;
	}

	if (!CanSpendPoint())
		return;

	// request spend a point in our skill
	player->RosterSpendSkillPoint(m_iMarineIndex, m_iSkillButtonIndex);
}

void RosterSkillButton::SetMarineProfile(CASW_Marine_Profile* pProfile)
{
	if (!pProfile)
		return;
	m_pMarineProfile = pProfile;

	if (!MarineProfileList())
		return;

	// find the index of the current profile in the profile list

	m_iMarineIndex = -1;
	for (int i=0;i<MarineProfileList()->m_NumProfiles;i++)
	{
		if (MarineProfileList()->m_Profiles[i] == m_pMarineProfile)
		{
			m_iMarineIndex = i;
			break;
		}
	}
	
	// todo: set what skill we are, if we're a class specific skill button
	if (m_iSkillButtonIndex < 3)
	{
		// class specific
		if (pProfile->GetMarineClass() == MARINE_CLASS_NCO)
		{
			if (m_iSkillButtonIndex == 0) { SetButtonImage("swarm/SkillButtons/Leadership"); m_iMaxSkillPoints = 5; }
			else if (m_iSkillButtonIndex == 1) { SetButtonImage("swarm/SkillButtons/Vindicator"); m_iMaxSkillPoints = 5; }
			else if (m_iSkillButtonIndex == 2) { SetButtonImage("swarm/SkillButtons/SkillIncendiary"); m_iMaxSkillPoints = 5; }
		}
		else if (pProfile->GetMarineClass() == MARINE_CLASS_SPECIAL_WEAPONS)
		{
			if (m_iSkillButtonIndex == 0) { SetButtonImage("swarm/SkillButtons/Autogun"); m_iMaxSkillPoints = 5; }
			else if (m_iSkillButtonIndex == 1) { SetButtonImage("swarm/SkillButtons/Secondary"); m_iMaxSkillPoints = 5; }
			else if (m_iSkillButtonIndex == 2) { SetButtonImage("swarm/SkillButtons/Piercing"); m_iMaxSkillPoints = 5; }
		}
		else if (pProfile->GetMarineClass() == MARINE_CLASS_MEDIC)
		{
			if (m_iSkillButtonIndex == 0) { SetButtonImage("swarm/SkillButtons/Healing"); m_iMaxSkillPoints = 5; }
			else if (m_iSkillButtonIndex == 1) { SetButtonImage("swarm/SkillButtons/Xenowound"); m_iMaxSkillPoints = 3; }
			else if (m_iSkillButtonIndex == 2) { SetButtonImage("swarm/SkillButtons/Drugs"); m_iMaxSkillPoints = 5; }
		}
		else if (pProfile->GetMarineClass() == MARINE_CLASS_TECH)
		{
			if (m_iSkillButtonIndex == 0) { SetButtonImage("swarm/SkillButtons/Hacking"); m_iMaxSkillPoints = 5; }
			else if (m_iSkillButtonIndex == 1) { SetButtonImage("swarm/SkillButtons/Scanner"); m_iMaxSkillPoints = 3; }
			else if (m_iSkillButtonIndex == 2) { SetButtonImage("swarm/SkillButtons/Engineering"); m_iMaxSkillPoints = 3; }
		}
	}
	else
	{
		// fixed:
		switch (m_iSkillButtonIndex)
		{
		case 3: SetButtonImage("swarm/SkillButtons/Accuracy"); m_iMaxSkillPoints = 5; break;
		case 4: SetButtonImage("swarm/SkillButtons/Grenade"); m_iMaxSkillPoints = 5; break;
		case 5: SetButtonImage("swarm/SkillButtons/Health"); m_iMaxSkillPoints = 5; break;
		case 6: SetButtonImage("swarm/SkillButtons/Melee"); m_iMaxSkillPoints = 5; break;
		case 7: SetButtonImage("swarm/SkillButtons/SkillReload"); m_iMaxSkillPoints = 5; break;
		case 8: SetButtonImage("swarm/SkillButtons/Agility"); m_iMaxSkillPoints = 5; break;
		case 9: SetButtonImage("swarm/SkillButtons/Spare"); m_iMaxSkillPoints = 0; break;
		default: Msg("Warning but skill button\n"); break;
		}
	}
	UpdateSkillPointLabel();
}

void RosterSkillButton::UpdateSkillPointLabel()
{
	// update our skill point count
	if ( m_pHeader && ASWGameResource() )
	{
		char buffer[128];		
		char cbuffer[128];
		Q_snprintf(buffer, sizeof(buffer), "%d", ASWGameResource()->GetMarineSkill(m_iMarineIndex, m_iSkillButtonIndex));
		m_pHeader->GetText(cbuffer, 128);
		if (strcmp(buffer, cbuffer))
		{			
			m_pHeader->SetText(buffer);
			if (IsCursorOver() && IsFullyVisible())
				SetTooltip();
		}
	}
}

void RosterSkillButton::SetButtonImage(const char *szImage)
{
	if (Q_strcmp(szImage, m_szButtonImageText) || m_bMouseOver != (IsCursorOver() && CanSpendPoint()))
	{
		Q_snprintf(m_szButtonImageText, sizeof(m_szButtonImageText), "%s", szImage);
		char buffer[64];
		m_bMouseOver = (IsCursorOver() && CanSpendPoint());
		Q_snprintf(buffer, sizeof(buffer), "%s%s", szImage, m_bMouseOver ? "_over" : "");
		
		if (!CanSpendPoint())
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
		
		m_pIcon->SetImage(buffer);
	}
}

void RosterSkillButton::OnThink()
{
	BaseClass::OnThink();

	UpdateSkillPoints();
	UpdateSkillPointLabel();

	// hide or show the plus
	if (!CanSpendPoint())
	{
		m_pPlusIcon->SetVisible(false);
	}
	else
	{
		m_pPlusIcon->SetVisible(true);
	}

	// light us up if the mouse is over and we have points to spend and this skill doesn't have prereqs
	if (IsCursorOver() && IsFullyVisible()
		&& GetAlpha() > 0)
	{
		// todo: light us up
		// tooltip
		if (g_hBriefingTooltip.Get() && g_hBriefingTooltip->GetTooltipPanel()!= this)
		{
			SetTooltip();
		}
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
	HFont sfont = pScheme->GetFont( "DefaultSmall", IsProportional() );
	m_pIcon->SetShouldScaleImage(true);
	m_pPlusIcon->SetShouldScaleImage(true);	
	m_pHeader->SetFont(sfont);
}

void RosterSkillButton::SetTooltip()
{
	if (asw_debug_tooltips.GetBool())
		Msg("skill button setting tooltip");
	int tx, ty, w, h;
	tx = ty = 0;
	LocalToScreen(tx, ty);
	GetSize(w, h);
	tx += w * 0.5f;
	ty -= h * 0.01f;

	if ( g_hBriefingTooltip.Get() )
	{
		wchar_t wszSkillTooltipTitle[ 1024 ];
		GetSkillTooltipTitle( wszSkillTooltipTitle, sizeof( wszSkillTooltipTitle ) );

		wchar_t wszSkillTooltipSubtext[ 1024 ];
		GetSkillTooltipSubtext( wszSkillTooltipSubtext, sizeof( wszSkillTooltipSubtext ) );

		g_hBriefingTooltip->SetTooltip( this, wszSkillTooltipTitle, wszSkillTooltipSubtext, tx, ty );
	}
}

void RosterSkillButton::PerformLayout()
{
	//int width = ScreenWidth();
	//int height = ScreenHeight();
	m_pIcon->SetSize(GetWide(), GetWide());
	m_pIcon->SetPos(0,0);
	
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

void RosterSkillButton::GetSkillTooltipTitle( wchar_t *pwchBuff, int nBuffSizeInBytes )
{
	char szSkillPoints[ 64 ];
	V_snprintf( szSkillPoints, sizeof( szSkillPoints ), "%d/%d", GetNumSkillPoints(), GetMaxSkillPoints() );
	wchar_t wszSkillPoints[ 64 ];
	g_pVGuiLocalize->ConvertANSIToUnicode( szSkillPoints, wszSkillPoints, sizeof( wszSkillPoints ) );

	g_pVGuiLocalize->ConstructString( pwchBuff, nBuffSizeInBytes, L"%s1 %s2", 2, g_pVGuiLocalize->Find( GetSkillTooltipTitle_name() ), wszSkillPoints );
}

const char * RosterSkillButton::GetSkillTooltipTitle_name()
{	
	if (!m_pMarineProfile)
		return " ";

	if (m_iSkillButtonIndex < 3)
	{
		// class specific
		if (m_pMarineProfile->GetMarineClass() == MARINE_CLASS_NCO)
		{
			if (m_iSkillButtonIndex == 0) return "#asw_leadership";
			else if (m_iSkillButtonIndex == 1) return "#asw_vindicator";
			else if (m_iSkillButtonIndex == 2) return "#asw_incendiarym";
		}
		else if (m_pMarineProfile->GetMarineClass() == MARINE_CLASS_SPECIAL_WEAPONS)
		{
			if (m_iSkillButtonIndex == 0) return "#asw_autogunsk";
			else if (m_iSkillButtonIndex == 1) return "#asw_stopping";
			else if (m_iSkillButtonIndex == 2) return "#asw_piercingbullets";
		}
		else if (m_pMarineProfile->GetMarineClass() == MARINE_CLASS_MEDIC)
		{
			if (m_iSkillButtonIndex == 0) return "#asw_healing";
			else if (m_iSkillButtonIndex == 1) return "#asw_xenowound";
			else if (m_iSkillButtonIndex == 2) return "#asw_combatdrugs";
		}
		else if (m_pMarineProfile->GetMarineClass() == MARINE_CLASS_TECH)
		{
			if (m_iSkillButtonIndex == 0) return "#asw_hacking";
			else if (m_iSkillButtonIndex == 1) return "#asw_scanner";
			else if (m_iSkillButtonIndex == 2) return "#asw_engineering";
		}
	}
	else
	{
		// fixed:
		switch (m_iSkillButtonIndex)
		{
		case 3: return "#asw_accuracy"; break;
		case 4: return "#asw_grenades"; break;
		case 5: return "#asw_health"; break;
		case 6: return "#asw_melee"; break;
		case 7: return "#asw_reloading"; break;
		case 8: return "#asw_agility"; break;
		case 9: return "#asw_points"; break;
		default: return " "; break;
		}
	}
	return " ";
}

void RosterSkillButton::GetSkillTooltipSubtext( wchar_t *pwchBuff, int nBuffSizeInBytes )
{
	g_pVGuiLocalize->ConstructString( pwchBuff, nBuffSizeInBytes, L"%s1\n\n%s2", 2, g_pVGuiLocalize->Find( GetSkillTooltipSubtext_desc() ), g_pVGuiLocalize->Find( "#asw_weapon_tooltip_increase" ) );
}

const char * RosterSkillButton::GetSkillTooltipSubtext_desc()
{
	if (!m_pMarineProfile)
		return " ";

	if (m_iSkillButtonIndex < 3)
	{
		// class specific
		if (m_pMarineProfile->GetMarineClass() == MARINE_CLASS_NCO)
		{
			if (m_iSkillButtonIndex == 0) return "#asw_leadership_desc";
			else if (m_iSkillButtonIndex == 1) return "#asw_vindicator_desc";
			else if (m_iSkillButtonIndex == 2) return "#asw_incendiarym_desc";
		}
		else if (m_pMarineProfile->GetMarineClass() == MARINE_CLASS_SPECIAL_WEAPONS)
		{
			if (m_iSkillButtonIndex == 0) return "#asw_autogun_desc";
			else if (m_iSkillButtonIndex == 1) return "#asw_stopping_desc";
			else if (m_iSkillButtonIndex == 2) return "#asw_piercingbullets_desc";
		}
		else if (m_pMarineProfile->GetMarineClass() == MARINE_CLASS_MEDIC)
		{
			if (m_iSkillButtonIndex == 0) return "#asw_healing_desc";
			else if (m_iSkillButtonIndex == 1) return "#asw_xenowound_desc";
			else if (m_iSkillButtonIndex == 2) return "#asw_combatdrugs_desc";
		}
		else if (m_pMarineProfile->GetMarineClass() == MARINE_CLASS_TECH)
		{
			if (m_iSkillButtonIndex == 0) return "#asw_hacking_desc";
			else if (m_iSkillButtonIndex == 1) return "#asw_scanner_desc";
			else if (m_iSkillButtonIndex == 2) return "#asw_engineering_desc";
		}
	}
	else
	{
		// fixed:
		switch (m_iSkillButtonIndex)
		{
		case 3: return "#asw_accuracy_desc"; break;
		case 4: return "#asw_grenades_desc"; break;
		case 5: return "#asw_health_desc"; break;
		case 6: return "#asw_melee_desc"; break;
		case 7: return "#asw_reloading_desc"; break;
		case 8: return "#asw_agility_desc"; break;
		case 9: return "#asw_points_desc"; break;
		default: return " "; break;
		}
	}
	return " ";

	// todo: provide more info on each skill
	if (CanSpendPoint())
	{
		return "Left click to increase this skill";
	}

	return "Complete missions to\nacquire extra skill points";
}

bool RosterSkillButton::CanSpendPoint()
{
	if (!ASWGameRules())
		return false;

	return ASWGameRules()->CanSpendPoint(C_ASW_Player::GetLocalASWPlayer(), m_iMarineIndex, m_iSkillButtonIndex);
}

bool RosterSkillButton::HasSpareSkillPoints()
{
	return ASWGameResource()->GetMarineSkill(m_iMarineIndex, 9) > 0;		// 9 is in the skill numer for spare skill points
}

int RosterSkillButton::GetNumSkillPoints()
{
	return ASWGameResource()->GetMarineSkill(m_iMarineIndex, m_iSkillButtonIndex);
}

int RosterSkillButton::GetMaxSkillPoints()
{
	return m_iMaxSkillPoints;
}

void RosterSkillButton::UpdateSkillPoints()
{
	if ( !ASWGameResource() )
		return;

	int points = ASWGameResource()->GetMarineSkill(m_iMarineIndex, m_iSkillButtonIndex);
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

void __MsgFunc_ASWSkillSpent( bf_read &msg )
{
	int iRosterIndex = msg.ReadByte();
	int iSkillIndex = msg.ReadByte();
	
	RosterSkillTreePanel *pSkillTree = dynamic_cast<RosterSkillTreePanel*>(GetClientMode()->GetViewport()->FindChildByName("rosterskillspanel", true));
	if (!pSkillTree)
	{
		Msg("ASWSkillSpent: Couldn't find RosterSkillTreePanel\n");
		return;
	}
	if (iSkillIndex < 0 || iSkillIndex >= ASW_NUM_SKILL_BUTTONS || !MarineProfileList())
		return;

	CASW_Marine_Profile* pProfile = MarineProfileList()->GetProfile(iRosterIndex);
	if (pProfile == pSkillTree->m_pMarineProfile)
	{
		if (pSkillTree->m_pSkillButtons[iSkillIndex])
			pSkillTree->m_pSkillButtons[iSkillIndex]->DoSpendPointAnimation();
	}

	// notify roster list that we've just spent a skill
	vgui::PanelListPanel *pList =  dynamic_cast<vgui::PanelListPanel*>(GetClientMode()->GetViewport()->FindChildByName("listpanel_roster", true));
	if (pList)
	{
		RosterEntryPanel *entry = dynamic_cast<RosterEntryPanel*>(pList->GetItemPanel(iRosterIndex));
		if (entry)
		{
			//Msg("resetting alpha on the %d'th entry in the roster list, which has an index of %d\n", iRosterIndex, entry->m_Index);
			entry->m_fPlusAlpha = 0.0f;
		}
	}
	// notify selected marines list that we've just spent a skill
	SelectedMarineListPanel *pSelectedList =  dynamic_cast<SelectedMarineListPanel*>(GetClientMode()->GetViewport()->FindChildByName("marinelistpanel", true));
	if (pSelectedList)
	{
		for (int i=0;i<pSelectedList->m_MarinePanels.Count();i++)
		{
			if (pSelectedList->m_MarinePanels[i])
			{
				CASW_Marine_Profile* pEntryProfile = pSelectedList->m_MarinePanels[i]->m_Profile;
				if (pEntryProfile->m_ProfileIndex == iRosterIndex)
				{
					pSelectedList->m_MarinePanels[i]->m_fPlusAlpha = 0.0f;
				}
			}
		}
	}
	// notify my loadout list that we've just spent a skill
	vgui::PanelListPanel *pMyLoadoutList =  dynamic_cast<vgui::PanelListPanel*>(GetClientMode()->GetViewport()->FindChildByName("listpanel_myloadout", true));
	if (pMyLoadoutList)
	{	
		for (int i=0;i<pMyLoadoutList->GetItemCount();i++)
		{
			LoadoutRow *entry = dynamic_cast<LoadoutRow*>(pMyLoadoutList->GetItemPanel(i));
			if (entry && entry->m_hMarineResource.Get() && entry->m_hMarineResource->GetProfileIndex() == iRosterIndex)
			{
				entry->m_fPlusAlpha = 0.0f;
			}
		}
	}
	// notify other players' loadout list that we've just spent a skill
	vgui::PanelListPanel *pOtherLoadoutList =  dynamic_cast<vgui::PanelListPanel*>(GetClientMode()->GetViewport()->FindChildByName("listpanel_myloadout", true));
	if (pOtherLoadoutList)
	{	
		for (int i=0;i<pOtherLoadoutList->GetItemCount();i++)
		{
			LoadoutRow *entry = dynamic_cast<LoadoutRow*>(pOtherLoadoutList->GetItemPanel(i));
			if (entry && entry->m_hMarineResource.Get() && entry->m_hMarineResource->GetProfileIndex() == iRosterIndex)
			{
				entry->m_fPlusAlpha = 0.0f;
			}
		}
	}
}
USER_MESSAGE_REGISTER( ASWSkillSpent );