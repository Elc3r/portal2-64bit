
#include "cbase.h"

#include "econ_item_tools.h"

//---------------------------------------------------------------------------------------
// Purpose:
//---------------------------------------------------------------------------------------
const char *IEconTool::GetUseCommandLocalizationToken( const IEconItemInterface *pItem ) const
{
	Assert( pItem );
	Assert( pItem->GetItemDefinition() );
	Assert( pItem->GetItemDefinition()->GetEconTool() == this );

	// If we have a custom schema-specified use string, use that.
	if ( GetUseString() )
		return GetUseString();

	// We're a tool of some kind so return a default string.
	return "#ApplyOnItem";
}

//---------------------------------------------------------------------------------------
// Purpose:
//---------------------------------------------------------------------------------------
bool IsLocalPlayerWrappedGift( const IEconItemInterface *pItem )
{
	Assert( pItem );
	Assert( pItem->GetItemDefinition() );
	Assert( pItem->GetItemDefinition()->GetTypedEconTool<CEconTool_WrappedGift>() );

	static CSchemaAttributeDefHandle pAttr_GifterAccountID( "gifter account id" );

	uint32 unGifterAccountID;
	if ( !pItem->FindAttribute( pAttr_GifterAccountID, &unGifterAccountID ) )
		return false;

	const uint32 unLocalAccountID = steamapicontext->SteamUser()->GetSteamID().GetAccountID();

	return unGifterAccountID == unLocalAccountID;
}

//---------------------------------------------------------------------------------------
// Purpose:
//---------------------------------------------------------------------------------------
bool CEconTool_WrappedGift::ShouldShowContainedItemPanel( const IEconItemInterface *pItem ) const
{
	Assert( pItem );
	Assert( pItem->GetItemDefinition() );
	Assert( pItem->GetItemDefinition()->GetEconTool() == this );

	return IsLocalPlayerWrappedGift( pItem );
}

//---------------------------------------------------------------------------------------
// Purpose:
//---------------------------------------------------------------------------------------
const char *CEconTool_WrappedGift::GetUseCommandLocalizationToken( const IEconItemInterface *pItem ) const
{
	Assert( pItem );
	Assert( pItem->GetItemDefinition() );
	Assert( pItem->GetItemDefinition()->GetEconTool() == this );

	return IsLocalPlayerWrappedGift( pItem )
		 ? "#DeliverGift"
		 : "#UnwrapGift";
}

//---------------------------------------------------------------------------------------
// Purpose:
//---------------------------------------------------------------------------------------
const char *CEconTool_WeddingRing::GetUseCommandLocalizationToken( const IEconItemInterface *pItem ) const
{
	Assert( pItem );
	Assert( pItem->GetItemDefinition() );
	Assert( pItem->GetItemDefinition()->GetEconTool() == this );

	// If the wedding ring has been gifted to us, we can use it to accept/reject the proposal.
	// If it hasn't been gifted we can't use it at all.
	static CSchemaAttributeDefHandle pAttrDef_GifterAccountID( "gifter account id" );

	if ( !pItem->FindAttribute( pAttrDef_GifterAccountID ) )
		return NULL;

	return "#ToolAction_WeddingRing_AcceptReject";
}

//---------------------------------------------------------------------------------------
// Purpose:
//---------------------------------------------------------------------------------------
const char *CEconTool_Collection::GetUseCommandLocalizationToken( const IEconItemInterface *pItem ) const
{
	return CEconSharedToolSupport::CollectionCompleted( pItem )
		 ? "#RedeemCollection"
		 : "#AddToCollection";
}

#ifndef TF_CLIENT_DLL
//---------------------------------------------------------------------------------------
// Purpose:
//---------------------------------------------------------------------------------------
void CEconTool_Noisemaker::OnClientUseConsumable( CEconItemView *pItem, vgui::Panel *pParent ) const
{
	Assert( !"CEconTool_Noisemaker::OnClientUseConsumable() is unimplemented!" );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CEconTool_WrappedGift::OnClientUseConsumable( CEconItemView *pItem, vgui::Panel *pParent ) const
{
	Assert( !"CEconTool_WrappedGift::OnClientUseConsumable() is unimplemented!" );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CEconTool_WeddingRing::OnClientUseConsumable( CEconItemView *pItem, vgui::Panel *pParent ) const
{
	Assert( !"CEconTool_WeddingRing::OnClientUseConsumable() is unimplemented!" );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CEconTool_BackpackExpander::OnClientUseConsumable( CEconItemView *pItem, vgui::Panel *pParent ) const
{
	Assert( !"CEconTool_BackpackExpander::OnClientUseConsumable() is unimplemented!" );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CEconTool_ClaimCode::OnClientUseConsumable( CEconItemView *pItem, vgui::Panel *pParent ) const
{
	Assert( !"CEconTool_ClaimCode::OnClientUseConsumable() is unimplemented!" );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CEconTool_Collection::OnClientUseConsumable( CEconItemView *pItem, vgui::Panel *pParent ) const
{
	Assert( !"CEconTool_Collection::OnClientUseConsumable() is unimplemented!" );
}
//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CEconTool_PaintCan::OnClientUseConsumable( CEconItemView *pItem, vgui::Panel *pParent ) const
{
	Assert( !"CEconTool_PaintCan::OnClientUseConsumable() is unimplemented!" );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CEconTool_Gift::OnClientUseConsumable( CEconItemView *pItem, vgui::Panel *pParent ) const
{
	Assert( !"CEconTool_Gift::OnClientUseConsumable() is unimplemented!" );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CEconTool_DuelingMinigame::OnClientUseConsumable( CEconItemView *pItem, vgui::Panel *pParent ) const
{
	Assert( !"CEconTool_DuelingMinigame::OnClientUseConsumable() is unimplemented!" );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CEconTool_Default::OnClientUseConsumable( CEconItemView *pItem, vgui::Panel *pParent ) const
{
	Assert( !"CEconTool_Default::OnClientUseConsumable() is unimplemented!" );
}

#endif // !defined( TF_CLIENT_DLL )