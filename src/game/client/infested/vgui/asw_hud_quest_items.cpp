#include "cbase.h"
#include "hud.h"
#include "iclientmode.h"
#include "asw_hudelement.h"
#include "c_asw_game_resource.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/EditablePanel.h>
#include <vgui/ILocalize.h>
#include <vgui/IVgui.h>
#include "asw_input.h"
#include "c_asw_game_resource.h"
#include "usermessages.h"

using namespace vgui;

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar asw_draw_hud;

#define ASW_QUEST_ITEMS_SHOW_TIME 4.0f

class CASWHudQuestItems : public CASW_HudElement, public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CASWHudQuestItems, vgui::EditablePanel );

public:
	CASWHudQuestItems( const char *pElementName );
	virtual void Init( void );
	virtual void VidInit( void );
	virtual void Reset( void );
	virtual void OnTick();
	virtual bool ShouldDraw();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

	vgui::Label *m_pQuestItemLabel;
	vgui::Label *m_pQuestItemCountLabel;
	vgui::ImagePanel *m_pQuestItemImage;
	vgui::Panel *m_pBackground;
	int m_nOldQuestItemCount;
	float m_flLastShowTime;
	float m_flAlpha;
};	


DECLARE_HUDELEMENT( CASWHudQuestItems );


void __MsgFunc_ASWQuestItemFound( bf_read &msg )
{
	// persistent marine ID
	CASWHudQuestItems *pHudQuestItems = GET_HUDELEMENT( CASWHudQuestItems );

	if ( !pHudQuestItems )
		return;

	char szBuff[ MAX_PATH ];
	msg.ReadString( szBuff, sizeof( szBuff ) );
	pHudQuestItems->m_pQuestItemLabel->SetText( szBuff );

	msg.ReadString( szBuff, sizeof( szBuff ) );
	pHudQuestItems->m_pQuestItemImage->SetImage( szBuff );
}


CASWHudQuestItems::CASWHudQuestItems( const char *pElementName ) : 
	CASW_HudElement( pElementName ), vgui::EditablePanel(NULL, "ASWHudQuestItems")
{
	SetParent( GetClientMode()->GetViewport() );
	SetHiddenBits( HIDEHUD_HEALTH | HIDEHUD_PLAYERDEAD );
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);
	m_pQuestItemLabel = new vgui::Label(this, "QuestItemLabel", "");
	m_pQuestItemCountLabel = new vgui::Label(this, "QuestItemCountLabel", "");
	m_pBackground = new vgui::Panel( this, "Background" );
	m_pQuestItemImage = new vgui::ImagePanel( this, "QuestItemImage" );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 50 );

	m_nOldQuestItemCount = -1;
}

void CASWHudQuestItems::Init()
{
	CASW_HudElement::Init();

	Reset();

	usermessages->HookMessage( "ASWQuestItemFound", __MsgFunc_ASWQuestItemFound );
}

void CASWHudQuestItems::Reset()
{
	m_flLastShowTime = 0;
	m_flAlpha = 0;
}

void CASWHudQuestItems::VidInit()
{
	Reset();
}

void CASWHudQuestItems::OnTick()
{
	C_ASW_Game_Resource *pGR = ASWGameResource();

	if ( !pGR )
		return;

	int nQuestItems = pGR->GetNumQuestItems();

	m_pQuestItemCountLabel->SetText( VarArgs( "%i", nQuestItems ) );

	if ( m_nOldQuestItemCount != nQuestItems )
	{
		m_nOldQuestItemCount = nQuestItems;
		m_flLastShowTime = gpGlobals->curtime;
	}

	float flDesiredAlpha = 0.0f;
	if ( nQuestItems > 0 && ( gpGlobals->curtime < m_flLastShowTime + ASW_QUEST_ITEMS_SHOW_TIME || ASWInput()->InventoryModeActive() ) )
	{
		flDesiredAlpha = 1.0f;
	}

	m_flAlpha = Approach( flDesiredAlpha, m_flAlpha, flDesiredAlpha > m_flAlpha ? 0.3f : 0.2f );
	SetAlpha( m_flAlpha * 255.0f );
	SetVisible( m_flAlpha > 0 );
}

void CASWHudQuestItems::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/HudQuestItems.res" );
}

bool CASWHudQuestItems::ShouldDraw()
{
	return CASW_HudElement::ShouldDraw();
}
