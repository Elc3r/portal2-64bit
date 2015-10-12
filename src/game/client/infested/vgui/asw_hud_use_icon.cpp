#include "cbase.h"
#include "vgui_BasePanel.h"
#include <vgui_controls/AnimationController.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/Label.h>
#include "vguimatsurface/imatsystemsurface.h"
#include "asw_hud_use_icon.h"
#include "vgui/ilocalize.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "c_asw_use_area.h"
#include "asw_input.h"
#include "asw_hud_objective.h"
#include "c_asw_weapon.h"
#include "ItemDescriptionPanel.h"
#include "asw_model_panel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar asw_hud_alpha;
extern ConVar asw_hud_scale;
extern ConVar asw_simple_hacking;

//#define USE_AREA_WIDTH (288.f * fScale)
#define USE_AREA_WIDTH (GetWide())
#define USE_AREA_HEIGHT (160.f * fScale)
#define SCREEN_CENTER_X (ScreenWidth() * 0.5f)
#define SCREEN_LEFT (15.0f * fScale)
//#define ICON_Y (m_bHacking ? 0 : (96.f * fScale) )
#define ICON_Y 0

CASW_HUD_Use_Icon::CASW_HUD_Use_Icon(vgui::Panel *pParent, const char *szPanelName) :
	vgui::Panel(pParent, szPanelName)
{
	m_bHasQueued = false;
	m_bUpdateCurrentActionString = false;

	m_pItemDescriptionPanel = new CItemDescriptionPanel( GetParent(), "UseIconItemDescriptionPanel" );
	m_pItemDescriptionPanel->SetZPos( GetZPos() - 1 );

	m_pUseGlowText = new vgui::Label(this, "UseText", "");
	m_pUseGlowText->SetAlpha(0);
	m_pUseGlowText->SetContentAlignment(vgui::Label::a_center);
	m_pUseText = new vgui::Label(this, "UseText", "");
	m_pUseText->SetAlpha(0);	
	m_pUseText->SetContentAlignment(vgui::Label::a_center);	

	m_iImageSize = 10;
	m_iImageX = 0;
	m_iImageY = 0;
	m_szUseKeyText[0] = '\0';

	m_CurrentAction.iUseIconTexture = -1;

	FindUseKeyBind();
}

void CASW_HUD_Use_Icon::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	//Msg("CASW_HUD_Use_Icon::ApplySchemeSettings\n");
	//m_pUseText->SetFont(ASW_GetDefaultFont(false));
	m_pUseText->SetFont( pScheme->GetFont("ItemDescriptionFont_Title", IsProportional()) );//VerdanaSmall
	m_pUseText->SetFgColor(Color(255,255,255,255));
	//m_pUseGlowText->SetFont(ASW_GetDefaultFont(true));
	m_pUseGlowText->SetFont( pScheme->GetFont("ItemDescriptionFont_TitleBlur", IsProportional()) );//VerdanaSmall
	m_pUseGlowText->SetFgColor(Color(35,214,250,255));
}

void CASW_HUD_Use_Icon::PerformLayout()
{
	float fScale = (ScreenHeight() / 768.0f) * asw_hud_scale.GetFloat();	
	// position ourself in the middle lower part of the screen	
	if (!GetParent())
		return;
	SetBounds(0, ICON_Y, ScreenWidth(), GetParent()->GetTall());
		
	// size our icon
	int border = 7.0f * fScale;		
	int border_thin = 3.5f * fScale;
	m_iImageSize = 90.0f * fScale;
	m_iImageY = border;
	int tx, ty;
	m_pUseText->GetContentSize(tx, ty);

	if ( m_bHacking )	// && !asw_simple_hacking.GetBool() 
	{
		m_iImageX = border + SCREEN_LEFT;
		// position text	
		m_pUseText->SetBounds(border + SCREEN_LEFT, m_iImageY + m_iImageSize + border, USE_AREA_WIDTH, ty + border_thin * 2);
		m_pUseGlowText->SetBounds(border + SCREEN_LEFT, m_iImageY + m_iImageSize + border, USE_AREA_WIDTH, ty + border_thin * 2);	
		m_pUseText->SetContentAlignment(vgui::Label::a_west);
		m_pUseGlowText->SetContentAlignment(vgui::Label::a_west);
	}
	else
	{
		m_iImageX = SCREEN_CENTER_X - (m_iImageSize * 0.5f);

		if ( m_CurrentAction.bShowTooltip )
		{
			//m_iImageSize *= 0.65f;
		}

		// position text	
		m_pUseText->SetBounds(SCREEN_CENTER_X - USE_AREA_WIDTH * 0.5f, m_iImageY + m_iImageSize + border, USE_AREA_WIDTH, ty + border_thin * 2);
		m_pUseGlowText->SetBounds(SCREEN_CENTER_X - USE_AREA_WIDTH * 0.5f, m_iImageY + m_iImageSize + border, USE_AREA_WIDTH, ty + border_thin * 2);	
		m_pUseText->SetContentAlignment(vgui::Label::a_center);
		m_pUseGlowText->SetContentAlignment(vgui::Label::a_center);
	}
}

void CASW_HUD_Use_Icon::Paint()
{
	if (m_CurrentAction.iUseIconTexture != -1 && m_pUseText->GetAlpha() > 0)
	{		
		// paint the backdrop
		if (m_nBlackBarTexture != -1)
		{			
			int bgalpha = m_pUseText->GetAlpha() * (asw_hud_alpha.GetFloat() / 255.0f);
			vgui::surface()->DrawSetColor(Color(255,
												255,
												255,
												bgalpha));
			float fScale = (ScreenHeight() / 768.0f) * asw_hud_scale.GetFloat();
			int border = 7.0f * fScale;
			int border_thin = 3.5f * fScale;

			int tx, ty;
			m_pUseText->GetContentSize(tx, ty);
			int backdrop_width = tx + border * 2;			
			int backdrop_x = SCREEN_CENTER_X - (backdrop_width * 0.5f);
			if (m_bHacking)
				backdrop_x = SCREEN_LEFT;
			int text_bg_height = ty + border_thin * 2;

			if (m_CurrentAction.fProgress > 0)
			{
				text_bg_height += ty*.5f + border_thin;
			}
			
			// backdrop behind text and progress bar
			vgui::surface()->DrawSetTexture(m_nBlackBarTexture);
			vgui::Vertex_t tpoints[4] = 
			{ 
			vgui::Vertex_t( Vector2D(backdrop_x, m_iImageY + m_iImageSize + border),										Vector2D(0,0) ), 
			vgui::Vertex_t( Vector2D(backdrop_x + backdrop_width, m_iImageY + m_iImageSize + border),									Vector2D(1,0) ), 
			vgui::Vertex_t( Vector2D(backdrop_x + backdrop_width, m_iImageY + m_iImageSize + border + text_bg_height),		Vector2D(1,1) ),
			vgui::Vertex_t( Vector2D(backdrop_x, m_iImageY + m_iImageSize + border + text_bg_height),		Vector2D(0,1) )
			};
			vgui::surface()->DrawTexturedPolygon( 4, tpoints );

			// backdrop behind image
			vgui::surface()->DrawSetTexture(m_nBlackBarTexture);
			vgui::Vertex_t points[4] = 
			{ 
			vgui::Vertex_t( Vector2D(m_iImageX - border, m_iImageY - border),										Vector2D(0,0) ), 
			vgui::Vertex_t( Vector2D(m_iImageX + m_iImageSize + border, m_iImageY - border),									Vector2D(1,0) ), 
			vgui::Vertex_t( Vector2D(m_iImageX + m_iImageSize + border, m_iImageY + m_iImageSize + border),		Vector2D(1,1) ),
			vgui::Vertex_t( Vector2D(m_iImageX - border, m_iImageY + m_iImageSize + border),		Vector2D(0,1) )
			};
			vgui::surface()->DrawTexturedPolygon( 4, points );

			// paint progress bar
			if (m_CurrentAction.fProgress > 0 && m_nProgressBar != -1)
			{
				vgui::surface()->DrawSetColor(Color(255,255,255,m_pUseText->GetAlpha()));
				vgui::surface()->DrawSetTexture(m_nProgressBar);
				int bar_left = backdrop_x + border;
				int bar_width = (backdrop_width - border * 2.0f) * m_CurrentAction.fProgress;
				int bar_top = m_iImageY + m_iImageSize + border + ty + border_thin*2;
				int bar_height = ty*0.5f;
				vgui::Vertex_t ppoints[4] = 
				{ 
				vgui::Vertex_t( Vector2D(bar_left,				bar_top),					Vector2D(0,0) ), 
				vgui::Vertex_t( Vector2D(bar_left + bar_width,	bar_top),					Vector2D(m_CurrentAction.fProgress,0) ), 
				vgui::Vertex_t( Vector2D(bar_left + bar_width,	bar_top + bar_height),		Vector2D(m_CurrentAction.fProgress,1) ),
				vgui::Vertex_t( Vector2D(bar_left,				bar_top + bar_height),		Vector2D(0,1) )
				};
				vgui::surface()->DrawTexturedPolygon( 4, ppoints );
			}
		}

		vgui::surface()->DrawSetColor(Color(m_CurrentAction.UseIconRed,
											m_CurrentAction.UseIconGreen,
											m_CurrentAction.UseIconBlue,
											m_pUseText->GetAlpha()));		

		// paint the icon		
		vgui::surface()->DrawSetTexture(m_CurrentAction.iUseIconTexture);
		vgui::Vertex_t points[4] = 
		{ 
		vgui::Vertex_t( Vector2D(m_iImageX, m_iImageY),										Vector2D(0,0) ), 
		vgui::Vertex_t( Vector2D(m_iImageX + m_iImageSize, m_iImageY),									Vector2D(1,0) ), 
		vgui::Vertex_t( Vector2D(m_iImageX + m_iImageSize, m_iImageY + m_iImageSize),		Vector2D(1,1) ),
		vgui::Vertex_t( Vector2D(m_iImageX, m_iImageY + m_iImageSize),		Vector2D(0,1) )
		};
		vgui::surface()->DrawTexturedPolygon( 4, points );

		//IASW_Client_Usable_Entity* pUsable = dynamic_cast<IASW_Client_Usable_Entity*>(m_CurrentAction.UseTarget.Get());
		//if (pUsable)
		//{
			//pUsable->CustomPaint(m_pUseText->GetAlpha());
		//}
	}
}

void CASW_HUD_Use_Icon::PositionIcon()
{
	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();
	bool bHacking = false;
	if (pPlayer && pPlayer->GetMarine() && pPlayer->GetMarine()->m_hUsingEntity.Get())
	{
		C_ASW_Use_Area *pArea = dynamic_cast<C_ASW_Use_Area*>(pPlayer->GetMarine()->m_hUsingEntity.Get());
		if (pArea)
			bHacking = true;
	}
	if (bHacking != m_bHacking)
	{
		m_bHacking = bHacking;
		InvalidateLayout(true);
		// we skip fade animation when we move places
		if (m_bHasQueued)
		{
			m_pUseText->SetAlpha(0);
			m_pUseGlowText->SetAlpha(0);
		}
	}
}

void CASW_HUD_Use_Icon::OnThink()
{
	if (m_bHasQueued)
	{
		if (m_pUseText->GetAlpha() <= 0)
		{
			PositionIcon();

			// can make the queued our current and fade in
			m_CurrentAction = m_QueuedAction;

			m_bHasQueued = false;

			if (m_QueuedAction.UseTarget == NULL)
			{
				// nothing to fade in
				m_CurrentAction.UseTarget = NULL;
			}
			else
			{
				float fDuration = 0.05f;
				m_pUseText->SetAlpha(128);
				wchar_t buffer[ 256 ];

				// copy the found key into wchar_t format (localize it if it's a token rather than a normal keyname)
				wchar_t keybuffer[24];
				if (m_szUseKeyText[0] == '#')
				{
					const wchar_t *pLocal = g_pVGuiLocalize->Find(m_szUseKeyText);
					if (pLocal)
						wcsncpy(keybuffer, pLocal, 24);
					else
						g_pVGuiLocalize->ConvertANSIToUnicode(m_szUseKeyText, keybuffer, sizeof(keybuffer));
				}
				else
					g_pVGuiLocalize->ConvertANSIToUnicode(m_szUseKeyText, keybuffer, sizeof(keybuffer));

				if (m_CurrentAction.wszText[0])
				{
					if (m_CurrentAction.bShowUseKey)
					{
						g_pVGuiLocalize->ConstructString( buffer, sizeof(buffer), g_pVGuiLocalize->Find("#asw_use_icon_format"), 2, keybuffer, m_CurrentAction.wszText );
						m_pUseText->SetText(buffer);
						m_pUseGlowText->SetText(buffer);
					}
					else
					{
						m_pUseText->SetText(m_CurrentAction.wszText);
						m_pUseGlowText->SetText(m_CurrentAction.wszText);
					}
				}
				else
				{
					m_pUseText->SetText("?");
					m_pUseGlowText->SetText("?");
				}

				m_bUpdateCurrentActionString = false;
				
				m_pUseGlowText->SetAlpha(1);

				// set text colors
				m_pUseText->SetFgColor(Color(m_CurrentAction.TextRed,m_CurrentAction.TextGreen,m_CurrentAction.TextBlue,255));	
				if (!m_CurrentAction.bTextGlow)
					m_pUseGlowText->SetFgColor(Color(0,0,0,0));
				else
					m_pUseGlowText->SetFgColor(Color(	35.0f * (m_CurrentAction.TextRed / 255.0f),
														214.0f * (m_CurrentAction.TextGreen / 255.0f),
														250.0f * (m_CurrentAction.TextBlue / 255.0f),
														255));
				
				vgui::GetAnimationController()->RunAnimationCommand(m_pUseText, "alpha", 255, 0, fDuration, vgui::AnimationController::INTERPOLATOR_LINEAR);
				vgui::GetAnimationController()->RunAnimationCommand(m_pUseGlowText, "alpha", 255, 0, fDuration, vgui::AnimationController::INTERPOLATOR_LINEAR);				
			}

			C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( m_CurrentAction.UseTarget.Get() );
			if ( pWeapon && m_CurrentAction.bShowTooltip )
			{
				CASWScriptCreatedItem *pItem = static_cast<CASWScriptCreatedItem*>(pWeapon->GetAttributeContainer() ? pWeapon->GetAttributeContainer()->GetItem() : NULL);
				if ( pItem )
				{
					InvalidateLayout(true);

					float fScale = (ScreenHeight() / 768.0f) * asw_hud_scale.GetFloat();	

					m_pItemDescriptionPanel->SetWeapon( pWeapon );
					m_pItemDescriptionPanel->SetVisible( true );

					//m_pItemDescriptionPanel->SetAnchor( m_iImageX + m_iImageSize + 30.0f * fScale, ICON_Y + 60.0f * fScale );
					m_pItemDescriptionPanel->SetAnchor( SCREEN_CENTER_X - (m_pItemDescriptionPanel->GetWide()/2), ICON_Y + (144.0f * fScale) );//ICON_Y + YRES(34) * fScale
				}
			}
			else
			{
				m_pItemDescriptionPanel->SetWeapon( NULL );
				m_pItemDescriptionPanel->SetVisible( false );
			}
		}
	}

	m_pItemDescriptionPanel->SetAlpha( m_pUseText->GetAlpha() );

	if ( m_bUpdateCurrentActionString )
	{
		if (m_CurrentAction.wszText[0])
		{
			m_pUseText->SetText(m_CurrentAction.wszText);
			m_pUseGlowText->SetText(m_CurrentAction.wszText);
		}
	}
}

void CASW_HUD_Use_Icon::ClearUseAction()
{
	ASWUseAction empty;
	SetUseAction(empty);
}

void CASW_HUD_Use_Icon::SetUseAction(ASWUseAction &action)
{	
	// don't change if we're already changing to this action, or we're already steadily showing it
	if ((m_bHasQueued && m_QueuedAction == action) || (!m_bHasQueued && m_CurrentAction == action))
		return;

	// if the only thing that changed is the progress then instantly copy that and don't bother with the fade/queuing
	if (m_bHasQueued && m_QueuedAction.RoughlyEqual(action))
	{
		m_QueuedAction.fProgress = action.fProgress;
		wcscpy_s( m_QueuedAction.wszText, action.wszText );
		m_bUpdateCurrentActionString = true;
		return;
	}
		
	if (!m_bHasQueued && m_CurrentAction.RoughlyEqual(action))
	{
		m_CurrentAction.fProgress = action.fProgress;
		wcscpy_s( m_CurrentAction.wszText, action.wszText );
		m_bUpdateCurrentActionString = true;
		return;
	}

	m_QueuedAction = action;
	m_bHasQueued = true;

	// fade out our labels - the queued action will get copied over to current when the fade completes in OnThink
	if (m_pUseText->GetAlpha() > 0)
	{
		float fDuration = m_QueuedAction.UseTarget == NULL ? 0.25f : 0.1f;
		vgui::GetAnimationController()->RunAnimationCommand(m_pUseText, "alpha", 0, 0, fDuration, vgui::AnimationController::INTERPOLATOR_LINEAR);
		vgui::GetAnimationController()->RunAnimationCommand(m_pUseGlowText, "alpha", 0, 0, fDuration, vgui::AnimationController::INTERPOLATOR_LINEAR);		
	}
}

void CASW_HUD_Use_Icon::FindUseKeyBind()
{
	char szOldKey[12];
	Q_snprintf(szOldKey, sizeof(szOldKey), "%s", m_szUseKeyText);		
	Q_snprintf(m_szUseKeyText, sizeof(m_szUseKeyText), "%s", ASW_FindKeyBoundTo("+use"));
	Q_strupr(m_szUseKeyText);
	if ( Q_stricmp( m_szUseKeyText, szOldKey) )
	{
		ClearUseAction();
	}
}