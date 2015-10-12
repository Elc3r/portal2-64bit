
#include "cbase.h"
#include "hud.h"
#include "hud_macros.h"
#include "view.h"
#include "vguimatsurface/imatsystemsurface.h"
#include <vgui/ISurface.h>
#include <vgui/ISystem.h>
#include <vgui_controls/Label.h>
#include <vgui_controls/AnimationController.h>
#include <vgui/ILocalize.h>

using namespace vgui;

#include "asw_hudelement.h"
#include "hud_numericdisplay.h"
#include "asw_marine_profile.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "c_asw_marine_resource.h"
#include "c_asw_weapon.h"
#include "c_asw_computer_area.h"
#include "c_asw_button_area.h"

#include "tier0/vprof.h"
#include "idebugoverlaypanel.h"
#include "engine/IVDebugOverlay.h"
#include "steam_connection_warning_panel.h"
#include "asw_gamerules.h"
#include "asw_marine_skills.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar asw_draw_hud;
extern ConVar asw_hud_alpha;
extern ConVar asw_marine_labels_bsnatchtext;
extern ConVar asw_simple_hacking;

#define ASW_SPECTATING_BAR_HEIGHT 0.06f

// shows various messages overlayed on the screen (e.g. INFESTED, POISONED, etc.)
class CASWHudOverlayMessages : public CASW_HudElement, public CHudNumericDisplay
{
	DECLARE_CLASS_SIMPLE( CASWHudOverlayMessages, CHudNumericDisplay );

public:
	CASWHudOverlayMessages( const char *pElementName );
	~CASWHudOverlayMessages();
	virtual void Init( void );
	virtual void VidInit( void );
	virtual void Reset( void );
	virtual void OnThink();
	virtual void Paint();
	virtual void PaintOverlays();
	virtual void PaintSpectatingOverlay();
	virtual void PaintStimStatus( int &yPos );
	virtual void PaintHackingProgress( int &yPos );
	virtual void PaintDevourProgress( int &yPos );
	void PaintDisinfestingProgress( int &yPos );
	virtual void DrawMessage(int row, char* buffer, int r, int g, int b);
	virtual void ApplySchemeSettings(IScheme *pScheme);
	virtual void PerformLayout();
	virtual bool ShouldDraw( void ) { return asw_draw_hud.GetBool() && CASW_HudElement::ShouldDraw(); }
	void UpdateSpectatingLabel();
	bool PaintGenericBar( int iTextureID, float xPos, float yPos, int width, int height, float flProgress, Color BgColor );

	vgui::Label *m_pSpectatingLabel;
	CHandle<C_ASW_Marine> m_hLastSpectatingMarine;

	CPanelAnimationVar( vgui::HFont, m_hOverlayFont, "OverlayFont", "Default" );
	CPanelAnimationVar( vgui::HFont, m_hSmallFont, "DefaultMedium", "DefaultMedium" );	
	CPanelAnimationVarAliasType( int, m_nBlackBarTexture, "BlackBarTexture", "vgui/swarm/HUD/ASWHUDBlackBar", "textureid" );
	CPanelAnimationVarAliasType( int, m_nWhiteTexture, "WhiteTexture", "vgui/white", "textureid" );
	CPanelAnimationVarAliasType( int, m_nVertAmmoBar, "VertAmmoBarTexture", "vgui/swarm/HUD/VertAmmoBar", "textureid" );

protected:
	void PaintOnscreenTextNotifications(); ///< important text the player needs to see
};	

DECLARE_HUDELEMENT( CASWHudOverlayMessages );

CASWHudOverlayMessages::CASWHudOverlayMessages( const char *pElementName ) : CASW_HudElement( pElementName ), CHudNumericDisplay(NULL, "ASWHudOverlayMessages")
{
	//SetHiddenBits( HIDEHUD_PLAYERDEAD );
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);

	m_pSpectatingLabel = new vgui::Label( this, "SpectatingLabel", "" );
	m_hLastSpectatingMarine = NULL;

	new CSteam_Connection_Warning_Panel( this );
}

CASWHudOverlayMessages::~CASWHudOverlayMessages()
{

}

void CASWHudOverlayMessages::Init()
{
	Reset();
}

void CASWHudOverlayMessages::Reset()
{
	SetLabelText(L" ");

	SetShouldDisplayValue(false);
	SetPaintBackgroundEnabled(false);
}

void CASWHudOverlayMessages::VidInit()
{
	Reset();
}


void CASWHudOverlayMessages::OnThink()
{
	VPROF_BUDGET( "CASWHudOverlayMessages::OnThink", VPROF_BUDGETGROUP_ASW_CLIENT );
	SetPaintEnabled(asw_draw_hud.GetBool());

	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	bool bShowSpectating = ( pPlayer && pPlayer->GetSpectatingMarine() );

	m_pSpectatingLabel->SetVisible( bShowSpectating );
	if ( bShowSpectating && pPlayer->GetSpectatingMarine() != m_hLastSpectatingMarine.Get() )
	{
		UpdateSpectatingLabel();
		m_hLastSpectatingMarine = pPlayer->GetSpectatingMarine();
	}
}

void CASWHudOverlayMessages::ApplySchemeSettings(IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetBgColor(Color(0,0,0,0));
	m_pSpectatingLabel->SetFgColor(Color(255,255,255,255));
	m_pSpectatingLabel->SetContentAlignment(vgui::Label::a_northwest);
}

void CASWHudOverlayMessages::PerformLayout()
{
	BaseClass::PerformLayout();
	int iBorder = ((float) ScreenHeight() / 768.0f) * 8;
	int iBarHeight = ScreenHeight() * ASW_SPECTATING_BAR_HEIGHT;
	m_pSpectatingLabel->SetBounds(iBorder, iBorder, ScreenWidth() - (iBorder * 2), iBarHeight - iBorder*2 );
}

void CASWHudOverlayMessages::Paint()
{
	VPROF_BUDGET( "CASWHudOverlayMessages::Paint", VPROF_BUDGETGROUP_ASW_CLIENT );
	BaseClass::Paint();
	PaintOverlays();
	PaintSpectatingOverlay();
	PaintOnscreenTextNotifications();

	int yPos = YRES( 80 );
	PaintStimStatus( yPos );
	PaintHackingProgress( yPos );
	PaintDevourProgress( yPos );
	PaintDisinfestingProgress( yPos );

	/*
	// test of skill description stuff
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if ( !pMarine )
		return;

	CASW_Marine_Profile *pProfile = pMarine->GetMarineProfile();
	if ( !pProfile )
		return;

	int iSkillID = pProfile->GetSelectedSkill( 0 );
	CASW_Skill_Details *pSkill = MarineSkills()->GetSkillDetails( pProfile->GetMarineClass(), iSkillID );
	if ( !pSkill )
		return;

	wchar_t wskill[ 512 ];
	pSkill->ConstructSkillDescription( wskill, sizeof( wskill ), "#asw_skill_test", pProfile->GetMarineSkill( iSkillID ) );
	vgui::surface()->DrawSetTextFont( m_hOverlayFont );
	vgui::surface()->DrawSetTextColor( 255, 255, 0, 200 );
	vgui::surface()->DrawSetTextPos( 50, 150 );
	vgui::surface()->DrawPrintText( wskill, Q_wcslen( wskill ) );
	*/
}

void CASWHudOverlayMessages::UpdateSpectatingLabel()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	C_ASW_Marine *pMarine = pPlayer->GetSpectatingMarine();
	if ( !pMarine )
		return;

	CASW_Marine_Profile *pProfile = pMarine->GetMarineProfile();
	if ( !pProfile )
		return;

	wchar_t wmarine[24];
	g_pVGuiLocalize->ConvertANSIToUnicode( pProfile->GetShortName(), wmarine, sizeof( wmarine ) );	

	wchar_t wbuffer[128];
	if ( pMarine->GetCommander() && pMarine->IsInhabited() )
	{
		wchar_t wplayer[34];
		g_pVGuiLocalize->ConvertANSIToUnicode( pMarine->GetCommander()->GetPlayerName(), wplayer, sizeof( wplayer ) );	
		g_pVGuiLocalize->ConstructString( wbuffer, sizeof( wbuffer ),
			g_pVGuiLocalize->Find( "#asw_spectating_player" ), 2,
			wmarine, wplayer);
	}
	else
	{
		g_pVGuiLocalize->ConstructString( wbuffer, sizeof( wbuffer ),
			g_pVGuiLocalize->Find( "#asw_spectating_marine" ), 1,
			wmarine );
	}
	
	m_pSpectatingLabel->SetText(wbuffer);
}

void CASWHudOverlayMessages::PaintSpectatingOverlay()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	if ( !pPlayer->GetSpectatingMarine() )
		return;

	// draw black bar
	int iBarHeight = ScreenHeight() * ASW_SPECTATING_BAR_HEIGHT;
	vgui::surface()->DrawSetColor( Color(255,255,255, asw_hud_alpha.GetInt()) );
	vgui::surface()->DrawSetTexture( m_nBlackBarTexture );
	vgui::surface()->DrawTexturedRect( 0, 0, ScreenWidth() + 1, iBarHeight);
}

/// @TODO: localize
void CASWHudOverlayMessages::PaintOverlays()
{
	C_ASW_Player *local = C_ASW_Player::GetLocalASWPlayer();
	if (!local)
		return;

	C_ASW_Marine *marine = dynamic_cast<C_ASW_Marine*>(local->GetMarine());
	if ( !marine || !marine->GetMarineResource())
		return;
	
	bool bReloading = marine->GetActiveASWWeapon() && marine->GetActiveASWWeapon()->IsReloading();
	bool bInfested = marine->IsInfested();
	bool bPoisoned = marine->m_fPoison > 0;
	bool bLowAmmo = marine->GetMarineResource()->IsLowAmmo();
	bool bFFGuard = marine->m_fFFGuardTime > gpGlobals->curtime;

	char buffer[64];
	int row = 0;

	if (!bReloading && !bInfested && !bPoisoned && !bLowAmmo && !bFFGuard)
		return;
	
	float f=(gpGlobals->curtime - int(gpGlobals->curtime) );
	if (f < 0) f = -f;
	if (f<=0.25 || (f>0.5 && f<=0.75))
	{		
		if (bInfested)
		{
			Q_snprintf(buffer, sizeof(buffer), "- INFESTED -");
			DrawMessage(row, buffer, 0, 255, 0);
			row++;
		}
		if (bPoisoned)
		{
			Q_snprintf(buffer, sizeof(buffer),  "- POISONED -");
			DrawMessage(row, buffer, 0, 255, 0);
			row++;
		}
		if (bReloading)
		{
			Q_snprintf(buffer, sizeof(buffer), "- RELOADING -");
			DrawMessage(row, buffer, 255, 0, 0);
			row++;
		}
		if (bFFGuard)
		{
			Q_snprintf(buffer, sizeof(buffer), "- FRIENDLY FIRE GUARD -");
			DrawMessage(row, buffer, 255, 0, 0);
			row++;
		}
		//else if (bLowAmmo)
		//{
			//Q_snprintf(buffer, sizeof(buffer), "- LOW AMMO -");
			//DrawMessage(row, buffer, 255, 255, 255);
			//row++;
		//}
	}	
}

void CASWHudOverlayMessages::DrawMessage(int row, char* buffer, int r, int g, int b)
{
	float xPos = ScreenWidth() * 0.5f;
	float yPos = ScreenHeight() * 0.2f;

	int wide = g_pMatSystemSurface->DrawTextLen(m_hOverlayFont, &buffer[0]);
	int tall = vgui::surface()->GetFontTall(m_hOverlayFont);
		
	// centre it on the x
	xPos -= (0.5f * wide);
	// count down rows
	yPos += tall * 1.5f * row;
	// drop shadow
	g_pMatSystemSurface->DrawColoredText(m_hOverlayFont, xPos+1, yPos+1, 0, 0, 
		0, 200, &buffer[0]);
	// actual text
	g_pMatSystemSurface->DrawColoredText(m_hOverlayFont, xPos, yPos, r, g, 
		b, 200, &buffer[0]);
}

void CASWHudOverlayMessages::PaintOnscreenTextNotifications()
{
	if ( !asw_marine_labels_bsnatchtext.GetBool() )
	{
		return;
	}

	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer ) 
		return;
	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if ( !pMarine ) 
		return;

	bool bMarineIsKnockedOut = pMarine->m_hKnockedOutRagdoll.Get() ? true : false;
	if ( bMarineIsKnockedOut )
	{
		char pTextLine1[] = "YOU HAVE BEEN";
		char pTextLine2[] = "BODY-SNATCHED!";
		int nLineHeight = vgui::surface()->GetFontTall(m_hOverlayFont);
		int nTextWidth = MAX( g_pMatSystemSurface->DrawTextLen( m_hOverlayFont, pTextLine1 ),
			g_pMatSystemSurface->DrawTextLen( m_hOverlayFont, pTextLine2 )	);
		// center the text
		int nLeftAlign = ( ScreenWidth() - nTextWidth ) / 2 ;
		int yPos = YRES(120);

#ifdef RIDICULOUS_WIGGLING_TEXT
		// lissajous
		float flXtm = fmod( gpGlobals->curtime , 0.8f ) * ( 2*M_PI ) / 0.8f;
		float flYtm = fmod( gpGlobals->curtime , 0.9f ) * ( 2*M_PI ) / 0.9f;

		nLeftAlign += sin(flXtm) * nLineHeight * 1.15f;
		yPos += sin(flYtm) * nLineHeight;
#endif

		//drop shadow
		g_pMatSystemSurface->DrawColoredText(m_hOverlayFont, nLeftAlign+1, yPos+1, 0, 0, 
			0, 200, pTextLine1 );
		// actual text
		g_pMatSystemSurface->DrawColoredText(m_hOverlayFont, nLeftAlign, yPos, 255, 0, 
			0, 200, pTextLine1);

		yPos += nLineHeight + ( nLineHeight >> 2 );

		//drop shadow
		g_pMatSystemSurface->DrawColoredText(m_hOverlayFont, nLeftAlign+1, yPos+1, 0, 0, 
			0, 200, pTextLine2 );
		// actual text
		g_pMatSystemSurface->DrawColoredText(m_hOverlayFont, nLeftAlign, yPos, 255, 0, 
			0, 200, pTextLine2);
	}

	/*

	int px = g_pMatSystemSurface->DrawTextLen(m_hPlayerNameFont, &playername[0]);
	//int py = vgui::surface()->GetFontTall(m_hPlayerNameFont);
	int diff = mx - px;
	xPos += diff * 0.5f;
	yPos += my;			// move it down a line	

	//drop shadow
	g_pMatSystemSurface->DrawColoredText(m_hPlayerNameFont, xPos+1, yPos+1, 0, 0, 
	0, 200, &playername[0]);
	// actual text
	g_pMatSystemSurface->DrawColoredText(m_hPlayerNameFont, xPos, yPos, r, g, 
	b, 200, &playername[0]);
	*/

}

bool CASWHudOverlayMessages::PaintGenericBar( int iTextureID, float xPos, float yPos, int width, int height, float flProgress, Color BgColor )
{
	vgui::surface()->DrawSetColor( BgColor );
	// draw black back
	vgui::surface()->DrawSetTexture( m_nWhiteTexture );

	// draw health bar
	int bar_y = yPos;
	int bar_y2 = bar_y + height;
	if ( flProgress <= 0 )
		return false;
	int using_pixels = (width * flProgress);

	if (flProgress > 0 && using_pixels <= 0)
		using_pixels = 1;
	int bar_x2 = xPos + using_pixels;
	int border = YRES( 1 );
	// black part first
	vgui::surface()->DrawTexturedRect( xPos - border, bar_y - border, xPos + width + border, bar_y2 + border );

	// red part
	vgui::surface()->DrawSetTexture( iTextureID );
	vgui::surface()->DrawSetColor( Color( 255, 255, 255, 255 ) );
	vgui::Vertex_t hpoints[4] = 
	{ 
		vgui::Vertex_t( Vector2D(xPos, bar_y),	Vector2D(0,0) ), 
		vgui::Vertex_t( Vector2D(bar_x2, bar_y),		Vector2D(flProgress,0) ), 
		vgui::Vertex_t( Vector2D(bar_x2, bar_y2),		Vector2D(flProgress,1) ), 
		vgui::Vertex_t( Vector2D(xPos, bar_y2),	Vector2D(0,1) )
	}; 
	vgui::surface()->DrawTexturedPolygon( 4, hpoints );

	return true;
}

void CASWHudOverlayMessages::PaintStimStatus( int &yPos )
{
	if ( !ASWGameRules() )
		return;

	float flStimEndTime = ASWGameRules()->GetStimEndTime();
	if ( flStimEndTime > gpGlobals->curtime )
	{
		float flStartStimTime = ASWGameRules()->GetStartStimTime();

		C_BasePlayer *pPlayer = dynamic_cast<C_BasePlayer*>( ASWGameRules()->GetStimSource() );
		char szTextLine[256];
		if ( !pPlayer )
		{
			Q_snprintf( szTextLine, sizeof( szTextLine ), "ADRENALINE ACTIVATED" );
		}
		else
		{
			Q_snprintf( szTextLine, sizeof( szTextLine ), "%s activated Adrenaline", pPlayer->GetPlayerName() );
		}
		int nLineHeight = vgui::surface()->GetFontTall( m_hOverlayFont );
		int nTextWidth = g_pMatSystemSurface->DrawTextLen( m_hOverlayFont, szTextLine );

		int nLeftAlign = ( ScreenWidth() - nTextWidth ) / 2 ;

		//drop shadow
		g_pMatSystemSurface->DrawColoredText( m_hOverlayFont, nLeftAlign+1, yPos+1, 0, 0, 
			0, 200, szTextLine );
		// actual text
		g_pMatSystemSurface->DrawColoredText( m_hOverlayFont, nLeftAlign, yPos, 66, 142, 
			192, 200, szTextLine );

		yPos += nLineHeight + ( nLineHeight >> 2 );

		float flTimeLeft = flStimEndTime - gpGlobals->curtime;
		float flStimProgress = flTimeLeft / ( flStimEndTime - flStartStimTime );
		PaintGenericBar( m_nVertAmmoBar, nLeftAlign, yPos, nTextWidth, YRES( 10 ), flStimProgress, Color( 0, 0, 0, 255 ) );

		yPos += YRES( 15 );
	}
}

void CASWHudOverlayMessages::PaintHackingProgress( int &yPos )
{
	if ( !ASWGameRules() || !asw_simple_hacking.GetBool() )
		return;

	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer ) 
		return;
	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if ( !pMarine ) 
		return;

	C_BaseEntity *pUsing = pMarine->GetUsingEntity();
	if ( !pUsing )
		return;

	C_ASW_Computer_Area *pComputer = dynamic_cast<C_ASW_Computer_Area*>( pUsing );
	C_ASW_Button_Area *pButton = dynamic_cast<C_ASW_Button_Area*>( pUsing );
	if ( !pComputer && !pButton )
		return;

	float flProgress = 0.0f;
	if ( pComputer )
	{
		flProgress = pComputer->GetHackProgress();
	}
	else if ( pButton )
	{
		flProgress = pButton->GetHackProgress();
	}

	char szTextLine[256];
	if ( pComputer )
	{
		if ( pComputer->m_nSiblingsUsed >= pComputer->m_nNeedSiblingsUsed )
		{
			Q_snprintf( szTextLine, sizeof( szTextLine ), "- DOWNLOADING DATA -" );		// TOOD: Localize
		}
		else
		{
			Q_snprintf( szTextLine, sizeof( szTextLine ), "- HACKERS (%i/%i) -", pComputer->m_nSiblingsUsed, pComputer->m_nNeedSiblingsUsed );		// TOOD: Localize
		}
	}
	else if ( pButton )
	{
		if ( pButton->m_nSiblingsUsed >= pButton->m_nNeedSiblingsUsed )
		{
			Q_snprintf( szTextLine, sizeof( szTextLine ), "- HACKING PANEL -" );	// TOOD: Localize
		}
		else
		{
			Q_snprintf( szTextLine, sizeof( szTextLine ), "- HACKERS (%i/%i) -", pButton->m_nSiblingsUsed, pButton->m_nNeedSiblingsUsed );		// TOOD: Localize
		}
	}
	int nLineHeight = vgui::surface()->GetFontTall( m_hSmallFont );
	int nTextWidth = g_pMatSystemSurface->DrawTextLen( m_hSmallFont, szTextLine );

	int nLeftAlign = ( ScreenWidth() - nTextWidth ) / 2 ;
	int border = YRES( 5 );

	vgui::surface()->DrawSetColor( Color( 0, 0, 0, 255 ) );
	vgui::surface()->DrawSetTexture( m_nWhiteTexture );
	vgui::surface()->DrawTexturedRect( nLeftAlign - border, yPos - border, nLeftAlign + nTextWidth + border * 2, yPos + nLineHeight + ( nLineHeight >> 2 ) + YRES( 10 ) + border );

	//drop shadow
	g_pMatSystemSurface->DrawColoredText( m_hSmallFont, nLeftAlign+1, yPos+1, 0, 0, 
		0, 200, szTextLine );
	// actual text
	g_pMatSystemSurface->DrawColoredText( m_hSmallFont, nLeftAlign, yPos, 221, 221, 221,
		200, szTextLine );

	yPos += nLineHeight + ( nLineHeight >> 2 );

	PaintGenericBar( m_nWhiteTexture, nLeftAlign, yPos, nTextWidth + border, YRES( 10 ), flProgress, Color( 65, 74, 96, 255 ) );

	yPos += YRES( 15 );
}

void CASWHudOverlayMessages::PaintDevourProgress( int &yPos )
{
	static ConVarRef asw_marine_death_parasite("asw_marine_death_parasite");
	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer ) 
		return;
	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if ( !pMarine ) 
		return;

	// only draw the bar if incapacitated for one reason or another.
	if (!( ( pMarine->m_bKnockedOut && pMarine->GetDevourEndTime() > 0 ) ||
		   ( asw_marine_death_parasite.GetBool() && pMarine->IsInfested() )
		))
		return;

	float flTotalTime  = pMarine->GetDevourEndTime() - pMarine->GetDevourStartTime();
	float flCurrentTime = gpGlobals->curtime - pMarine->GetDevourStartTime();
	float flProgress = 1.0f - clamp( flCurrentTime / flTotalTime, 0.0f, 1.0f );

	char szTextLine[256];
	Q_snprintf( szTextLine, sizeof( szTextLine ), "- INFESTED -" );		// TOOD: Localize
	
	int nLineHeight = vgui::surface()->GetFontTall( m_hSmallFont );
	int nTextWidth = g_pMatSystemSurface->DrawTextLen( m_hSmallFont, szTextLine );

	int nLeftAlign = ( ScreenWidth() - nTextWidth ) / 2 ;
	int border = YRES( 5 );

	vgui::surface()->DrawSetColor( Color( 0, 0, 0, 255 ) );
	vgui::surface()->DrawSetTexture( m_nWhiteTexture );
	vgui::surface()->DrawTexturedRect( nLeftAlign - border, yPos - border, nLeftAlign + nTextWidth + border * 2, yPos + nLineHeight + ( nLineHeight >> 2 ) + YRES( 10 ) + border );

	//drop shadow
	g_pMatSystemSurface->DrawColoredText( m_hSmallFont, nLeftAlign+1, yPos+1, 0, 0, 
		0, 200, szTextLine );
	// actual text
	g_pMatSystemSurface->DrawColoredText( m_hSmallFont, nLeftAlign, yPos, 255, 0, 0,
		200, szTextLine );

	yPos += nLineHeight + ( nLineHeight >> 2 );

	PaintGenericBar( m_nWhiteTexture, nLeftAlign, yPos, nTextWidth + border, YRES( 10 ), flProgress, Color( 255, 0, 0, 255 ) );

	yPos += YRES( 15 );
}

void CASWHudOverlayMessages::PaintDisinfestingProgress( int &yPos )
{
	static ConVarRef asw_marine_death_parasite("asw_marine_death_parasite");
	static ConVarRef asw_marine_death_parasite_healtime("asw_marine_death_parasite_healtime");
	if ( !asw_marine_death_parasite.GetBool() )
		return;

	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer ) 
		return;
	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if ( !pMarine ) 
		return;

	// If I'm helping a buddy, print a bar that I'm rescuing him.
	// If I'm being rescued, print that too.
	char szTextLine[256];
	float flTimeLeft;
	float flProgress;

	if ( pMarine->IsInfested() && pMarine->GetDisinfestor() )
	{
		C_ASW_Marine *pRescuer = pMarine->GetDisinfestor();

		flTimeLeft = pMarine->GetDisinfestmentTime() - gpGlobals->curtime ; 
		if ( flTimeLeft > 0 )
		{
			flProgress = flTimeLeft / asw_marine_death_parasite_healtime.GetFloat();
			// TOOD: Localize
			Q_snprintf( szTextLine, sizeof( szTextLine ), "- BEING CURED BY %s -", pRescuer->GetPlayerName() );			// TODO: Localize
		}
		else
		{
			return;
		}

	}
	else	// am I rescuing someone else?
	{
		C_BaseEntity * pUsingEnt = pMarine->GetUsingEntity();
		if (!pUsingEnt) 
			return;
		C_ASW_Marine * pPatient = dynamic_cast<C_ASW_Marine *>(pUsingEnt);

		if (!( pPatient && pPatient->IsInfested() ))
			return;

		flTimeLeft = pPatient->GetDisinfestmentTime() - gpGlobals->curtime ; 
		if ( flTimeLeft > 0 )
		{
			flProgress = flTimeLeft / asw_marine_death_parasite_healtime.GetFloat();
			// TOOD: Localize
			Q_snprintf( szTextLine, sizeof( szTextLine ), "- CURING %s -", pPatient->GetPlayerName() );			// TODO: Localize	
		}
		else
		{
			return;
		}
	}
	

	int nLineHeight = vgui::surface()->GetFontTall( m_hSmallFont );
	int nTextWidth = g_pMatSystemSurface->DrawTextLen( m_hSmallFont, szTextLine );

	int nLeftAlign = ( ScreenWidth() - nTextWidth ) / 2 ;
	int border = YRES( 5 );

	vgui::surface()->DrawSetColor( Color( 0, 0, 0, 255 ) );
	vgui::surface()->DrawSetTexture( m_nWhiteTexture );
	vgui::surface()->DrawTexturedRect( nLeftAlign - border, yPos - border, nLeftAlign + nTextWidth + border * 2, yPos + nLineHeight + ( nLineHeight >> 2 ) + YRES( 10 ) + border );

	//drop shadow
	g_pMatSystemSurface->DrawColoredText( m_hSmallFont, nLeftAlign+1, yPos+1, 0, 0, 
		0, 200, szTextLine );
	// actual text
	g_pMatSystemSurface->DrawColoredText( m_hSmallFont, nLeftAlign, yPos, 255, 0, 0,
		200, szTextLine );

	yPos += nLineHeight + ( nLineHeight >> 2 );

	PaintGenericBar( m_nWhiteTexture, nLeftAlign, yPos, nTextWidth + border, YRES( 10 ), flProgress, Color( 255, 0, 0, 255 ) );

	yPos += YRES( 15 );


#if 0
	// only draw the bar if incapacitated for one reason or another.
	if (!( ( pMarine->m_bKnockedOut && pMarine->GetDevourEndTime() > 0 ) ||
		( asw_marine_death_parasite.GetBool() && pMarine->IsInfested() )
		))
		return;

	float flTotalTime  = pMarine->GetDevourEndTime() - pMarine->GetDevourStartTime();
	float flCurrentTime = gpGlobals->curtime - pMarine->GetDevourStartTime();
	float flProgress = 1.0f - clamp( flCurrentTime / flTotalTime, 0.0f, 1.0f );

	char szTextLine[256];
	Q_snprintf( szTextLine, sizeof( szTextLine ), "- BEING DEVOURED -" );		// TOOD: Localize

	int nLineHeight = vgui::surface()->GetFontTall( m_hSmallFont );
	int nTextWidth = g_pMatSystemSurface->DrawTextLen( m_hSmallFont, szTextLine );

	int nLeftAlign = ( ScreenWidth() - nTextWidth ) / 2 ;
	int border = YRES( 5 );

	vgui::surface()->DrawSetColor( Color( 0, 0, 0, 255 ) );
	vgui::surface()->DrawSetTexture( m_nWhiteTexture );
	vgui::surface()->DrawTexturedRect( nLeftAlign - border, yPos - border, nLeftAlign + nTextWidth + border * 2, yPos + nLineHeight + ( nLineHeight >> 2 ) + YRES( 10 ) + border );

	//drop shadow
	g_pMatSystemSurface->DrawColoredText( m_hSmallFont, nLeftAlign+1, yPos+1, 0, 0, 
		0, 200, szTextLine );
	// actual text
	g_pMatSystemSurface->DrawColoredText( m_hSmallFont, nLeftAlign, yPos, 255, 0, 0,
		200, szTextLine );

	yPos += nLineHeight + ( nLineHeight >> 2 );
#endif

}