#include "cbase.h"
#include "nb_weapon_detail.h"
#include "vgui_controls/Label.h"
#include "asw_weapon_parse.h"
#include "asw_equipment_list.h"
#include <vgui/ILocalize.h>
#include "StatsBar.h"
#include "asw_briefing.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CNB_Weapon_Detail::CNB_Weapon_Detail( vgui::Panel *parent, const char *name ) : BaseClass( parent, name )
{
	// == MANAGED_MEMBER_CREATION_START: Do not edit by hand ==
	m_pTitleLabel = new vgui::Label( this, "TitleLabel", "" );
	m_pValueLabel = new vgui::Label( this, "ValueLabel", "" );
	m_pStatsBar = new StatsBar( this, "StatsBar" );
	// == MANAGED_MEMBER_CREATION_END ==

	m_pStatsBar->SetShowMaxOnCounter( true );
	m_pStatsBar->SetColors( Color( 255, 255, 255, 0 ), Color(66,142,192,255), Color( 255, 255, 255, 255), Color(65,74,96,255) );
	m_pStatsBar->m_flBorder = 0.0f;
	m_pStatsBar->AddMinMax( 0, 1.0f );
	m_nEquipIndex = -1;
}

CNB_Weapon_Detail::~CNB_Weapon_Detail()
{

}

void CNB_Weapon_Detail::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	
	LoadControlSettings( "resource/ui/nb_weapon_detail.res" );
}

void CNB_Weapon_Detail::PerformLayout()
{
	BaseClass::PerformLayout();
}

void CNB_Weapon_Detail::OnThink()
{
	BaseClass::OnThink();
	
	if ( m_nEquipIndex != -1 && ASWEquipmentList() )
	{
		CASW_EquipItem *pItem = ASWEquipmentList()->GetItemForSlot( m_nInventorySlot, m_nEquipIndex );
		if ( pItem )
		{
			CASW_WeaponInfo* pWeaponInfo = ASWEquipmentList()->GetWeaponDataFor( STRING( pItem->m_EquipClass ) );
			if ( pWeaponInfo )
			{
				UpdateLabels( pWeaponInfo );
			}
		}
	}
}

void CNB_Weapon_Detail::SetWeaponDetails( int nEquipIndex, int nInventorySlot, int nDetailIndex )
{
	m_nEquipIndex = nEquipIndex;
	m_nInventorySlot = nInventorySlot;
	m_nDetailIndex = nDetailIndex;
}

void CNB_Weapon_Detail::UpdateLabels( CASW_WeaponInfo *pWeaponData )
{
	switch( m_nDetailIndex )
	{
	case 0:
		{
		// fire power
		static wchar_t wszPowerLine[32];
		_snwprintf( wszPowerLine, sizeof( wszPowerLine ), g_pVGuiLocalize->Find( "#asw_weapon_details_firepower" ) );
		int iDamValue = pWeaponData->m_flBaseDamage*pWeaponData->m_iNumPellets;
		wchar_t wzDamValue[10];
		_snwprintf( wzDamValue, ARRAYSIZE( wzDamValue ), L"%d", iDamValue );

		m_pTitleLabel->SetText( wszPowerLine );
		m_pValueLabel->SetText( wzDamValue );
		
		float flCurrent = MAX( ((pWeaponData->m_flBaseDamage*pWeaponData->m_iNumPellets)-5.0f) / 45.0f, 0.05f );
		m_pStatsBar->Init( flCurrent, flCurrent, 0.1f, false, false );
		break;
		}
	case 1:
		{
			// fire rate
			static wchar_t wszRateLine[32];
			_snwprintf( wszRateLine, sizeof( wszRateLine ), g_pVGuiLocalize->Find( "#asw_weapon_details_firerate" ) );
			m_pTitleLabel->SetText( wszRateLine );

			float flRate = pWeaponData->m_flFireRate;
			wchar_t wzFireValue[32];

			float flCurrent = 0.0f;
			if ( flRate <= 0 )
			{
				_snwprintf( wzFireValue, ARRAYSIZE( wzFireValue ), L"" );
			}
			else
			{
				_snwprintf( wzFireValue, ARRAYSIZE( wzFireValue ), L"%.1f / %s", (1.0f/flRate), g_pVGuiLocalize->Find( "#asw_weapon_details_seconds" ) );
				if ( flRate <= 0.125f )
					flCurrent = 1.0f - MIN( ((pWeaponData->m_flFireRate-0.03f)/0.125f)*0.5f, 0.48f );
				else
					flCurrent = 1.0f - MIN( ((pWeaponData->m_flFireRate-0.6f)/0.6f)+0.5f, 0.98f );
			}

			m_pValueLabel->SetText( wzFireValue );

			flCurrent = MAX( ((pWeaponData->m_flBaseDamage*pWeaponData->m_iNumPellets)-5.0f) / 45.0f, 0.05f );
			m_pStatsBar->Init( flCurrent, flCurrent, 0.1f, false, false );
		}
		break;
	case 2:
		{
			// reload time
			static wchar_t wszReloadLine[32];
			_snwprintf( wszReloadLine, sizeof( wszReloadLine ), g_pVGuiLocalize->Find( "#asw_weapon_details_reload" ) );
			float flReload = pWeaponData->flReloadTime;
			wchar_t wzReloadValue[10];
			_snwprintf( wzReloadValue, ARRAYSIZE( wzReloadValue ), L"%.1f %s", flReload, g_pVGuiLocalize->Find( "#asw_weapon_details_seconds" ) );
			float flCurrent = 1.0f - MIN( (pWeaponData->flReloadTime-1.0f)/1.2f, 0.98f );

			m_pTitleLabel->SetText( wszReloadLine );
			m_pValueLabel->SetText( wzReloadValue );
			m_pStatsBar->Init( flCurrent, flCurrent, 0.1f, false, false );
		}
		break;
	case 3:
		{
			// clip capacity
			static wchar_t wszClipLine[32];
			_snwprintf( wszClipLine, sizeof( wszClipLine ), g_pVGuiLocalize->Find( "#asw_weapon_details_clipsize" ) );
			int iClipValue = pWeaponData->iMaxClip1;
			wchar_t wzClipValue[10];
			_snwprintf( wzClipValue, ARRAYSIZE( wzClipValue ), L"%d", iClipValue );
			float flCurrent = MIN( (float)pWeaponData->iMaxClip1/200.0f, 1.0f );

			m_pTitleLabel->SetText( wszClipLine );
			m_pValueLabel->SetText( wzClipValue );
			m_pStatsBar->Init( flCurrent, flCurrent, 0.1f, false, false );
		}
		break;
	case 4:
		{
			// alt fire
			static wchar_t wszAltLine[32];
			_snwprintf( wszAltLine, sizeof( wszAltLine ), g_pVGuiLocalize->Find( "#asw_weapon_details_altfire" ) );
			wchar_t wzAltValue[64];
			bool bHighlightText = false;
			if ( !Q_stricmp( pWeaponData->szAltFireText, "" ) )
				_snwprintf( wzAltValue, sizeof( wzAltValue ), g_pVGuiLocalize->Find( "#asw_weapon_altfire_none" ) );
			else
			{
				int iAltFire = pWeaponData->iDefaultClip2;
				if ( iAltFire > 0 )
					_snwprintf( wzAltValue, ARRAYSIZE( wzAltValue ), L"%d %s", iAltFire, g_pVGuiLocalize->Find( pWeaponData->szAltFireText ) );
				else
					_snwprintf( wzAltValue, ARRAYSIZE( wzAltValue ), g_pVGuiLocalize->Find( pWeaponData->szAltFireText ) );
				bHighlightText = true;
			}

			m_pTitleLabel->SetText( wszAltLine );
			m_pValueLabel->SetText( wzAltValue );
			m_pStatsBar->SetVisible( false );
		}
		break;
	}	
}