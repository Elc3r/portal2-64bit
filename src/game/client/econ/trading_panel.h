//========= Copyright © 1996-2006, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef TRADING_PANEL_H
#define TRADING_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include "backpack_panel.h"
#include "vgui_controls/scrollableeditablepanel.h"
#include "econ_gcmessages.h"
#include "hud_basechat.h"
#include "econ_trading_session.h"
#include "vgui_avatarimage.h"

#ifdef TF_CLIENT_DLL
#include "charinfo_armory_subpanel.h"
#endif

// Backpack view on trading page
#define TRADING_BACKPACK_SLOTS_PER_PAGE	20
#define TRADING_BACKPACK_ROWS				5
#define TRADING_BACKPACK_COLUMNS			(TRADING_BACKPACK_SLOTS_PER_PAGE / TRADING_BACKPACK_ROWS)

// Slots for my & their offerings
#define TRADING_SLOTS_ROWS					2
#define TRADING_SLOTS_COLUMNS				4
#define TRADING_SLOTS_OFFERING_COUNT		(TRADING_SLOTS_ROWS * TRADING_SLOTS_COLUMNS)
#define TRADING_SLOTS_COUNT					(TRADING_SLOTS_OFFERING_COUNT * 2)				// 1 set for me & 1 for them
//#define TRADING_SLOTS_COUNT					((TRADING_SLOTS_OFFERING_COUNT * 2) + 2)	// 1 set for me & 1 for them, +2 for the showcase slots

//-----------------------------------------------------------------------------
// An inventory screen that handles trading between two players
//-----------------------------------------------------------------------------
class CTradingPanel : public CBackpackPanel
{
	DECLARE_CLASS_SIMPLE( CTradingPanel, CBackpackPanel );
public:
	CTradingPanel( vgui::Panel *parent );
	~CTradingPanel( void );

	void		 UpdateTradeInfo( void );

	virtual const char *GetResFile( void ) { return "Resource/UI/econ/TradingPanel.res"; }
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void ApplySettings( KeyValues *inResourceData );
	virtual void PerformLayout( void );
	virtual void OnShowPanel( bool bVisible, bool bReturningFromArmory );
	virtual bool UsesRarityControls( void ) { return false; }
	virtual void OnCommand( const char *command );

	virtual int	 GetNumItemPanels( void ) { return TRADING_BACKPACK_SLOTS_PER_PAGE + TRADING_SLOTS_COUNT; };
	virtual int	 GetNumSlotsPerPage( void ) { return TRADING_BACKPACK_SLOTS_PER_PAGE; }
	virtual int	 GetNumColumns( void ) { return TRADING_BACKPACK_COLUMNS; }
	virtual int	 GetNumRows( void ) { return TRADING_BACKPACK_ROWS; }
	virtual int	 GetNumPages( void );

	virtual const char *GetGreyOutItemPanelReason( CItemModelPanel *pItemPanel );
	virtual void AssignItemToPanel( CItemModelPanel *pPanel, int iIndex );
	virtual int  GetBackpackPosForPanelIndex( int iPanelIndex );

	bool		 IsTradingSlot( int iSlot ) { return (iSlot >= TRADING_BACKPACK_SLOTS_PER_PAGE); }
	bool		 IsMyOffering( int iSlot ) { return IsTradingSlot(iSlot) && (iSlot < (TRADING_BACKPACK_SLOTS_PER_PAGE + TRADING_SLOTS_OFFERING_COUNT)); }
	bool		 IsTheirOffering( int iSlot ) { return (iSlot >= (TRADING_BACKPACK_SLOTS_PER_PAGE + TRADING_SLOTS_OFFERING_COUNT) && (iSlot < (TRADING_BACKPACK_SLOTS_PER_PAGE + (TRADING_SLOTS_OFFERING_COUNT*2)))); }

	// Disabled showcases for now
	bool		 IsMyShowCase( int iSlot ) { return false; } //iSlot == (TRADING_BACKPACK_SLOTS_PER_PAGE + TRADING_SLOTS_COUNT - 2); }
	bool		 IsTheirShowCase( int iSlot ) { return false; } // iSlot == (TRADING_BACKPACK_SLOTS_PER_PAGE + TRADING_SLOTS_COUNT - 1); }

	virtual void PositionItemPanel( CItemModelPanel *pPanel, int iIndex );

	virtual void StartDrag( int x, int y );
	virtual void StopDrag( bool bSucceeded );
	virtual bool CanDragTo( CItemModelPanel *pItemPanel, int iPanelIndex );
	virtual void HandleDragTo( CItemModelPanel *pItemPanel, int iPanelIndex );

	virtual void UpdateModelPanels( void );
	
	virtual bool AllowSelection( void );
	virtual bool AllowDragging( CItemModelPanel *panel );
	virtual void OnTick( void );
	virtual bool NeedsDerivedTickSignal( void ) { return IsVisible(); }

	MESSAGE_FUNC_PTR( OnItemPanelMouseDoublePressed, "ItemPanelMouseDoublePressed", panel );
	MESSAGE_FUNC( OnChatEntrySend, "ChatEntrySend" );
	MESSAGE_FUNC( OnChatEntryStopMessageMode, "ChatEntryStopMessageMode" );
	MESSAGE_FUNC( OnArmoryClosed, "ArmoryClosed" );
	MESSAGE_FUNC_PTR( OnAvatarMousePressed, "AvatarMousePressed", panel );
	MESSAGE_FUNC_PARAMS( OnTextChanged, "TextChanged", data );

	virtual ConVar	*GetExplanationConVar( void );

	void		ChatMsgReceived( const char *pszMsg );
	void		PartnerIsTyping();

private:
	void		 PrintDeltaToChat( const tTradeItemsVector &from, const tTradeItemsVector &to, tTradeItemsVector *vecChanged, const char *pszMsg, Color chatCol );

private:
	bool			m_bLocalPlayerIsPartyA;		// True if they're PartyA in the trading session, false if they're B

#ifdef TF_CLIENT_DLL
	CArmoryPanel	*m_pArmoryPanel;			// Our embedded armory panel
#endif

	// Ready handling
	vgui::ImagePanel	*m_pReadyImages[2];
	CExLabel			*m_pReadyLabels[2];
	CExButton			*m_pConfirmButton;
	CExButton			*m_pReadyButton;
	CExLabel			*m_pConfirmDisabledLabel;

	// Chat handling
	CBaseHudChatInputLine	*m_pChatInput;
	CHudChatHistory			*m_pChatHistory;
	Color					m_MyChatColor;
	Color					m_TheirChatColor;
	vgui::Label				*m_pPartnerIsTypingLabel;
	bool					m_bTyping;

	bool					m_bEventLogging;
	int						m_iTickCount;

	// other party's avatar
	vgui::Panel			*m_pTradingPartnerAvatarContainerPanel;
	CAvatarImagePanel	*m_pTradingPartnerAvatar;

	// Cache of the previous other player's items. We use this to show changes in chat.
	tTradeItemsVector	m_PartnerItemCache;

	CPanelAnimationVarAliasType( int, m_iItemTradingOffcenterX, "item_trading_offcenter_x", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iItemMyOfferingsYPos, "item_ypos_myofferings", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iItemTheirOfferingsYPos, "item_ypos_theirofferings", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iMyShowcaseOffcenterX, "item_offcenterx_myshowcase", "0", "proportional_xpos" );
	CPanelAnimationVarAliasType( int, m_iMyShowcaseY, "item_ypos_myshowcase", "0", "proportional_ypos" );
	CPanelAnimationVarAliasType( int, m_iTheirShowcaseOffcenterX, "item_offcenterx_theirshowcase", "0", "proportional_xpos" );
	CPanelAnimationVarAliasType( int, m_iTheirShowcaseY, "item_ypos_theirshowcase", "0", "proportional_ypos" );
};

CTradingPanel *OpenTradingPanel( void );
CTradingPanel *GetTradingPanel( void );

#endif // TRADING_PANEL_H
