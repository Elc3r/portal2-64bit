#include "cbase.h"
#include "nb_lobby_tooltip.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/Panel.h"
#include "asw_marine_profile.h"
#include "asw_briefing.h"
#include "nb_skill_panel.h"
#include "nb_weapon_detail.h"
#include "asw_equipment_list.h"
#include "asw_weapon_parse.h"
#include "asw_marine_profile.h"
#include "vgui_controls/Panel.h"
#include "asw_model_panel.h"
#include <vgui/IVgui.h>
#include <vgui_controls/AnimationController.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CNB_Lobby_Tooltip::CNB_Lobby_Tooltip( vgui::Panel *parent, const char *name ) : BaseClass( parent, name )
{
	// == MANAGED_MEMBER_CREATION_START: Do not edit by hand ==	
	m_pBackground = new vgui::Panel( this, "Background" );
	m_pBackgroundInner = new vgui::Panel( this, "BackgroundInner" );
	m_pTitleBG = new vgui::Panel( this, "TitleBG" );
	m_pTitleBGBottom = new vgui::Panel( this, "TitleBGBottom" );
	m_pTitle = new vgui::Label( this, "Title", "" );
	m_pSkillPanel0 = new CNB_Skill_Panel( this, "SkillPanel0" );
	m_pSkillPanel1 = new CNB_Skill_Panel( this, "SkillPanel1" );
	m_pSkillPanel2 = new CNB_Skill_Panel( this, "SkillPanel2" );
	m_pSkillPanel3 = new CNB_Skill_Panel( this, "SkillPanel3" );
	m_pSkillPanel4 = new CNB_Skill_Panel( this, "SkillPanel4" );
	m_pWeaponDetail0 = new CNB_Weapon_Detail( this, "WeaponDetail0" );
	m_pWeaponDetail1 = new CNB_Weapon_Detail( this, "WeaponDetail1" );
	m_pWeaponDetail2 = new CNB_Weapon_Detail( this, "WeaponDetail2" );
	m_pWeaponDetail3 = new CNB_Weapon_Detail( this, "WeaponDetail3" );
	m_pWeaponDetail4 = new CNB_Weapon_Detail( this, "WeaponDetail4" );
	m_pTitleBGLine = new vgui::Panel( this, "TitleBGLine" );
	m_pItemModelPanel = new CASW_Model_Panel( this, "ItemModelPanel" );
	// == MANAGED_MEMBER_CREATION_END ==

	m_pItemModelPanel->m_bShouldPaint = false;
	m_pItemModelPanel->SetVisible( false );

	m_nLobbySlot = -1;
	m_nLastWeaponHash = -1;

	vgui::ivgui()->AddTickSignal( GetVPanel() );
}

CNB_Lobby_Tooltip::~CNB_Lobby_Tooltip()
{

}

void CNB_Lobby_Tooltip::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	
	LoadControlSettings( "resource/ui/nb_lobby_tooltip.res" );
}

void CNB_Lobby_Tooltip::PerformLayout()
{
	BaseClass::PerformLayout();

	KeyValues *pKV = new KeyValues( "ItemModelPanel" );
	pKV->SetInt( "fov", 20 );
	pKV->SetInt( "start_framed", 0 );
	pKV->SetInt( "disable_manipulation", 1 );
	m_pItemModelPanel->ApplySettings( pKV );
}

void CNB_Lobby_Tooltip::OnThink()
{
	BaseClass::OnThink();


}

void CNB_Lobby_Tooltip::ShowMarineTooltip( int nLobbySlot )
{
	m_bMarineTooltip = true;
	m_nLobbySlot = nLobbySlot;
}

void CNB_Lobby_Tooltip::ShowWeaponTooltip( int nLobbySlot, int nInventorySlot )
{
	m_bMarineTooltip = false;
	m_nLobbySlot = nLobbySlot;
	m_nInventorySlot = nInventorySlot;
}

void CNB_Lobby_Tooltip::OnTick()
{
	m_bValidTooltip = false;
	m_pTitle->SetVisible( false );

	if ( m_nLobbySlot == -1 || !Briefing()->IsLobbySlotOccupied( m_nLobbySlot ) )
	{
		m_pTitle->SetVisible( false );
		m_pSkillPanel0->SetVisible( false );
		m_pSkillPanel1->SetVisible( false );
		m_pSkillPanel2->SetVisible( false );
		m_pSkillPanel3->SetVisible( false );
		m_pSkillPanel4->SetVisible( false );

		m_pWeaponDetail0->SetVisible( false );
		m_pWeaponDetail1->SetVisible( false );
		m_pWeaponDetail2->SetVisible( false );
		m_pWeaponDetail3->SetVisible( false );
		m_pWeaponDetail4->SetVisible( false );
	}
	else if ( m_bMarineTooltip )
	{
		CASW_Marine_Profile *pProfile = Briefing()->GetMarineProfile( m_nLobbySlot );
		if ( pProfile )
		{
			m_pTitle->SetVisible( true );
			m_pSkillPanel0->SetVisible( true );		
			m_pSkillPanel1->SetVisible( true );
			m_pSkillPanel2->SetVisible( true );
			m_pSkillPanel3->SetVisible( true );
			m_pSkillPanel4->SetVisible( true );

			m_pWeaponDetail0->SetVisible( false );
			m_pWeaponDetail1->SetVisible( false );
			m_pWeaponDetail2->SetVisible( false );
			m_pWeaponDetail3->SetVisible( false );
			m_pWeaponDetail4->SetVisible( false );
			m_pItemModelPanel->m_bShouldPaint = false;
			m_pItemModelPanel->SetVisible( false );

			m_pTitle->SetText( Briefing()->GetMarineName( m_nLobbySlot ) );
			m_pSkillPanel0->SetSkillDetails( Briefing()->GetMarineClass( m_nLobbySlot ), 0, Briefing()->GetMarineSkillPoints( m_nLobbySlot, 0 ) );
			m_pSkillPanel1->SetSkillDetails( Briefing()->GetMarineClass( m_nLobbySlot ), 1, Briefing()->GetMarineSkillPoints( m_nLobbySlot, 1 ) );
			m_pSkillPanel2->SetSkillDetails( Briefing()->GetMarineClass( m_nLobbySlot ), 2, Briefing()->GetMarineSkillPoints( m_nLobbySlot, 2 ) );
			m_pSkillPanel3->SetSkillDetails( Briefing()->GetMarineClass( m_nLobbySlot ), 3, Briefing()->GetMarineSkillPoints( m_nLobbySlot, 3 ) );
			m_pSkillPanel4->SetSkillDetails( Briefing()->GetMarineClass( m_nLobbySlot ), 4, Briefing()->GetMarineSkillPoints( m_nLobbySlot, 4 ) );

			m_bValidTooltip = true;
		}
	}
	else
	{
		m_pTitle->SetVisible( true );
		m_pSkillPanel0->SetVisible( false );
		m_pSkillPanel1->SetVisible( false );
		m_pSkillPanel2->SetVisible( false );
		m_pSkillPanel3->SetVisible( false );
		m_pSkillPanel4->SetVisible( false );

		int nWeapon = Briefing()->GetMarineSelectedWeapon( m_nLobbySlot, m_nInventorySlot );

		if ( nWeapon == -1 || !ASWEquipmentList() )
		{
			m_pTitle->SetVisible( false );
			m_pWeaponDetail0->SetVisible( false );
			m_pWeaponDetail1->SetVisible( false );
			m_pWeaponDetail2->SetVisible( false );
			m_pWeaponDetail3->SetVisible( false );
			m_pWeaponDetail4->SetVisible( false );
			m_pItemModelPanel->m_bShouldPaint = false;
			m_pItemModelPanel->SetVisible( false );
			return;
		}

		CASW_EquipItem *pItem = ASWEquipmentList()->GetItemForSlot( m_nInventorySlot, nWeapon );
		if ( !pItem )
			return;

		CASW_WeaponInfo* pWeaponInfo = ASWEquipmentList()->GetWeaponDataFor( STRING( pItem->m_EquipClass ) );
		if ( !pWeaponInfo )
			return;

		bool bShowDetails = ( m_nInventorySlot != ASW_INVENTORY_SLOT_EXTRA && pWeaponInfo->m_flBaseDamage > 0 );

		int nWeaponHash = nWeapon * ( m_nInventorySlot + 1 );
		bool bWeaponChanged = false;
		if ( nWeaponHash != m_nLastWeaponHash )
		{
			m_nLastWeaponHash = nWeaponHash;
			bWeaponChanged = true;
		}

		if ( bShowDetails )
		{
			m_pWeaponDetail0->SetVisible( true );
			m_pWeaponDetail1->SetVisible( true );
			m_pWeaponDetail2->SetVisible( true );
			m_pWeaponDetail3->SetVisible( true );
			m_pWeaponDetail4->SetVisible( true );
			m_pItemModelPanel->m_bShouldPaint = false;
			m_pItemModelPanel->SetVisible( false );
		}
		else
		{
			m_pWeaponDetail0->SetVisible( false );
			m_pWeaponDetail1->SetVisible( false );
			m_pWeaponDetail2->SetVisible( false );
			m_pWeaponDetail3->SetVisible( false );
			m_pWeaponDetail4->SetVisible( false );

			Vector vecPos = Vector( -275.0, 0.0, 190.0 );
			QAngle angRot = QAngle( 32.0, 0.0, 0.0 );

			Vector vecBoundsMins, vecBoundsMax;
			m_pItemModelPanel->GetBoundingBox( vecBoundsMins, vecBoundsMax );
			int iMaxBounds = -vecBoundsMins.x + vecBoundsMax.x;
			iMaxBounds = MAX( iMaxBounds, -vecBoundsMins.y + vecBoundsMax.y );
			iMaxBounds = MAX( iMaxBounds, -vecBoundsMins.z + vecBoundsMax.z );
			vecPos *= (float)iMaxBounds/64.0f;

			m_pItemModelPanel->SetCameraPositionAndAngles( vecPos, angRot );
			m_pItemModelPanel->SetModelAnglesAndPosition( QAngle( 0.0f, gpGlobals->curtime * 45.0f , 0.0f ), vec3_origin );

			if ( bWeaponChanged )
			{
				m_pItemModelPanel->ClearMergeMDLs();
				if ( Q_stricmp( pWeaponInfo->szDisplayModel, "" ) )
				{
					m_pItemModelPanel->SetMDL( pWeaponInfo->szDisplayModel );
					if ( Q_stricmp( pWeaponInfo->szDisplayModel2, "" ) )
						m_pItemModelPanel->SetMergeMDL( pWeaponInfo->szDisplayModel2 );
				}
				else
				{
					m_pItemModelPanel->SetMDL( pWeaponInfo->szWorldModel );
				}

				m_pItemModelPanel->SetModelAnim( m_pItemModelPanel->FindAnimByName( "idle" ) );
				m_pItemModelPanel->m_bShouldPaint = true;
				m_pItemModelPanel->SetVisible( true );

				// force resetup of various things (this block of code fixes size popping when changing model)
				m_pItemModelPanel->InvalidateLayout( true );

				m_pItemModelPanel->GetBoundingBox( vecBoundsMins, vecBoundsMax );
				int iMaxBounds = -vecBoundsMins.x + vecBoundsMax.x;
				iMaxBounds = MAX( iMaxBounds, -vecBoundsMins.y + vecBoundsMax.y );
				iMaxBounds = MAX( iMaxBounds, -vecBoundsMins.z + vecBoundsMax.z );
				vecPos *= (float)iMaxBounds/64.0f;

				m_pItemModelPanel->SetCameraPositionAndAngles( vecPos, angRot );
				m_pItemModelPanel->SetModelAnglesAndPosition( QAngle( 0.0f, gpGlobals->curtime * 45.0f , 0.0f ), vec3_origin );

				m_pItemModelPanel->InvalidateLayout( true );
				m_pItemModelPanel->SetAlpha( 0 );
				vgui::GetAnimationController()->RunAnimationCommand( m_pItemModelPanel, "Alpha", 255, 0.01f, 0.5f, vgui::AnimationController::INTERPOLATOR_LINEAR);
			}
		}

		CASW_Marine_Profile *pProfile = Briefing()->GetMarineProfile( m_nLobbySlot );
		if ( pProfile )
		{
			int nProfileIndex = pProfile->m_ProfileIndex;
			int nEquipIndex = Briefing()->GetProfileSelectedWeapon( nProfileIndex, m_nInventorySlot );
			m_pWeaponDetail0->SetWeaponDetails( nEquipIndex, m_nInventorySlot, 0 );
			m_pWeaponDetail1->SetWeaponDetails( nEquipIndex, m_nInventorySlot, 1 );
			m_pWeaponDetail2->SetWeaponDetails( nEquipIndex, m_nInventorySlot, 2 );
			m_pWeaponDetail3->SetWeaponDetails( nEquipIndex, m_nInventorySlot, 3 );
			m_pWeaponDetail4->SetWeaponDetails( nEquipIndex, m_nInventorySlot, 4 );
		}

		m_pTitle->SetText( pWeaponInfo->szEquipLongName );

		m_bValidTooltip = true;
	}

	//SetVisible( m_bValidTooltip );
}