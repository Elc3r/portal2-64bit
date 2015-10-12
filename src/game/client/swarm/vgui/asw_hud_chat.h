#ifndef ASW_HUD_CHAT_H
#define ASW_HUD_CHAT_H
#ifdef _WIN32
#pragma once
#endif

#include <hud_basechat.h>

#ifdef INFESTED_DLL
extern ConVar asw_draw_hud;

class CASWChatLine : public CBaseHudChatLine
{
	DECLARE_CLASS_SIMPLE( CASWChatLine, CBaseHudChatLine );

public:
	CASWChatLine( vgui::Panel *parent, const char *panelName );

	virtual void	ApplySchemeSettings(vgui::IScheme *pScheme);
	void			PerformFadeout( void );	

private:
	CASWChatLine( const CASWChatLine & ); // not defined, not accessible
};

//-----------------------------------------------------------------------------
// Purpose: The prompt and text entry area for chat messages
//-----------------------------------------------------------------------------
class CASWChatInputLine : public CBaseHudChatInputLine
{
	DECLARE_CLASS_SIMPLE( CASWChatInputLine, CBaseHudChatInputLine );

public:
	CASWChatInputLine( CBaseHudChat *parent, char const *panelName ) : CBaseHudChatInputLine( parent, panelName ) {}

	virtual void	ApplySchemeSettings(vgui::IScheme *pScheme);
};

#endif

class CHudChat : public CBaseHudChat
{
	DECLARE_CLASS_SIMPLE( CHudChat, CBaseHudChat );

public:
	CHudChat( const char *pElementName );

	virtual void	Init( void );

	void			MsgFunc_SayText(bf_read &msg);
	void			MsgFunc_SayText2( bf_read &msg );
	void			MsgFunc_TextMsg(bf_read &msg);

#ifdef INFESTED_DLL
	virtual void	CreateChatInputLine( void );
	virtual void	CreateChatLines( void );
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual bool ShouldDraw( void ) { return asw_draw_hud.GetBool() && CHudElement::ShouldDraw(); }
	int GetChatInputOffset( void );

	virtual void	OnTick( void );
	void UpdateBackground();

	virtual void	StartMessageMode( int iMessageModeType );
	virtual void	StopMessageMode( bool bFade = true );

	virtual Color	GetTextColorForClient( TextColor colorNum, int clientIndex );
	virtual Color	GetClientColor( int clientIndex );

	virtual void InsertBlankPage();

	// hijacking the chat!
	virtual void HijackChat( vgui::Panel *pNewParent );
	virtual void ReturnChat( vgui::Panel *pOldParent );
	vgui::DHANDLE<vgui::Panel> m_hHijacker;
#endif
};

#endif	//ASW_HUD_CHAT_H