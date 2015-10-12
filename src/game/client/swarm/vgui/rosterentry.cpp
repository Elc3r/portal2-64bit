#include "cbase.h"
#include "RosterEntry.h"

#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/TextImage.h"
#include "WrappedLabel.h"
#include "asw_marine_profile.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "c_asw_campaign_save.h"
#include "RosterPanel.h"
#include "RosterDetailsPanel.h"
#include "c_asw_player.h"
#include <vgui/ISurface.h>
#include "controller_focus.h"
#include "asw_gamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

RosterEntryPanel::RosterEntryPanel(vgui::Panel *parent, const char *name) : vgui::Panel(parent, name)
{	
	// create a blank imagepanel for the objective pic
	m_MarineImagePanel = new vgui::ImagePanel(this, "RosterEntryImagePanel");
	m_MarineImagePanel->SetShouldScaleImage(true);
	m_MarineImagePanel->SetMouseInputEnabled(false);
		
	m_pPlusImage = new vgui::ImagePanel(this, "RosterEntryPlusImage");
	m_pPlusImage->SetShouldScaleImage(true);
	m_pPlusImage->SetMouseInputEnabled(false);
	m_pPlusImage->SetImage("swarm/SkillButtons/SkillPlus");
	m_pPlusImage->SetAlpha(0);
	m_pPlusImage->SetVisible(false);

	m_pWoundedImage = new vgui::ImagePanel(this, "RosterEntryWoundedImage");
	m_pWoundedImage->SetShouldScaleImage(true);
	m_pWoundedImage->SetMouseInputEnabled(false);

	m_pReservedImage = new vgui::ImagePanel(this, "RosterEntryReservedImage");
	m_pReservedImage->SetShouldScaleImage(true);
	m_pReservedImage->SetMouseInputEnabled(false);

	m_MarineNameLabel = new vgui::Label(this, "RosterEntryPanelLabel", "Marine");
	m_MarineNameLabel->SetMouseInputEnabled(false);

	m_bImageSet = false;
	m_bTextSet = false;
	m_fSlideIn = 0;
	m_RosterDetailsPanel = 0;
	m_fPlusAlpha = 0;
	
	m_fNextPlaySoundTime = 0;
	m_fPlayViewSoundTime = 0;

	m_bShowingWounded = true;
	
	if (GetControllerFocus())
		GetControllerFocus()->AddToFocusList(this, true);
}
	
RosterEntryPanel::~RosterEntryPanel()
{
	if (GetControllerFocus())
		GetControllerFocus()->RemoveFromFocusList(this);
}

void RosterEntryPanel::MarkForDeletion()
{
	if (GetControllerFocus())
		GetControllerFocus()->RemoveFromFocusList(this);
	BaseClass::MarkForDeletion();
}

// a single panel showing a marine
void RosterEntryPanel::PerformLayout()
{	
	int width = ScreenWidth();
	int portrait_size = ScreenHeight() * 0.07f;
	SetSize(width * 0.21, portrait_size);
	int label_left = portrait_size + width * 0.003;
	m_MarineNameLabel->SetSize(width * 0.21 - (label_left + 1), portrait_size);
	m_MarineNameLabel->SetPos(label_left, 0);
	m_MarineImagePanel->SetSize(portrait_size, portrait_size);
	m_MarineImagePanel->SetPos(0, 0);
	int iWoundedSize = width * 0.04 / 3.0f;
	int inset = width * 0.06 * 0.08f;
	m_pWoundedImage->SetSize(iWoundedSize, iWoundedSize);
	m_pWoundedImage->SetPos(inset, portrait_size - (inset + iWoundedSize));
	m_pReservedImage->SetSize(iWoundedSize, iWoundedSize);
	m_pReservedImage->SetPos(inset + iWoundedSize + inset, portrait_size - (inset + iWoundedSize));

	m_pPlusImage->SetSize(iWoundedSize, iWoundedSize);
	m_pPlusImage->SetPos(inset, inset);
}


// sets this roster entry to show the picture/name of the specified profile
void RosterEntryPanel::InitFor(CASW_Marine_Profile* profile)
{
	m_MarineNameLabel->SetText(profile->m_ShortName);
	char imagename[255];
	Q_snprintf(imagename, sizeof(imagename), "swarm/PortraitsSmall/%s", profile->m_PortraitName);

	m_MarineImagePanel->SetImage(imagename);
	m_pWoundedImage->SetImage("swarm/Briefing/statdamage");
	m_bShowingWounded = true;
	m_pReservedImage->SetImage("swarm/Briefing/marinereserved");
	m_Profile = profile;
}

void RosterEntryPanel::OnThink()
{
	BaseClass::OnThink();

	if (!ASWGameRules() || !ASWGameResource())
		return;
	
	m_pPlusImage->SetVisible(false);
	
#ifdef TOOD_ASW_OLD_CHATTER_SYSTEM
	if (m_fPlayViewSoundTime != 0 && m_fPlayViewSoundTime <= gpGlobals->curtime)
	{
		m_fPlayViewSoundTime = 0;
		if (gpGlobals->curtime > m_fNextPlaySoundTime || m_fNextPlaySoundTime == 0)
		{
			CLocalPlayerFilter filter;
			char buffer[128];
			Q_snprintf(buffer, sizeof(buffer), "%s%d", m_Profile->m_Chatter[CHATTER_SELECTION], random->RandomInt(0, m_Profile->m_iChatterCount[CHATTER_SELECTION] -1 ));
			C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, buffer );

			m_fNextPlaySoundTime = gpGlobals->curtime + 1.5f;
		}
	}
#endif

	if (m_RosterPanel->GetAlpha() < 255.0f)	
		m_fSlideIn = -0.2f + (m_RosterPanel->GetAlpha() / 255.0f) + 0.6f* ((7-m_Index) / 7.0f);
	else if (m_fSlideIn < 1.0f)
		m_fSlideIn += gpGlobals->frametime;
	if (m_fSlideIn > 1.0f) m_fSlideIn = 1.0f;

	if (m_fSlideIn < 0) m_fSlideIn = 0;

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	bool bDead = false;
	// hide or show the wounded blood drop and check for dead marines
	if (pGameResource->IsCampaignGame())
	{
		C_ASW_Campaign_Save *pSave = pGameResource->GetCampaignSave();
		if (pSave)			
		{
			if (m_pWoundedImage)
			{
				if (pSave->IsMarineAlive(m_Index))
				{
					if (pSave->IsMarineWounded(m_Index) && !m_pWoundedImage->IsVisible())
					{
						m_pWoundedImage->SetVisible(true);
						if (!m_bShowingWounded)
						{
							m_pWoundedImage->SetImage("swarm/Briefing/statdamage");
							m_bShowingWounded = true;
						}
					}
					else if (!pSave->IsMarineWounded(m_Index) && m_pWoundedImage->IsVisible())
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
			if (!pSave->IsMarineAlive(m_Index))
			{
				bDead = true;
			}
		}
	}

	if (bDead)
	{
		m_MarineImagePanel->SetAlpha(100);
		m_MarineNameLabel->SetFgColor(Color(30,30,30,255));
	}
	else if (pGameResource->IsRosterSelected(m_Index) || pGameResource->IsRosterReserved(m_Index))
	{
		m_MarineImagePanel->SetAlpha(100);
		m_MarineNameLabel->SetFgColor(Color(120,120,120,255));
	}
	else
	{
		m_MarineImagePanel->SetAlpha(255);

		if (IsCursorOver() || m_MarineImagePanel->IsCursorOver() || m_MarineNameLabel->IsCursorOver())
		{
			m_MarineNameLabel->SetFgColor(Color(255,255,255,255));
		}
		else
		{
			m_MarineNameLabel->SetFgColor(Color(128,128,128,255));
		}
	}

	m_pReservedImage->SetVisible(pGameResource->IsRosterReserved(m_Index));
}

void RosterEntryPanel::Paint()
{
	BaseClass::Paint();
}

void RosterEntryPanel::OnMouseReleased(vgui::MouseCode code)
{
	BaseClass::OnMouseReleased(code);

	if ( code != MOUSE_LEFT )
		return;

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	if (m_RosterDetailsPanel)
		m_RosterDetailsPanel->ShowMarineProfile(m_Profile);	

	// don't play sound for a dead man
	bool bDead = false;	
	if (pGameResource->IsCampaignGame())
	{
		C_ASW_Campaign_Save *pSave = pGameResource->GetCampaignSave();
		if (pSave)			
		{			
			if (!pSave->IsMarineAlive(m_Index))
			{
				bDead = true;
				return;
			}
		}
	}

	m_fPlayViewSoundTime = gpGlobals->curtime + 0.6f;
	// clear play view sound time on all other roster entry panels
	if (GetParent())
	{
		int c = GetParent()->GetChildCount();
		for (int i=0;i<c;i++)
		{
			vgui::Panel *pChild = GetParent()->GetChild(i);
			if (pChild != this)
			{
				RosterEntryPanel *r = dynamic_cast<RosterEntryPanel*>(pChild);
				if (r)
				{
					r->m_fPlayViewSoundTime = 0;
				}
			}
		}
	}
}

void RosterEntryPanel::OnMouseDoublePressed(vgui::MouseCode code)
{
	BaseClass::OnMouseDoublePressed(code);

	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if (!player)
		return;

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	if ( code != MOUSE_LEFT )
		return;

	// don't select a dead man
	bool bDead = false;	
	if (pGameResource->IsCampaignGame())
	{
		C_ASW_Campaign_Save *pSave = pGameResource->GetCampaignSave();
		if (pSave)			
		{			
			if (!pSave->IsMarineAlive(m_Index))
			{
				bDead = true;
				return;
			}
		}
	}

	bool bSelectedByMe = false;
	int iMyMarines = 0;
	int iNumMarines = 0;
	for (int i=0; i<pGameResource->GetMaxMarineResources();i++)
	{
		C_ASW_Marine_Resource *pMarineResource = pGameResource->GetMarineResource(i);
		if (pMarineResource)
		{
			iNumMarines++;
			if (pMarineResource->GetProfileIndex() == m_Index)
			{
				bSelectedByMe = (pMarineResource->GetCommander() == player);				
			}
			if (pMarineResource->GetCommander() == player)
			{
				iMyMarines++;
			}
		}
	}

	if (!pGameResource->IsRosterSelected(m_Index))
	{
		bool bFullSelection = ( (iMyMarines > 0 && pGameResource->m_bOneMarineEach)
						|| (iNumMarines >= pGameResource->m_iMaxMarines) );

		if (bFullSelection)
			return;

		player->RosterSelectMarine(m_Index);

#ifdef TOOD_ASW_OLD_CHATTER_SYSTEM
		if (gpGlobals->curtime > m_fNextPlaySoundTime || m_fNextPlaySoundTime == 0)
		{
			CLocalPlayerFilter filter;
			char buffer[128];
			Q_snprintf(buffer, sizeof(buffer), "%s%d", m_Profile->m_Chatter[CHATTER_USE], random->RandomInt(0, m_Profile->m_iChatterCount[CHATTER_USE] -1 ));
			C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, buffer );
			m_fNextPlaySoundTime = gpGlobals->curtime + 1.5f;
		}
#endif
	}
	else if (bSelectedByMe)
		player->RosterDeselectMarine(m_Index);
}

void RosterEntryPanel::OnCursorEntered()
{
	BaseClass::OnCursorEntered();
}

void RosterEntryPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetZPos(21);
	m_MarineNameLabel->SetZPos(22);
	m_MarineImagePanel->SetZPos(22);
	m_pWoundedImage->SetZPos(23);
	m_pWoundedImage->SetVisible(false);	
	m_pReservedImage->SetZPos(23);
	m_pReservedImage->SetVisible(false);
	m_pPlusImage->SetZPos(23);
	m_pPlusImage->SetDrawColor(Color(255,255,255,255));
	m_pPlusImage->SetAlpha(0);
}