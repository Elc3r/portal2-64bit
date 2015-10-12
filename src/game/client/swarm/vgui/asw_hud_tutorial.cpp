
#include "cbase.h"
#include "hud.h"
#include "hud_macros.h"
#include "view.h"
#include "input.h"
#include "iclientmode.h"
#include "c_user_message_register.h"
#include <KeyValues.h>
#include <vgui/ISurface.h>
#include <vgui/ISystem.h>
#include <vgui_controls/AnimationController.h>
#include <vgui_controls/Label.h>
#include <vgui_controls/TextImage.h>
#include <vgui/ILocalize.h>

using namespace vgui;

#include <filesystem.h>
#include <keyvalues.h>
#include "asw_hud_tutorial.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "asw_marine_profile.h"
#include "c_asw_marine_resource.h"
#include "c_asw_game_resource.h"
#include "c_asw_scanner_info.h"
#include "vgui/ISurface.h"
#include <vgui/IInput.h>
#include "fx.h"
#include "tier0/vprof.h"
#include "WrappedLabel.h"
#include "asw_weapon_flamer_shared.h"
#include "asw_weapon_welder_shared.h"
#include "inputsystem/iinputsystem.h"
#include "asw_input.h"

#include "ConVar.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar asw_draw_hud;
extern ConVar asw_hud_alpha;

/*
each tutorial message entry will be:
#asw_tutorial_string, bind1, bind2, bind3, bind4, bind5
*/

#define TUTORIAL_MESSAGE_NONE -1
#define TUTORIAL_NO_QUEUED_MESSAGE -2

static char const *s_TutorialMessage[ASW_NUM_TUTORIAL_MESSAGES][ASW_NUM_TUTORIAL_SUBMESSAGES]={
	// 1 TUTORIAL_START
	{"asw_tutorial_message_1", "+forward", "+moveleft", "+back", "+moveright", ""},		// WASD to move
	// 2 TUTORIAL_RIFLE_ROOM
	{"asw_tutorial_message_2", "+use", "", "", "", ""},								// E to pickup
	{"asw_tutorial_message_3", "+attack", "+attack2", "", "", ""},						// left mouse to fire, right mouse to fire grenade
	// 3 TUTORIAL_PANEL_ROOM
	{"asw_tutorial_message_4", "+use", "", "", "", ""},								// E to use panel
	// 4 TUTORIAL_FLAMER_ROOM
	{"asw_tutorial_message_5", "ASW_InvNext", "ASW_InvPrev", "", "", ""},				// mousewheel down/up to change weapon
	{"asw_tutorial_message_6", "+attack", "", "", "", ""},								// left mouse to fire. Swarm biomass is vulnerable to flame
	// 5 TUTORIAL_MELEE_ROOM
	{"asw_tutorial_message_7", "+alt1", "", "", "", ""},								// middle mouse to melee attack
	// 6 TUTORIAL_CUTTING_ROOM
	{"asw_tutorial_message_8", "+attack", "+attack2", "", "", ""},						// left mouse to seal door.  right mouse to cut door open
	// 7 TUTORIAL_MARINE_ROOM
	{"asw_tutorial_message_9", "+holdorder", "asw_OrderMarinesFollow", "+use", "", ""}, // Number keys to select marine.  Q order other marine to a specific spot, V order other marine to follow current marine, E order marine under the mouse cursor
	{"asw_tutorial_message_10", "", "", "", "", ""},									// Number keys to select marine.
	// 8 TUTORIAL_DOOR_HACK
	{"asw_tutorial_message_11", "+use", "", "", "", ""},								// Number keys to select marine.  E to use panel
	// 9 TUTORIAL_FLARE_ROOM
	{"asw_tutorial_message_12", "+use", "+grenade1", "", "", ""},					// E to pick up flares.  F to throw a flare.
	// 10 TUTORIAL_TEAM_HACK
	// 11 TUTORIAL_SEAL_ROOM
	{"asw_tutorial_message_13", "+use", "ASW_InvNext", "ASW_InvPrev", "", ""},		// E to pickup.  MOusewheel to change weapon.
	// 12 TUTORIAL_AMMO_ROOM
	{"asw_tutorial_message_14", "+use", "+reload", "", "", ""},						// E to pickup ammo, R to reload
	// 13 TUTORIAL_GATE_ROOM
	{"asw_tutorial_message_15", "+use", "", "", "", ""},								// E to use panel
	// 14 TUTORIAL_FILES_ROOM
	{"asw_tutorial_message_16", "+use", "", "", "", ""},								// E to use terminal
	// 15 TUTORIAL_FOLLOW_ORDER
	{"asw_tutorial_message_17", "asw_OrderMarinesFollow", "asw_orderMarinesHold", "+holdorder", "", ""},	// V to order follow, Q to order hold, c to command specific marine
};


//MWHEELDOWN
	//MOUSE3
	//MWHEELUP

ConVar asw_tutorial("asw_tutorial", "0", FCVAR_CHEAT, "Set to true when game is on the tutorial level");

// Disabled for now - replaced by instructor hints
//DECLARE_HUDELEMENT( CASWHudTutorial );

CASWHudTutorial::CASWHudTutorial( const char *pElementName ) : CASW_HudElement( pElementName ), vgui::Panel(NULL, "ASWHudTutorial")
{
	//Msg("****************8 CASWHudTutorial created ***********\n");
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );
	SetHiddenBits( HIDEHUD_PLAYERDEAD );
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);

	m_pBackdrop = new vgui::Panel(this, "Backdrop");
	m_pTutorialLabel = new WrappedLabel(this, "TutorialLabel", "");	
}

CASWHudTutorial::~CASWHudTutorial()
{
	
}

void CASWHudTutorial::PerformLayout()
{
	BaseClass::PerformLayout();
	
	float fScale = ScreenWidth() / 1024.0f;
	int border = 8 * fScale;
	int width, tall;
	GetSize(width, tall);
	m_pTutorialLabel->SetBounds(border, border, width - border * 2, tall - border * 2);
	m_pTutorialLabel->SetContentAlignment(vgui::Label::a_northwest);
	m_pTutorialLabel->InvalidateLayout(true);

	int w, t;
	m_pTutorialLabel->GetTextImage()->GetContentSize(w, t);
	int label_x = border; //(width * 0.5f) - ( (w + border) * 0.5f );
	if (label_x < 0)
		label_x = 0;
	m_pTutorialLabel->SetPos(label_x, border);
	m_pBackdrop->SetBounds(label_x - border, 0,
							w + (border * 2), t + (border * 2));	// backdrop is border expanded around the content size
}

void CASWHudTutorial::Init()
{	
	Reset();
}

void CASWHudTutorial::Reset()
{
	m_iQueuedMessage = TUTORIAL_NO_QUEUED_MESSAGE;
	m_iCurrentMessage = TUTORIAL_MESSAGE_NONE;
	m_iTutorialStage = TUTORIAL_NONE;
	m_fFlashTime = 0;
}

void CASWHudTutorial::VidInit()
{
	Reset();
}


void CASWHudTutorial::OnThink()
{
	int iCur = GetCurrentTutorialMessage();
	if (iCur != m_iCurrentMessage && iCur != m_iQueuedMessage)
		ChangeMessage(iCur);

	// check if we have a message queued up
	if (m_iQueuedMessage != TUTORIAL_NO_QUEUED_MESSAGE)
	{
		// if our message has faded out, then we can make the change
		if (m_pTutorialLabel->GetAlpha() <= 0)
		{
			Msg("setting tutorial message to %d\n", m_iQueuedMessage);
			m_iCurrentMessage = m_iQueuedMessage;
			m_iQueuedMessage = TUTORIAL_NO_QUEUED_MESSAGE;
			UpdateTutorialLabel();
			vgui::GetAnimationController()->RunAnimationCommand(m_pTutorialLabel, "Alpha", 255, 0, 0.2f, AnimationController::INTERPOLATOR_LINEAR);
			if ( m_iTutorialStage != TUTORIAL_NONE )
				vgui::GetAnimationController()->RunAnimationCommand(m_pBackdrop, "Alpha", 255, 0, 0.2f, AnimationController::INTERPOLATOR_LINEAR);

			if ( m_iCurrentMessage == 0 || m_iCurrentMessage == 2 || m_iCurrentMessage == 3 )
			{
				SetPos( ScreenWidth() * 0.4f, ScreenHeight() * 0.3f );
				vgui::GetAnimationController()->RunAnimationCommand(this, "xpos", (150.0f / 640.0f) * ScreenWidth(), 1.0, 0.5f, AnimationController::INTERPOLATOR_LINEAR);
				vgui::GetAnimationController()->RunAnimationCommand(this, "ypos", (10.0f / 480.0f) * ScreenHeight(), 1.0, 0.5f, AnimationController::INTERPOLATOR_LINEAR);
			}

			m_fFlashTime = gpGlobals->curtime + 0.75f;
		}
	}
	else
	{
		if (gpGlobals->curtime < m_fFlashTime)
		{
			float f = int(gpGlobals->curtime * 8) % 2;
			if (f > 0)
				m_pTutorialLabel->SetFgColor(Color(255,255,255,255));
			else
				m_pTutorialLabel->SetFgColor(Color(66,142,192,255));
		}
		else
		{
			m_pTutorialLabel->SetFgColor(Color(255,255,255,255));
		}
	}
}

void CASWHudTutorial::ApplySchemeSettings(IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetBgColor(Color(255,255,255,0));

	m_pTutorialLabel->SetFont( pScheme->GetFont( "Default", IsProportional() ) );
	m_pTutorialLabel->SetFgColor(Color(255,255,255,255));
	m_pBackdrop->SetPaintBackgroundEnabled(true);
	m_pBackdrop->SetPaintBackgroundType(0);
	m_pBackdrop->SetBgColor(Color(0,0,0,128));
	m_pBackdrop->SetAlpha(0);
}

void CASWHudTutorial::Paint()
{	
	BaseClass::Paint();	
}

void CASWHudTutorial::UpdateTutorialLabel()
{
	// set m_pTutorialLabel to the current message 
	if (m_iCurrentMessage < 0)
	{
		m_pTutorialLabel->SetText("");
	}
	else if (m_iCurrentMessage >= 0 && m_iCurrentMessage < ASW_NUM_TUTORIAL_MESSAGES)
	{
		// resolve bindings to strings
		char szKeys[ASW_NUM_TUTORIAL_SUBMESSAGES][32];
		wchar_t szWideKeys[ASW_NUM_TUTORIAL_SUBMESSAGES][32];
		for (int i=1;i<ASW_NUM_TUTORIAL_SUBMESSAGES;i++)
		{
			const char* pKey = "";
			if (Q_strlen(s_TutorialMessage[m_iCurrentMessage][i]) > 0)
			{
				pKey = ASW_FindKeyBoundTo(s_TutorialMessage[m_iCurrentMessage][i]);				
			}
			Q_strncpy(szKeys[i], pKey, sizeof( szKeys[i] ));
			Q_strupr(szKeys[i]);

			if (szKeys[i][0]== '#')
			{
				//Msg("looking up token for %s\n", szKeys[i]);
				wchar_t* pLocal = g_pVGuiLocalize->Find(szKeys[i]);
				if (pLocal)
				{
					//Msg("found it, copying!\n");
					wcsncpy( szWideKeys[i], pLocal, 32 );
				}
				else
				{
					//Msg("didn't find it :(\n");
					g_pVGuiLocalize->ConvertANSIToUnicode(szKeys[i], szWideKeys[i], sizeof(szWideKeys[i]));
				}
			}
			else	
			{
				g_pVGuiLocalize->ConvertANSIToUnicode(szKeys[i], szWideKeys[i], sizeof(szWideKeys[i]));
				//Msg("no token, so just copying key over %s\n", szKeys[i]);
			}
		}

		wchar_t buffer[ 256 ];
		g_pVGuiLocalize->ConstructString( buffer, sizeof(buffer), g_pVGuiLocalize->Find(s_TutorialMessage[m_iCurrentMessage][0]),
				5, szWideKeys[1], szWideKeys[2], szWideKeys[3], szWideKeys[4], szWideKeys[5] );
		m_pTutorialLabel->SetText(buffer);
		//Msg("setting tutorial label to %s\n", buffer);
		InvalidateLayout(true);
	}
}

void CASWHudTutorial::ChangeMessage(int iNewMessage)
{
	if (m_iQueuedMessage != iNewMessage)
	{
		m_iQueuedMessage = iNewMessage;
		// send fade animation to the tutorial text label		
		vgui::GetAnimationController()->RunAnimationCommand(m_pTutorialLabel, "Alpha", 0, 0, 0.2f, AnimationController::INTERPOLATOR_LINEAR);
		vgui::GetAnimationController()->RunAnimationCommand(m_pBackdrop, "Alpha", 0, 0, 0.2f, AnimationController::INTERPOLATOR_LINEAR);		
	}
}

// returns an index into the tutorial messages array, or -1 if no message should be currently shown
int CASWHudTutorial::GetCurrentTutorialMessage()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (!pPlayer)
		return -1;
	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if (!pMarine)
		return -1;

	C_ASW_Weapon *pWeapon = pMarine->GetActiveASWWeapon();
	C_ASW_Weapon *pPrimaryWeapon = pMarine->GetASWWeapon(0);
	C_ASW_Weapon *pSecondaryWeapon = pMarine->GetASWWeapon(1);
	C_ASW_Weapon *pExtraWeapon = pMarine->GetASWWeapon(2);

	switch (m_iTutorialStage)
	{
	case TUTORIAL_START:
		return 0;
	case TUTORIAL_RIFLE_ROOM:
		{
			if (pWeapon)	// 2 if we have an active weapon
				return 2;
			else
				return 1;
		}
	case TUTORIAL_PANEL_ROOM:
		return 3;
	case TUTORIAL_FLAMER_ROOM:
		{
			C_ASW_Weapon_Flamer *pFlamer = dynamic_cast<C_ASW_Weapon_Flamer*>(pPrimaryWeapon);
			if (!pFlamer)
				pFlamer = dynamic_cast<C_ASW_Weapon_Flamer*>(pSecondaryWeapon);
			if (pFlamer)
			{
				if (pFlamer == pWeapon)
					return 5;	// 5 if flamer is active weapon
				else
					return 4;	// 4 if we have a flamer but it's not active
			}
			return 1;
		}
	case TUTORIAL_MELEE_ROOM:
		{
			return 6;
		}
	case TUTORIAL_CUTTING_ROOM:
		{
			C_ASW_Weapon_Welder *pWelder = dynamic_cast<C_ASW_Weapon_Welder*>(pExtraWeapon);
			if (pWelder)
			{
				if (pWelder == pWeapon)
					return 7;	// 7 if we have the welder as active weapon
				else
					return 4;	// 4 if we have a welder but not active
			}
			return 1;	
		}
	case TUTORIAL_MARINE_ROOM:
		return 8;
	case TUTORIAL_DOOR_HACK:
		return 10;
	case TUTORIAL_FLARE_ROOM:
		return 11;
	case TUTORIAL_TEAM_HACK:
		{
			//if (pMarine->GetMarineResource() && pMarine->GetMarineResource()->GetProfileIndex() == 6)	// 10 if we have crash selected
				//return 10;
			return 9;
		}
	case TUTORIAL_SEAL_ROOM:
		{
			C_ASW_Weapon_Welder *pWelder = dynamic_cast<C_ASW_Weapon_Welder*>(pExtraWeapon);
			if (pWelder)
			{
				if (pWelder == pWeapon)
					return 7;	// 7 if we have the welder as active weapon
				else
					return 4;	// 4 if we have a welder but not active
			}
			return 1;
		}
	case TUTORIAL_AMMO_ROOM:
		return 13;
	case TUTORIAL_GATE_ROOM:
		return 14;
	case TUTORIAL_FILES_ROOM:
		return 15;
	case TUTORIAL_FOLLOW_ORDER:
		return 16;
	case TUTORIAL_NONE:
	default:
		return -1;
	}		
	return -1;
}

void CASWHudTutorial::SetTutorialStage(int i)
{
	if (i>=TUTORIAL_NONE && i <= TUTORIAL_LAST )
	{
		Msg("CASWHudTutorial::SetTutorialStage %d\n", i);
		m_iTutorialStage = i;
	}
}

// message coming from asw_tutorial_message entity, so the mapper can set which tutorial message this hud element should be showing
static void __MsgFunc_TutorialStage( bf_read &msg )
{
	int stage = msg.ReadShort();
	Msg("__MsgFunc_TutorialStage %d\n", stage);
	
	CASWHudTutorial *pTutorial = GET_HUDELEMENT( CASWHudTutorial );
	if ( pTutorial && stage >=TUTORIAL_NONE && stage <= TUTORIAL_LAST )
	{
		pTutorial->SetTutorialStage(stage);
	}
}

USER_MESSAGE_REGISTER( TutorialStage );