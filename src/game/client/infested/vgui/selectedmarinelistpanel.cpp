#include "cbase.h"
#include "c_asw_player.h"
#include "c_asw_game_resource.h"
#include <vgui/vgui.h>
#include <vgui_controls/Controls.h>
#include "vgui_controls/frame.h"
#include "iclientmode.h"
#include "vgui_controls\Label.h"
#include "vgui_controls\ImagePanel.h"
#include <vgui/ILocalize.h>
#include "SelectedMarinePanel.h"
#include "SelectedMarineListPanel.h"
#include "asw_marine_profile.h"
#include "c_asw_marine_resource.h"
#include "asw_gamerules.h"
#include "c_playerresource.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

ConVar asw_debug_roster_selected("asw_debug_roster_selected", "0", 0, "Debug the selected marines panel on the roster screen");

SelectedMarineListPanel::SelectedMarineListPanel(vgui::Panel *parent, const char *name) : vgui::EditablePanel( parent, name )
{	
	m_hSmallFont = vgui::INVALID_FONT;

	// roster list
	m_ListHeader = new vgui::Label(this, "ListHeaderLabel", "- MARINES -" );
	m_ListHeader->SetContentAlignment(vgui::Label::a_north);

	m_pMarinesLeftLabel = new vgui::Label(this, "MarinesLeftLabel", "");
	m_pMarinesLeftLabel->SetContentAlignment(vgui::Label::a_northwest);
	
	m_pTechReqLabel = new vgui::Label(this, "TechReqLabel", "#asw_tech_required");
	m_pTechReqLabel->SetContentAlignment(vgui::Label::a_northwest);
}

void SelectedMarineListPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	m_ListHeader->SetFont(pScheme->GetFont("Default"));
	m_ListHeader->SetFgColor(pScheme->GetColor("LightBlue", Color(255,255,255,255)));
		
	if (ScreenHeight() <= 600)
		m_hSmallFont = pScheme->GetFont("VerdanaSmall", true);
	else
		m_hSmallFont = pScheme->GetFont("DefaultSmall");
	m_pMarinesLeftLabel->SetFont(m_hSmallFont);
	m_pMarinesLeftLabel->SetFgColor(pScheme->GetColor("DarkGrey", Color(128,128,128,255)));
	m_pTechReqLabel->SetFont(m_hSmallFont);
	m_pTechReqLabel->SetFgColor(pScheme->GetColor("DarkGrey", Color(128,128,128,255)));	
}

SelectedMarineListPanel::~SelectedMarineListPanel()
{

}

void SelectedMarineListPanel::OnThink()
{
	BaseClass::OnThink();	

	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if (player == NULL)
		return;

	C_ASW_Game_Resource* pGameResource = ASWGameResource();	
	if (asw_debug_roster_selected.GetBool())
		Msg("SelectedMarineListPanel::OnThink\n");
	if (!pGameResource)
		return;

	if (asw_debug_roster_selected.GetBool())
		Msg(" game resource exists\n");
	int current_portrait = 0;
	int side = 0;
	float current_y = 0.05;
	// show portraits for this player
	// position the name label
	int current_label = 0;
	if (asw_debug_roster_selected.GetBool())
		Msg("  label count is %d current_label = %d\n", m_PlayerLabels.Count(), current_label);
	if (m_PlayerLabels.Count() <= current_label)
	{
		if (asw_debug_roster_selected.GetBool())
			Msg("   Making new label\n");
		MakeNewLabel();		
		if (asw_debug_roster_selected.GetBool())
			Msg("   label count is %d current_label = %d\n", m_PlayerLabels.Count(), current_label);
	}		
	vgui::Label* pLocalPlayerLabel = m_PlayerLabels[current_label];
	vgui::Label* pLocalSpectatingLabel = m_SpectatingLabels[current_label];
	current_label++;
	if (pLocalPlayerLabel != NULL)
	{
		if (asw_debug_roster_selected.GetBool())
			Msg("  pLocalPlayerLabel isn't null\n");
		/*if (player == pGameResource->GetLeader())
		{
			char buffer[64];
			if (asw_debug_roster_selected.GetBool())
				Msg("printing leader name %s\n", player->GetPlayerName());
			Q_snprintf(buffer, sizeof(buffer), "%s (leader)", player->GetPlayerName());
			pLocalPlayerLabel->SetText(buffer);
		}
		else */if (pGameResource->IsPlayerReady(player))
		{
			char buffer[64];
			//pLocalPlayerLabel->SetText(player->GetPlayerName());
			Q_snprintf(buffer, sizeof(buffer), "%s (ready)", player->GetPlayerName());
			pLocalPlayerLabel->SetText(buffer);
			if (asw_debug_roster_selected.GetBool())
				Msg("printing name %s\n", player->GetPlayerName());
		}
		else
		{
			pLocalPlayerLabel->SetText(player->GetPlayerName());
			if (asw_debug_roster_selected.GetBool())
				Msg("printing name %s\n", player->GetPlayerName());
		}
		pLocalPlayerLabel->SetPos(0, current_y * ScreenHeight());
		pLocalPlayerLabel->SetVisible(true);
	}
	else
	{
		if (asw_debug_roster_selected.GetBool())
			Msg("  pLocalPlayerLabel is null\n");
	}
	current_y += 0.03;

	// go through the marine resource list, any that are set and have this player as commander, show
	if (asw_debug_roster_selected.GetBool())
		Msg("going through marine list looking for local player's marines\n");
	for ( int i=0;i<pGameResource->GetMaxMarineResources();i++ )
	{
		if (asw_debug_roster_selected.GetBool())
			Msg("[%d] ", i);
		C_ASW_Marine_Resource* pMR = pGameResource->GetMarineResource( i );
		if ( pMR )
		{
			if ( asw_debug_roster_selected.GetBool() )
				Msg("[MR] ");
			if ( (C_ASW_Player*) pMR->m_Commander == player )
			{
				if ( m_MarinePanels.Count() <= current_portrait )
					MakeNewMarinePanel();

				if ( m_MarinePanels[current_portrait] )
				{
					if ( asw_debug_roster_selected.GetBool() ) Msg( "[Panel] " );
					CASW_Marine_Profile* profile = pMR->GetProfile();
					if ( profile )
					{
						if ( asw_debug_roster_selected.GetBool() ) Msg( "[Profile] " );
						m_MarinePanels[ current_portrait ]->InitFor( profile );
						m_MarinePanels[ current_portrait ]->UpdateReadyCheck( pMR );
						int per_portrait = ScreenHeight() * 0.0875;
						m_MarinePanels[ current_portrait ]->SetPos(side * per_portrait,
							current_y * ScreenHeight());
						m_MarinePanels[ current_portrait ]->SetVisible( true );
						side = 1 - side;
						current_y += 0.05;
						current_portrait++;
					}
				}
			}
		}
		if (asw_debug_roster_selected.GetBool())
			Msg("\n");
	}
	if (asw_debug_roster_selected.GetBool()) Msg("  done with local player's marines\n");
	if (current_portrait == 0
			&& (pGameResource->IsPlayerReady(player)) // only show spectating if player is ready with no marines
			&& player != pGameResource->GetLeader() )	
	{
		pLocalSpectatingLabel->SetPos(ScreenHeight() * 0.03f, current_y * ScreenHeight());
		pLocalSpectatingLabel->SetSize(0.5f * ScreenWidth(), 0.05f * ScreenHeight());
		pLocalSpectatingLabel->SetVisible(true);
		current_y += 0.03;
	}
	else
	{		
		pLocalSpectatingLabel->SetVisible(false);
	}
	// show portraits for other players
	static int iCounter = 1;
	//if (asw_debug_roster_selected.GetBool()) iCounter++;
	//if (iCounter % 5 == 0) Msg("Listing portraits for %d other players:\n", gpGlobals->maxClients);
	if (asw_debug_roster_selected.GetBool()) Msg("Searching for other player's marines\n");
	for( int iClient = 1; iClient < MAX_PLAYERS; iClient++ )
	{
		if (asw_debug_roster_selected.GetBool()) Msg("Client %d...\n", iClient);
		if (!g_PR->IsConnected(iClient))
		{
			if (asw_debug_roster_selected.GetBool()) Msg("  Skipping %d as not connected\n", iClient);
			continue;
		}

		if ( iClient == player->entindex() )
		{
			if (asw_debug_roster_selected.GetBool()) Msg("  Skipping %d as entindex matches local player's (%d)\n", iClient, player->entindex());
			continue;
		}

		//if (pOtherPlayer && pOtherPlayer != player)
		{
			current_y += 0.05;
			side = 0;
			// make his player label
			if (m_PlayerLabels.Count() <= current_label)
			{
				MakeNewLabel();					
			}				
			vgui::Label* name = m_PlayerLabels[current_label];
			vgui::Label* spectating = m_SpectatingLabels[current_label];
			if (name != NULL)
			{
				//if (pOtherPlayer == pGameResource->GetLeader())
				/*if (iClient == pGameResource->GetLeaderEntIndex())
				{
					char buffer[64];
					//Q_snprintf(buffer, sizeof(buffer), "%s (leader)", pOtherPlayer->GetPlayerName());
					Q_snprintf(buffer, sizeof(buffer), "%s (leader)", g_PR->GetPlayerName(iClient));
					m_PlayerLabels[current_label]->SetText(buffer);
				}
				else */if (pGameResource->IsPlayerReady(iClient))
				{
					char buffer[64];
					//pLocalPlayerLabel->SetText(player->GetPlayerName());
					Q_snprintf(buffer, sizeof(buffer), "%s (ready)", g_PR->GetPlayerName(iClient));
					m_PlayerLabels[current_label]->SetText(buffer);
				}
				else
				{
					//m_PlayerLabels[current_label]->SetText(pOtherPlayer->GetPlayerName());
					m_PlayerLabels[current_label]->SetText(g_PR->GetPlayerName(iClient));
				}						
				m_PlayerLabels[current_label]->SetPos(0, current_y * ScreenHeight());	
				m_PlayerLabels[current_label]->SetSize(0.5f * ScreenWidth(), 0.05f * ScreenHeight());
				m_PlayerLabels[current_label]->SetVisible(true);
			}
			current_label++;
			current_y += 0.03;
			// show all marines owned by this player:
			int iNumMarines = 0;
			if (asw_debug_roster_selected.GetBool()) Msg("  Searching for this player's marines\n");
			for (int i=0;i<pGameResource->GetMaxMarineResources();i++)
			{
				if (asw_debug_roster_selected.GetBool()) Msg("   [%d]", i);
				C_ASW_Marine_Resource* pMR = pGameResource->GetMarineResource(i);
				if (pMR)
				{
					if (asw_debug_roster_selected.GetBool()) Msg("[MR] ");
					if (pMR->m_iCommanderIndex == iClient)
					{
						if (asw_debug_roster_selected.GetBool()) Msg("[Playermatch!] ");
						if (m_MarinePanels.Count() <= current_portrait)
							MakeNewMarinePanel();

						if (m_MarinePanels[current_portrait])
						{
							if (asw_debug_roster_selected.GetBool()) Msg("[panel] ");
							CASW_Marine_Profile* profile = pMR->GetProfile();
							if (profile)
							{
								if (asw_debug_roster_selected.GetBool()) Msg("[profile] ");
								m_MarinePanels[current_portrait]->InitFor(profile);
								m_MarinePanels[current_portrait]->InvalidateLayout(true);
								int per_portrait = ScreenHeight() * 0.0875;
								m_MarinePanels[current_portrait]->SetPos(side * per_portrait,
									current_y * ScreenHeight());
								m_MarinePanels[current_portrait]->SetVisible(true);
								side = 1 - side;
								current_y += 0.05;
								current_portrait++;
								iNumMarines++;
							}
						}			
					}
				}
				if (asw_debug_roster_selected.GetBool()) Msg("\n");
			}
			if (iNumMarines == 0
				&& (pGameResource->IsPlayerReady(iClient))	// only show spectating label if they're ready with no marines
				&& iClient != pGameResource->GetLeaderEntIndex() )		// leader can never be a proper spectator
			{
				spectating->SetPos(ScreenHeight() * 0.03f, current_y * ScreenHeight());
				spectating->SetSize(0.5f * ScreenWidth(), 0.05f * ScreenHeight());
				spectating->SetVisible(true);
				current_y += 0.03;
			}
			else
			{		
				spectating->SetVisible(false);
			}
		}
	}
	// position the label showing how many marines are left
	current_y += 0.05;
	m_pMarinesLeftLabel->SetBounds(0, current_y * ScreenHeight(), GetWide(), ScreenHeight() * 0.2f);
	current_y += 0.03;	
	m_pTechReqLabel->SetBounds(0, current_y * ScreenHeight(), GetWide(), ScreenHeight() * 0.2f);
	m_pTechReqLabel->SetVisible(StillNeedTech());
	current_y += 0.03;

	int iMarinesLeft = pGameResource->m_iMaxMarines - current_portrait;

	if (iMarinesLeft > 0 || pGameResource->m_bOneMarineEach)
	{
		char buffer[8];
		Q_snprintf(buffer, sizeof(buffer), "%d", iMarinesLeft);

		wchar_t wnumber[8];
		g_pVGuiLocalize->ConvertANSIToUnicode(buffer, wnumber, sizeof( wnumber ));
		const char* pszToken = "#asw_marines_left";
		if (pGameResource->m_bOneOfEachClass)
		{
			pszToken = "#asw_marines_one_per_class";
		}
		else if (pGameResource->m_bOneMarineEach)
		{
			if (iMarinesLeft > 0)
				pszToken = "#asw_marines_left_one";			
			else
			{
				// no need for the number here
				g_pVGuiLocalize->ConvertANSIToUnicode("", wnumber, sizeof( wnumber ));
				pszToken = "#asw_one_marine_each";
			}
		}
		else
		{
			pszToken = "#asw_marines_left";
		}
		wchar_t wbuffer[96];		
		g_pVGuiLocalize->ConstructString( wbuffer, sizeof(wbuffer),
			g_pVGuiLocalize->Find(pszToken), 1,
				wnumber);
		m_pMarinesLeftLabel->SetText(wbuffer);
	}
	else	// if all marines are selected and we have no 'one marine' message to say, just hide the label
	{
		m_pMarinesLeftLabel->SetText("");
	}

	// blank out any portraits unoccupied
	if (current_portrait < m_MarinePanels.Count())
	{
		for (int i=current_portrait; i<m_MarinePanels.Count(); i++)
		{
			m_MarinePanels[i]->SetVisible(false);
		}
	}
	// blank out any labels unused
	if (current_label < m_PlayerLabels.Count())
	{
		for (int i=current_label; i<m_PlayerLabels.Count(); i++)
		{
			m_PlayerLabels[i]->SetVisible(false);
			m_SpectatingLabels[i]->SetVisible(false);
		}
		
	}
}

// this is the page for showing the roster, a column on the left
void SelectedMarineListPanel::PerformLayout()
{
	BaseClass::PerformLayout();

	SetSize(ScreenWidth() *0.18, ScreenHeight() * 0.9);
	SetPos(ScreenWidth() * 0.8, ScreenHeight() *0.1);

	m_ListHeader->SetPos(0, 0);
	m_ListHeader->SetSize(ScreenWidth() * 0.18, ScreenHeight() * 0.05);

	// resize all image panels
	for (int i=0;i<m_MarinePanels.Count();i++)
		m_MarinePanels[i]->InvalidateLayout(true);

	for (int i=0;i<m_PlayerLabels.Count();i++)
		m_PlayerLabels[i]->SetSize(ScreenWidth() * 0.5f, ScreenHeight() * 0.05f);
}

void SelectedMarineListPanel::MakeNewLabel()
{
	int index = m_PlayerLabels.AddToTail();
	m_PlayerLabels[index] = new vgui::Label(this, "SelectedMarinesPlayerLabel", "<player>");
	m_PlayerLabels[index]->SetContentAlignment(vgui::Label::a_northwest);

	int sindex = m_SpectatingLabels.AddToTail();
	m_SpectatingLabels[sindex] = new vgui::Label(this, "SelectedMarinesSpecLabel", "#asw_spectating");
	m_SpectatingLabels[sindex]->SetContentAlignment(vgui::Label::a_northwest);	
	m_SpectatingLabels[sindex]->SetFont(m_hSmallFont);
}

void SelectedMarineListPanel::MakeNewMarinePanel()
{
	int index = m_MarinePanels.AddToTail();	
	Msg( "Made new marine panel %d\n", index );
	m_MarinePanels[index] = new SelectedMarinePanel(this, "SelectedMarinePanel");
}

// do the players still need to select a tech to start this mission
bool SelectedMarineListPanel::StillNeedTech()
{
	if ( !ASWGameRules() )
		return false;
	if ( ASWGameRules()->m_bMissionRequiresTech )
	{
		C_ASW_Game_Resource *pGameResource = ASWGameResource();
		if (!pGameResource)
			return false;

		bool bTechSelected = false;
		for ( int i=0;i<pGameResource->GetMaxMarineResources();i++ )
		{
			C_ASW_Marine_Resource *pMR = pGameResource->GetMarineResource(i);
			if ( pMR && pMR->GetProfile() && pMR->GetProfile()->CanHack() )
			{
				bTechSelected = true;
				break;
			}
		}
		return !bTechSelected;
	}
	return false;
}