#include "cbase.h"
#include "BriefingOptionsPanel.h"
#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/TextImage.h"
#include "ImageButton.h"
#include "asw_gamerules.h"
#include "c_asw_player.h"
#include "c_asw_game_resource.h"
#include "controller_focus.h"
#include "BriefingDialog.h"
#include "BriefingTooltip.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_debug_tooltips;
extern ConVar asw_campaign_death;

BriefingOptionsPanel::BriefingOptionsPanel(vgui::Panel *parent, const char *name) : vgui::Panel(parent, name)
{	
	m_pDifficultyLabel = new vgui::Label(this, "DifficultyLabel", "#asw_difficulty");
	m_pSkillLevelLabel = new vgui::Label(this, "SkillLevelLabel", " ");
	m_pSkillDescriptionLabel  = new vgui::Label(this, "SkillDLevelLabel", " ");
	m_pSkillDescriptionLabel->SetWrap(true);
	m_pDifficultyDownButton = new ImageButton(this, "DifficultyDownButton", "-");
	m_pDifficultyDownButton->SetContentAlignment(vgui::Label::a_center);
	m_pDifficultyDownButton->SetButtonTexture("swarm/Briefing/ShadedButton");
	m_pDifficultyDownButton->SetButtonOverTexture("swarm/Briefing/ShadedButton_over");
	m_pDifficultyDownButton->AddActionSignalTarget(this);
	KeyValues *msg = new KeyValues("Command");
	msg->SetString("command", "Down");
	m_pDifficultyDownButton->SetCommand(msg);
	m_pDifficultyUpButton = new ImageButton(this, "DifficultyUpButton", "+");
	m_pDifficultyUpButton->SetContentAlignment(vgui::Label::a_center);
	m_pDifficultyUpButton->SetButtonTexture("swarm/Briefing/ShadedButton");
	m_pDifficultyUpButton->SetButtonOverTexture("swarm/Briefing/ShadedButton_over");
	m_pDifficultyUpButton->AddActionSignalTarget(this);
	KeyValues *msg2 = new KeyValues("Command");
	msg2->SetString("command", "Up");
	m_pDifficultyUpButton->SetCommand(msg2);
	m_iLastSkillLevel = 2;
	m_pSkillLevelLabel->SetText("#asw_difficulty_normal");
	m_pSkillDescriptionLabel->SetText("#asw_difficulty_chooser_normald");

	m_pReviveButton = new ImageButton(this, "ReviveButton", "");
	m_pReviveButton->SetContentAlignment(vgui::Label::a_center);
	m_pReviveButton->SetButtonTexture("swarm/Briefing/ShadedButton");
	m_pReviveButton->SetButtonOverTexture("swarm/Briefing/ShadedButton_over");
	m_pReviveButton->SetText("#asw_revive_marines");
	m_pReviveButton->AddActionSignalTarget(this);
	KeyValues *revivek = new KeyValues("Command");
	revivek->SetString("command", "ReviveMarines");
	m_pReviveButton->SetCommand(revivek);

	m_pStyleLabel = new vgui::Label(this, "StyleLabel", "#asw_style");
	for (int i=0;i<ASW_NUM_GAME_STYLES;i++)
	{
		m_pGameStyle[i] = new ImageButton(this, "GameStyleButton", "");
		m_pGameStyle[i]->SetContentAlignment(vgui::Label::a_center);
		m_pGameStyle[i]->SetButtonTexture("swarm/Briefing/ShadedButton");
		m_pGameStyle[i]->SetButtonOverTexture("swarm/Briefing/ShadedButton_over");
		m_pGameStyle[i]->AddActionSignalTarget(this);
		m_pGameStyle[i]->SetVisible(false);
	}
	
	KeyValues *gamestyle0 = new KeyValues("Command");
	gamestyle0->SetString("command", "GameStyleNormal");
	m_pGameStyle[0]->SetCommand(gamestyle0);

	KeyValues *gamestyle1 = new KeyValues("Command");
	gamestyle1->SetString("command", "GameStyleCarnage");
	m_pGameStyle[1]->SetCommand(gamestyle1);

	KeyValues *gamestyle2 = new KeyValues("Command");
	gamestyle2->SetString("command", "GameStyleUber");
	m_pGameStyle[2]->SetCommand(gamestyle2);

	KeyValues *gamestyle3 = new KeyValues("Command");
	gamestyle3->SetString("command", "GameStyleHardcore");
	m_pGameStyle[3]->SetCommand(gamestyle3);

	m_pGameStyle[0]->SetText("#asw_gamestyle_normal");
	m_pGameStyle[1]->SetText("#asw_gamestyle_carnage");
	m_pGameStyle[2]->SetText("#asw_gamestyle_uber");
	m_pGameStyle[3]->SetText("#asw_gamestyle_hardcore");

	if (GetControllerFocus())
	{
		GetControllerFocus()->AddToFocusList(m_pDifficultyDownButton);
		GetControllerFocus()->AddToFocusList(m_pDifficultyUpButton);
		GetControllerFocus()->AddToFocusList(m_pReviveButton);
		for (int i=0;i<ASW_NUM_GAME_STYLES;i++)
		{
			GetControllerFocus()->AddToFocusList(m_pGameStyle[i]);
		}
	}
}

void BriefingOptionsPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	m_pSkillLevelLabel->SetFont(pScheme->GetFont( "Default", IsProportional() ) );
	m_pSkillLevelLabel->SetFgColor(pScheme->GetColor("LightBlue", Color(255,255,255,255)));	
	m_pSkillDescriptionLabel->SetFont(pScheme->GetFont( "Default", IsProportional() ) );
	m_pSkillDescriptionLabel->SetFgColor(pScheme->GetColor("White", Color(255,255,255,255)));	
	m_pDifficultyLabel->SetFont( pScheme->GetFont( "Default", IsProportional() ) );

	m_pStyleLabel->SetFont( pScheme->GetFont("Default", IsProportional() ) );

	for (int i=0;i<ASW_NUM_GAME_STYLES;i++)
	{
		m_pGameStyle[i]->SetFont( pScheme->GetFont( "Default", IsProportional() ) );
		m_pGameStyle[i]->SetFgColor(pScheme->GetColor("LightBlue", Color(255,255,255,255)));	
	}

	Color white(255,255,255,255);
	Color disabled(64,64,64,255);
	Color blue(66,142,192,255);
	Color black(0,0,0,255);		
	m_pReviveButton->SetColors(white, disabled, blue, disabled, white);
}

BriefingOptionsPanel::~BriefingOptionsPanel()
{
	if (GetControllerFocus())
	{
		GetControllerFocus()->RemoveFromFocusList(m_pDifficultyDownButton);
		GetControllerFocus()->RemoveFromFocusList(m_pDifficultyUpButton);
		GetControllerFocus()->RemoveFromFocusList(m_pReviveButton);
		for (int i=0;i<ASW_NUM_GAME_STYLES;i++)
		{
			GetControllerFocus()->RemoveFromFocusList(m_pGameStyle[i]);
		}
	}
}

void BriefingOptionsPanel::OnCommand(char const* command)
{
	//Msg("BriefingOptionsPanel row got command: %s\n", command);
	if (!stricmp(command, "Up"))
	{
		if (C_ASW_Player::GetLocalASWPlayer())
		{
			C_ASW_Player::GetLocalASWPlayer()->RequestSkillUp();
			CLocalPlayerFilter filter;
			C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Button3" );
		}
	}
	else if (!stricmp(command, "Down"))
	{
		if (C_ASW_Player::GetLocalASWPlayer())
		{
			C_ASW_Player::GetLocalASWPlayer()->RequestSkillDown();
			CLocalPlayerFilter filter;
			C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Button3" );
		}
	}
	else if (!stricmp(command, "GameStyleNormal"))
	{		
		Msg("activating normal mode\n");
		engine->ClientCmd("cl_carnage 0; cl_uber 0; cl_hardcore 0");
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Button3" );
	}
	else if (!stricmp(command, "GameStyleCarnage"))
	{
		Msg("activating carnage mode\n");
		engine->ClientCmd("cl_carnage 1; cl_uber 0; cl_hardcore 0");
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Button3" );
	}
	else if (!stricmp(command, "GameStyleUber"))
	{		
		Msg("activating uber mode\n");
		engine->ClientCmd("cl_carnage 0; cl_uber 1; cl_hardcore 0");
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Button3" );
	}
	else if (!stricmp(command, "GameStyleHardcore"))
	{		
		Msg("activating hardcore mode\n");
		engine->ClientCmd("cl_carnage 0; cl_uber 0; cl_hardcore 1");
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Button3" );
	}
	else if (!stricmp(command, "ReviveMarines"))
	{				
		if (m_pReviveButton->IsEnabled() && m_pReviveButton->IsVisible())
		{
			new BriefingDialog(GetParent()->GetParent(), "ReviveDialog", "#asw_revive_warning",
				"#asw_revive_marines", "#asw_button_cancel", "cl_revive");
		}
	}	
}

// this is the page for showing the roster, a column on the left
void BriefingOptionsPanel::PerformLayout()
{
	int width = ScreenWidth();
	int height = ScreenHeight();

	SetSize(width, height * 0.9);
	SetPos(0, height *0.09);

	int options_left = width * 0.22f;
	int options_y = height * 0.15f;

	m_pDifficultyLabel->SetSize(width * 0.4f, height * 0.06f);
	m_pSkillLevelLabel->SetSize(width * 0.4f, height * 0.06f);
	m_pDifficultyLabel->SetPos(options_left, options_y);	 options_y += height * 0.05f;
	m_pSkillLevelLabel->SetPos(options_left, options_y);
	
	m_pDifficultyUpButton->SetPos(options_left + width * 0.29f, options_y);
	m_pDifficultyUpButton->SetSize(width * 0.03f, width * 0.03f);
	m_pDifficultyDownButton->SetPos(options_left + width * 0.25f, options_y);
	m_pDifficultyDownButton->SetSize(width * 0.03f, width * 0.03f);

	options_y += height * 0.05f;
	m_pSkillDescriptionLabel->SetPos(options_left, options_y);
	m_pSkillDescriptionLabel->SetSize(width - (options_left * 2), height * 0.15f);
	m_pSkillDescriptionLabel->InvalidateLayout(true);
	m_pSkillDescriptionLabel->GetTextImage()->RecalculateNewLinePositions();

	options_y += 0.18f * height;

	m_pStyleLabel->SetSize(width * 0.4f, height * 0.06f);
	m_pStyleLabel->SetPos(options_left, options_y);

	options_y = height * 0.5f;

	for (int i=0;i<ASW_NUM_GAME_STYLES;i++)
	{
		m_pGameStyle[i]->SetBounds(options_left, options_y + height * 0.053f * i, width * 0.17f, height * 0.05f);
	}

	m_pReviveButton->SetBounds(width * 0.60f, options_y, width * 0.17f, height * 0.05f);
}

void BriefingOptionsPanel::OnThink()
{
	if (!ASWGameRules())
		return;
	
	// check the label reflects the actual difficulty of the game rules
	if (m_iLastSkillLevel != ASWGameRules()->GetSkillLevel())
	{
		m_iLastSkillLevel = ASWGameRules()->GetSkillLevel();
		if (m_iLastSkillLevel == 4)
			m_pSkillLevelLabel->SetText("#asw_difficulty_insane");
		else if (m_iLastSkillLevel == 3)
			m_pSkillLevelLabel->SetText("#asw_difficulty_hard");
		else if (m_iLastSkillLevel == 1)
			m_pSkillLevelLabel->SetText("#asw_difficulty_easy");
		else 
			m_pSkillLevelLabel->SetText("#asw_difficulty_normal");

		// update description label
		switch (m_iLastSkillLevel)
		{
		case 1: m_pSkillDescriptionLabel->SetText("#asw_difficulty_chooser_easyd"); break;
		case 2: m_pSkillDescriptionLabel->SetText("#asw_difficulty_chooser_normald"); break;
		case 3: m_pSkillDescriptionLabel->SetText("#asw_difficulty_chooser_hardd"); break;
		case 4: m_pSkillDescriptionLabel->SetText("#asw_difficulty_chooser_insaned"); break;
		default: m_pSkillDescriptionLabel->SetText("???"); break;
		}
		
	}

	if (!ASWGameRules() || !ASWGameResource())
		return;

	m_pReviveButton->SetVisible( ASWGameRules()->IsCampaignGame() && asw_campaign_death.GetBool() );

	int iLeaderIndex = ASWGameResource()->GetLeaderEntIndex();
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	bool bLeader = (pPlayer && (pPlayer->entindex() == iLeaderIndex));
	if (bLeader)
	{
		if (!m_pDifficultyUpButton->IsVisible())
			m_pDifficultyUpButton->SetVisible(true);
		if (!m_pDifficultyDownButton->IsVisible())
			m_pDifficultyDownButton->SetVisible(true);

		Color white(255,255,255,255);
		Color disabled(64,64,64,255);
		Color blue(66,142,192,255);
		m_pReviveButton->SetColors(white, disabled, blue, disabled, white);
		m_pReviveButton->SetEnabled(true);
	}
	else
	{
		if (m_pDifficultyUpButton->IsVisible())
			m_pDifficultyUpButton->SetVisible(false);
		if (m_pDifficultyDownButton->IsVisible())
			m_pDifficultyDownButton->SetVisible(false);

		Color grey(64,64,64,255);
		Color white(255,255,255,255);
		Color blue(66,142,192,255);
		Color black(0,0,0,255);

		m_pReviveButton->SetColors(black, black, grey, grey, grey);
		m_pReviveButton->SetEnabled(false);
	}

	if (bLeader)
		m_pReviveButton->SetDoMouseOvers(true);
	else
		m_pReviveButton->SetDoMouseOvers(false);

	if (bLeader)
	{
		// game style
		Color white(255,255,255,255);
		Color disabled(64,64,64,255);
		Color blue(66,142,192,255);
		Color black(0,0,0,255);
		if (ASWGameRules()->IsCarnageMode())
		{
			m_pGameStyle[1]->SetColors(white, disabled, white, blue, white);
		}
		else
		{
			m_pGameStyle[1]->SetColors(white, disabled, blue, blue, white);			
		}
		
		if (ASWGameRules()->IsUberMode())
		{
			m_pGameStyle[2]->SetColors(white, disabled, white, blue, white);		
		}
		else
		{
			m_pGameStyle[2]->SetColors(white, disabled, blue, blue, white);			
		}

		if (ASWGameRules()->IsHardcoreMode())
		{
			m_pGameStyle[3]->SetColors(white, disabled, white, blue, white);		
		}
		else
		{
			m_pGameStyle[3]->SetColors(white, disabled, blue, blue, white);			
		}

		if (!ASWGameRules()->IsUberMode() && !ASWGameRules()->IsCarnageMode() && !ASWGameRules()->IsHardcoreMode())
		{
			m_pGameStyle[0]->SetColors(white, disabled, white, blue, white);		
		}
		else
		{
			m_pGameStyle[0]->SetColors(white, disabled, blue, blue, white);			
		}
		for (int i=0;i<3;i++)
		{
			m_pGameStyle[i]->SetDoMouseOvers(true);
		}
	}
	else
	{
		// game style
		Color grey(64,64,64,255);
		Color white(255,255,255,255);
		Color blue(66,142,192,255);
		Color black(0,0,0,255);
		if (ASWGameRules()->IsCarnageMode())
		{
			m_pGameStyle[1]->SetColors(black, black, white, grey, grey);		
		}
		else
		{
			m_pGameStyle[1]->SetColors(black, black, grey, grey, grey);
		}
		
		if (ASWGameRules()->IsUberMode())
		{
			m_pGameStyle[2]->SetColors(black, black, white, grey, grey);		
		}
		else
		{
			m_pGameStyle[2]->SetColors(black, black, grey, grey, grey);
		}

		if (ASWGameRules()->IsHardcoreMode())
		{
			m_pGameStyle[3]->SetColors(black, black, white, grey, grey);		
		}
		else
		{
			m_pGameStyle[3]->SetColors(black, black, grey, grey, grey);
		}

		if (!ASWGameRules()->IsUberMode() && !ASWGameRules()->IsCarnageMode() && !ASWGameRules()->IsHardcoreMode())
		{
			m_pGameStyle[0]->SetColors(black, black, white, grey, grey);		
		}
		else
		{
			m_pGameStyle[0]->SetColors(black, black, grey, grey, grey);
		}
		for (int i=0;i<ASW_NUM_GAME_STYLES;i++)
		{
			m_pGameStyle[i]->SetDoMouseOvers(false);
		}
	}

	// update visible gamemodes
	m_pGameStyle[0]->SetVisible(true);
	m_pGameStyle[1]->SetVisible((ASWGameRules()->GetUnlockedModes() & ASW_SM_CARNAGE) > 0);
	m_pGameStyle[2]->SetVisible((ASWGameRules()->GetUnlockedModes() & ASW_SM_UBER) > 0);
	m_pGameStyle[3]->SetVisible((ASWGameRules()->GetUnlockedModes() & ASW_SM_HARDCORE) > 0);

	m_pGameStyle[0]->SetEnabled(true);
	m_pGameStyle[1]->SetEnabled((ASWGameRules()->GetUnlockedModes() & ASW_SM_CARNAGE) > 0);
	m_pGameStyle[2]->SetEnabled((ASWGameRules()->GetUnlockedModes() & ASW_SM_UBER) > 0);
	m_pGameStyle[3]->SetEnabled((ASWGameRules()->GetUnlockedModes() & ASW_SM_HARDCORE) > 0);

	CheckTooltip();
}

void BriefingOptionsPanel::CheckTooltip()
{
	for (int i=0;i<ASW_NUM_GAME_STYLES;i++)
	{
		if (m_pGameStyle[i]->IsVisible() && m_pGameStyle[i]->IsCursorOver()
			&& IsFullyVisible()
			)
		{
			switch (i)
			{
				case 3: SetTooltip(m_pGameStyle[i], "#asw_gamestyle_hardcore", "#asw_mode_hardcore_tt"); break;
				case 2: SetTooltip(m_pGameStyle[i], "#asw_gamestyle_uber", "#asw_mode_uber_tt"); break;
				case 1: SetTooltip(m_pGameStyle[i], "#asw_gamestyle_carnage", "#asw_mode_carnage_tt"); break;
				default:
				SetTooltip(m_pGameStyle[i], "#asw_gamestyle_normal", "#asw_mode_normal_tt"); break;
			}
		}
	}
}

void BriefingOptionsPanel::SetTooltip(vgui::Panel *pPanel, const char* pText, const char *pSubText)
{
	if (!pPanel)
		return;
	if (asw_debug_tooltips.GetBool())
		Msg("BriefingOptionsPanel setting tooltip");
	int tx, ty, w, h;
	tx = ty = 0;
	pPanel->LocalToScreen(tx, ty);
	pPanel->GetSize(w, h);
	tx += w * 1.1f;
	//ty += h;

	if (g_hBriefingTooltip.Get())
		g_hBriefingTooltip->SetTooltip(pPanel, pText, pSubText,
			tx, ty, true);
}