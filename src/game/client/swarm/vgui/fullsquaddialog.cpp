#include "cbase.h"
#include "FullSquadDialog.h"
#include <vgui/vgui.h>
#include <vgui_controls/Controls.h>
#include <vgui_controls/TextImage.h>
#include "vgui_controls/frame.h"
#include "iclientmode.h"
#include "vgui_controls\Label.h"
#include <vgui/ILocalize.h>
#include <vgui/ISurface.h>
#include "controller_focus.h"
#include "WrappedLabel.h"
#include "ImageButton.h"
#include "BriefingTooltip.h"
#include "BriefingStartButton.h"
#include "ForceReadyPanel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

FullSquadDialog::FullSquadDialog(vgui::Panel *parent, BriefingStartButton* pStartButton, const char *name, const char *message,
		const char *oktext, const char *canceltext)
				: vgui::Panel(parent, name), m_pStartButton(pStartButton)
{	
	if (g_hBriefingTooltip.Get())
		g_hBriefingTooltip->SetTooltipsEnabled(false);

	if (g_hPopupDialog.Get())
	{
		g_hPopupDialog->MarkForDeletion();
		g_hPopupDialog->SetVisible(false);
		g_hPopupDialog = NULL;
	}
	g_hPopupDialog = this;
		
	m_pMessageBox = new vgui::Panel(this, "MessageBox");
	m_pMessage = new vgui::WrappedLabel(this, "Message", message);
	m_pOkayButton = new ImageButton(this, "OkayButton", oktext);
	m_pOkayButton->AddActionSignalTarget(this);	
	KeyValues *msg = new KeyValues("Command");	
	msg->SetString("command", "OkayButton");
	m_pOkayButton->SetCommand(msg);

	m_pCancelButton = new ImageButton(this, "CancelButton", canceltext);
	m_pCancelButton->AddActionSignalTarget(this);	
	KeyValues *msg2 = new KeyValues("Command");	
	msg2->SetString("command", "CancelButton");
	m_pCancelButton->SetCommand(msg2);

	m_pOkayButton->SetButtonTexture("swarm/Briefing/ShadedButton");
	m_pOkayButton->SetButtonOverTexture("swarm/Briefing/ShadedButton_over");	
	m_pOkayButton->SetContentAlignment(vgui::Label::a_center);
	m_pOkayButton->SetEnabled(true);

	m_pCancelButton->SetButtonTexture("swarm/Briefing/ShadedButton");
	m_pCancelButton->SetButtonOverTexture("swarm/Briefing/ShadedButton_over");	
	m_pCancelButton->SetContentAlignment(vgui::Label::a_center);
	m_pCancelButton->SetEnabled(true);

	if (GetControllerFocus())
	{
		GetControllerFocus()->AddToFocusList(m_pOkayButton, false, true);
		GetControllerFocus()->AddToFocusList(m_pCancelButton, false, true);
		GetControllerFocus()->SetFocusPanel(m_pCancelButton, false);
	}

	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Button3" );
}

FullSquadDialog::~FullSquadDialog()
{
	if (g_hBriefingTooltip.Get())
		g_hBriefingTooltip->SetTooltipsEnabled(true);

	if (g_hPopupDialog.Get() == this)
	{
		g_hPopupDialog = NULL;
	}


	if (GetControllerFocus())
	{
		GetControllerFocus()->RemoveFromFocusList(m_pOkayButton);
		GetControllerFocus()->RemoveFromFocusList(m_pCancelButton);
		//GetControllerFocus()->SetFocusPanel(m_pStartButton, false);
	}
}

void FullSquadDialog::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	m_pMessageBox->SetBgColor(pScheme->GetColor("DarkBlueTrans", Color(0,0,0,128)));
	m_pMessageBox->SetPaintBackgroundEnabled(true);
	m_pMessageBox->SetPaintBackgroundType(0);

	m_pMessage->SetContentAlignment(vgui::Label::a_northwest);
	m_pMessage->SetFont( pScheme->GetFont( "Default", IsProportional() ) );
	m_pMessage->SetFgColor(pScheme->GetColor("LightBlue", Color(255,255,255,255)));	

	SetBgColor(Color(0,0,0,220));
	SetPaintBackgroundEnabled(true);
	SetPaintBackgroundType(0);
}

void FullSquadDialog::PerformLayout()
{
	BaseClass::PerformLayout();

	SetBounds(0, 0, ScreenWidth(), ScreenHeight());

	int text_wide = ScreenWidth() * 0.6f;
	m_pMessage->SetBounds(0, 0, text_wide, ScreenHeight());
	m_pMessage->InvalidateLayout(true);

	int w, t;
	m_pMessage->GetTextImage()->GetContentSize(w, t);
	int text_left = ScreenWidth() * 0.5f - w * 0.5f;
	int text_top = ScreenHeight() * 0.5f - t * 0.5f;
	m_pMessage->SetBounds(text_left, text_top, text_wide, ScreenHeight());

	int padding = 0.02f * ScreenHeight();
	int button_wide = ScreenWidth()*0.16f;
	int button_height = ScreenHeight()*0.04f;
	m_pMessageBox->SetBounds(text_left - padding, text_top - padding, w + padding * 2, t + padding * 3 + button_height);

	int button_top = text_top + t + padding;
	m_pOkayButton->SetBounds(ScreenWidth() * 0.5f - (button_wide + padding), button_top, button_wide, button_height);
	m_pCancelButton->SetBounds(ScreenWidth() * 0.5f + padding, button_top, button_wide, button_height);
}

void FullSquadDialog::OnCommand(char const* command)
{
	//Msg("BriefingOptionsPanel row got command: %s\n", command);
	if (!strcmp(command, "CancelButton"))
	{
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Button3" );

		MarkForDeletion();
		SetVisible(false);
		return;
	}
	else if (!strcmp(command, "OkayButton"))
	{
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Button3" );		

		MarkForDeletion();
		SetVisible(false);

		// player doesn't care about not having enough marines, turn this warning off and click the start button for him
		if (m_pStartButton)
		{
			m_pStartButton->m_bSkipFullSquadWarning = true;
			m_pStartButton->ButtonClicked();
		}
		return;
	}
	BaseClass::OnCommand(command);
}