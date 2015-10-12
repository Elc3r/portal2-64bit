#include "cbase.h"
#include "nb_lobby_row.h"
#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/Panel.h"
#include "StatsBar.h"
#include "vgui_bitmapbutton.h"
#include <vgui/ILocalize.h>
#include "asw_marine_profile.h"
#include "asw_briefing.h"
#include "asw_equipment_list.h"
#include "asw_weapon_parse.h"
#include "asw_player_shared.h"
#include "nb_lobby_tooltip.h"
#include "controller_focus.h"
#include "nb_main_panel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CNB_Lobby_Row::CNB_Lobby_Row( vgui::Panel *parent, const char *name ) : BaseClass( parent, name )
{
	// == MANAGED_MEMBER_CREATION_START: Do not edit by hand ==
	m_pAvatarImage = new vgui::ImagePanel( this, "AvatarImage" );
	m_pNameLabel = new vgui::Label( this, "NameLabel", "" );
	m_pLevelLabel = new vgui::Label( this, "LevelLabel", "" );
	m_pXPBar = new StatsBar( this, "XPBar" );
	m_pClassLabel = new vgui::Label( this, "ClassLabel", "" );
	m_pBackground = new vgui::ImagePanel( this, "Background" );
	// == MANAGED_MEMBER_CREATION_END ==
	m_pPortraitButton = new CBitmapButton( this, "PortraitButton", "" );
	m_pWeaponButton0 = new CBitmapButton( this, "WeaponButton0", "" );
	m_pWeaponButton1 = new CBitmapButton( this, "WeaponButton1", "" );
	m_pWeaponButton2 = new CBitmapButton( this, "WeaponButton2", "" );

	m_pPortraitButton->AddActionSignalTarget( this );
	m_pPortraitButton->SetCommand( "ChangeMarine" );

	m_pWeaponButton0->AddActionSignalTarget( this );
	m_pWeaponButton1->AddActionSignalTarget( this );
	m_pWeaponButton2->AddActionSignalTarget( this );

	m_pWeaponButton0->SetCommand( "ChangeWeapon0" );
	m_pWeaponButton1->SetCommand( "ChangeWeapon1" );
	m_pWeaponButton2->SetCommand( "ChangeWeapon2" );

	m_nLobbySlot = -1;

	for ( int i = 0;i < ASW_NUM_INVENTORY_SLOTS; i++ )
	{
		m_szLastWeaponImage[i][0] = 0;
	}
	m_szLastPortraitImage[0] = 0;

	m_pXPBar->SetShowMaxOnCounter( true );
	m_pXPBar->SetColors( Color( 255, 255, 255, 0 ), Color(66,142,192,255), Color( 255, 255, 255, 255), Color(65,74,96,255) );
	//m_pXPBar->m_bShowCumulativeTotal = true;
	for ( int i = 0; i < ASW_NUM_EXPERIENCE_LEVELS - 1; i++ )
	{
		m_pXPBar->AddMinMax( g_iLevelExperience[ i ], g_iLevelExperience[ i + 1 ] );
	}

	m_pXPBar->m_flBorder = 0.0f;
	m_nLobbySlot = 0;
}

CNB_Lobby_Row::~CNB_Lobby_Row()
{

}

void CNB_Lobby_Row::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	
	LoadControlSettings( "resource/ui/nb_lobby_row.res" );

	for ( int i = 0;i < ASW_NUM_INVENTORY_SLOTS; i++ )
	{
		m_szLastWeaponImage[i][0] = 0;
	}
	m_szLastPortraitImage[ 0 ] = 0;
}

void CNB_Lobby_Row::PerformLayout()
{
	BaseClass::PerformLayout();
}

void CNB_Lobby_Row::OnThink()
{
	BaseClass::OnThink();

	UpdateDetails();
}

void CNB_Lobby_Row::UpdateDetails()
{
	color32 white;
	white.r = 255;
	white.g = 255;
	white.b = 255;
	white.a = 255;

	if ( m_nLobbySlot == -1 || !Briefing()->IsLobbySlotOccupied( m_nLobbySlot ) )
	{
		if ( Briefing()->GetMaxPlayers() == 1 )
		{
			// in singleplayer, empty slots show the empty portrait button
			const char *szEmptyFace = "vgui/briefing/face_empty";
			const char *szEmptyFaceLit = "vgui/briefing/face_empty_lit";
			if ( Q_strcmp( szEmptyFace, m_szLastPortraitImage ) )
			{
				Q_snprintf( m_szLastPortraitImage, sizeof( m_szLastPortraitImage ), "%s", szEmptyFace );
				m_pPortraitButton->SetImage( CBitmapButton::BUTTON_ENABLED, szEmptyFace, white );
				m_pPortraitButton->SetImage( CBitmapButton::BUTTON_PRESSED, szEmptyFace, white );

				if ( Briefing()->IsLobbySlotLocal( m_nLobbySlot ) )
				{
					m_pPortraitButton->SetImage( CBitmapButton::BUTTON_ENABLED_MOUSE_OVER, szEmptyFaceLit, white );
				}
				else
				{
					m_pPortraitButton->SetImage( CBitmapButton::BUTTON_ENABLED_MOUSE_OVER, szEmptyFace, white );
				}
			}
			m_pPortraitButton->SetVisible( true );
		}
		m_pXPBar->SetVisible( false );
		m_pLevelLabel->SetVisible( false );
		m_pNameLabel->SetVisible( false );
		m_pAvatarImage->SetVisible( false );
		m_pClassLabel->SetVisible( false );
		return;
	}

	color32 invisible;
	invisible.r = 0;
	invisible.g = 0;
	invisible.b = 0;
	invisible.a = 0;

	color32 lightblue;
	lightblue.r = 66;
	lightblue.g = 142;
	lightblue.b = 192;
	lightblue.a = 255;

	m_pNameLabel->SetText( Briefing()->GetMarineOrPlayerName( m_nLobbySlot ) );
	m_pNameLabel->SetVisible( true );

	int nLevel = Briefing()->GetCommanderLevel( m_nLobbySlot ) + 1;		// levels start from 0 in code, but present as 1
	int nXP = Briefing()->GetCommanderXP( m_nLobbySlot );

	if ( nLevel == -1 || nXP == -1 )
	{
		m_pXPBar->SetVisible( false );
		m_pLevelLabel->SetVisible( false );
	}
	else
	{
		m_pXPBar->SetVisible( true );
		m_pLevelLabel->SetVisible( true );

		m_pXPBar->Init( nXP, nXP, 1.0, true, false );
	
		wchar_t szLevelNum[16]=L"";
		_snwprintf( szLevelNum, ARRAYSIZE( szLevelNum ), L"%i", nLevel );

		wchar_t wzLevelLabel[64];
		g_pVGuiLocalize->ConstructString( wzLevelLabel, sizeof( wzLevelLabel ), g_pVGuiLocalize->Find( "#nb_commander_level" ), 1, szLevelNum );
		m_pLevelLabel->SetText( wzLevelLabel );
	}

	ASW_Marine_Class nMarineClass = Briefing()->GetMarineClass( m_nLobbySlot );
	switch( nMarineClass )
	{
	case MARINE_CLASS_NCO: m_pClassLabel->SetText( "#marine_class_officer" ); break;
	case MARINE_CLASS_SPECIAL_WEAPONS: m_pClassLabel->SetText( "#marine_class_sw" ); break;
	case MARINE_CLASS_MEDIC: m_pClassLabel->SetText( "#marine_class_medic" ); break;
	case MARINE_CLASS_TECH: m_pClassLabel->SetText( "#marine_class_tech" ); break;
	default: m_pClassLabel->SetText( "" ); break;
	}
	m_pClassLabel->SetVisible( true );
	
	m_pAvatarImage->SetVisible( true );
	if ( Briefing()->GetMaxPlayers() == 1 && m_nLobbySlot != 0 )
	{
		// AI slots
		switch( nMarineClass )
		{
		case MARINE_CLASS_NCO: m_pAvatarImage->SetImage( "swarm/ClassIcons/NCOClassIcon" ); break;
		case MARINE_CLASS_SPECIAL_WEAPONS: m_pAvatarImage->SetImage( "swarm/ClassIcons/SpecialWeaponsClassIcon" ); break;
		case MARINE_CLASS_MEDIC: m_pAvatarImage->SetImage( "swarm/ClassIcons/MedicClassIcon" ); break;
		case MARINE_CLASS_TECH: m_pAvatarImage->SetImage( "swarm/ClassIcons/TechClassIcon" ); break;
		}
		m_pLevelLabel->SetVisible( false );
	}
	else
	{
		m_pAvatarImage->SetImage( "swarm/SkillButtons/Leadership" );
	}
	

	CASW_Marine_Profile *pProfile = Briefing()->GetMarineProfile( m_nLobbySlot );
	if ( !pProfile )
	{
		// Set to some blank image
		const char *szEmptyFace = "vgui/briefing/face_empty";
		const char *szEmptyFaceLit = "vgui/briefing/face_empty_lit";
		if ( Q_strcmp( szEmptyFace, m_szLastPortraitImage ) )
		{
			Q_snprintf( m_szLastPortraitImage, sizeof( m_szLastPortraitImage ), "%s", szEmptyFace );
			m_pPortraitButton->SetImage( CBitmapButton::BUTTON_ENABLED, szEmptyFace, white );
			m_pPortraitButton->SetImage( CBitmapButton::BUTTON_PRESSED, szEmptyFace, white );

			if ( Briefing()->IsLobbySlotLocal( m_nLobbySlot ) )
			{
				m_pPortraitButton->SetImage( CBitmapButton::BUTTON_ENABLED_MOUSE_OVER, szEmptyFaceLit, white );
			}
			else
			{
				m_pPortraitButton->SetImage( CBitmapButton::BUTTON_ENABLED_MOUSE_OVER, szEmptyFace, white );
			}
		}
	}
	else
	{
		char imagename[255];
		Q_snprintf( imagename, sizeof(imagename), "vgui/briefing/face_%s", pProfile->m_PortraitName );		
		if ( Q_strcmp( imagename, m_szLastPortraitImage ) )
		{
			Q_snprintf( m_szLastPortraitImage, sizeof( m_szLastPortraitImage ), "%s", imagename );
			m_pPortraitButton->SetImage( CBitmapButton::BUTTON_ENABLED, imagename, white );
			m_pPortraitButton->SetImage( CBitmapButton::BUTTON_PRESSED, imagename, white );

			if ( Briefing()->IsLobbySlotLocal( m_nLobbySlot ) )
			{
				Q_snprintf( imagename, sizeof(imagename), "vgui/briefing/face_%s_lit", pProfile->m_PortraitName );
			}
			m_pPortraitButton->SetImage( CBitmapButton::BUTTON_ENABLED_MOUSE_OVER, imagename, white );
		}
	}

	for ( int i = 0; i < ASW_NUM_INVENTORY_SLOTS; i++ )
	{
		bool bSetButtonImage = false;
		CBitmapButton *pButton = NULL;
		switch ( i )
		{
			case ASW_INVENTORY_SLOT_PRIMARY:  pButton = m_pWeaponButton0; break;
			case ASW_INVENTORY_SLOT_SECONDARY:  pButton = m_pWeaponButton1; break;
			case ASW_INVENTORY_SLOT_EXTRA:  pButton = m_pWeaponButton2; break;
		}

		int nWeapon = Briefing()->GetMarineSelectedWeapon( m_nLobbySlot, i );	
		if ( nWeapon != -1 && ASWEquipmentList() )
		{
			CASW_EquipItem *pItem = ASWEquipmentList()->GetItemForSlot( i, nWeapon );
			if ( pItem )
			{
				CASW_WeaponInfo* pWeaponInfo = ASWEquipmentList()->GetWeaponDataFor( STRING( pItem->m_EquipClass ) );
				if ( pButton && pWeaponInfo )
				{				
					bSetButtonImage = true;
					char imagename[255];
					Q_snprintf( imagename, sizeof(imagename), "vgui/%s", pWeaponInfo->szEquipIcon );
					if ( Q_strcmp( imagename, m_szLastWeaponImage[i] ) )
					{
						Q_snprintf( m_szLastWeaponImage[i], sizeof( m_szLastWeaponImage[i] ), "%s", imagename );
						pButton->SetImage( CBitmapButton::BUTTON_ENABLED, imagename, lightblue );
						pButton->SetImage( CBitmapButton::BUTTON_ENABLED_MOUSE_OVER, imagename, Briefing()->IsLobbySlotLocal( m_nLobbySlot ) ? white : lightblue );
						pButton->SetImage( CBitmapButton::BUTTON_PRESSED, imagename, lightblue );
					}
				}
			}
		}
		if ( !bSetButtonImage )
		{
			// TODO: Set to some blank image
			if ( Q_strcmp( "vgui/white", m_szLastWeaponImage[i] ) )
			{
				Q_snprintf( m_szLastWeaponImage[i], sizeof( m_szLastWeaponImage[i] ), "%s", "vgui/white" );
				pButton->SetImage( CBitmapButton::BUTTON_ENABLED, "vgui/white", invisible );
			}
		}
	}
}

void CNB_Lobby_Row::CheckTooltip( CNB_Lobby_Tooltip *pTooltip )
{
	if ( CControllerFocus::IsPanelReallyVisible( m_pPortraitButton ) && m_pPortraitButton->IsCursorOver() )
	{
		pTooltip->ShowMarineTooltip( m_nLobbySlot );
	}
	else if ( CControllerFocus::IsPanelReallyVisible( m_pWeaponButton0 ) && m_pWeaponButton0->IsCursorOver() )
	{
		pTooltip->ShowWeaponTooltip( m_nLobbySlot, ASW_INVENTORY_SLOT_PRIMARY );
	}
	else if ( CControllerFocus::IsPanelReallyVisible( m_pWeaponButton1 ) && m_pWeaponButton1->IsCursorOver() )
	{
		pTooltip->ShowWeaponTooltip( m_nLobbySlot, ASW_INVENTORY_SLOT_SECONDARY );
	}
	else if ( CControllerFocus::IsPanelReallyVisible( m_pWeaponButton2 ) && m_pWeaponButton2->IsCursorOver() )
	{
		pTooltip->ShowWeaponTooltip( m_nLobbySlot, ASW_INVENTORY_SLOT_EXTRA );
	}
}

void CNB_Lobby_Row::OnCommand( const char *command )
{
	CNB_Main_Panel *pMainPanel = dynamic_cast<CNB_Main_Panel*>( GetParent() );
	if ( !pMainPanel )
	{
		Warning( "Error, parent of lobby row is not the main panel\n" );
		return;
	}

	if ( !Q_stricmp( command, "ChangeMarine" ) )
	{
		pMainPanel->ChangeMarine( m_nLobbySlot );
	}
	else if ( !Q_stricmp( command, "ChangeWeapon0" ) )
	{
		pMainPanel->ChangeWeapon( m_nLobbySlot, 0 );
	}	
	else if ( !Q_stricmp( command, "ChangeWeapon1" ) )
	{
		pMainPanel->ChangeWeapon( m_nLobbySlot, 1 );
	}
	else if ( !Q_stricmp( command, "ChangeWeapon2" ) )
	{
		pMainPanel->ChangeWeapon( m_nLobbySlot, 2 );
	}
}