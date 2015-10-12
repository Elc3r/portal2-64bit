//========= Copyright © 1996-2006, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//

#include "cbase.h"
#include "vgui/IInput.h"
#include <vgui/IVGUI.h>
#include <vgui/IScheme.h>
#include "item_model_panel.h"
#include "character_info_panel.h"
#include "iclientmode.h"
#include "baseviewport.h"
#include "item_base.h"
#include "c_tf_player.h"
#include "gamestringpool.h"
#include "vgui_controls/TextImage.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/Button.h"
#include "persistent_item_system.h"
#include "ienginevgui.h"
#include "VGuiMatSurface/IMatSystemSurface.h"
#include "renderparm.h"

DECLARE_BUILD_FACTORY( CItemModelPanel );
DECLARE_BUILD_FACTORY( CEmbeddedItemModelPanel );

int g_iNextCacheToUse = 0;

struct item_model_cache_t
{
	item_model_cache_t()
	{
		iItemGlobalIndex = 0u;
		iItemDefinitionIndex = 0u;
		iWidth = 0;
		iHeight = 0;
		pMaterial = NULL;
	}
	uint64		iItemGlobalIndex;
	uint32		iItemDefinitionIndex;
	int			iWidth;
	int			iHeight;
	IMaterial	*pMaterial;
};
item_model_cache_t g_ItemModelImageCache[ITEM_MODEL_IMAGE_CACHE_SIZE];

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CEmbeddedItemModelPanel::CEmbeddedItemModelPanel( vgui::Panel *pParent, const char *pName ) : BaseClass( pParent, pName )
{
	m_bUseItemRenderTarget = false;
	m_pOuterPanel = NULL;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CEmbeddedItemModelPanel::Paint( void )
{
	if ( !m_pOuterPanel )
		return;

	CScriptCreatedItem *pItem = m_pOuterPanel->GetItem();
	if ( !pItem )
		return;

	CMatRenderContextPtr pRenderContext( materials );

	int iWidth = GetWide();
	int iHeight = GetTall();

	// If it's in our image cache, just use the current render target
	for ( int i = 0; i < ITEM_MODEL_IMAGE_CACHE_SIZE; i++ )
	{
		bool bMatch = ( g_ItemModelImageCache[i].iItemGlobalIndex >= 0 && g_ItemModelImageCache[i].iItemGlobalIndex == pItem->GetGlobalIndex() ||
					    g_ItemModelImageCache[i].iItemGlobalIndex == -1 && g_ItemModelImageCache[i].iItemDefinitionIndex == pItem->GetItemIndex() );
		bMatch = bMatch ? (iWidth == g_ItemModelImageCache[i].iWidth && iHeight == g_ItemModelImageCache[i].iHeight) : false;
		if ( bMatch && g_ItemModelImageCache[i].pMaterial )
		{
			unsigned char pColor[4] = {255, 255, 255, 255};
			CMeshBuilder meshBuilder;
			pRenderContext->Bind( g_ItemModelImageCache[i].pMaterial );
			IMesh* pMesh = pRenderContext->GetDynamicMesh( true );

			meshBuilder.Begin( pMesh, MATERIAL_QUADS, 1 );

			int x = 0;
			int y = 0;
			float flTexW = ((float)iWidth / (float)g_ItemModelImageCache[i].pMaterial->GetMappingWidth());
			float flTexH = ((float)iHeight / (float)g_ItemModelImageCache[i].pMaterial->GetMappingHeight());

			ipanel()->GetAbsPos(GetVPanel(), x,y );

			meshBuilder.Position3f( x, y, 0.0f );
			meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
			meshBuilder.Color4ubv( pColor );
			meshBuilder.AdvanceVertex();

			meshBuilder.Position3f( x + iWidth, y, 0.0f );
			meshBuilder.TexCoord2f( 0, flTexW, 0.0f );
			meshBuilder.Color4ubv( pColor );
			meshBuilder.AdvanceVertex();

			meshBuilder.Position3f( x + iWidth, y + iHeight, 0.0f );
			meshBuilder.TexCoord2f( 0, flTexW, flTexH );
			meshBuilder.Color4ubv( pColor );
			meshBuilder.AdvanceVertex();

			meshBuilder.Position3f( x, y + iHeight, 0.0f );
			meshBuilder.TexCoord2f( 0, 0.0f, flTexH );
			meshBuilder.Color4ubv( pColor );
			meshBuilder.AdvanceVertex();

			meshBuilder.End();
			pMesh->Draw();
			return;
		}
	}

	// Turn off depth-write to dest alpha so that we get white there instead.  The code that uses
	// the render target needs a mask of where stuff was rendered.
	pRenderContext->SetIntRenderingParameter( INT_RENDERPARM_WRITE_DEPTH_TO_DESTALPHA, false );

	if ( m_bUseItemRenderTarget )
	{
		g_iNextCacheToUse = (g_iNextCacheToUse < (ITEM_MODEL_IMAGE_CACHE_SIZE-1)) ? g_iNextCacheToUse+1 : 0;
		g_pMatSystemSurface->Set3DPaintTempRenderTarget( VarArgs("_rt_ItemModelPanel%d",g_iNextCacheToUse) );

		g_ItemModelImageCache[g_iNextCacheToUse].iItemGlobalIndex = pItem ? pItem->GetGlobalIndex() : 0;
		g_ItemModelImageCache[g_iNextCacheToUse].iItemDefinitionIndex = pItem ? pItem->GetItemIndex() : 0;
		g_ItemModelImageCache[g_iNextCacheToUse].iWidth = iWidth;
		g_ItemModelImageCache[g_iNextCacheToUse].iHeight = iHeight;

		if ( !g_ItemModelImageCache[g_iNextCacheToUse].pMaterial && g_pMaterialSystem )
		{
			KeyValues *pVMTKeyValues = new KeyValues( "UnlitGeneric" );
			pVMTKeyValues->SetString( "$basetexture", VarArgs("_rt_ItemModelPanel%d",g_iNextCacheToUse) );
			pVMTKeyValues->SetInt( "$translucent", 1 );
			pVMTKeyValues->SetInt( "$ignorez", 1 );
			g_ItemModelImageCache[g_iNextCacheToUse].pMaterial = g_pMaterialSystem->FindProceduralMaterial( VarArgs("_rt_ItemModelPanel%d",g_iNextCacheToUse), TEXTURE_GROUP_OTHER, pVMTKeyValues );
		}
	}

	BaseClass::Paint();

	if ( m_bUseItemRenderTarget )
	{
		g_pMatSystemSurface->Reset3DPaintTempRenderTarget();
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CItemModelPanel::CItemModelPanel( vgui::Panel *parent, const char *name ) : vgui::EditablePanel( parent, name )
{
	m_pModelPanel = NULL;
	m_pItemNameLabel = NULL;
	m_pItemAttribLabel = NULL;
	m_ItemData = NULL;

	m_pFontNameSmall = vgui::INVALID_FONT;
	m_pFontNameLarge = vgui::INVALID_FONT;
	m_pFontAttribSmall = vgui::INVALID_FONT;
	m_pFontAttribLarge = vgui::INVALID_FONT;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemModelPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "Resource/UI/ItemModelPanel.res" );
	m_pModelPanel = dynamic_cast<CEmbeddedItemModelPanel*>( FindChildByName("itemmodelpanel") );
	m_pItemNameLabel = dynamic_cast<vgui::Label*>( FindChildByName("namelabel") );
	m_pItemAttribLabel = dynamic_cast<vgui::Label*>( FindChildByName("attriblabel") );

	m_pFontNameSmall = pScheme->GetFont( "ItemFontNameSmall", true );
	m_pFontNameLarge = pScheme->GetFont( "ItemFontNameLarge", true );
	m_pFontAttribSmall = pScheme->GetFont( "ItemFontAttribSmall", true );
	m_pFontAttribLarge = pScheme->GetFont( "ItemFontAttribLarge", true );

	SetBorder( pScheme->GetBorder("TFFatLineBorder") );
	SetPaintBackgroundEnabled( false );

	if ( m_pModelPanel )
	{
		m_pModelPanel->SetOuterPanel( this );
	}

	UpdatePanels();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemModelPanel::PerformLayout( void ) 
{
	int w,h;
	GetSize( w, h );

	int iTextW = m_iTextWide ? m_iTextWide : w;
	int iModelW = m_iModelWide ? m_iModelWide : w;
	int iModelT = m_iModelTall ? m_iModelTall : ( h * 0.75); // By default, leave the bottom quarter for our name & attributes

	if ( m_pModelPanel )
	{
		m_pModelPanel->SetBounds( m_iModelXPos, m_iModelYPos, iModelW, iModelT );
	}

	ResizeLabels();

	if ( m_pItemNameLabel && m_pItemAttribLabel )
	{
		// Force the labels to layout now, and get their height.
		m_pItemNameLabel->InvalidateLayout( true );
		m_pItemAttribLabel->InvalidateLayout( true );
		m_pItemNameLabel->SizeToContents();
		m_pItemAttribLabel->SizeToContents();

		// "" strings still size themselves as one font-heighth tall, but 0 wide. If there's no
		// text in the attribute, we want 0 tall as well, so we don't get blank lines.
		int iAttribTall = m_pItemAttribLabel->GetWide() ? m_pItemAttribLabel->GetTall() : 0;
		int iNameTall = m_pItemNameLabel->GetTall();

		if ( m_iTextYPos )
		{
			m_pItemNameLabel->SetSize( iTextW, iNameTall );
			m_pItemAttribLabel->SetSize( iTextW, iAttribTall );
		}
		else if ( m_bTextCenter )
		{
			m_pItemNameLabel->SetSize( iTextW, iNameTall );
			m_pItemAttribLabel->SetSize( iTextW, iAttribTall );
		}
		else
		{
			m_pItemNameLabel->SetSize( iTextW, iNameTall );
			m_pItemAttribLabel->SetSize( iTextW, iAttribTall );
		}

		m_pItemNameLabel->InvalidateLayout( true );

		// Force attrib layout to update now in its new size.
		m_pItemAttribLabel->InvalidateLayout( true );
		m_pItemAttribLabel->SizeToContents();
		iAttribTall = m_pItemAttribLabel->GetWide() ? m_pItemAttribLabel->GetTall() : 0;
		// HACK: Now we resize it again. Sets our height properly. Ridiculous. 
		m_pItemAttribLabel->SetSize( iTextW, iAttribTall );

		// Ignore attributes if we're only showing the name
		if ( m_bNameOnly )
		{
			iAttribTall = 0;
		}

		// Position the name label now we know where our attrib label is
		// If we've got a Y pos, use it. Otherwise, stack up from the bottom of the panel.
		if ( m_iTextYPos )
		{
			m_pItemNameLabel->SetPos( m_iTextXPos, m_iTextYPos );
			m_pItemAttribLabel->SetPos( m_iTextXPos, m_iTextYPos + iNameTall );
		}
		else if ( m_bTextCenter )
		{
			int iYTop = (GetTall() - (iNameTall + iAttribTall)) * 0.5;
			m_pItemNameLabel->SetPos( m_iTextXPos, iYTop );
			m_pItemAttribLabel->SetPos( m_iTextXPos, iYTop + iNameTall );
		}
		else
		{
			int iOffsetY = YRES(8);
			m_pItemNameLabel->SetPos( m_iTextXPos, h - iAttribTall - iNameTall - iOffsetY );
			m_pItemAttribLabel->SetPos( m_iTextXPos, h - iAttribTall - iOffsetY );
		}
	}

	BaseClass::PerformLayout();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemModelPanel::OnSizeChanged( int newWide, int newTall )
{
	BaseClass::OnSizeChanged( newWide, newTall );
	InvalidateLayout( true );
	if ( m_pItemNameLabel )
	{
		m_pItemNameLabel->GetTextImage()->RecalculateNewLinePositions();
	}
	if ( m_pItemAttribLabel )
	{
		m_pItemAttribLabel->GetTextImage()->RecalculateNewLinePositions();
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemModelPanel::ResizeLabels( void )
{
	if ( !m_pItemNameLabel || !m_pItemAttribLabel )
		return;

	int w,h;
	GetSize( w, h );
	int iTextW = m_iTextWide ? m_iTextWide : w;

	m_pItemNameLabel->SetCenterWrap( false );
	m_pItemNameLabel->SizeToContents();
	m_pItemAttribLabel->SizeToContents();

	// If these fonts won't fit, use the smaller ones
	if ( m_pItemNameLabel->GetWide() > iTextW || (!m_bNameOnly && m_pItemAttribLabel->GetWide() > iTextW) )
	{
		m_pItemNameLabel->SetFont( m_pFontNameSmall );
		m_pItemAttribLabel->SetFont( m_pFontAttribSmall );

		m_pItemNameLabel->InvalidateLayout( true );
		m_pItemNameLabel->SizeToContents();
	}

	// If it still doesn't fit, turn on wrap and pray
	if ( m_pItemNameLabel->GetWide() > iTextW )
	{
		m_pItemNameLabel->SetCenterWrap( true );
	}

	// Now restore the sizes
	m_pItemNameLabel->SetSize( iTextW, m_pItemNameLabel->GetTall() );
	m_pItemAttribLabel->SetSize( iTextW, m_pItemAttribLabel->GetTall() );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemModelPanel::SetItem( CScriptCreatedItem *pItem )
{
	m_ItemData = pItem;
	UpdatePanels();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemModelPanel::UpdatePanels( void )
{
	if ( !m_ItemData || m_ItemData->GetItemIndex() == INVALID_ITEM_INDEX )
	{
		m_pItemNameLabel->SetVisible( false );
		m_pItemAttribLabel->SetVisible( false );
		m_pModelPanel->SetMDL( MDLHANDLE_INVALID );
		return;
	}

	if ( m_ItemData->GetInventoryModel() )
	{
		MDLHandle_t hMDL = mdlcache->FindMDL( m_ItemData->GetInventoryModel() );
		m_pModelPanel->SetMDL( hMDL );
	}
	else
	{
		m_pModelPanel->SetMDL( MDLHANDLE_INVALID );
	}
	SetDialogVariable( "itemname", m_ItemData->GetItemName() );
	SetDialogVariable( "attriblist", m_ItemData->GetAttributeDescription() );

	m_pItemNameLabel->SetVisible( true );
	m_pItemAttribLabel->SetVisible( !m_bNameOnly );

	InvalidateLayout();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CItemModelPanel::HasItem( void )
{
	return ( m_ItemData && m_ItemData->IsValid() );
}
