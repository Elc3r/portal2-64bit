#include "cbase.h"
#include "EquippedPanel.h"
#include "asw_shareddefs.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>
#include "asw_equipment_list.h"
#include "asw_ammodef.h"
#include "asw_weapon_parse.h"
#include "c_asw_weapon.h"
#include "asw_persistent_items.h"
#include "InventoryItemPanel.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "asw_input.h"
#include "asw_persistent_marines.h"
#include "asw_marine_profile.h"
#include <vgui_controls/AnimationController.h>
#include <vgui_controls/ProgressBar.h>
#include "asw_hud_objective.h"
#include "asw_hud_minimap.h" // asw

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_item_hotbar_hud;
extern ConVar asw_active_reload_enabled;

#define ASW_EQUIPPED_CRIT_AREA	YRES(60)

EquippedPanel::EquippedPanel(vgui::Panel *parent, const char *name) : BaseClass( parent, name )
{
	m_bInventoryOpen = false;
	m_bLayoutInitialized = false;
	m_bLowAmmo = false;

	m_nNumStoredCrits = 0;
	m_bSupressCritFX = false;

	m_flLastReloadProgress = 0;
	m_flLastNextAttack = 0;
	m_flLastActiveReloadStart = 0;
	m_flLastActiveReloadEnd = 0;

	m_hSelectedWeapon = NULL;

	m_pBackgroundLabel = new vgui::Label( this, "BackgroundLabel", "" );

	m_pAmmoImage1Panel = new vgui::ImagePanel( this, "AmmoImage1Panel" );
	m_pAmmoImage1Panel->SetShouldScaleImage( true );
	m_pAmmoImage2Panel = new vgui::ImagePanel( this, "AmmoImage2Panel" );
	m_pAmmoImage2Panel->SetShouldScaleImage( true );

	m_pAmmoCount1Label = new vgui::Label( this, "AmmoCount1Label", "" );
	m_pAmmoCount2Label = new vgui::Label( this, "AmmoCount2Label", "" );

	//m_pAmmoProgressBar = new vgui::ProgressBar(this, "AmmoProgressBar");
	//m_pAmmoProgressBar->SetProgress(0.0f);

	for ( int i=0; i<ASW_MAX_STORED_CRITS; i++ )
	{
		m_pStoredCrits[i] = new vgui::ImagePanel( this, "StoredCrits" );
		m_pStoredCrits[i]->SetShouldScaleImage( true );
		m_pStoredCrits[i]->SetImage("hud/attributes/attrib_icon_crit");
		m_pStoredCrits[i]->SetMouseInputEnabled( false );
	}
}

void EquippedPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	//m_pBackgroundLabel
	m_pBackgroundLabel->SetBgColor( Color(0, 0, 0, 180) );
	m_pBackgroundLabel->SetPaintBackgroundEnabled(true);
	m_pBackgroundLabel->SetPaintBackgroundType(2);

	m_pAmmoCount1Label->SetFont( pScheme->GetFont("ASW_AmmoHudFont_Big", IsProportional()) );//VerdanaSmall
	m_pAmmoCount1Label->SetContentAlignment( vgui::Label::a_northeast );
	m_pAmmoCount1Label->SetFgColor(Color(228, 222, 202,255));

	m_pAmmoCount2Label->SetFont( pScheme->GetFont("ASW_AmmoHudFont_ClipCount", IsProportional()) );//VerdanaSmall
	m_pAmmoCount2Label->SetContentAlignment( vgui::Label::a_northeast );
	m_pAmmoCount2Label->SetFgColor(Color(228, 222, 202, 255));

	m_pAmmoImage1Panel->SetDrawColor( Color( 67, 115, 152, 255 ) );
	m_pAmmoImage2Panel->SetDrawColor( Color( 67, 115, 152, 255 ) );	

	for ( int i=0; i<ASW_MAX_STORED_CRITS; i++ )
	{
		m_pStoredCrits[i]->SetVisible( false );
	}

	SetPaintBackgroundEnabled(false);
	//SetPaintBackgroundType(2);
}

void EquippedPanel::PerformLayout()
{
	LayoutItemPanels();

	int w, h;
	GetSize( w, h );

	//
	int iMapH = 175;
	int iMapW = iMapH;
	int iBarWidth = YRES(ASW_HEALTHBAR_WIDTH);

	CASWHudMinimap* pMap = GET_HUDELEMENT( CASWHudObjective )->GetMinimap();
	if ( pMap )
		pMap->GetSize( iMapW, iMapH );

	int dotwidth = w / (ASW_MAX_STORED_CRITS + ASW_MAX_STORED_CRITS);
	for ( int i=0; i<ASW_MAX_STORED_CRITS; i++ )
	{
		m_pStoredCrits[i]->SetBounds( YRES(1) + (dotwidth * i), ASW_EQUIPPED_CRIT_AREA - dotwidth - YRES(2), dotwidth, dotwidth );
	}

	SetPos( ScreenWidth()/2 + iMapH/2 + iBarWidth, ScreenHeight()-h-YRES(12));
}

void EquippedPanel::Paint()
{
	BaseClass::Paint();

	/*
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if ( !pMarine )
		return;

	C_ASW_Weapon *pWeapon = pMarine->GetActiveASWWeapon();
	if ( !pWeapon )
		return;

	bool bFailure = pWeapon->m_bActiveReloadFailure;
	bool bSuccess = pWeapon->m_bActiveReloadSuccess;

	if ( pWeapon->IsReloading() && asw_active_reload_enabled.GetBool() )
	{
		float flBGAlpha = 200.0f;
		Color colorBG =		Color( 32, 32, 32, flBGAlpha );
		Color colorWindow =	Color( 170, 170, 170, 255 );
		Color colorBar =	Color( 255, 255, 255, 255 );
		float flAlphaFade = 1.0f;

		int iYPos = YRES(26);
		int w = GetWide();
		int t = iYPos + YRES(14);
		int iGap = YRES(1);
		//int iGap2 = YRES(1);

		float fStart = pWeapon->m_fReloadStart;
		if ( !bFailure && !bSuccess )
		{
			m_flLastNextAttack = pWeapon->m_flNextPrimaryAttack;
		}

		float fTotalTime = m_flLastNextAttack - fStart;
		if (fTotalTime <= 0)
			fTotalTime = 0.1f;

		if ( !bFailure && !bSuccess )
		{
			m_flLastReloadProgress = pWeapon->m_fReloadProgress;
			m_flLastActiveReloadStart = (pWeapon->m_fFastReloadStart - fStart) / fTotalTime;
			m_flLastActiveReloadEnd = (pWeapon->m_fFastReloadEnd - fStart) / fTotalTime;
		}
		//Msg( "C: %f - %f - %f Reload Progress = %f\n", gpGlobals->curtime, fFastStart, fFastEnd, flProgress );

		if ( bFailure )
		{
			flBGAlpha = 220.0f;
			if ( pWeapon->m_fReloadProgress > 0.75f )
				flAlphaFade = (1.0f - pWeapon->m_fReloadProgress) / 0.25f;

			colorBG = Color( 128, 32, 16, flBGAlpha * flAlphaFade );
			colorWindow = Color( 200, 128, 128, 250 * flAlphaFade );
			colorBar =	Color( 255, 255, 255, 255 * flAlphaFade  );
		}
		else if ( bSuccess )
		{
			flAlphaFade = 1.0f - pWeapon->m_fReloadProgress;
			colorBG = Color( 170, 170, 170, flBGAlpha * flAlphaFade );
			colorWindow = Color( 190, 220, 190, 255 * flAlphaFade );
			colorBar =	Color( 255, 255, 255, 255 * flAlphaFade  );
		}

		// draw the BG first
		vgui::surface()->DrawSetColor(colorBG);
		vgui::surface()->DrawSetTexture(m_nActiveReloadBarBG);
		vgui::Vertex_t bgpoints[4] = 
		{ 
			vgui::Vertex_t( Vector2D(0,	iYPos),				Vector2D(0, 0) ), 
			vgui::Vertex_t( Vector2D(w,	iYPos),				Vector2D(1, 0) ),
			vgui::Vertex_t( Vector2D(w,	t),					Vector2D(1, 1) ), 
			vgui::Vertex_t( Vector2D(0,	t),					Vector2D(0, 1) )
		}; 
		vgui::surface()->DrawTexturedPolygon( 4, bgpoints );

		// then the charging bar
		vgui::surface()->DrawSetColor(colorWindow);
		vgui::surface()->DrawSetTexture(m_nActiveReloadBarBG);
		vgui::Vertex_t chargepoints[4] = 
		{ 
			vgui::Vertex_t( Vector2D(w*m_flLastActiveReloadStart,		iYPos+iGap),		Vector2D(m_flLastActiveReloadStart, 0) ), 
			vgui::Vertex_t( Vector2D(w*m_flLastActiveReloadEnd,			iYPos+iGap),		Vector2D(m_flLastActiveReloadEnd, 0) ), 
			vgui::Vertex_t( Vector2D(w*m_flLastActiveReloadEnd,			t-iGap),			Vector2D(m_flLastActiveReloadEnd, 1) ), 
			vgui::Vertex_t( Vector2D(w*m_flLastActiveReloadStart,		t-iGap),			Vector2D(m_flLastActiveReloadStart, 1) )
		}; 
		vgui::surface()->DrawTexturedPolygon( 4, chargepoints );

		// now the delay bar
		vgui::surface()->DrawSetColor(colorBar);
		vgui::surface()->DrawSetTexture(m_nActiveReloadBarBG);
		vgui::Vertex_t delaypoints[4] = 
		{ 
			vgui::Vertex_t( Vector2D(w*(MAX(m_flLastReloadProgress-0.02f,0)),		iYPos),			Vector2D( MAX(m_flLastReloadProgress-0.02f,0), 0 ) ), 
			vgui::Vertex_t( Vector2D(w*m_flLastReloadProgress,						iYPos),			Vector2D( m_flLastReloadProgress, 0) ), 
			vgui::Vertex_t( Vector2D(w*m_flLastReloadProgress,						t),				Vector2D( m_flLastReloadProgress, 0) ), 
			vgui::Vertex_t( Vector2D(w*(MAX(m_flLastReloadProgress-0.02f,0)),		t),				Vector2D( MAX(m_flLastReloadProgress-0.02f,0), 0 ) )
		}; 
		vgui::surface()->DrawTexturedPolygon( 4, delaypoints );
	}
*/
}

void EquippedPanel::UpdateInventoryAnimations( void )
{
	if ( !m_bLayoutInitialized )
	{
		LayoutItemPanels();
		m_bLayoutInitialized = true;
	}

	if ( !m_bLayoutInitialized || ( m_bInventoryOpen && !ASWInput()->InventoryModeActive() ) )
	{
		m_bInventoryOpen = false;
		LayoutItemPanels();
		m_bLayoutInitialized = true;
	}
	else if ( !m_bInventoryOpen && ASWInput()->InventoryModeActive() )
	{
		m_bInventoryOpen = true;
		LayoutItemPanels();
		m_bLayoutInitialized = true;
	}
}

void EquippedPanel::OnThink()
{
	BaseClass::OnThink();

	UpdateAmmoDisplay();
}

void EquippedPanel::UpdateItems()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if ( !pMarine )
		return;

	// pull out equipped items
	for ( int i = 0; i < GetInventoryEquipSlots(); i++ )
	{
		if ( i >= m_ItemPanels.Count() )
		{
			InventoryItemPanel *pItemPanel = new InventoryItemPanel( this, "ItemPanel" );
			pItemPanel->m_bDragable = false;
			m_ItemPanels.AddToTail( pItemPanel );
			InvalidateLayout();
		}

		m_ItemPanels[i]->SetItemEntity( pMarine->GetWeapon( i + GetStartInventorySlot() ) );
		m_ItemPanels[i]->SetIsInEquipPanel();
	}

	if ( m_hSelectedWeapon && m_hSelectedWeapon == pMarine->GetActiveASWWeapon() )
	{
		UpdateCritDisplay();
	}

	if ( m_hSelectedWeapon == NULL )
		m_hSelectedWeapon = pMarine->GetActiveASWWeapon();
}

bool EquippedPanel::FinishedDraggingWorldItem( C_BaseEntity *pEntity )
{
	for ( int i = 0; i < m_ItemPanels.Count() ; i++ )
	{
		if ( m_ItemPanels[i]->IsCursorOver() )
		{
			// TODO: Pick up the world item and put it into this particular slot
			C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( pEntity );
			if ( !pWeapon || !pWeapon->GetAttributeContainer() )
				continue;

			engine->ClientCmd( VarArgs( "cl_pickup %d %d", pEntity->entindex(), i + GetStartInventorySlot() ) );
			//m_TempInventory[i] = pWeapon->GetAttributeContainer()->GetItem();

			if ( pWeapon->GetWeaponInfo() && pWeapon->GetWeaponInfo()->m_szPickupSound && pWeapon->GetWeaponInfo()->m_szPickupSound[0] )
			{
				CLocalPlayerFilter filter;
				C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, pWeapon->GetWeaponInfo()->m_szPickupSound );
			}

			LayoutItemPanels();
			return true;
		}
	}
	return false;
}

bool EquippedPanel::FinishedDraggingInventoryItem( InventoryItemPanel *pItemPanel )
{
	LayoutItemPanels();
	return BaseClass::FinishedDraggingInventoryItem( pItemPanel );
	/*
	// TODO: Check from dragging an item from the BeltPanel (check parent of the panel first)

	// find our old slot
	int iTempInventorySlot = -1;
	for ( int i = 0; i < m_ItemPanels.Count() ; i++ )
	{
		if ( pItemPanel == m_ItemPanels[i] )
		{
			iTempInventorySlot = i;
			break;
		}
	}

	for ( int i = 0; i < m_ItemPanels.Count() ; i++ )
	{
		if ( m_ItemPanels[i]->IsCursorOver() && pItemPanel != m_ItemPanels[i] )
		{
			// 
			CScriptCreatedItem *pTemp = m_TempInventory[i];
			m_TempInventory[i] = pItemPanel->m_pItem;
			if ( iTempInventorySlot != -1 )
			{
				m_TempInventory[iTempInventorySlot] = pTemp;
			}

			if ( !m_TempInventory[i] )
				continue;

			asw_item_scriptfile_data *pStaticData = m_TempInventory[i]->GetStaticData();
			if ( !pStaticData )
				continue;

			CASW_WeaponInfo* pWI = ASWEquipmentList()->GetWeaponDataFor( pStaticData->m_pszItemClassname );
			if ( !pWI )
				continue;

			if ( pWI->m_szPickupSound && pWI->m_szPickupSound[0] )
			{
				CLocalPlayerFilter filter;
				C_BaseEntity::EmitSound( filter, -1 , pWI->m_szPickupSound );
			}
			return true;
		}
	}
	return false;*/
}

bool EquippedPanel::DraggedItemToWorld( InventoryItemPanel *pItemPanel )
{
	int index = m_ItemPanels.Find( pItemPanel );
	if ( index == m_ItemPanels.InvalidIndex() )
		return false;

	engine->ClientCmd( VarArgs( "cl_drop %d", index ) );

	LayoutItemPanels();

	return true;
}

void EquippedPanel::GetWeaponHudPos( int iWep, int &x, int &y )
{
	int iPosX = 0, iPosY = 0;
	if ( iWep < m_ItemPanels.Count() && m_ItemPanels[iWep] )
		m_ItemPanels[iWep]->GetPos( iPosX, iPosY );

	x = iPosX;
	y = iPosY;
}

void EquippedPanel::LayoutItemPanels()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if ( !pMarine )
		return;

	int iCritArea = ASW_EQUIPPED_CRIT_AREA;

	bool bSwappedWeapons = false;
	if ( m_hSelectedWeapon.Get() != pMarine->GetActiveASWWeapon() )
	{
		bSwappedWeapons = true;
		m_hSelectedWeapon = pMarine->GetActiveASWWeapon();
		m_nNumStoredCrits = 0;
		m_bSupressCritFX = true;
		UpdateCritDisplay();
	}

	// lay out the item panels
	int iPosX = 0;
	int iAmmoWidth = YRES( 52 );
	for ( int i = 0; i < m_ItemPanels.Count() ; i++ )
	{
		m_ItemPanels[i]->InvalidateLayout( true );

		bool bThisWepSelected = m_ItemPanels[i]->IsActiveWeapon();

		if ( bThisWepSelected )
			iPosX = m_iBorder + iAmmoWidth;
		else	
		{
			if ( !m_bInventoryOpen )
				iPosX = m_iBorder + iAmmoWidth + YRES(66) + m_iPadding;
			else
				iPosX = iAmmoWidth + YRES(63);
		}

		float t_selected = YRES(2);
		if ( !m_bInventoryOpen )
		{
			if ( bThisWepSelected )
				t_selected -= m_iBorder;
			else
				t_selected += m_iBorder - YRES(2);
		}

		if ( bSwappedWeapons )
		{
			vgui::GetAnimationController()->RunAnimationCommand( m_ItemPanels[i], "xpos", iPosX,					0,	0.1f,	vgui::AnimationController::INTERPOLATOR_DEACCEL );
			vgui::GetAnimationController()->RunAnimationCommand( m_ItemPanels[i], "ypos", m_iBorder + t_selected + iCritArea,	0,	0.1f,	vgui::AnimationController::INTERPOLATOR_DEACCEL );
		}
		else
		{
			m_ItemPanels[i]->SetPos( iPosX, m_iBorder + t_selected + iCritArea );
		}
	}

	m_pBackgroundLabel->SetPos( 0, iCritArea );
	m_pBackgroundLabel->SetSize( YRES(170), m_iBorder * 2 + YRES(26) );
	// fit around all the item panels with a border
	SetSize( YRES(170), m_iBorder * 2 + YRES(26) + iCritArea );
}

void EquippedPanel::DisplayUseHighlight( int slot )
{
	m_ItemPanels[slot]->DisplaySelectOverlay();
}

void EquippedPanel::UpdateCritDisplay()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if ( !pMarine )
		return;

	C_ASW_Weapon *pWeapon = pMarine->GetActiveASWWeapon();
	if ( !pWeapon )
		return;

	int iNumCrits = 0;
	for ( int i=0; i<ASW_MAX_STORED_CRITS; i++ )
	{
		int iCritType = pWeapon->GetStoredCrit(i);
		if ( iCritType > 0 )
		{
			m_pStoredCrits[i]->SetDrawColor( ASWGameRules()->GetCritIconColoring( pWeapon->GetStoredCrit(i) ) );
			m_pStoredCrits[i]->SetVisible( true );
			iNumCrits++;
		}
		else
		{
			m_pStoredCrits[i]->SetVisible( false );
			int w, h;
			GetSize( w, h );
			int dotwidth = w / (ASW_MAX_STORED_CRITS + ASW_MAX_STORED_CRITS);
			m_pStoredCrits[i]->SetBounds( YRES(1) + (dotwidth * i), ASW_EQUIPPED_CRIT_AREA - dotwidth - YRES(2), dotwidth, dotwidth );
		}
	}

	if ( m_nNumStoredCrits != iNumCrits )
	{
		if ( !m_bSupressCritFX )
		{
			if ( m_nNumStoredCrits > iNumCrits )
			{
				DisplayCritIconFlash();
			}
			else
			{
				CLocalPlayerFilter filter;
				C_BaseEntity::EmitSound( filter, -1, "ASW_Weapon_Crit.Aquire" );

				int x, y;
				m_pStoredCrits[iNumCrits-1]->GetPos( x, y );
				m_pStoredCrits[iNumCrits-1]->SetPos( x, y-YRES(60) );
				m_pStoredCrits[iNumCrits-1]->SetAlpha( 1 );

				vgui::GetAnimationController()->RunAnimationCommand( m_pStoredCrits[iNumCrits-1], "alpha", 255, 0,	0.1, vgui::AnimationController::INTERPOLATOR_LINEAR );
				vgui::GetAnimationController()->RunAnimationCommand( m_pStoredCrits[iNumCrits-1], "xpos", x,	0,	0.25f,	vgui::AnimationController::INTERPOLATOR_DEACCEL );
				vgui::GetAnimationController()->RunAnimationCommand( m_pStoredCrits[iNumCrits-1], "ypos", y,	0,	0.25f,	vgui::AnimationController::INTERPOLATOR_DEACCEL );
			}
		}
		else
		{
			m_bSupressCritFX = false;
		}
	}

	m_nNumStoredCrits = iNumCrits;
}

void EquippedPanel::UpdateAmmoDisplay()
{
	C_ASW_Player *local = C_ASW_Player::GetLocalASWPlayer();
	if (!local)
		return;

	C_ASW_Marine *pMarine = dynamic_cast<C_ASW_Marine*>(local->GetMarine());
	if ( !pMarine )
		return;

	C_ASW_Weapon *pWeapon = pMarine->GetActiveASWWeapon();
	if ( !pWeapon )
		return;

	int iCritArea = ASW_EQUIPPED_CRIT_AREA;

	//int iAmmoWidth = YRES( 60 );
	int height;
	int width;
	GetSize( width, height );

	int	nClip1 = pWeapon->Clip1();
	if ( nClip1 < 0 )
		return;

	/*
	if ( pWeapon->IsReloading() )
	{
		int nBGWidth = YRES(18);
		int iProgWidth = YRES(174);

		if ( nClip1 > 99 )
			nBGWidth += YRES(8);
		else if ( nClip1 > 9 )
			nBGWidth += YRES(4);

		// progress bar segement setup
		int gap = 2;
		int wid = 1;
		// if maxclip is 0, we'll get divide by zero errors below
		int maxclip = MAX( pWeapon->GetMaxClip1(), 1 );
		int progwidth = iProgWidth-YRES(2);
		if ( maxclip != 1 && maxclip < progwidth  )
		{
			if (maxclip < 20)
				gap = 4;
			else if (maxclip < 10)
				gap = 6;
			else if (maxclip < 5)
				gap = 10;

			wid = MAX( 1, ( (progwidth / maxclip) - gap ));
		}
		m_pAmmoProgressBar->SetSegmentInfo( gap, wid );

		// get the progress of the bar for drawing
		float flProgress = 0.0;
		if (pWeapon->IsReloading())
		{
			float fStart = pWeapon->m_fReloadStart;
			float fNext = pWeapon->m_flNextPrimaryAttack;
			float fTotalTime = fNext - fStart;
			if (fTotalTime <= 0)
				fTotalTime = 0.1f;

			flProgress = (gpGlobals->curtime - fStart) / fTotalTime;

			if ((int(gpGlobals->curtime*4) % 2) == 0)
				m_pAmmoProgressBar->SetFgColor( Color( 255, 128, 128, 255) );
		}
		else
		{
			flProgress = float(nClip1) / float(pWeapon->GetMaxClip1()); 
			m_pAmmoProgressBar->SetFgColor( Color( 255, 255, 255, 255) );
		}

		if ( flProgress < 0.02 && nClip1 > 0 )
			flProgress = 0.02;
	}*/

	// set the ammo image panel to what is defined in the weapon script file
	CASW_AmmoDef*	pAmmoDef	= GetASWAmmoDef();
	const char* szAmmoClass = pAmmoDef->GetAmmoClassname( pWeapon->GetPrimaryAmmoType() );
	if ( szAmmoClass )
	{
		CASW_WeaponInfo* pAmmoData = ASWEquipmentList()->GetWeaponDataFor( szAmmoClass );
		if ( pAmmoData && pAmmoData->szAmmoIcon )
		{
			m_pAmmoImage1Panel->SetImage( pAmmoData->szAmmoIcon );
		}
	}

	// set the ammo count based on the amount int he clip
	m_pAmmoCount1Label->SetText( VarArgs( "%d", nClip1 ) );
	m_pAmmoCount1Label->SetVisible(true);
	m_pAmmoImage1Panel->SetBounds( YRES(42), YRES(5)+iCritArea, YRES(12), YRES(12) );
	m_pAmmoCount1Label->SetBounds( YRES(2), YRES(1)+iCritArea, YRES(38), YRES(54) );

	int iClips = pWeapon->GetMarine()->GetAmmoCount(pWeapon->GetPrimaryAmmoType());
	m_pAmmoCount2Label->SetText( VarArgs( "%d", iClips ) );
	//m_pAmmoCount2Label->SetVisible(true);
	m_pAmmoImage2Panel->SetImage( "inventory/ammo/DefaultClipIcon" );
	//m_pAmmoImage2Panel->SetVisible(true);
	
	m_pAmmoImage2Panel->SetBounds( YRES(43), YRES(21)+iCritArea, YRES(10), YRES(10) );
	m_pAmmoCount2Label->SetBounds( YRES(2), YRES(20)+iCritArea, YRES(38), YRES(30) );
	

	float flProgress = float(nClip1) / float(pWeapon->GetMaxClip1()); 
	if ( flProgress > 0.75 )
		m_bLowAmmo = false;

	if ( flProgress < 0.25 && !m_bLowAmmo )
	{
		m_bLowAmmo = true;
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1, "ASWHud.LowAmmo" );
	}

	if ( flProgress < 0.25 && (int(gpGlobals->curtime*10) % 2) == 0 )
		m_pAmmoCount1Label->SetFgColor(Color(248, 182, 102,255));
	else
		m_pAmmoCount1Label->SetFgColor(Color(228, 222, 202,255));

	if ( iClips == 0 && (int(gpGlobals->curtime*5) % 2) == 0 )
	{
		m_pAmmoCount2Label->SetFgColor(Color(248, 80, 70, 255));
		//m_pAmmoImage2Panel->SetDrawColor( Color(220, 60, 55, 255) );
	}
	else
	{	
		m_pAmmoCount2Label->SetFgColor(Color(228, 222, 202, 255));
		//m_pAmmoImage2Panel->SetDrawColor( Color( 67, 115, 152, 255 ) );	
	}	


	//m_pAmmoBGLabel->SetBounds( 0, height-YRES(20), nBGWidth, height-YRES(18) );

	/*
	m_pAmmoProgressBar->SetBounds( YRES(4), YRES(36), iProgWidth, YRES(13) );
	m_pAmmoProgressBar->SetProgress( flProgress );
	m_pAmmoProgressBar->SetVisible(true);
	*/
}

void EquippedPanel::DisplayCritIconFlash( void )
{
	new CASWCritIconFlash( m_pStoredCrits[0] );
}


//-----------------------------------------------------------------------------
//	CASWCritIconFlash
// 
//	creates a highlight pulse over the panel of an offhand item that has just been used
//
//-----------------------------------------------------------------------------
CASWCritIconFlash::CASWCritIconFlash( vgui::Panel* pParent )
{
	SetPaintBackgroundEnabled( false );
	m_pParent = NULL;
	m_bStarted = false;
	m_fScale = 1.3;

	if ( pParent )
	{
		m_pParent = pParent;
		SetParent( pParent->GetParent() );
		Initialize();
	}
	else
	{
		MarkForDeletion();
		SetVisible( false );
	}
}

CASWCritIconFlash::~CASWCritIconFlash()
{
}

void CASWCritIconFlash::Initialize()
{
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);	

	m_pOverlayLabel = new vgui::ImagePanel( this, "CritOverlayImage" );

	m_fStartTime = gpGlobals->curtime;

	int x, y;
	m_pParent->GetPos( x, y );

	int w, h;
	m_pParent->GetSize( w, h );

	SetSize( w * m_fScale, h * m_fScale );
	SetPos( x - ( GetWide() - w ) / 2, y - ( GetTall() - h ) / 2 );
	SetZPos( 100 );

	if ( m_pOverlayLabel )
	{
		m_pOverlayLabel->SetImage( "hud/attributes/attrib_icon_crit" );
		//m_pOverlayLabel->SetImage( "circle" );
		m_pOverlayLabel->SetShouldScaleImage( true );
		m_pOverlayLabel->SetAlpha( 255 );
		//m_pOverlayLabel->SetPos( ((w*m_fScale)*0.25), ((h*m_fScale)*0.25) );
		//m_pOverlayLabel->SetSize( w, h );
		m_pOverlayLabel->SetPos( 0, 0 );
		m_pOverlayLabel->SetSize( w * m_fScale, h * m_fScale );

		m_bStarted = true;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Delete panel when highlight has faded out
//-----------------------------------------------------------------------------
void CASWCritIconFlash::OnThink()
{
	if ( m_pOverlayLabel && gpGlobals->curtime > m_fStartTime )
	{
		if ( m_bStarted )
		{
			//int x, y;
			//m_pOverlayLabel->GetPos( x, y );
			//int w, h;
			//m_pOverlayLabel->GetSize( w, h );
			//int wp, hp;
			//m_pOverlayLabel->GetParent()->GetSize( wp, hp );

			m_bStarted = false;
			//vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "alpha", 255,		0.0, 0.2f, vgui::AnimationController::INTERPOLATOR_ACCEL );
			vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "alpha",	0,		0.21, 0.5f, vgui::AnimationController::INTERPOLATOR_DEACCEL );

			//vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "xpos",	0,			0,		0.3f, vgui::AnimationController::INTERPOLATOR_ACCEL );
			//vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "wide",	wp,			0,		0.3f, vgui::AnimationController::INTERPOLATOR_ACCEL );
			//vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "ypos",	0,			0,		0.3f, vgui::AnimationController::INTERPOLATOR_LINEAR );
			//vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "tall",	hp,			0,		0.3f, vgui::AnimationController::INTERPOLATOR_LINEAR );

			//vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "xpos",	x,			0.32,	0.6f, vgui::AnimationController::INTERPOLATOR_DEACCEL );
			//vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "wide",	w,			0.32,	0.6f, vgui::AnimationController::INTERPOLATOR_DEACCEL );
			//vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "ypos",	y,			0.32,	0.6f, vgui::AnimationController::INTERPOLATOR_LINEAR );
			//vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "tall",	h,			0.32,	0.6f, vgui::AnimationController::INTERPOLATOR_LINEAR );

		}
		else if ( m_pOverlayLabel->GetAlpha() <= 0 )
		{
			MarkForDeletion();
			SetVisible( false );
		}
	}
}