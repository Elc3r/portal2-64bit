#include "cbase.h"
#include "LoadoutRow.h"

#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/TextImage.h"
#include "WrappedLabel.h"
#include "asw_marine_profile.h"
#include "c_asw_game_resource.h"
#include "RosterPanel.h"
#include "RosterDetailsPanel.h"
#include "c_asw_player.h"
#include <vgui/ISurface.h>
#include "c_asw_marine_resource.h"
#include "asw_equipment_list.h"
#include "BriefingTooltip.h"
#include "LoadoutPanel.h"
#include "asw_weapon_parse.h"
#include "c_playerresource.h"
#include "asw_gamerules.h"
#include "controller_focus.h"
#include "c_asw_campaign_save.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

using namespace vgui;

LoadoutRow::LoadoutRow(Panel *parent, const char *name) : Panel(parent, name)
{		
	m_pLoadoutPanel = static_cast<LoadoutPanel*>(parent);

	// marine pic
	m_MarineImagePanel = new vgui::ImagePanel(this, "LoadoutRowMarinePic");
	m_MarineImagePanel->SetShouldScaleImage(true);

	m_pWoundedImage = new vgui::ImagePanel(this, "RosterEntryWoundedImage");
	m_pWoundedImage->SetShouldScaleImage(true);
	m_pWoundedImage->SetImage("swarm/Briefing/statdamage");
	m_pWoundedImage->SetMouseInputEnabled(false);
	m_pWoundedImage->SetZPos(23);

	m_pPlusImage = new vgui::ImagePanel(this, "RosterEntryPlusImage");
	m_pPlusImage->SetShouldScaleImage(true);
	m_pPlusImage->SetMouseInputEnabled(false);
	m_pPlusImage->SetImage("swarm/SkillButtons/SkillPlus");
	m_pPlusImage->SetAlpha(0);
	m_pPlusImage->SetZPos(23);

	m_bShowingWounded = true;
	m_fPlusAlpha = 0;

	// equip
	char const *arrPanelNames[] = { "LoadoutRowPrimaryPic", "LoadoutRowSecondaryPic", "LoadoutRowExtraPic", "", "", "", "" };
	for ( int k = 0; k < MIN( ARRAYSIZE( arrPanelNames ), ARRAYSIZE( m_WeaponsImagePanel ) ); ++ k )
	{
		m_WeaponsImagePanel[k] = new LoadoutImagePanel( this, arrPanelNames[k] );
		m_WeaponsImagePanel[k]->SetShouldScaleImage(true);
		m_WeaponsImagePanel[k]->SetMouseInputEnabled(true);
		m_WeaponsImagePanel[k]->AddActionSignalTarget(this);
	}

	wchar_t *text = L"<marinename>";
	m_MarineNameLabel = new vgui::Label(this, "LoadoutRowMarineName", text);
	m_MarineNameLabel->SetContentAlignment(vgui::Label::a_southeast);
	m_MarineNameLabel->SetMouseInputEnabled(false);

	wchar_t *text2 = L" ";
	m_PlayerNameLabel = new vgui::Label(this, "LoadoutRowPlayerName", text2);
	m_PlayerNameLabel->SetContentAlignment(vgui::Label::a_northwest);
	m_PlayerNameLabel->SetMouseInputEnabled(false);
	
	m_hMarineResource = NULL;
	memset( m_iWeaponsInSlotsEquipIndex, -1, sizeof( m_iWeaponsInSlotsEquipIndex ) );
	m_iPlayerIndex = -1;
}

LoadoutRow::~LoadoutRow()
{

}

// a single panel showing a marine
void LoadoutRow::PerformLayout()
{
	int width = ScreenWidth();
	int height = ScreenHeight();

	float row_height = height *0.08;
	float equip_width = row_height * 2;

	SetSize(width * 0.6, height * 0.08);
	m_MarineNameLabel->SetSize(width * 0.108, row_height*0.5);
	m_MarineNameLabel->SetPos(width * 0, row_height*0.5);

	m_PlayerNameLabel->SetSize(width * 0.81, row_height*0.7);
	m_PlayerNameLabel->SetPos(width * 0, 0);

	m_MarineImagePanel->SetSize(row_height, row_height);
	m_MarineImagePanel->SetPos(width * 0.12, 0);

	int iWoundedSize = ScreenWidth() * 0.04 / 3.0f;
	int inset = ScreenWidth() * 0.06 * 0.08f;
	m_pWoundedImage->SetSize(iWoundedSize, iWoundedSize);
	m_pWoundedImage->SetPos(width * 0.12 + inset, (ScreenHeight() * 0.08) - (inset + iWoundedSize));

	m_pPlusImage->SetSize(iWoundedSize, iWoundedSize);
	m_pPlusImage->SetPos(width * 0.12 + (row_height - (iWoundedSize + inset)), row_height - (iWoundedSize + inset));

	float arrPanelWidthFactor[] = { 1, 1, 0.5 };
	for ( int k = 0; k < ARRAYSIZE( m_WeaponsImagePanel ); ++ k )
	{
		float flFactor = arrPanelWidthFactor[ ClampArrayBounds( k, ARRAYSIZE( arrPanelWidthFactor ) - 1 ) ];
		m_WeaponsImagePanel[k]->SetSize( equip_width * flFactor, row_height );
	}

	float equip_x = width * 0.15 + row_height + 0.01;
	float equip_spacing = equip_width + (width*0.02);

	for ( int k = 0; k < ARRAYSIZE( m_WeaponsImagePanel ); ++ k )
	{
		m_WeaponsImagePanel[k]->SetPos( equip_x, 0 );
		equip_x += equip_spacing;
	}
}


void LoadoutRow::OnThink()
{
	BaseClass::OnThink();
	UpdateMarineResource();
	UpdatePlayerName();
	UpdateEquipPanels();

	m_PlayerNameLabel->SetContentAlignment(vgui::Label::a_northwest);
	m_MarineNameLabel->SetContentAlignment(vgui::Label::a_southeast);

	if (!IsVisible() || !m_pLoadoutPanel || !m_pLoadoutPanel->IsVisible()
		|| GetAlpha() <= 0 || m_pLoadoutPanel->GetAlpha() <= 0)
		return;	
	
	for ( int k = 0; k < ARRAYSIZE( m_WeaponsImagePanel ); ++ k )
	{
		// set the highlight color accordingly
		if ( m_WeaponsImagePanel[k]->IsCursorOver() || m_WeaponsImagePanel[k]->m_bSelected )
			m_WeaponsImagePanel[k]->SetDrawColor(m_LitColor);
		else
			m_WeaponsImagePanel[k]->SetDrawColor(m_NormalColor);

		// set tooltips for our various elements
		if ( m_WeaponsImagePanel[k]->IsCursorOver() && m_WeaponsImagePanel[k]->IsFullyVisible() )
		{
			if ( g_hBriefingTooltip.Get() && g_hBriefingTooltip->GetTooltipPanel() != m_WeaponsImagePanel[k] )
			{
				CASW_EquipItem* pItem = ASWEquipmentList()->GetItemForSlot( k, m_iWeaponsInSlotsEquipIndex[k] );
				if ( !pItem )
					continue;

				CASW_WeaponInfo* pWeaponData = ASWEquipmentList()->GetWeaponDataFor(pItem->m_EquipClass);
				int tx, ty, w, h;
				tx = ty = 0;
				m_WeaponsImagePanel[k]->LocalToScreen(tx, ty);
				m_WeaponsImagePanel[k]->GetSize(w, h);
				tx += w * 0.5f;
				ty -= h * 0.25f;

				int screenx, screeny;
				vgui::surface()->GetScreenSize( screenx, screeny );
				if (ty < screeny * 0.1f)
					ty += h * 2.5f;
				g_hBriefingTooltip->SetTooltip(m_WeaponsImagePanel[k], pWeaponData->szEquipLongName, GetTooltipSubText(),
					tx, ty);

				m_pLoadoutPanel->ShowWeaponInfo( k < 2, m_iWeaponsInSlotsEquipIndex[k] );
			}
		}
	}

	if ( !ASWGameResource() || !m_hMarineResource.Get() )
		return;

	C_ASW_Game_Resource *pGameResource = ASWGameResource();

	CASW_Marine_Profile* pProfile = m_hMarineResource->GetProfile();
	if (!pProfile)
		return;

	int ProfileIndex = pProfile->m_ProfileIndex;

	// hide or show the wounded blood drop and check for dead marines
	if (pGameResource->IsCampaignGame())
	{
		C_ASW_Campaign_Save *pSave = pGameResource->GetCampaignSave();
		if (pSave)			
		{			
			if (m_pWoundedImage)
			{
				if (pSave->IsMarineAlive(ProfileIndex))
				{
					if (pSave->IsMarineWounded(ProfileIndex) && !m_pWoundedImage->IsVisible())
					{
						m_pWoundedImage->SetVisible(true);
						if (!m_bShowingWounded)
						{
							m_pWoundedImage->SetImage("swarm/Briefing/statdamage");
							m_bShowingWounded = true;
						}
					}
					else if (!pSave->IsMarineWounded(ProfileIndex) && m_pWoundedImage->IsVisible())
					{
						m_pWoundedImage->SetVisible(false);
					}
				}
				else
				{
					if (m_bShowingWounded)
					{
						m_pWoundedImage->SetImage("swarm/Briefing/deadmarine");
						m_bShowingWounded = false;
					}
					m_pWoundedImage->SetVisible(true);
				}
			}
		}
		else
		{
			m_pWoundedImage->SetVisible(false);
		}
	}
	else
	{
		m_pWoundedImage->SetVisible(false);
	}

	int iSpare = pGameResource->GetMarineSkill(ProfileIndex, ASW_NUM_MARINE_SKILLS-1);
	if (iSpare > 0)
	{
		if (m_fPlusAlpha < 1.0f)
		{
			m_fPlusAlpha += gpGlobals->frametime;
			if (m_fPlusAlpha > 1.0f)
				m_fPlusAlpha = 1.0f;			
		}
		m_pPlusImage->SetVisible(true);
		m_pPlusImage->SetAlpha(m_fPlusAlpha * 255.0f);
	}
	else
	{
		if (m_fPlusAlpha > 0)
		{
			m_fPlusAlpha -= gpGlobals->frametime;
			if (m_fPlusAlpha < 0)
				m_fPlusAlpha = 0;			
		}
		m_pPlusImage->SetVisible(true);
		m_pPlusImage->SetAlpha(m_fPlusAlpha * 255.0f);
	}
}

void LoadoutRow::OnMouseReleased(MouseCode code)
{
	BaseClass::OnMouseReleased(code);
	// check for clicking on a slot - should start selecting equipment for this slot,
	//  or show detailed weapon info depending on the mouse button pressed
	for ( int k = 0; k < ARRAYSIZE( m_WeaponsImagePanel ); ++ k )
	{
		bool bCursorOver = false;

		if ( ASWInput()->ControllerModeActive() )
		{
			bCursorOver = ( GetControllerFocus()->GetFocusPanel() == m_WeaponsImagePanel[k] );
		}
		else
		{
			bCursorOver = m_WeaponsImagePanel[k]->IsCursorOver();
		}
		if ( !bCursorOver )
			continue;

		if (code == MOUSE_LEFT && IsPlayerRow())
		{
			m_pLoadoutPanel->HighlightEquip(m_WeaponsImagePanel[k]);
			m_pLoadoutPanel->SelectingEquip(k, m_hMarineResource.Get());
		}
		else if (code == MOUSE_RIGHT)
		{
			m_pLoadoutPanel->ShowWeaponInfo( k < 2, m_iWeaponsInSlotsEquipIndex[k] );
		}
	}
}

void LoadoutRow::OnCursorEntered()
{
	BaseClass::OnCursorEntered();

}

void LoadoutRow::SetMarineResource(C_ASW_Marine_Resource* pMarineResource)
{
	if (m_hMarineResource.Get() == pMarineResource)
		return;

	m_hMarineResource = pMarineResource;
	CASW_Marine_Profile* pProfile = pMarineResource->GetProfile();
	if (!pProfile)
		return;

	m_MarineNameLabel->SetText(pProfile->m_ShortName);
	char imagename[255];
	Q_snprintf(imagename, sizeof(imagename), "swarm/PortraitsSmall/%s", pProfile->m_PortraitName);
	m_MarineImagePanel->SetImage(imagename);

	m_pWoundedImage->SetImage("swarm/Briefing/statdamage");	
	m_bShowingWounded = true;

	C_ASW_Player *player = C_ASW_Player::GetLocalASWPlayer();
	if (!player)
		return;
	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	int ProfileIndex = pProfile->m_ProfileIndex;
	int iSpare = pGameResource->GetMarineSkill(ProfileIndex, ASW_NUM_MARINE_SKILLS-1);	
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

	UpdateMarineResource();
	UpdateEquipPanels();

	//if (m_PlayerNameLabel)
	//{
		//if (pMarineResource->GetCommander() && pMarineResource->GetCommander() == C_ASW_Player::GetLocalASWPlayer())
		//{
			//m_PlayerNameLabel->SetFgColor(Color(255,255,255,255));
		//}
		//else
		//{
			//m_MarineNameLabel->SetFgColor(Color(128,128,128,255));
		//}
	//}
}

void LoadoutRow::UpdateMarineResource()
{
	if (m_hMarineResource.Get() == NULL)
		return;
	CASW_Marine_Profile* pProfile = m_hMarineResource->GetProfile();
	if (!pProfile)
		return;

	m_MarineNameLabel->SetText(pProfile->m_ShortName);
	char imagename[255];
	Q_snprintf(imagename, sizeof(imagename), "swarm/PortraitsSmall/%s", pProfile->m_PortraitName);
	m_MarineImagePanel->SetImage(imagename);

	m_pWoundedImage->SetImage("swarm/Briefing/statdamage");	
	m_bShowingWounded = true;
}

void LoadoutRow::UpdateEquipPanels()
{
	if (m_hMarineResource.Get() == NULL)
		return;

	if ( !ASWEquipmentList() )
		return;

	for ( int k = 0; k < ARRAYSIZE( m_WeaponsImagePanel ); ++ k )
	{
		if ( m_iWeaponsInSlotsEquipIndex[k] == m_hMarineResource->m_iWeaponsInSlots[k] )
			continue;
		
		m_iWeaponsInSlotsEquipIndex[k] = m_hMarineResource->m_iWeaponsInSlots[k];
		
		// need to get weapon class from equipment list
		CASW_EquipItem* pItem = ASWEquipmentList()->GetItemForSlot( k, m_iWeaponsInSlotsEquipIndex[k] );
		if (!pItem)
			continue;

		CASW_WeaponInfo* pWeaponData = ASWEquipmentList()->GetWeaponDataFor(pItem->m_EquipClass);
		m_WeaponsImagePanel[k]->SetImage(pWeaponData->szEquipIcon);
	}
}

void LoadoutRow::SetPlayer(int iPlayerIndex) //C_ASW_Player *pPlayer)
{
	m_iPlayerIndex = iPlayerIndex;
}

void LoadoutRow::UpdatePlayerName()
{	
	if (m_iPlayerIndex == -1 || !ASWGameRules())
	{
		m_PlayerNameLabel->SetText(" ");
		return;
	}

	C_ASW_Game_Resource *pGameResource = ASWGameResource();
	if (!pGameResource)
		return;
	
	
	if (m_iPlayerIndex == pGameResource->GetLeaderEntIndex())
	{
		char buffer[64];		
		Q_snprintf(buffer, sizeof(buffer), "%s\n(leader)", g_PR->GetPlayerName(m_iPlayerIndex));
		m_PlayerNameLabel->SetText(buffer);
	}
	else if (pGameResource->IsPlayerReady(m_iPlayerIndex))
	{
		char buffer[64];
		Q_snprintf(buffer, sizeof(buffer), "%s\n(ready)", g_PR->GetPlayerName(m_iPlayerIndex));
		m_PlayerNameLabel->SetText(buffer);		
	}
	else
	{
		char buffer[64];
		Q_snprintf(buffer, sizeof(buffer), "%s", g_PR->GetPlayerName(m_iPlayerIndex));
		m_PlayerNameLabel->SetText(buffer);		
	}
}

void LoadoutRow::ApplySchemeSettings(IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	
	Color colFill = pScheme->GetColor("DarkBlueTrans", Color(0,0,0,64));
	colFill.SetColor(65,74,96,128);	// HACK: ignoring scheme color!

	m_LitColor = pScheme->GetColor("White", Color(255,255,255,255));
	m_NormalColor = pScheme->GetColor("LightBlue", Color(64,64,255,255));
	
	m_PlayerNameLabel->SetFgColor(Color(255,255,255,255));

	for ( int k = 0; k < ARRAYSIZE( m_WeaponsImagePanel ); ++ k )
	{
		m_WeaponsImagePanel[k]->SetFillColor( colFill );
		m_WeaponsImagePanel[k]->SetDrawColor( m_NormalColor );
	}
}

const char* LoadoutRow::GetTooltipSubText()
{
	if ( IsPlayerRow() )
		return "#asw_weapon_tooltip_change";
	else
		return "";

	/*
	if (IsPlayerRow())
		return "Left click to change\nRight click for weapon info";
	else
		return "Right click for weapon info";
	*/
}

void LoadoutRow::OnCommand(char const* command)
{
	//Msg("row got command: %s\n");
}

bool LoadoutRow::IsPlayerRow()
{
	if (!m_hMarineResource.Get())
		return false;

	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if (!player)
		return false;

	return (m_hMarineResource->GetCommanderIndex() == player->entindex());
}

LoadoutImagePanel::LoadoutImagePanel(vgui::Panel *parent, const char *name, vgui::Panel* pClickTarget,
					int iIndex, bool bRegular) :
	ImagePanel(parent, name),
	m_bRegular(bRegular),
	m_iIndex(iIndex),
	m_bSelected(false)
{
	if (pClickTarget)
		m_pClickTarget = pClickTarget;
	else
		m_pClickTarget = parent;

	if (GetControllerFocus())
		GetControllerFocus()->AddToFocusList(this);	
}

LoadoutImagePanel::~LoadoutImagePanel()
{
	if (GetControllerFocus())
		GetControllerFocus()->RemoveFromFocusList(this);
}

void LoadoutImagePanel::OnMouseReleased(vgui::MouseCode code)
{
	LoadoutPanel* pPanel = dynamic_cast<LoadoutPanel*>(m_pClickTarget);
	if (pPanel)
	{
		pPanel->EquipClicked(code, this);
	}
	else
	{	
		m_pClickTarget->OnMouseReleased(code);
	}
}