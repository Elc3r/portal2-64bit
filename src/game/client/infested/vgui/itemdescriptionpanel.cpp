#include "cbase.h"
#include "ItemDescriptionPanel.h"
#include "asw_hud_objective.h"
#include "asw_gamerules.h"
#include "asw_shareddefs.h"
#include "c_asw_weapon.h"
#include "c_asw_ammo.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "asw_gamerules.h"
#include "asw_persistent_marines.h"
#include "asw_equipment_list.h"
#include "asw_marine_profile.h"
#include "asw_model_panel.h"
#include "c_asw_item_store.h"
#include <vgui/ILocalize.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define ASW_MAX_WEAPON_DATA_LINES 6

CWeaponInfoLineLabel::CWeaponInfoLineLabel(vgui::Panel *pParent, const char *szPanelName ) : BaseClass( pParent, szPanelName )
{
	SetMouseInputEnabled( false );

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);	

	m_pStringLabel = new vgui::Label( this, "InfoStringLabel", "" );
	m_pNumberLabel = new vgui::Label( this, "InfoNumberLabel", "" );
	m_pNumberModLabel = new vgui::Label( this, "InfoNumberModLabel", "" );
	m_pIconImage = new vgui::ImagePanel( this, "InfoIconImage" );
	m_pIconImage->SetShouldScaleImage( true );

	m_pStringLabel->SetMouseInputEnabled( false );
	m_pNumberLabel->SetMouseInputEnabled( false );
	m_pNumberModLabel->SetMouseInputEnabled( false );
	m_pIconImage->SetMouseInputEnabled( false );

	m_flValue = 0;
	m_bModdedValue = false;
	m_bIsWepType = false;
	m_bHasPellets = false;
	//m_bConstantDamage = false;
}

void CWeaponInfoLineLabel::PerformLayout()
{
	BaseClass::PerformLayout();

	m_pStringLabel->SetPos( 0, 0 );
	m_pStringLabel->SizeToContents();
	m_pStringLabel->InvalidateLayout(true);

	m_pNumberLabel->SetTall( m_pStringLabel->GetTall() );
	m_pNumberLabel->InvalidateLayout(true);
	m_pNumberModLabel->SetTall( m_pStringLabel->GetTall() );
	//m_pNumberModLabel->SizeToContents();
	m_pNumberModLabel->InvalidateLayout(true);

	SetTall( m_pStringLabel->GetTall() );
}

void CWeaponInfoLineLabel::ApplySchemeSettings( vgui::IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );
	SetPaintBackgroundEnabled( true );
	SetPaintBackgroundType( 2 );

	m_pStringLabel->SetFgColor(Color(200,200,200,255));
	m_pStringLabel->SetFont( scheme->GetFont("ItemDescriptionFont_Data", IsProportional()) );//VerdanaSmall
	m_pStringLabel->SetContentAlignment( vgui::Label::a_west );

	// always go green now
	//if ( m_bModdedValue )
		m_pNumberLabel->SetFgColor( Color( 120, 255, 120, 255 ) );
	//else
	//	m_pNumberLabel->SetFgColor( Color( 255, 255, 255, 255 ) );
	m_pNumberLabel->SetFont( scheme->GetFont("ItemDescriptionFont_Data", IsProportional()) );//VerdanaSmall
	m_pNumberLabel->SetContentAlignment( vgui::Label::a_east );

	m_pNumberModLabel->SetFgColor( Color( 200, 200, 200, 255 ) );
	m_pNumberModLabel->SetFont( scheme->GetFont("ItemDescriptionFont_DataModNumber", IsProportional()) );//VerdanaSmall
	m_pNumberModLabel->SetContentAlignment( vgui::Label::a_east );
}

void CWeaponInfoLineLabel::SetInfo( CASWScriptCreatedItem* pItem, int iType )
{
	if ( !pItem )
		return;

	bool bConstantDamage = false;
	bool bShowNumber = true;
	asw_item_scriptfile_data *pScriptData = pItem->GetASWStaticData();
	if ( pScriptData )
	{
		// weapon data script file
		CASW_WeaponInfo* pWepData = ASWEquipmentList()->GetWeaponDataFor( pScriptData->m_pszItemClassname );
		if ( pWepData )
		{
			bConstantDamage = pWepData->m_bConstantDamage;
		}
	}

	SetValue( 0 );
	m_bModdedValue = false;
	m_bIsWepType = false;

	switch ( iType )
	{
	case ASW_WEPDAT_WEPTYPE:
		m_bIsWepType = true;
		m_pStringLabel->SetText( g_pVGuiLocalize->FindSafe( pScriptData->m_pszItemTypeName ) );
		break;
	case ASW_WEPDAT_DAMAGE:
		if ( pItem->IsMeleeWeapon() )
			m_pStringLabel->SetText( g_pVGuiLocalize->FindSafe( "#asw_wepdat_melee" ) );
		else
			m_pStringLabel->SetText( g_pVGuiLocalize->FindSafe( "#asw_wepdat_dps" ) );
		break;
	case ASW_WEPDAT_PROTECTION:
		m_pStringLabel->SetText( g_pVGuiLocalize->FindSafe( "#asw_wepdat_protection" ) );
		break;
	case ASW_WEPDAT_BURN:
		m_pStringLabel->SetText( g_pVGuiLocalize->FindSafe( "#asw_wepdat_burn" ) );
		break;
	case ASW_WEPDAT_FREEZE:
		m_pStringLabel->SetText( g_pVGuiLocalize->FindSafe( "#asw_wepdat_freezing" ) );
		bShowNumber = false;
		break;
	case ASW_WEPDAT_ARC:
		m_pStringLabel->SetText( g_pVGuiLocalize->FindSafe( "#asw_wepdat_electrical" ) );
		break;
	case ASW_WEPDAT_PIERCE:
		m_pStringLabel->SetText( g_pVGuiLocalize->FindSafe( "#asw_wepdat_piercing" ) );
		bShowNumber = false;
		break;
	case ASW_WEPDAT_EXPLOSIVE:
		m_pStringLabel->SetText( g_pVGuiLocalize->FindSafe( "#asw_wepdat_explosive" ) );
		bShowNumber = false;
		break;
	/*case ASW_WEPDAT_CUSTOM1:
		m_pStringLabel->SetText( "Custom" );
		bShowNumber = false;
		break;
	case ASW_WEPDAT_CUSTOM2:
		m_pStringLabel->SetText( "Custom" );
		bShowNumber = false;
		break;*/
	}
	m_pStringLabel->InvalidateLayout( true );

	float flBaseValue = GetBaseWeaponData( pItem, iType );
	float flModValue = GetModifiedWeaponData( pItem, iType );

	SetValue( flModValue );
	
	if ( bShowNumber && !m_bIsWepType )
	{
		int iValue = flModValue;
		bool bInteger = ( iValue == flModValue );

		wchar_t wzValue[10];
		// print the string to our output buffer
		if ( bInteger )
			_snwprintf( wzValue, ARRAYSIZE( wzValue ), L"%d", iValue );
		else
			_snwprintf( wzValue, ARRAYSIZE( wzValue ), L"%.1f", flModValue );

		if ( iType == ASW_WEPDAT_DAMAGE && pItem->IsMeleeWeapon() )
		{
			wchar_t wzPlusValue[16];
			_snwprintf( wzPlusValue, ARRAYSIZE( wzPlusValue ), L"+%s", wzValue );
			m_pNumberLabel->SetText( wzPlusValue );
		}
		else
		{
			int iPellets	= MAX( 1, pItem->GetBaseNumPellets() );
			if ( iPellets > 1 )
			{
				wchar_t wzPelletValue[16];
				_snwprintf( wzPelletValue, ARRAYSIZE( wzPelletValue ), L"x%d", iPellets );
				m_pNumberModLabel->SetText( wzPelletValue );
				m_bHasPellets = true;
			}
			else
			{
				m_bHasPellets = false;
			}

			m_pNumberLabel->SetText( wzValue );
		}

		if ( flModValue != flBaseValue )
			m_bModdedValue = true;
	}

	m_pNumberLabel->InvalidateLayout( true );
	m_pNumberLabel->SetVisible( bShowNumber && !m_bIsWepType );
	//m_pNumberModLabel->SizeToContents();
	m_pNumberModLabel->InvalidateLayout( true );
	m_pNumberModLabel->SetVisible( bShowNumber && !m_bIsWepType && m_bHasPellets );
	m_pIconImage->SetImage( GetIconImageName( pItem, iType ) );
	m_pIconImage->SetDrawColor( GetIconColor( pItem, iType ) );
	m_pIconImage->SetVisible( !m_bIsWepType );
}

float CWeaponInfoLineLabel::GetBaseWeaponData( CASWScriptCreatedItem* pItem, int iType )
{
	if ( !pItem )
		return 0;

	switch ( iType )
	{
	case ASW_WEPDAT_WEPTYPE:
		return 1;
	case ASW_WEPDAT_DAMAGE:
		if ( pItem->IsMeleeWeapon() )
			return pItem->GetBaseDamage();
		else
			return ASWGameRules()->GetBaseWeaponDPS( pItem );
	case ASW_WEPDAT_PROTECTION:
		return pItem->GetBaseArmorValue();
	case ASW_WEPDAT_BURN:
		return pItem->GetBaseBurnDamage() * pItem->GetBaseBurnDuration();
	case ASW_WEPDAT_FREEZE:
		return pItem->GetBaseFreezing();
	case ASW_WEPDAT_ARC:
		return pItem->GetBaseElectricDamage();
	case ASW_WEPDAT_PIERCE:
		return pItem->GetBasePiercing();
	case ASW_WEPDAT_EXPLOSIVE:
		return pItem->GetBaseExploding();
	//case ASW_WEPDAT_CUSTOM1:
	//	return 1;
	//case ASW_WEPDAT_CUSTOM2:
	//	return 1;
	}

	return 0;
}

float CWeaponInfoLineLabel::GetModifiedWeaponData( CASWScriptCreatedItem* pItem, int iType )
{
	if ( !pItem )
		return 0;

	switch ( iType )
	{
	case ASW_WEPDAT_WEPTYPE:
		return 1;
	case ASW_WEPDAT_DAMAGE:
		if ( pItem->IsMeleeWeapon() )
		{
			float flModDam = pItem->GetAppliedAttributeValue( pItem->GetBaseDamage(), "mod_damage" );
			float flMeleeDam = pItem->GetAppliedAttributeValue( flModDam, "mod_melee_damage" );
			flMeleeDam = pItem->GetAppliedAttributeValue( flMeleeDam, "mod_melee_damage_scale" );

			return flMeleeDam;
		}
		else
			return ASWGameRules()->GetModifiedWeaponDPS( pItem );
	case ASW_WEPDAT_PROTECTION:
		return pItem->GetAppliedAttributeValue( pItem->GetBaseArmorValue(), "mod_armor" );
	case ASW_WEPDAT_BURN:
		return pItem->GetBaseBurnDamage() * pItem->GetBaseBurnDuration();
	case ASW_WEPDAT_FREEZE:
		return pItem->GetBaseFreezing();
	case ASW_WEPDAT_ARC:
		return pItem->GetBaseElectricDamage();
	case ASW_WEPDAT_PIERCE:
		return pItem->GetBasePiercing();
	case ASW_WEPDAT_EXPLOSIVE:
		return pItem->GetBaseExploding();
	//case ASW_WEPDAT_CUSTOM1:
	//	return 1;
	//case ASW_WEPDAT_CUSTOM2:
	//	return 1;
	}

	return 0;
}

/*
float CWeaponInfoLineLabel::GetWeaponDPS( float flDamage, float flFireRate, float flReloadTime, float flMaxClip, float flPellets )
{
	float flTotalTime = ((flMaxClip*flFireRate) + flReloadTime);
	float fltemp = ( (flMaxClip*flPellets) / flTotalTime ) * flDamage;

	//int round = fltemp * 10;
	//float flDPS = round / 10;

	return fltemp;
}

// TODO: move these to game code
float CWeaponInfoLineLabel::GetBaseWeaponDPS( CASWScriptCreatedItem* pItem )
{
	if ( !pItem )
		return 0;

	float flDamage		= pItem->GetBaseDamage();
	float flFireRate	= MAX( 0.01, pItem->GetBaseFireRate() );
	float flReloadTime	= MAX( 0.01, pItem->GetBaseReloadTime() );
	float flMaxClip		= MAX( 1, pItem->GetBaseMaxClip1() );
	float flPellets		= MAX( 1, pItem->GetBaseNumPellets() );

	return GetWeaponDPS( flDamage, flFireRate, flReloadTime, flMaxClip, flPellets );	
}

float CWeaponInfoLineLabel::GetModifiedWeaponDPS( CASWScriptCreatedItem* pItem )
{
	if ( !pItem )
		return 0;

	float flDamage = pItem->GetAppliedAttributeValue( pItem->GetBaseDamage(), "mod_damage" );
	// this code is duplicated from ApplyExtraWeaponDamage
	// TODO: make it so we don't have to duplicate this code and we can call one fuction to get the total damage

	float flStartDamage = flDamage;

	// this is the number that we want to mod
	float flModdedDamage = pItem->GetAppliedAttributeValue( flStartDamage, "mod_fire_damage" );
	if ( flModdedDamage > flStartDamage )
		flDamage += flModdedDamage - flStartDamage;

	flModdedDamage = pItem->GetAppliedAttributeValue( flStartDamage, "mod_electric_damage" );
	if ( flModdedDamage > flStartDamage )
		flDamage += flModdedDamage - flStartDamage;

	flModdedDamage = pItem->GetAppliedAttributeValue( flStartDamage, "mod_freeze_damage" );
	if ( flModdedDamage > flStartDamage )
		flDamage += flModdedDamage - flStartDamage;

	flModdedDamage = pItem->GetAppliedAttributeValue( flStartDamage, "mod_chem_damage" );
	if ( flModdedDamage > flStartDamage )
		flDamage += flModdedDamage - flStartDamage;

	float flFireRate = MAX( 0.001, pItem->GetAppliedAttributeValue( pItem->GetBaseFireRate(), "mod_fire_rate" ) );
	float flReloadTime = MAX( 0.001, pItem->GetAppliedAttributeValue( pItem->GetBaseReloadTime(), "mod_reload_time" ) );
	float flMaxClip = MAX( 1, pItem->GetAppliedAttributeValue( pItem->GetBaseMaxClip1(), "mod_clip_size" ) );
	float flPellets  = MAX( 1, pItem->GetBaseNumPellets() );

	return GetWeaponDPS( flDamage, flFireRate, flReloadTime, flMaxClip, flPellets );
}
*/

const char *CWeaponInfoLineLabel::GetIconImageName( CASWScriptCreatedItem* pItem, int iType )
{
	if ( !pItem )
	{
		Warning( "Trying to get icon name (ItemDescriptionPanel), but pItem is NULL" );
		return "";
	}

	switch ( iType )
	{
	case ASW_WEPDAT_PROTECTION:
		return "hud/attributes/attrib_icon_armor.vmt";
	case ASW_WEPDAT_DAMAGE:
		if ( pItem->IsMeleeWeapon() )
			return "hud/attributes/attrib_icon_melee.vmt";
		else
			return "hud/attributes/attrib_icon_damage.vmt";
	case ASW_WEPDAT_BURN:
		return "hud/attributes/attrib_icon_ignite.vmt";
	case ASW_WEPDAT_FREEZE:
		return "hud/attributes/attrib_icon_freeze.vmt";
	case ASW_WEPDAT_ARC:
		return "hud/attributes/attrib_icon_electrical.vmt";
	case ASW_WEPDAT_PIERCE:
		return "hud/attributes/attrib_icon_pierce.vmt";
	case ASW_WEPDAT_EXPLOSIVE:
		return "hud/attributes/attrib_icon_explosive.vmt";
	//case ASW_WEPDAT_CUSTOM1:
	//	return "";
	//case ASW_WEPDAT_CUSTOM2:
	//	return "";
	default:
		return "";
	}

	Warning( "Asked for a weapon data icon, but the operator is out of range!" );
	return "";
}

Color CWeaponInfoLineLabel::GetIconColor( CASWScriptCreatedItem* pItem, int iType )
{
	if ( !pItem )
	{
		Warning( "Trying to get icon color (ItemDescriptionPanel), but pItem is NULL" );
		return Color( 255, 255, 255, 255 );
	}

	const char *szAttributeGroup;
	switch ( iType )
	{
	case ASW_WEPDAT_PROTECTION:
		szAttributeGroup = "attrib_armor";
		break;
	case ASW_WEPDAT_DAMAGE:
		if ( pItem->IsMeleeWeapon() )
			szAttributeGroup = "attrib_melee_damage";
		else
			szAttributeGroup = "attrib_damage";
		break;
	case ASW_WEPDAT_BURN:
		szAttributeGroup = "attrib_fire_damage";
		break;
	case ASW_WEPDAT_FREEZE:
		szAttributeGroup = "attrib_freeze_damage";
		break;
	case ASW_WEPDAT_ARC:
		szAttributeGroup = "attrib_electric_damage";
		break;
	case ASW_WEPDAT_PIERCE:
		szAttributeGroup = "attrib_piercing";
		break;
	case ASW_WEPDAT_EXPLOSIVE:
		szAttributeGroup = "attrib_explosive";
		break;
	default:
		szAttributeGroup = "";
		break;
	}

	return ASWGameRules()->GetAttributeColoring( szAttributeGroup );
}

/////////////////////////////////////////////////////////
//  CWeaponInfoPanel
/////////////////////////////////////////////////////////
CWeaponInfoPanel::CWeaponInfoPanel(vgui::Panel *pParent, const char *szPanelName ) : BaseClass( pParent, szPanelName )
{
	SetMouseInputEnabled( false );

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);	

	for ( int i=0; i<ASW_WEPDAT_LAST; i++ )
	{
		m_InfoLines.AddToTail(new CWeaponInfoLineLabel( this, "WeaponDataLine" ) );
	}
}

void CWeaponInfoPanel::PerformLayout()
{
	BaseClass::PerformLayout();

	int iBorderBuffer = YRES(2);
	int iLineBuffer = YRES(2);
	int iMaxStringWide = YRES(20);
	int iNumLines = 0;
	int iLineHeight = m_InfoLines[0]->GetTall();
	for ( int i=0; i<ASW_WEPDAT_LAST; i++ )
	{
		if ( m_InfoLines[i]->GetValue() > 0 )
		{
			m_InfoLines[i]->SetPos( iBorderBuffer, iLineBuffer+(iLineHeight*iNumLines) );
			iMaxStringWide = MAX( iMaxStringWide, m_InfoLines[i]->GetStringLabel()->GetWide() );
			m_InfoLines[i]->SetVisible( true );
			iNumLines++;
		}
		else
		{
			m_InfoLines[i]->SetVisible( false );
		}
	}
	iMaxStringWide += iLineHeight*6;

	iNumLines = MAX( iNumLines, 3 );

	for ( int i=0; i<ASW_WEPDAT_LAST; i++ )
	{
		m_InfoLines[i]->GetIconImage()->SetPos( iMaxStringWide-iLineHeight-iLineBuffer, 0 );
		m_InfoLines[i]->GetIconImage()->SetSize( iLineHeight, iLineHeight );
		int iNumOffset = 0;
		if ( m_InfoLines[i]->m_bHasPellets )
		{
			// TODO: find out why the NumberModLabel isn't sizing to contents properly
			//iNumOffset = m_InfoLines[i]->GetNumberModLabel()->GetWide(); 
			// for now, just fudge it
			iNumOffset = YRES(7); 
		}

		m_InfoLines[i]->GetNumberLabel()->SetPos( iMaxStringWide-(iLineHeight*5 + YRES(2))-iLineBuffer-iNumOffset, 0 );
		m_InfoLines[i]->GetNumberLabel()->SetWide( iLineHeight*4 );
		m_InfoLines[i]->GetNumberModLabel()->SetPos( iMaxStringWide-(iLineHeight*5 + YRES(2))-iLineBuffer, 0 );
		m_InfoLines[i]->GetNumberModLabel()->SetWide( iLineHeight*4 );
		//m_InfoLines[i]->GetNumberModLabel()->SetBgColor( Color( 255, 255, 255, 128 ));
		m_InfoLines[i]->SetWide( iMaxStringWide );
	}
	SetSize( iMaxStringWide + iBorderBuffer*2, (iLineHeight*iNumLines) + iLineBuffer*(iNumLines-1) );
}

void CWeaponInfoPanel::ApplySchemeSettings( vgui::IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );
	SetPaintBackgroundEnabled( false );
	//SetPaintBackgroundType( 2 );
}

void CWeaponInfoPanel::SetInfo( CASWScriptCreatedItem* pItem )
{
	for ( int i=0; i<ASW_WEPDAT_LAST; i++ )
		m_InfoLines[i]->SetInfo( pItem, i );
}

/////////////////////////////////////////////////////////
//  CCompareLineLabel
/////////////////////////////////////////////////////////
CCompareLineLabel::CCompareLineLabel(vgui::Panel *pParent, const char *szPanelName ) : BaseClass( pParent, szPanelName )
{
	SetMouseInputEnabled( false );

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);	

	m_pCompareLabel = new vgui::Label( this, "LocationLabel", "" );
	m_pCompareImage = new vgui::ImagePanel( this, "CompareImage" );
	m_pCompareImage->SetShouldScaleImage( true );
	m_pAttribIcon = new vgui::ImagePanel( this, "AttribIcon" );
	m_pAttribIcon->SetShouldScaleImage( true );
	m_pBgImage = new vgui::ImagePanel( this, "BgImage" );
	m_pBgImage->SetShouldScaleImage( true );

	m_pCompareLabel->SetMouseInputEnabled( false );
	m_pCompareImage->SetMouseInputEnabled( false );
	m_pAttribIcon->SetMouseInputEnabled( false );
	m_pBgImage->SetMouseInputEnabled( false );

	m_iCompareType = 0;
	m_bIsDPSLabel = false;
	m_iCompareMaxWide = 0;
}

void CCompareLineLabel::PerformLayout()
{
	BaseClass::PerformLayout();

	m_pCompareLabel->SizeToContents();
	if ( m_iCompareMaxWide > 0 )
		m_pCompareLabel->SetWide( m_iCompareMaxWide );
	m_pCompareLabel->InvalidateLayout(true);
}

void CCompareLineLabel::ApplySchemeSettings( vgui::IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );
	SetPaintBackgroundEnabled( true );
	SetPaintBackgroundType( 2 );
}

void CCompareLineLabel::SetupCompareLineLayout( bool bIsCompare )
{
	if ( !bIsCompare )
		m_iCompareMaxWide = 0;

	int iconheight = GetCompareLabel()->GetTall();
	GetCompareImage()->SetSize( iconheight, iconheight );
	GetAttributeIcon()->SetSize( iconheight, iconheight );
	GetAttributeIcon()->SetPos( iconheight, 0 );

	if ( GetCompareType() == ASW_ATTR_COMPARE_GREATER || GetCompareType() == ASW_ATTR_COMPARE_LESS || GetCompareType() == ASW_ATTR_COMPARE_EQUALS )
	{
		GetCompareImage()->SetImage( GetCompareIconName() );
		GetCompareImage()->SetVisible( true );	
	}
	else
		GetCompareImage()->SetVisible( false );

	int extraheight = 0;
	int dpsoffset_y = 0;
	if ( m_bIsDPSLabel )
	{
		iconheight /= 2;
		extraheight = iconheight*2;
		dpsoffset_y = GetCompareLabel()->GetTall()/2;
	}
	SetSize( GetCompareLabel()->GetWide() + (iconheight*2),  GetCompareLabel()->GetTall() + extraheight );

	GetCompareImage()->SetPos( 0, dpsoffset_y );
	GetCompareLabel()->SetPos( (iconheight*2) + YRES(3), dpsoffset_y );
	InvalidateLayout(true);
}

void CCompareLineLabel::SetupCompareLineLayoutPost( int max_wide, int max_wide_attr, bool bIsComparingToActive, bool bIsCompareActive )
{
	if ( bIsCompareActive )
		m_iCompareMaxWide = max_wide - YRES(19);
	else	
		m_iCompareMaxWide = 0;

	int iBgWidth = YRES( 90 );
	int iconsize = GetTall();
	GetBgImage()->SetSize( iBgWidth, iconsize );
	// reduce the size for dps label because our bg is larger
	if ( m_bIsDPSLabel )
		iconsize /= 2;

	SetWide( max_wide );
	if ( bIsComparingToActive )
	{
		GetAttributeIcon()->SetPos( MAX( 0, max_wide - max_wide_attr ) + YRES(1), 0 );
		int dpsoffset_y = (GetTall()-GetCompareLabel()->GetTall())/2;
		if ( m_bIsDPSLabel )
			iconsize = 0;

		GetCompareLabel()->SetPos( MAX( 0, max_wide - max_wide_attr ) + iconsize + YRES(3), dpsoffset_y );
		GetCompareImage()->SetPos( GetWide() - GetCompareLabel()->GetTall(), dpsoffset_y );
		GetBgImage()->SetPos( max_wide - iBgWidth, 0 );

		GetBgImage()->SetImage( "hud/tooltip/attrib_bg_glow_L.vmt" );
	}
	else
	{
		GetBgImage()->SetImage( "hud/tooltip/attrib_bg_glow_R.vmt" );
		GetBgImage()->SetPos( 0, 0 );
	}

	if ( bIsCompareActive )
	{
		GetCompareLabel()->SetWide( m_iCompareMaxWide );
		GetCompareLabel()->InvalidateLayout(true);
	}

	InvalidateLayout(true);
}

void CCompareLineLabel::SetAttribute( CScriptCreatedAttribute *pAttribute )
{
	if ( !pAttribute )
		return;

	GetCompareLabel()->SetText( pAttribute->GetDescription() );

	attribute_scriptfile_data *pData =	pAttribute->GetStaticData();
	const char *pszIconString = pData->pKVAttribute->GetString( "attribute_icon", "attrib_icon_unknown" );

	GetAttributeIcon()->SetImage( VarArgs( "hud/attributes/%s.vmt ", pszIconString ) );
	GetAttributeIcon()->SetDrawColor( ASWGameRules()->GetAttributeColoring( pAttribute ) );
	//g_pGameRules->GetNextBestWeapon(this, pCurrent);
	//GetAttributeColoring
}

const char *CCompareLineLabel::GetCompareIconName( void )
{
	switch ( m_iCompareType )
	{
	case ASW_ATTR_COMPARE_NONE:
		return "hud/tooltip/attrib_icon_dot";

	case ASW_ATTR_COMPARE_GREATER:
		return "hud/tooltip/icon_compare_increase";

	case ASW_ATTR_COMPARE_LESS:
		return "hud/tooltip/icon_compare_decrease";

	case ASW_ATTR_COMPARE_ADD:
		return "hud/tooltip/attrib_icon_dot";  //"hud/tooltip/icon_compare_add";

	case ASW_ATTR_COMPARE_REMOVE:
		return "hud/tooltip/attrib_icon_dot";  //"hud/tooltip/icon_compare_remove";

	case ASW_ATTR_COMPARE_EQUALS:
		return "hud/tooltip/icon_compare_equals";

	default:
		Warning( "Asked for a compare icon, but the operator is out of range!" );
		return "";
	}
}

/////////////////////////////////////////////////////////
//  CItemLevelLineLabel
/////////////////////////////////////////////////////////
CItemLevelLineLabel::CItemLevelLineLabel(vgui::Panel *pParent, const char *szPanelName ) : BaseClass( pParent, szPanelName )
{
	SetMouseInputEnabled( false );

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);	

	m_pLevelLabel = new vgui::Label( this, "ItemLevelLabel", "" );
	m_pQualityLabel = new vgui::Label( this, "ItemQualityLabel", "" );
	m_pMedicIcon = new vgui::ImagePanel( this, "ItemMedicIcon" );
	m_pMedicIcon->SetShouldScaleImage( true );
	m_pSWIcon = new vgui::ImagePanel( this, "ItemSWIcon" );
	m_pSWIcon->SetShouldScaleImage( true );
	m_pNCOIcon = new vgui::ImagePanel( this, "ItemNCOIcon" );
	m_pNCOIcon->SetShouldScaleImage( true );
	m_pTechIcon = new vgui::ImagePanel( this, "ItemTechIcon" );
	m_pTechIcon->SetShouldScaleImage( true );

	m_pMedicIcon->SetMouseInputEnabled( false );
	m_pSWIcon->SetMouseInputEnabled( false );
	m_pNCOIcon->SetMouseInputEnabled( false );
	m_pTechIcon->SetMouseInputEnabled( false );

	m_iLabelWidth = YRES( 40 );
	m_bIsAmmo = false;
	m_bMeetsLevel = true;
	m_bIsLoadoutCompareActive = false;
}

void CItemLevelLineLabel::PerformLayout()
{
	BaseClass::PerformLayout();

	m_pQualityLabel->SizeToContents();
	m_pQualityLabel->InvalidateLayout(true);

	int iTall = m_pQualityLabel->GetTall();
	int iIndentMin = 0;
	int iPad = YRES(2);
	int iMaxTall = iTall + (iPad*2);
	int iIconPos = iMaxTall/2 - (iTall + iPad)/2;
	int iIconWidth = iTall + iPad;

	m_pQualityLabel->SetPos( 0, iIconPos+YRES(1) );
	
	iIndentMin += m_pQualityLabel->GetWide() + YRES( 6 );

	m_pLevelLabel->SizeToContents();
	m_pLevelLabel->SetPos( iIndentMin, iIconPos+YRES(1) );
	m_pLevelLabel->InvalidateLayout( true );

	int iClassPad = YRES(3);
	if ( m_bIsAmmo )
		iIndentMin += iIconWidth*2;
	else
		iIndentMin += m_pLevelLabel->GetWide() + iPad*3;

	if ( m_bIsLoadoutCompareActive )
	{
		m_iLabelWidth = MAX( iIndentMin, m_iLabelWidth );
		m_pTechIcon->SetVisible( false );
		m_pNCOIcon->SetVisible( false );
		m_pSWIcon->SetVisible( false );
		m_pMedicIcon->SetVisible( false );
	}
	else
	{
		iIndentMin += iIconWidth*4 + iClassPad*3;
		m_iLabelWidth = MAX( iIndentMin, m_iLabelWidth );

		m_pTechIcon->SetImage( "class_icons/tech_engineer.vmt" );
		m_pNCOIcon->SetImage( "class_icons/officer.vmt" );
		m_pSWIcon->SetImage( "class_icons/special_weapons.vmt" );
		m_pMedicIcon->SetImage( "class_icons/medic.vmt" );

		int iIndentMax = m_iLabelWidth - (iIconWidth + iPad*3);
		m_pTechIcon->SetBounds( iIndentMax, iIconPos, iIconWidth, iIconWidth );

		iIndentMax -= iClassPad + iIconWidth;
		m_pNCOIcon->SetBounds( iIndentMax, iIconPos, iIconWidth, iIconWidth  );

		iIndentMax -= iClassPad + iIconWidth;
		m_pSWIcon->SetBounds( iIndentMax, iIconPos, iIconWidth, iIconWidth  );

		iIndentMax -= iClassPad + iIconWidth;
		m_pMedicIcon->SetBounds( iIndentMax, iIconPos, iIconWidth, iIconWidth  );

		m_pTechIcon->SetVisible( true );
		m_pNCOIcon->SetVisible( true );
		m_pSWIcon->SetVisible( true );
		m_pMedicIcon->SetVisible( true );
	}


	SetSize( m_iLabelWidth, iTall + (iPad*2) );
}

void CItemLevelLineLabel::ApplySchemeSettings( vgui::IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );
	SetPaintBackgroundEnabled( false );
	//SetPaintBackgroundType( 2 );

	if ( m_bMeetsLevel )
		m_pLevelLabel->SetFgColor(Color(160,160,160,255));
	else
		m_pLevelLabel->SetFgColor(Color(255,32,32,255));
	m_pLevelLabel->SetFont( scheme->GetFont("ItemDescriptionFont", IsProportional()) );//VerdanaSmall
	m_pLevelLabel->SetContentAlignment( vgui::Label::a_center );

	m_pQualityLabel->SetFgColor(Color(255,255,255,255));
	m_pQualityLabel->SetFont( scheme->GetFont("ItemDescriptionFont", IsProportional()) );//VerdanaSmall
	m_pQualityLabel->SetContentAlignment( vgui::Label::a_center );
}

void CItemLevelLineLabel::SetLevelLineMaxWide( int max_wide )
{
	m_iLabelWidth = max_wide;
	InvalidateLayout(true);
}

void CItemLevelLineLabel::SetLevel( int iLevel, bool bMeetsLevel, bool bIsLoadoutCompareActive )
{
	m_bMeetsLevel = bMeetsLevel;
	m_bIsLoadoutCompareActive = bIsLoadoutCompareActive;

	static wchar_t wszLevel_buffer[512];
	if ( m_bMeetsLevel )
		_snwprintf( wszLevel_buffer, sizeof( wszLevel_buffer ), L"" );
	else if ( m_bIsLoadoutCompareActive )
		_snwprintf( wszLevel_buffer, sizeof( wszLevel_buffer ), L"Req. Rank %d", iLevel ); // TODO: LOCALIZE!
	else
		_snwprintf( wszLevel_buffer, sizeof( wszLevel_buffer ), L"Requires Rank %d", iLevel );

	m_pLevelLabel->SetText( wszLevel_buffer );

	//m_pLevelLabel->SetText( VarArgs( "%d", iLevel ) );
}

void CItemLevelLineLabel::SetQuality( int iQuality )
{
	wchar_t* wszQuality = L"";
	switch ( iQuality )
	{
	case AE_RARITY1: 
		{ 
			wszQuality = g_pVGuiLocalize->Find( "#item_common" );
			//m_pItemLevelBgImage->SetDrawColor(Color(35,214,250,255)); 
			m_pQualityLabel->SetFgColor(Color(35,214,250,255)); 
			break;
		}
	case AE_RARITY2: 
		{
			wszQuality = g_pVGuiLocalize->Find( "#item_rare" );
			//m_pItemLevelBgImage->SetDrawColor(Color(0,255,0,255)); 
			m_pQualityLabel->SetFgColor(Color(0,255,0,255)); 
			break;
		}
	case AE_UNIQUE: 
		{
			wszQuality = g_pVGuiLocalize->Find( "#item_unique" );
			//m_pItemLevelBgImage->SetDrawColor(Color(255,255,0,255)); 
			m_pQualityLabel->SetFgColor(Color(255,255,0,255)); 
			break;
		}
	default: 
		{
			wszQuality = g_pVGuiLocalize->Find( "#item_normal" );
			//m_pItemLevelBgImage->SetDrawColor(Color(160,160,160,255));
			m_pQualityLabel->SetFgColor(Color(160,160,160,255));
			break;
		}
	}

	m_pQualityLabel->SetText( wszQuality );
}

void CItemLevelLineLabel::SetClassCanUse( CASWScriptCreatedItem* pScriptCreatedItem )
{
	if ( !pScriptCreatedItem )
		return;
	//asw_item_scriptfile_data *pScriptData = pScriptCreatedItem->GetASWStaticData();
	ASW_Marine_Class iThisMarineClass = MARINE_CLASS_UNDEFINED;
	CASW_Marine_Profile *pProfile = ASWPersistentMarines()->GetCurrentPersistentMarine();
	if ( pProfile )
		iThisMarineClass = pProfile->GetMarineClass();

	bool bCanUse = pScriptCreatedItem->IsUsableByMarineClass( pProfile );

	m_pNCOIcon->SetDrawColor( Color( 100, 100, 100, 230 ) );
	m_pSWIcon->SetDrawColor( Color( 100, 100, 100, 230 ) );
	m_pMedicIcon->SetDrawColor( Color( 100, 100, 100, 230 ) );
	m_pTechIcon->SetDrawColor( Color( 100, 100, 100, 230 ) );

	/*
	MARINE_CLASS_UNDEFINED = -1,
	MARINE_CLASS_NCO = 0,
	MARINE_CLASS_SPECIAL_WEAPONS,
	MARINE_CLASS_MEDIC,
	MARINE_CLASS_TECH,
	*/
	if ( pScriptCreatedItem->IsUsableByMarineClass( MARINE_CLASS_NCO ) )
	{
		if ( !bCanUse && iThisMarineClass != MARINE_CLASS_NCO )
			m_pNCOIcon->SetDrawColor( Color( 255, 32, 32, 255 ) );
		else
			m_pNCOIcon->SetDrawColor( Color( 255, 255, 255, 255 ) );
	}

	if ( pScriptCreatedItem->IsUsableByMarineClass( MARINE_CLASS_SPECIAL_WEAPONS ) )
	{
		if ( !bCanUse && iThisMarineClass != MARINE_CLASS_SPECIAL_WEAPONS )
			m_pSWIcon->SetDrawColor( Color( 255, 32, 32, 255 ) );
		else
			m_pSWIcon->SetDrawColor( Color( 255, 255, 255, 255 ) );
	}

	if ( pScriptCreatedItem->IsUsableByMarineClass( MARINE_CLASS_MEDIC ) )
	{
		if ( !bCanUse && iThisMarineClass != MARINE_CLASS_MEDIC )	
			m_pMedicIcon->SetDrawColor( Color( 255, 32, 32, 255 ) );
		else
			m_pMedicIcon->SetDrawColor( Color( 255, 255, 255, 255 ) );
	}

	if ( pScriptCreatedItem->IsUsableByMarineClass( MARINE_CLASS_TECH ) )
	{
		if ( !bCanUse && iThisMarineClass != MARINE_CLASS_TECH )	
			m_pTechIcon->SetDrawColor( Color( 255, 32, 32, 255 ) );
		else
			m_pTechIcon->SetDrawColor( Color( 255, 255, 255, 255 ) );
	}
}

void CItemLevelLineLabel::SetIsAmmo( bool bIsAmmo )
{
	m_bIsAmmo = bIsAmmo;
	m_pLevelLabel->SetVisible( !bIsAmmo );
	m_pQualityLabel->SetVisible( !bIsAmmo );
}

//{ m_bIsAmmo = bIsAmmo; }

//////////////////////////////////////////////////////////////
// CItemDescriptionPanel
//////////////////////////////////////////////////////////////
CItemDescriptionPanel::CItemDescriptionPanel(vgui::Panel *pParent, const char *szPanelName ) : BaseClass( pParent, szPanelName )
{
	SetWorldPositionCurrentFrame( true );
	SetMouseInputEnabled( false );
	m_bShowLocation = false;
	m_bShowTitle = true;
	m_hWeapon = NULL;
	m_bIsAmmo = false;
	m_bIsSuitUpgrade = false;
	m_bConsumable = false;
	m_bDoesDamage = false;
	m_bCanUseItem = true;
	m_bMeetsLevel = true;
	m_bGrowUpwards = true;
	m_bIsCompareActive = false;
	m_bIsCompareNew = false;
	m_bModdedDPS = false;
	m_bIsIdentified = true;
	m_bForceIdentified = false;
	m_bIsLoadoutCompareActive = false;
	m_bShowCostValue = true;
	m_bShowDropMessage = false;
	m_bIsInStore = false;
	m_GlobalIndex = INVALID_ITEM_ID;
	m_GlobalIndexCompare = INVALID_ITEM_ID;
	m_vecComparePanelPos = Vector( 0, 0, 0 );

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);	

	m_pLocationLabel = new vgui::Label( this, "LocationLabel", "" );
	m_pTitleLabelGlow = new vgui::Label( this, "TitleLabelGlow", "" );
	m_pTitleLabel = new vgui::Label( this, "TitleLabel", "" );
	m_pCountLabel = new vgui::Label( this, "CountLabel", "" );

	m_pItemLevelLabel = new vgui::Label( this, "ItemLevelLabel", "" );
	m_pItemLevelBgImage = new vgui::ImagePanel( this, "ItemLevelBgImage" );
	m_pItemLevelBgImage->SetShouldScaleImage( true );
	m_pItemLevelBgImage->SetMouseInputEnabled( false );

	m_pInfoPanelBG_R = new vgui::ImagePanel( this, "InfoPanelBG_R" );
	m_pInfoPanelBG_R->SetShouldScaleImage( true );
	m_pInfoPanelBG_L = new vgui::ImagePanel( this, "InfoPanelBG_L" );
	m_pInfoPanelBG_L->SetShouldScaleImage( true );

	m_InfoPanel = new CWeaponInfoPanel( this, "WeaponInfoPanel" );

	m_pItemModelPanel = new CASW_Model_Panel( this, "ItemModelPanel" );
	m_pItemModelPanel->SetMDL( "models/weapons/autogun/autogun.mdl" );
	//m_pItemModelPanel->SetMDL( MDLHANDLE_INVALID );
	m_pItemModelPanel->m_bShouldPaint = false;
	m_pItemModelPanel->SetMouseInputEnabled( false );

	m_pCompanyNameLabel = new vgui::Label( this, "CompanyName", "" );

	m_pRestrictionLabelGlow = new vgui::Label( this, "TitleLabelGlow", "" );
	m_pRestrictionLabel = new vgui::Label( this, "TitleLabel", "" );

	/*
	for ( int i=0; i<ASW_MAX_WEAPON_DATA_LINES; i++ )
	{
		m_DataLines.AddToTail(new CCompareLineLabel( this, "WeaponDataLine" ) );
	}
	*/

	for ( int i=0; i<ASW_MAX_ATTRIBUTES_ON_ITEM; i++ )
	{
		m_AttributeLines.AddToTail(new CCompareLineLabel( this, "CompareLineLabel" ) );
	}

	m_pQualityRequiredLabel = new CItemLevelLineLabel( this, "ItemLevelLineLabel" );
	m_pConsumableLabel = new vgui::Label( this, "ConsumableLabel", "#consumable" );
	//m_pDPSLabel = new CCompareLineLabel( this, "DPSLineLabel" );
	//m_pDPSLabel->SetIsDPSPanel( true );

	m_pValueLabel = new vgui::Label( this, "ValueLabel", "" );

	m_pCompareDarkenPanel = new vgui::Panel( this, "CompareDarkenPanel" ); 
	m_pCompareDarkenPanel->SetMouseInputEnabled( false );

	m_iAnchorX = m_iAnchorY = 0;
	m_iHeight = m_iWidth = 0;
	m_iBGAlpha = 0;
	m_iQuality = AE_NORMAL;

	m_iNumAttributes = 0;
	m_iNumActiveLines = 0;
	m_iNumActiveDataLines = 0;

	SetZPos( 2 );
}

void CItemDescriptionPanel::UpdateLabels( CASWScriptCreatedItem* pScriptCreatedItem )
{
	//m_bClassRestriction = false;
	//bool bMeetsLevel = true;

	CASW_Weapon *pWeapon = m_hWeapon.Get();
	if ( pWeapon )
	{
		pScriptCreatedItem = static_cast<CASWScriptCreatedItem*>( pWeapon->GetAttributeContainer() ? pWeapon->GetAttributeContainer()->GetItem() : NULL );
		
		C_ASW_Marine *pMarine = C_ASW_Marine::GetLocalMarine();
		if ( pMarine && pMarine->GetMarineResource() )
		{
			m_bShowLocation = pMarine->GetActiveASWWeapon() == pWeapon;

			m_bMeetsLevel = pMarine->GetMarineProfile()->GetLevel() >= pScriptCreatedItem->GetRequiredLevel();

			C_ASW_Marine_Resource *pMR = pMarine->GetMarineResource();
			m_bCanUseItem = pScriptCreatedItem->IsUsableByMarineClass( pMR );
		}

		// set whether the item is identified or not
		m_bIsIdentified = pWeapon->IsIdentified();
	}
	else
	{
		m_bIsLoadoutCompareActive = m_bIsCompareActive;
		m_bShowLocation = m_bIsCompareActive;

		m_bCanUseItem = true;
		if ( asw_persistent_marines.GetBool() && pScriptCreatedItem && pScriptCreatedItem->GetASWStaticData() )
		{
			//const char *szItemClass = pScriptCreatedItem->GetASWStaticData()->m_pszItemClassname;
			CASW_Marine_Profile *pProfile = ASWPersistentMarines()->GetCurrentPersistentMarine();
			if ( pProfile )
			{
				m_bCanUseItem = pScriptCreatedItem->IsUsableByMarineClass( pProfile );
				m_bMeetsLevel = pProfile->GetLevel() >= pScriptCreatedItem->GetRequiredLevel();
			}
		}
	}

	if ( !pScriptCreatedItem )
	{
		m_pLocationLabel->SetText("");
		m_pTitleLabel->SetText("");
		m_pTitleLabelGlow->SetText("");
		m_pRestrictionLabel->SetText("");
		m_pRestrictionLabelGlow->SetText("");
		m_pCountLabel->SetText("");
		//m_pItemModelPanel->SetMDL( MDLHANDLE_INVALID );
		m_pItemModelPanel->m_bShouldPaint = false;
		m_bIsAmmo = false;
		m_bCanUseItem = true;
		m_bShowLocation = false;
		m_bIsCompareActive = false;
		m_bIsCompareNew = false;
		m_bModdedDPS = false;
		m_bIsIdentified = true;
		m_iNumAttributes = 0;
		m_iNumActiveLines = 0;
		m_iNumActiveDataLines = 0;
		InvalidateLayout();
		return;
	}
	
	m_bModdedDPS = false;
	/*
	for ( int i=0; i<ASW_MAX_WEAPON_DATA_LINES; i++ )
	{
		m_DataLines[i]->SetCompareType( ASW_ATTR_COMPARE_BLANK );
		m_DataLines[i]->GetCompareLabel()->SetText( "" );
	}
	*/

	m_iNumActiveDataLines = 0;
	if ( pScriptCreatedItem )
	{
		asw_item_scriptfile_data *pScriptData = pScriptCreatedItem->GetASWStaticData();
		if ( pScriptData )
		{
			m_bIsAmmo = pScriptCreatedItem->IsAmmo();
			m_bDoesDamage  = pScriptCreatedItem->GetBaseDamage() > 0;
			m_bIsSuitUpgrade = pScriptCreatedItem->IsSuitUpgrade();

			m_pItemLevelLabel->SetText( VarArgs( "%d", pScriptCreatedItem->GetItemLevel() ) );

			// show what classes can use
			m_pQualityRequiredLabel->SetClassCanUse( pScriptCreatedItem );

			// weapon data script file
			CASW_WeaponInfo* pWepData = ASWEquipmentList()->GetWeaponDataFor( pScriptData->m_pszItemClassname );
			if ( pWepData )
			{
				m_bConsumable = pWepData->m_bIsConsumable;
			
				if ( m_bDoesDamage || m_bIsSuitUpgrade )
				{
					m_InfoPanel->SetInfo( pScriptCreatedItem );
				}
			}	
		}

		if ( !m_bCanUseItem )
		{
			m_pRestrictionLabel->SetText( g_pVGuiLocalize->FindSafe( "#asw_class_cannot_use" ) );
			m_pRestrictionLabelGlow->SetText( g_pVGuiLocalize->FindSafe( "#asw_class_cannot_use" ) );
			/*
			wchar_t wszText[ 128 ];
			if ( ASWGameRules()->GetClassRestrictMessage( pScriptCreatedItem, wszText, sizeof( wszText ) ) )
			{
				//m_bClassRestriction = true;
				//m_pClassRestrictionLabel->SetText( wszText );
			}
			*/
		}
		else if ( !m_bMeetsLevel )
		{
			m_pRestrictionLabel->SetText( g_pVGuiLocalize->FindSafe( "#asw_too_low_level_to_use" ) );
			m_pRestrictionLabelGlow->SetText( g_pVGuiLocalize->FindSafe( "#asw_too_low_level_to_use" ) );
			/*
			const char *pszRestrictText = ASWGameRules()->GetEquipDenialMessage();
			if ( Q_strcmp( pszRestrictText, "" ) != 0 )
			{
				//m_bClassRestriction = true;
				//m_pClassRestrictionLabel->SetText( pszRestrictText );
			}
			*/
		}

		if ( m_bIsSuitUpgrade )
		{
			m_pItemModelPanel->SetMDL( pScriptCreatedItem->GetPlayerDisplayModel() );
			m_pItemModelPanel->SetSkin( pScriptCreatedItem->GetPlayerModelSkin() );
		}
		else
		{
			m_pItemModelPanel->SetMDL( pScriptCreatedItem->GetInventoryModel() );
			m_pItemModelPanel->SetSkin( pScriptCreatedItem->GetInventoryModelSkin() );
		}
		m_pItemModelPanel->SetModelAnim( m_pItemModelPanel->FindAnimByName( "idle" ) );

		m_iNumAttributes = pScriptCreatedItem->GetNumAttributes();
		m_iNumActiveLines = 0;

		// blank out all the lines first before we set them up
		//m_pDPSLabel->SetCompareType( ASW_ATTR_COMPARE_BLANK );

		for ( int i=0; i<ASW_MAX_ATTRIBUTES_ON_ITEM; i++ )
		{
			m_AttributeLines[i]->SetCompareType( ASW_ATTR_COMPARE_BLANK );
			m_AttributeLines[i]->GetCompareLabel()->SetText( "" );
		}

		m_pTitleLabel->SetText( GetItemName( pScriptCreatedItem ) );
		m_pTitleLabelGlow->SetText( GetItemName( pScriptCreatedItem ) );

		m_pCompanyNameLabel->SetText( GetItemCompanyName( pScriptCreatedItem ) );

		// here is where we do the comparison if we need to
		//CompareDPSLines( pScriptCreatedItem );
		SetAttributeLines( pScriptCreatedItem );
		
		m_iQuality = pScriptCreatedItem->GetItemQuality();

		m_pQualityRequiredLabel->SetLevel( pScriptCreatedItem->GetRequiredLevel(), m_bMeetsLevel, m_bIsLoadoutCompareActive );

		m_bShowCostValue = (m_bIsIdentified || m_bForceIdentified) && !m_bIsAmmo;
		m_bShowDropMessage = !( m_bIsIdentified || m_bForceIdentified ) && pWeapon && pWeapon->GetOwner();

		if ( m_bIsAmmo )
		{
			C_ASW_Ammo *pAmmo = dynamic_cast<C_ASW_Ammo*>( pWeapon );
			if ( pAmmo )
			{
				m_pCountLabel->SetText( VarArgs( "Clips: %d", pAmmo->GetClipCount() ) ); //TODO: Localize!
			}
		}

		if ( m_bShowLocation )
		{
			m_pLocationLabel->SetText( "Currently Equipped" );  // TODO - LOCALIZE!!
		}

		if ( m_bShowDropMessage )
		{
			m_pValueLabel->SetText( "RIGHT CLICK TO DROP ITEM" );			// TODO: Localize
		}
		else if ( m_bShowCostValue )
		{
			//char szBuff[ 32 ];
			//Q_snprintf( szBuff, sizeof( szBuff ), "Value = $%i", iSellAmount ); // TODO: Localize me!
			//m_pSellItemValueLabel->SetText( szBuff );

			if ( m_bIsInStore )
			{
				m_pValueLabel->SetText( VarArgs( "Cost: %d.  RIGHT CLICK TO PURCHASE ITEM", pScriptCreatedItem->GetItemCost( true ) ) );			// TODO: Localize
			}
			else
			{
				C_ASW_Item_Store *pStore = GetLocalItemStore();
				if ( pStore )
				{
					m_pValueLabel->SetText( VarArgs( "Value: %d.  RIGHT CLICK TO SELL ITEM", pScriptCreatedItem->GetItemCost( false ) ) );		// TODO: Localize
				}
				else
				{
					m_pValueLabel->SetText( VarArgs( "Value: %d", pScriptCreatedItem->GetItemCost( false ) ) );		// TODO: Localize
				}
			}
		}
	}
	else
	{
		m_pLocationLabel->SetText("");
		m_pTitleLabel->SetText("");
		m_pTitleLabelGlow->SetText("");
		m_pRestrictionLabel->SetText("");
		m_pRestrictionLabelGlow->SetText("");
		m_pCountLabel->SetText("");
		m_bIsCompareActive = false;
		m_bIsCompareNew = false;
		m_bDoesDamage = false;
		m_bIsSuitUpgrade = false;
		m_iQuality = AE_NORMAL;
	}
	
	m_pLocationLabel->SetVisible( m_bShowLocation );
	m_pTitleLabel->SetVisible( m_bShowTitle );
	m_pTitleLabelGlow->SetVisible( m_bShowTitle );
	m_pRestrictionLabel->SetVisible( !m_bMeetsLevel || !m_bCanUseItem );
	m_pRestrictionLabelGlow->SetVisible( !m_bMeetsLevel || !m_bCanUseItem );
	m_pItemLevelLabel->SetVisible( m_bShowTitle && !m_bIsAmmo );
	m_pItemLevelBgImage->SetVisible( m_bShowTitle && !m_bIsAmmo );
	m_pQualityRequiredLabel->SetVisible( true );		// m_iQuality > 0 && 
	m_pQualityRequiredLabel->SetIsAmmo( m_bIsAmmo );
	m_pConsumableLabel->SetVisible( m_bConsumable );
	//m_pDPSLabel->SetVisible( m_bDoesDamage && ( m_bIsIdentified || m_bForceIdentified ) );
	m_pCountLabel->SetVisible( m_bIsAmmo );
	
	bool bShowInfoR = (m_bIsIdentified || m_bForceIdentified) && (m_bDoesDamage || m_bIsSuitUpgrade);
	bool bShowInfoL = (m_bIsIdentified || m_bForceIdentified) && (m_bDoesDamage || m_bIsSuitUpgrade) && !m_bIsLoadoutCompareActive;
		//m_bIsSuitUpgrade

	m_InfoPanel->SetVisible( bShowInfoR );
	m_pItemModelPanel->m_bShouldPaint = ( bShowInfoL || !m_bIsIdentified || !m_bForceIdentified ) && !m_bIsAmmo;
	m_pItemModelPanel->SetVisible( (bShowInfoL || !m_bIsIdentified || !m_bForceIdentified) && !m_bIsAmmo );
	m_pCompanyNameLabel->SetVisible( bShowInfoL );
	m_pInfoPanelBG_R->SetVisible( bShowInfoR );
	m_pInfoPanelBG_L->SetVisible( bShowInfoL );

	m_pValueLabel->SetVisible( m_bShowCostValue || m_bShowDropMessage );

	m_pCompareDarkenPanel->SetVisible( m_bIsLoadoutCompareActive );

	if ( m_bIsIdentified || m_bForceIdentified )
	{	
		/*
		for ( int i=0; i<ASW_MAX_WEAPON_DATA_LINES; i++ )
		{
			bool bVisible = (m_DataLines[i]->GetCompareType() != ASW_ATTR_COMPARE_BLANK);
			m_DataLines[i]->SetVisible( bVisible );
		}
		*/

		for ( int i=0; i<ASW_MAX_ATTRIBUTES_ON_ITEM; i++ )
		{
			bool bVisible = (m_AttributeLines[i]->GetCompareType() != ASW_ATTR_COMPARE_BLANK);
			m_AttributeLines[i]->SetVisible( bVisible );
		}
	}

	InvalidateLayout(true, true);
}

void CItemDescriptionPanel::PerformLayout()
{
	BaseClass::PerformLayout();

	KeyValues *pKV = new KeyValues( "ItemModelPanel" );
	pKV->SetInt( "fov", 20 );
	pKV->SetInt( "start_framed", 0 );
	pKV->SetInt( "disable_manipulation", 1 );
	m_pItemModelPanel->ApplySettings( pKV );

	// size children to their contents
	m_pLocationLabel->SizeToContents();
	m_pLocationLabel->InvalidateLayout(true);
	m_pTitleLabel->SizeToContents();
	m_pTitleLabel->InvalidateLayout(true);
	m_pTitleLabelGlow->SizeToContents();
	// extend the width of the glow label so the glow doesn't get cut off at the end
	int x, y;
	m_pTitleLabelGlow->GetSize( x, y );
	m_pTitleLabelGlow->SetSize( x + m_iTextInset, y );
	m_pTitleLabelGlow->InvalidateLayout(true);
	m_pCountLabel->SizeToContents();
	m_pCountLabel->InvalidateLayout(true);
	
	if ( m_bIsLoadoutCompareActive )
	{
		m_pItemLevelLabel->SetSize( y*1.8, y*1.8 );
		m_pItemLevelBgImage->SetSize( y*1.8, y*1.8 );
	}
	else
	{
		m_pItemLevelLabel->SetSize( y*1.4, y*1.4 );
		m_pItemLevelBgImage->SetSize( y*1.4, y*1.4 );
	}
	m_pItemLevelBgImage->SetImage( "hud/tooltip/icon_level_bg.vmt" );

	m_pRestrictionLabel->SizeToContents();
	//m_pRestrictionLabel->InvalidateLayout(true);
	//m_pRestrictionLabelGlow->SizeToContents();
	// extend the width of the glow label so the glow doesn't get cut off at the end
	//int x2, y2;
	//m_pRestrictionLabelGlow->GetSize( x2, y2 );
	//m_pRestrictionLabelGlow->SetSize( x2 + m_iTextInset, y2 );
	//m_pRestrictionLabelGlow->InvalidateLayout(true);

	m_pConsumableLabel->SizeToContents();
	m_pConsumableLabel->InvalidateLayout(true);

	m_InfoPanel->InvalidateLayout( true );

	/*
	for ( int i=0; i<ASW_MAX_WEAPON_DATA_LINES; i++ )
	{
		if ( m_DataLines[i]->GetCompareType() != ASW_ATTR_COMPARE_BLANK )
			m_DataLines[i]->SetupCompareLineLayout( m_bIsCompareActive || m_bIsCompareNew );
	}
	*/

	for ( int i=0; i<m_iNumActiveLines; i++ )
	{
		m_AttributeLines[i]->SetupCompareLineLayout( m_bIsCompareActive || m_bIsCompareNew );
	}

	// have to reset the max wide here so it doesn't keep growing
	m_pQualityRequiredLabel->SetLevelLineMaxWide( 0 );
	m_pQualityRequiredLabel->InvalidateLayout(true);

	m_pCompanyNameLabel->SizeToContents();
	m_pCompanyNameLabel->InvalidateLayout(true);

	m_pValueLabel->SizeToContents();
	m_pValueLabel->InvalidateLayout(true);

	//m_pDPSLabel->SetupCompareLineLayout( m_bIsCompareActive || m_bIsCompareNew );

	int indent_x = YRES(3);
	int cursor_y = m_iBorder;
	int max_wide = m_pTitleLabel->GetWide();
	int iLocHeight = YRES(7);
	int iTitleHeight = YRES(10);

	if ( m_bShowLocation )
	{
		m_pLocationLabel->SetPos( m_iBorder, m_iBorder );
		cursor_y += iLocHeight;
		max_wide = MAX( max_wide,  m_pLocationLabel->GetWide() );
	}

	if ( m_bIsLoadoutCompareActive )
	{
		m_pItemLevelLabel->SetPos( m_iBorder+YRES(1), cursor_y+YRES(1) );
		m_pItemLevelBgImage->SetPos( m_iBorder+YRES(1), cursor_y+YRES(1) );
	}
	else
	{
		m_pItemLevelLabel->SetPos( (m_iBorder*0.85), cursor_y - (m_pItemLevelLabel->GetTall()-m_pTitleLabel->GetTall())/3 );
		m_pItemLevelBgImage->SetPos( (m_iBorder*0.85), cursor_y - (m_pItemLevelLabel->GetTall()-m_pTitleLabel->GetTall())/3 );
	}

	if ( m_bShowTitle )
	{
		m_pTitleLabel->SetPos( m_iBorder + m_pItemLevelLabel->GetWide() + YRES(3), cursor_y + ( iTitleHeight - m_pTitleLabel->GetTall() - YRES(2) ) );
		m_pTitleLabelGlow->SetPos( m_iBorder + m_pItemLevelLabel->GetWide() + YRES(3), cursor_y + ( iTitleHeight - m_pTitleLabel->GetTall() - YRES(2) ) );
		cursor_y += MAX( iTitleHeight, m_pTitleLabel->GetTall()+YRES(2) );
		max_wide = MAX( max_wide,  m_pTitleLabel->GetWide() + m_pItemLevelLabel->GetWide() + YRES(3) );
	}

	if ( m_bIsAmmo )
		m_pCountLabel->SetPos( m_iBorder+indent_x, cursor_y );

	if ( m_bConsumable )
	{
		m_pConsumableLabel->SetPos( m_iBorder+indent_x, cursor_y );
		cursor_y += m_pConsumableLabel->GetTall();		
		max_wide = MAX( max_wide,  m_pConsumableLabel->GetWide()+indent_x );	
	}

/*
	char pszRestrictText[64];
	m_pClassRestrictionLabel->GetText( pszRestrictText, 64 );
	if ( m_bClassRestriction && strcmp( pszRestrictText, "" ) != 0 )
	{
		m_pClassRestrictionLabel->SetPos( m_iBorder+indent_x, cursor_y );
		cursor_y += m_pClassRestrictionLabel->GetTall();		
		max_wide = MAX( max_wide,  m_pClassRestrictionLabel->GetWide()+indent_x );	
	}
*/

	int max_wide_attr = 1;
	int iInfoPanelY = 0;
	if ( m_bIsIdentified || m_bForceIdentified )
	{
		// formatting text is a pain in the butt
		if ( m_bDoesDamage || m_bIsSuitUpgrade )
		{
			cursor_y += YRES(2);
			iInfoPanelY = cursor_y;
			m_InfoPanel->SetPos( m_iBorder+indent_x, iInfoPanelY );
			cursor_y += m_InfoPanel->GetTall()+YRES(1);	
			if ( m_bIsLoadoutCompareActive )
				max_wide = MAX( max_wide, m_InfoPanel->GetWide() );	
			else
				max_wide = MAX( max_wide, m_InfoPanel->GetWide() + MAX( m_pCompanyNameLabel->GetWide()+YRES(5), m_InfoPanel->GetWide()/2 ) );	

			//int iBuffer = 0;//m_pDPSLabel->GetTall() / 2;
			/*
			if ( !m_bIsCompareActive )
				m_pDPSLabel->SetPos( YRES(2), cursor_y + iBuffer );
			else
				m_pDPSLabel->SetPos( m_iBorder+indent_x-YRES(1), cursor_y + iBuffer );//

			cursor_y += m_pDPSLabel->GetTall() + YRES( 1 ) + iBuffer;		
			max_wide = MAX( max_wide,  m_pDPSLabel->GetWide()+indent_x );
			max_wide_attr = MAX( max_wide_attr, m_pDPSLabel->GetWide()+indent_x );

			for ( int i=0; i<ASW_MAX_WEAPON_DATA_LINES; i++ )
			{
				if ( m_DataLines[i]->GetCompareType() != ASW_ATTR_COMPARE_BLANK )
				{
					if ( !m_bIsCompareActive )
						m_DataLines[i]->SetPos( YRES(2), cursor_y + iBuffer );
					else
						m_DataLines[i]->SetPos( m_iBorder+indent_x-YRES(1), cursor_y + iBuffer );//

					cursor_y += m_DataLines[i]->GetTall() + YRES( 1 ) + iBuffer;		
					max_wide = MAX( max_wide,  m_DataLines[i]->GetWide()+indent_x );
					max_wide_attr = MAX( max_wide_attr, m_DataLines[i]->GetWide()+indent_x );
				}
			}
			*/
		}
	}

	// QUALITY AND REQUIREMENTS LINE
	m_pQualityRequiredLabel->SetIsAmmo( m_bIsAmmo );

	m_pQualityRequiredLabel->SetPos( m_iBorder+indent_x, cursor_y );
	//m_pQualityLabel->SetPos( m_iBorder+indent_x + m_pQualityRequiredLabel->GetWide(), cursor_y );
	cursor_y += m_pQualityRequiredLabel->GetTall();		
	max_wide = MAX( max_wide,  m_pQualityRequiredLabel->GetWide()+indent_x );

	if ( !m_bMeetsLevel || !m_bCanUseItem )
	{
		m_pRestrictionLabel->SetPos( m_iBorder, cursor_y + YRES(1) );
		m_pRestrictionLabelGlow->SetPos( m_iBorder, cursor_y + YRES(1) );
		cursor_y += m_pRestrictionLabel->GetTall()+YRES(1);
		max_wide = MAX( max_wide,  m_pRestrictionLabel->GetWide() );
	}

	if ( m_bIsIdentified || m_bForceIdentified )
	{
		cursor_y += YRES(3);	

		for ( int i=0; i<m_iNumActiveLines; i++ )
		{
			//int buffer = YRES( 4 );
			int iAttributeBuffer = YRES(1);
			if ( i == 0 && !m_bDoesDamage )
			{
				iAttributeBuffer = YRES(2);
				//iAttributeBuffer = m_AttributeLines[i]->GetTall();
			}

			if ( !m_bIsCompareActive )
				m_AttributeLines[i]->SetPos( YRES(2), cursor_y + iAttributeBuffer );
			else
				m_AttributeLines[i]->SetPos( m_iBorder+indent_x-YRES(1), cursor_y + iAttributeBuffer );

			cursor_y += m_AttributeLines[i]->GetTall() + iAttributeBuffer;

			if ( m_bIsLoadoutCompareActive )
			{
				max_wide_attr = max_wide;
			}
			else
			{
				max_wide = MAX( max_wide,  m_AttributeLines[i]->GetWide()+indent_x );
				max_wide_attr = MAX( max_wide_attr,  m_AttributeLines[i]->GetWide()+indent_x );
			}
		}
	
		if ( m_bShowCostValue )
		{
			cursor_y += YRES(3);	
			m_pValueLabel->SetPos( m_iBorder+indent_x, cursor_y );
			cursor_y += m_pValueLabel->GetTall();		
			max_wide = MAX( max_wide,  m_pValueLabel->GetWide()+indent_x );
		}
	}
	else
	{
		// if it's not identified, show the model panel bigger 
		m_pItemModelPanel->SetBounds( m_iBorder/2, cursor_y-YRES(10), max_wide - m_iBorder, YRES(54) );
		cursor_y += YRES(36);

		if ( m_bShowDropMessage )
		{
			cursor_y += YRES(3);	
			m_pValueLabel->SetPos( m_iBorder+indent_x, cursor_y );
			cursor_y += m_pValueLabel->GetTall();		
			max_wide = MAX( max_wide,  m_pValueLabel->GetWide()+indent_x );
		}
	}

	m_iWidth = ( m_iBorder * 2 ) + max_wide;
	m_iHeight = cursor_y + m_iBorder;
	
	SetSize( m_iWidth, m_iHeight );
	m_pCompareDarkenPanel->SetSize( m_iWidth, m_iHeight );

	if ( m_bGrowUpwards )
	{
		SetPos( m_iAnchorX, m_iAnchorY - GetTall() );
	}
	else
	{
		SetPos( m_iAnchorX, m_iAnchorY );
	}

	// now that we have our max width, realign any lines that need to have their icons right-justified
	
	//m_pLocationLabel->SetWide( max_wide );
	//int qX, qY;
	//m_pQualityLabel->GetPos( qX, qY );
	//m_pQualityLabel->SetPos( max_wide - m_pQualityLabel->GetWide(), qY );
	
	m_pQualityRequiredLabel->SetLevelLineMaxWide( max_wide );

	m_pRestrictionLabel->SetWide( max_wide );
	m_pRestrictionLabel->InvalidateLayout(true);
	// extend the width of the glow label so the glow doesn't get cut off at the end
	int x2, y2;
	m_pRestrictionLabel->GetSize( x2, y2 );
	m_pRestrictionLabelGlow->SetSize( x2 + m_iTextInset, y2 );
	m_pRestrictionLabelGlow->InvalidateLayout(true);

	if ( (m_bIsSuitUpgrade || m_bDoesDamage) && ( m_bIsIdentified || m_bForceIdentified ) )
	{
		int iPosR = m_iBorder+indent_x;
		if ( !m_bIsLoadoutCompareActive )
			iPosR = (max_wide + m_iBorder) - m_InfoPanel->GetWide();

		m_InfoPanel->SetPos( iPosR, iInfoPanelY );
		m_pInfoPanelBG_R->SetPos( iPosR, iInfoPanelY );
		int iX, iY;
		m_InfoPanel->GetSize( iX, iY );
		m_pInfoPanelBG_R->SetSize( iX, iY );
		m_pInfoPanelBG_L->SetSize( max_wide - iX, iY );
		m_pInfoPanelBG_L->SetPos( m_iBorder, iInfoPanelY );
		m_pCompanyNameLabel->SetPos( m_iBorder+YRES(4), (iInfoPanelY+iY) - (m_pCompanyNameLabel->GetTall()+YRES(4)) );

		if ( m_pItemModelPanel && ( m_bIsIdentified || m_bForceIdentified ) )
		{
			m_pItemModelPanel->SetBounds( m_iBorder/2, iInfoPanelY-YRES(11), max_wide - (iX-m_iBorder), iInfoPanelY+YRES(22) );
		}


		/*
		m_pDPSLabel->SetupCompareLineLayoutPost( max_wide, max_wide_attr, m_bIsCompareActive );
		if ( m_pDPSLabel->GetCompareType() == ASW_ATTR_COMPARE_LESS )
			m_pDPSLabel->GetBgImage()->SetDrawColor(Color(130,0,0,50));
		else if ( m_pDPSLabel->GetCompareType() == ASW_ATTR_COMPARE_GREATER )
			m_pDPSLabel->GetBgImage()->SetDrawColor(Color(0,130,0,50));	
		else
			m_pDPSLabel->GetBgImage()->SetDrawColor(Color(64,64,64,60));	

		for ( int i=0; i<ASW_MAX_WEAPON_DATA_LINES; i++ )
		{
			if ( m_DataLines[i]->GetCompareType() != ASW_ATTR_COMPARE_BLANK )
			{
				m_DataLines[i]->SetupCompareLineLayoutPost( max_wide, max_wide_attr, m_bIsCompareActive );
				if ( m_DataLines[i]->GetCompareType() == ASW_ATTR_COMPARE_LESS )
					m_DataLines[i]->GetBgImage()->SetDrawColor(Color(130,0,0,50));
				else if ( m_DataLines[i]->GetCompareType() == ASW_ATTR_COMPARE_GREATER )
					m_DataLines[i]->GetBgImage()->SetDrawColor(Color(0,130,0,50));	
				else
					m_DataLines[i]->GetBgImage()->SetDrawColor(Color(64,64,64,60));	
			}
		}
		*/
	}

	for ( int i=0; i<m_iNumActiveLines; i++ )
	{
		m_AttributeLines[i]->SetupCompareLineLayoutPost( max_wide, max_wide_attr, ( m_GlobalIndexCompare != INVALID_ITEM_ID && !m_bIsCompareActive ), m_bIsCompareActive );

		if ( (i & 1) == 0 )
		{
			if ( m_AttributeLines[i]->GetCompareType() == ASW_ATTR_COMPARE_LESS )
				m_AttributeLines[i]->GetBgImage()->SetDrawColor(Color(120,0,0,80));
			else if ( m_AttributeLines[i]->GetCompareType() == ASW_ATTR_COMPARE_GREATER )
				m_AttributeLines[i]->GetBgImage()->SetDrawColor(Color(0,120,0,80));	
			else if ( m_AttributeLines[i]->GetCompareType() == ASW_ATTR_COMPARE_EQUALS )
				m_AttributeLines[i]->GetBgImage()->SetDrawColor(Color(32,64,180,80));	
			else
				m_AttributeLines[i]->GetBgImage()->SetDrawColor(Color(64,64,64,52));
		}
		else
		{
			if ( m_AttributeLines[i]->GetCompareType() == ASW_ATTR_COMPARE_LESS )
				m_AttributeLines[i]->GetBgImage()->SetDrawColor(Color(100,0,0,70));
			else if ( m_AttributeLines[i]->GetCompareType() == ASW_ATTR_COMPARE_GREATER )
				m_AttributeLines[i]->GetBgImage()->SetDrawColor(Color(0,100,0,70));	
			else if ( m_AttributeLines[i]->GetCompareType() == ASW_ATTR_COMPARE_EQUALS )
				m_AttributeLines[i]->GetBgImage()->SetDrawColor(Color(16,32,140,70));	
			else
				m_AttributeLines[i]->GetBgImage()->SetDrawColor(Color(0,0,0,32));
		}
	}
}

void CItemDescriptionPanel::ApplySchemeSettings( vgui::IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );

	m_hTitleFont = scheme->GetFont("ItemDescriptionFont_Title", IsProportional());
	m_hTitleBlurFont = scheme->GetFont("ItemDescriptionFont_TitleBlur", IsProportional());
	m_hRestrictFont = scheme->GetFont("ItemDescriptionFont_Restriction", IsProportional());
	m_hRestrictBlurFont = scheme->GetFont("ItemDescriptionFont_RestrictionBlur", IsProportional());
	m_hTitleFont_Compare = scheme->GetFont("ItemDescriptionFont_Title_Compare", IsProportional());
	m_hTitleBlurFont_Compare = scheme->GetFont("ItemDescriptionFont_TitleBlur_Compare", IsProportional());

	//ItemDescriptionFont_Restriction
	//ItemDescriptionFont_RestrictionBlue
	m_pLocationLabel->SetFgColor(Color(84,140,220,255));
	m_pLocationLabel->SetFont( m_hTitleFont_Compare );
	m_pLocationLabel->SetContentAlignment( vgui::Label::a_west );

	if ( m_bIsLoadoutCompareActive )
	{
		m_pTitleLabel->SetFont( m_hTitleFont_Compare );
		m_pTitleLabelGlow->SetFont( m_hTitleBlurFont_Compare );
	}
	else
	{
		m_pTitleLabel->SetFont( m_hTitleFont );
		m_pTitleLabelGlow->SetFont( m_hTitleBlurFont );
	}

	m_pTitleLabel->SetTextInset( m_iTextInset, 0 );
	m_pTitleLabel->SetFgColor(Color(255,255,255,255));
	m_pTitleLabel->SetContentAlignment( vgui::Label::a_west );

	m_pTitleLabelGlow->SetTextInset( m_iTextInset, 0 );
	m_pTitleLabelGlow->SetFgColor(Color(64,100,128,240));
	m_pTitleLabelGlow->SetContentAlignment( vgui::Label::a_west );

	m_pRestrictionLabel->SetFont( m_hRestrictFont );
	m_pRestrictionLabel->SetTextInset( m_iTextInset, 0 );
	m_pRestrictionLabel->SetFgColor(Color(255,255,255,255));
	m_pRestrictionLabel->SetContentAlignment( vgui::Label::a_center );
	
	m_pRestrictionLabelGlow->SetFont( m_hRestrictBlurFont );
	m_pRestrictionLabelGlow->SetTextInset( m_iTextInset, 0 );
	m_pRestrictionLabelGlow->SetFgColor(Color(255,0,0,255));
	m_pRestrictionLabelGlow->SetContentAlignment( vgui::Label::a_center );

	m_pItemLevelLabel->SetFgColor( Color( 255, 255, 255, 255 ) );
	m_pItemLevelLabel->SetFont( scheme->GetFont("ItemDescriptionFont_Level", IsProportional()) );
	m_pItemLevelLabel->SetContentAlignment( vgui::Label::a_center );

	m_pCountLabel->SetFgColor(Color(255,255,255,255));
	m_pCountLabel->SetFont( scheme->GetFont("ItemDescriptionFont", IsProportional()) );//VerdanaSmall
	m_pCountLabel->SetContentAlignment( vgui::Label::a_west );

	m_pInfoPanelBG_R->SetImage( "hud/tooltip/weapon_data_bg_R.vmt" );
	m_pInfoPanelBG_L->SetImage( "hud/tooltip/weapon_data_bg_L.vmt" );

	/*
	for ( int i=0; i<ASW_MAX_WEAPON_DATA_LINES; i++ )
	{
		m_DataLines[i]->GetCompareLabel()->SetFgColor(Color(255,255,255,255));
		m_DataLines[i]->GetCompareLabel()->SetFont( scheme->GetFont("ItemDescriptionFont", IsProportional()) );
		m_DataLines[i]->GetCompareLabel()->SetContentAlignment( vgui::Label::a_northwest );
	}
	*/

	for ( int i=0; i<ASW_MAX_ATTRIBUTES_ON_ITEM; i++ )
	{
		m_AttributeLines[i]->GetCompareLabel()->SetFgColor(Color(255,255,255,255));
		m_AttributeLines[i]->GetCompareLabel()->SetFont( scheme->GetFont("ItemDescriptionFont", IsProportional()) );
		m_AttributeLines[i]->GetCompareLabel()->SetContentAlignment( vgui::Label::a_northwest );
	}

	m_pConsumableLabel->SetFgColor(Color(35,214,250,255));
	m_pConsumableLabel->SetFont( scheme->GetFont("ItemDescriptionFont", IsProportional()) );
	m_pConsumableLabel->SetContentAlignment( vgui::Label::a_northwest );

	m_pCompanyNameLabel->SetFgColor(Color(220,220,220,180));
	m_pCompanyNameLabel->SetFont( scheme->GetFont("ItemDescriptionFont_CompanyName", IsProportional()) );
	m_pCompanyNameLabel->SetContentAlignment( vgui::Label::a_northwest );

	if ( m_bIsInStore )
	{
		m_pValueLabel->SetFgColor(Color(255,255,255,255));
		m_pValueLabel->SetFont( m_hTitleFont );
	}
	else
	{
		m_pValueLabel->SetFgColor(Color(160,160,160,255));
		m_pValueLabel->SetFont( scheme->GetFont("ItemDescriptionFont", IsProportional()) );
	}
	
	m_pValueLabel->SetContentAlignment( vgui::Label::a_northwest );

	//m_pClassRestrictionLabel->SetFont( scheme->GetFont("ItemDescriptionFont", IsProportional()) );
	//m_pClassRestrictionLabel->SetContentAlignment( vgui::Label::a_northwest );

	/*
	if ( m_bModdedDPS )	
		m_pDPSLabel->GetCompareLabel()->SetFgColor(Color(255, 255, 255, 255));
	else
		m_pDPSLabel->GetCompareLabel()->SetFgColor(Color(180, 180, 180, 255));
	m_pDPSLabel->GetCompareLabel()->SetFont( scheme->GetFont("ItemDescriptionFont", IsProportional()) );
	m_pDPSLabel->GetCompareLabel()->SetContentAlignment( vgui::Label::a_west );
	*/

	m_pQualityRequiredLabel->SetQuality( m_iQuality );
	switch ( m_iQuality )
	{
	case AE_RARITY1: 
		{ 
			m_pInfoPanelBG_R->SetDrawColor(Color(32,72,100,180));
			m_pInfoPanelBG_L->SetDrawColor(Color(32,72,100,112));
			m_pTitleLabelGlow->SetFgColor(Color(35,210,255,255)); 
			m_pItemLevelBgImage->SetDrawColor(Color(35,214,250,200)); 
			break;
		}
	case AE_RARITY2: 
		{
			m_pInfoPanelBG_R->SetDrawColor(Color(38,118,38,80)); 
			m_pInfoPanelBG_L->SetDrawColor(Color(38,118,38,50)); 
			m_pTitleLabelGlow->SetFgColor(Color(64,250,64,255)); 
			m_pItemLevelBgImage->SetDrawColor(Color(0,255,0,200)); 
			break;
		}
	case AE_UNIQUE: 
		{
			m_pInfoPanelBG_R->SetDrawColor(Color(128,128,0,180));
			m_pInfoPanelBG_L->SetDrawColor(Color(128,128,0,120));
			m_pTitleLabelGlow->SetFgColor(Color(255,255,0,255));
			m_pItemLevelBgImage->SetDrawColor(Color(255,255,0,200)); 
			break;
		}
	default: 
		{
			m_pInfoPanelBG_R->SetDrawColor(Color(64,64,64,110));
			m_pInfoPanelBG_L->SetDrawColor(Color(64,64,64,86));
			m_pTitleLabelGlow->SetFgColor(Color(255,255,255,255));
			m_pItemLevelBgImage->SetDrawColor(Color(160,160,160,180));
			break;
		}
	}

	m_iBGAlpha = 254;

	if ( m_hWeapon.Get() )					// in game, the background is slightly more translucent
		m_iBGAlpha = 200; 

	//if ( m_bIsCompareActive )
	//	SetBgColor( Color( 12, 22, 42, alpha ) );
	//else
	//	SetBgColor( Color( 0, 0, 0, alpha ) );

	if ( m_bCanUseItem == false )  //m_bClassRestriction
	{
		m_pInfoPanelBG_R->SetDrawColor(Color(128,128,128,40));
		m_pInfoPanelBG_L->SetDrawColor(Color(128,128,128,20));
		//m_pClassRestrictionLabel->SetFgColor(Color(255,0,0,255));
		//SetBgColor(Color(74,0,0,alpha));
	}
	else
	{
		//m_pDescriptionLabel->SetFgColor(Color(255,255,255,255));
		//m_pClassRestrictionLabel->SetFgColor(Color(200,200,200,255));
	}

	m_pCompareDarkenPanel->SetBgColor( Color( 0, 0, 0, 128 ) );
	m_pCompareDarkenPanel->SetPaintBackgroundEnabled( true );
	m_pCompareDarkenPanel->SetPaintBackgroundType( 2 );
	SetPaintBackgroundEnabled( false );
	//SetPaintBackgroundType( 2 );
}

void CItemDescriptionPanel::Paint()
{
	BaseClass::Paint();

	//vgui::surface()->DrawWordBubble( m_iAnchorX, m_iAnchorY, m_iAnchorX + m_iWidth, m_iAnchorY + m_iHeight, 4, 
	//	rgbaBackground, rgbaBorder, bPointer, nPointerX, nPointerY, pTarget->m_wide );

	Color cBackground = Color( 0, 0, 0, m_iBGAlpha );
	Color cBorder = Color( 90, 90, 90, MIN( 255, m_iBGAlpha + 15) );

	if ( !m_bCanUseItem )
	{
		//cBackground = Color( 74, 0, 0, m_iBGAlpha );
		cBorder = Color( 100, 32, 32, MIN( 255, m_iBGAlpha + 15) );
	}
	else
	{
		switch ( m_iQuality )
		{
		case AE_RARITY1: 
			{ 
				cBorder = Color( 32, 70, 100, MIN( 255, m_iBGAlpha + 15) );
				break;
			}
		case AE_RARITY2: 
			{
				cBorder = Color( 40, 100, 40, MIN( 255, m_iBGAlpha + 15) );
				break;
			}
		case AE_UNIQUE: 
			{
				cBorder = Color( 100, 100, 64, MIN( 255, m_iBGAlpha + 15) ); 
				break;
			}
		}
	}
	
	bool bDrawArrow = false;

	if ( m_bIsLoadoutCompareActive )
		bDrawArrow = true;

	int x = 0, y = 0;
	GetPos( x, y );

	vgui::surface()->DrawWordBubble( 0, 0, m_iWidth, m_iHeight, 3, 
		cBackground, cBorder, bDrawArrow, m_vecComparePanelPos.x - x, m_vecComparePanelPos.y - y, YRES(48) );
}

void CItemDescriptionPanel::OnThink()
{
	BaseClass::OnThink();

	if ( m_pItemModelPanel )
	{
		Vector vecPos = Vector( -225.0, 0.0, 190.0 );
		QAngle angRot = QAngle( 39.0, 0.0, 0.0 );

		/*matrix3x4_t cameraMatrix;
		if ( m_pItemModelPanel->GetAttachment( "camera", cameraMatrix ) )
		{
			angRot = vec3_angle;
			vecPos = vec3_origin;
			MatrixAngles( cameraMatrix, angRot, vecPos );
			angRot[PITCH] += 90;
			angRot[ROLL] -= 90;
		}*/

		m_pItemModelPanel->SetCameraPositionAndAngles( vecPos, angRot );
		m_pItemModelPanel->SetModelAnglesAndPosition( QAngle( 0.0f, gpGlobals->curtime * 90.0f , 0.0f ), vec3_origin );
	}
}


CCompareLineLabel* CItemDescriptionPanel::GetAttributeLine( int nLine )
{
	if ( nLine < 0 || nLine >= m_AttributeLines.Count() )
		return NULL;

	return m_AttributeLines[ nLine ];
}

void CItemDescriptionPanel::SetAttributeLines( CASWScriptCreatedItem* pScriptCreatedItem )
{
	if ( !pScriptCreatedItem || !( m_bIsIdentified || m_bForceIdentified ) )
		return;

	// do the new weapon first
	// we have to check the active weapon's attributes first so we can order
	// the new weapon's attribute list to match it
	if ( m_bIsCompareNew && m_GlobalIndexCompare != INVALID_ITEM_ID )
	{
		// keep track of what slots we used already
		bool bSlotUsedActive[ASW_MAX_ATTRIBUTES_ON_ITEM];
		bool bSlotUsedNew[ASW_MAX_ATTRIBUTES_ON_ITEM];
		for ( int i=0; i<ASW_MAX_ATTRIBUTES_ON_ITEM; i++ )
		{
			bSlotUsedActive[i] = false;
			bSlotUsedNew[i] = false;
		}

		CASWScriptCreatedItem* pScriptItemActive = static_cast<CASWScriptCreatedItem*>( ASWInventoryManager()->GetLocalInventory()->GetInventoryItemByGlobalIndex( m_GlobalIndexCompare ) );
		int iNumAttrOnActive = 0;
		for ( int i=0; i<pScriptItemActive->GetNumAttributes(); i++ )
		{
			// get the active weapon's first attribute
			CScriptCreatedAttribute *pAttributeActive = pScriptItemActive->GetAttribute(i);
			
			// Don't include hidden attributes in the description
			if ( pAttributeActive->GetStaticData()->m_bHidden )
				continue;

			// now go through the new item's attributes and see if we find a match
			for ( int j=0; j<m_iNumAttributes; j++ )
			{
				CScriptCreatedAttribute *pAttribute = pScriptCreatedItem->GetAttribute(j);
				
				int iCompareValue = CompareAttributes( pAttribute, pAttributeActive );
				// if the compare value is greater than -1, the attributes matched
				if ( iCompareValue > -1 )
				{
					// we found the same attribute on the new item, so set those slots as being used
					bSlotUsedActive[iNumAttrOnActive] = true;
					bSlotUsedNew[j] = true;

					// now insert it into the same slot as it is on the active weapon
					m_AttributeLines[iNumAttrOnActive]->SetAttribute( pAttribute );
					m_AttributeLines[iNumAttrOnActive]->SetCompareType( iCompareValue );
					break;
				}
			}
			// increment the number of active attributes on the active weapon so we can keep track of the slots that they are in
			iNumAttrOnActive++;
		}	

		// now we should have a list of ones that match, now fill in the blanks
		for ( int i=0; i<ASW_MAX_ATTRIBUTES_ON_ITEM; i++ )
		{
			if ( bSlotUsedActive[i] == false )
			{
				// find an attribute on the new item that didn't match and fill it in here
				for ( int j=0; j<m_iNumAttributes; j++ )
				{
					if ( bSlotUsedNew[j] == false && pScriptCreatedItem->GetAttribute(j) )
					{
						// we found an attribute on the new item that hasn't been used
						// put it in the i slot and mark it as an ADD
						m_AttributeLines[i]->SetAttribute( pScriptCreatedItem->GetAttribute(j) );
						m_AttributeLines[i]->SetCompareType( ASW_ATTR_COMPARE_ADD );
						bSlotUsedActive[i] = true;
						bSlotUsedNew[j] = true;
						break;
					}
				}
			}

			// get the total number of lines that we're using
			// include blank spaces if they are between used slots
			if ( bSlotUsedActive[i] == true )
				m_iNumActiveLines = i+1;
		}
		
		return;
	}

	for ( int i=0; i<m_iNumAttributes; i++ )
	{
		// check if is the active weapon that we are setting up
		// if so, compare our attributes against the new weapon we have our cursor over
		if ( m_bIsCompareActive && m_GlobalIndexCompare != INVALID_ITEM_ID )
		{
			CScriptCreatedAttribute *pAttribute = pScriptCreatedItem->GetAttribute(i);
			if ( !pAttribute )
				return;

			// Don't include hidden attributes in the description
			if ( pAttribute->GetStaticData()->m_bHidden )
				continue;

			m_AttributeLines[m_iNumActiveLines]->SetAttribute( pAttribute );

			CASWScriptCreatedItem* pScriptItemNew = static_cast<CASWScriptCreatedItem*>( ASWInventoryManager()->GetLocalInventory()->GetInventoryItemByGlobalIndex( m_GlobalIndexCompare ) );
			if ( pScriptItemNew )
			{
				bool bFound = false;
				// now check to see if this attribute exists on the new item
				for ( int i=0; i<pScriptItemNew->GetNumAttributes(); i++ )
				{
					CScriptCreatedAttribute *pAttributeNew = pScriptItemNew->GetAttribute(i);

					int iCompareValue = CompareAttributes( pAttribute, pAttributeNew );
					if ( iCompareValue > -1 )
					{
						m_AttributeLines[m_iNumActiveLines]->SetCompareType( iCompareValue );
						bFound = true;
						break;
					}
				}	
				// if we didn't find the same attribute on the new item,
				// set it as being REMOVED
				if ( !bFound )
					m_AttributeLines[m_iNumActiveLines]->SetCompareType( ASW_ATTR_COMPARE_REMOVE );
			}

			m_iNumActiveLines++;
		}
		else
		{
			CScriptCreatedAttribute *pAttribute = pScriptCreatedItem->GetAttribute(i);

			// Don't include hidden attributes in the description
			if ( pAttribute->GetStaticData()->m_bHidden )
				continue;

			m_AttributeLines[m_iNumActiveLines]->SetAttribute( pAttribute );
			m_AttributeLines[m_iNumActiveLines]->SetCompareType( ASW_ATTR_COMPARE_NONE );

			m_iNumActiveLines++;
		}
	}
}

int CItemDescriptionPanel::CompareAttributes( CScriptCreatedAttribute *pThisAttribute, CScriptCreatedAttribute *pOtherAttribute )
{
	attribute_scriptfile_data *pThisAttribData =	pThisAttribute->GetStaticData();
	attribute_scriptfile_data *pOtherAttribData =	pOtherAttribute->GetStaticData();

	if ( pThisAttribData->m_iszAttributeClass == pOtherAttribData->m_iszAttributeClass )
	{
		// we found the same attribute on the new item, find out if it's better or worse
		float flAttribValue1 = pThisAttribute->GetValue();
		float flAttribValue2 = pOtherAttribute->GetValue();

		// if we use an inverted percentage, swap the values because lower is better
		if ( pThisAttribData->m_iDescriptionFormat == ATTDESCFORM_VALUE_IS_INVERTED_PERCENTAGE )
		{
			flAttribValue1 = pOtherAttribute->GetValue();
			flAttribValue2 = pThisAttribute->GetValue();
		}

		if ( flAttribValue1 > flAttribValue2 )
			return ASW_ATTR_COMPARE_GREATER;
		else if ( flAttribValue1 < flAttribValue2 )
			return ASW_ATTR_COMPARE_LESS;
		else
			return ASW_ATTR_COMPARE_EQUALS;
	}

	return -1;
}
/*
void CItemDescriptionPanel::CompareDPSLines( CASWScriptCreatedItem* pScriptCreatedItem )
{
	if ( !pScriptCreatedItem )
		return;

	// do the new weapon first
	// we have to check the active weapon's attributes first so we can order
	// the new weapon's attribute list to match it
	if ( m_bIsCompareNew && m_hCompareWeapon.Get() )
	{
		CASWScriptCreatedItem* pScriptItemActive = static_cast<CASWScriptCreatedItem*>( m_hCompareWeapon->GetAttributeContainer() ? m_hCompareWeapon->GetAttributeContainer()->GetItem() : NULL );
		if ( !pScriptItemActive )
			return;

		asw_item_scriptfile_data *pScriptDataActive = pScriptItemActive->GetASWStaticData();
		if ( pScriptDataActive )
		{
			// weapon data script file
			CASW_WeaponInfo* pWepData = ASWEquipmentList()->GetWeaponDataFor( pScriptDataActive->m_pszItemClassname );
			if ( pWepData )
			{
				if ( pScriptItemActive->GetBaseDamage() <= 0 )
					return;

				int iCompareValue = CompareDPS( m_pDPSLabel->GetValue(), GetModifiedWeaponDPS( pWepData, pScriptItemActive ) );
				if ( iCompareValue > -1 )
				{
					m_pDPSLabel->SetCompareType( iCompareValue );
				}
			}
		}
	}
	else if ( m_bIsCompareActive && m_hCompareWeapon.Get() )
	{
		CASWScriptCreatedItem* pScriptItemNew = static_cast<CASWScriptCreatedItem*>( m_hCompareWeapon->GetAttributeContainer() ? m_hCompareWeapon->GetAttributeContainer()->GetItem() : NULL );
		if ( !pScriptItemNew )
			return;

		asw_item_scriptfile_data *pScriptDataNew = pScriptItemNew->GetASWStaticData();
		if ( pScriptDataNew )
		{
			// weapon data script file
			CASW_WeaponInfo* pWepData = ASWEquipmentList()->GetWeaponDataFor( pScriptDataNew->m_pszItemClassname );
			if ( pWepData )
			{
				if ( pScriptItemNew->GetBaseDamage() <= 0 )
					return;

				int iCompareValue = CompareDPS( m_pDPSLabel->GetValue(), GetModifiedWeaponDPS( pWepData, pScriptItemNew ) );
				if ( iCompareValue > -1 )
				{
					m_pDPSLabel->SetCompareType( iCompareValue );
				}
			}
		}
	}
}

int CItemDescriptionPanel::CompareDPS( float flThisDPS, float flOtherDPS )
{
	if ( flThisDPS > flOtherDPS )
		return ASW_ATTR_COMPARE_GREATER;
	else if ( flThisDPS < flOtherDPS )
		return ASW_ATTR_COMPARE_LESS;
	else
		return ASW_ATTR_COMPARE_EQUALS;

	return -1;
}
*/
void CItemDescriptionPanel::SetWeapon( C_ASW_Weapon* pWeapon )
{
	if ( m_hWeapon.Get() != pWeapon )
	{
		m_hWeapon = pWeapon;
		m_GlobalIndex = INVALID_ITEM_ID;
		m_GlobalIndexCompare = INVALID_ITEM_ID;
		m_bIsCompareActive = false;
		m_bIsCompareNew = false;
		m_bIsInStore = false;
		UpdateLabels( NULL );
	}
}

void CItemDescriptionPanel::SetItemCompareTo( CASWScriptCreatedItem* pItem, CASWScriptCreatedItem* pCompareItem, bool bIsInStore )
{
	if ( !pItem || !pCompareItem )
		return;

	if ( m_GlobalIndex != pItem->GetGlobalIndex() || m_GlobalIndexCompare != pCompareItem->GetGlobalIndex() )
	{
		m_bIsInStore = bIsInStore;
		m_bIsCompareActive = false;
		m_bIsCompareNew = true;
		m_GlobalIndex = pItem->GetGlobalIndex();
		m_GlobalIndexCompare = pCompareItem->GetGlobalIndex();
		UpdateLabels( pItem );
	}
}

void CItemDescriptionPanel::SetItem( CASWScriptCreatedItem* pItem, bool bIsInStore )
{
	if ( !pItem )
	{
		return;
	}
	if ( pItem->GetGlobalIndex() != m_GlobalIndex )
	{
		m_bIsInStore = bIsInStore;
		m_hWeapon = NULL;
		m_GlobalIndex = pItem->GetGlobalIndex();
		m_GlobalIndexCompare = INVALID_ITEM_ID;
		m_bCanUseItem = true;
		m_bIsCompareActive = false;
		m_bIsCompareNew = false;
		UpdateLabels( pItem );
	}
}

void CItemDescriptionPanel::SetIsComparePanel( CASWScriptCreatedItem* pThisItem, CASWScriptCreatedItem* pOtherItem )
{
	//C_ASW_Marine *pMarine = C_ASW_Marine::GetLocalMarine();
	//if ( !pMarine )
	//	return;

	if ( pOtherItem->GetGlobalIndex() != m_GlobalIndex || pThisItem->GetGlobalIndex() != m_GlobalIndexCompare )
	{
		m_bIsInStore = false;
		m_bIsCompareActive = true;

		m_GlobalIndex = pOtherItem->GetGlobalIndex();
		m_GlobalIndexCompare = pThisItem->GetGlobalIndex();
		UpdateLabels( pOtherItem );
	}
}

void CItemDescriptionPanel::SetForceIdentified( bool bIdentified )
{
	m_bForceIdentified = bIdentified;
}

#define WCHARBUFFERSIZE 100
const wchar_t *CItemDescriptionPanel::GetItemName( CASWScriptCreatedItem* RESTRICT pItem ) const
{
	// Return value is a pointer into a static wide character buffer. 
	// This is not thread safe, but Jonathan promises we will never have 
	// multiple threads using this function.
	static wchar_t wszLocalized[WCHARBUFFERSIZE] = {0};

	// catch null items and bail
	Assert( pItem );
	if ( !pItem )
	{
		g_pVGuiLocalize->ConstructString( wszLocalized, sizeof(wszLocalized), L"ERROR NULL ITEM", 0 );
		return wszLocalized;
	}

	const asw_item_scriptfile_data * RESTRICT pData = pItem->GetASWStaticData();
	if ( !pData || !pData->m_pszItemBaseName )
	{
		return L"Missing base name";
	}

	if ( !pData->m_pszItemTypeName )
	{
		return L"Missing item type name";
	}

	char szMakerToken[ 128 ];
	Q_snprintf( szMakerToken, sizeof( szMakerToken ), "%s_maker", pData->m_pszItemBaseName );	
	const wchar_t * RESTRICT wszMakerName = g_pVGuiLocalize->Find( szMakerToken );

	//asw_unidentified
	if ( m_bIsIdentified || m_bForceIdentified )
	{
		return pItem->GetItemName();
	}
	else
	{
		const wchar_t * RESTRICT wszName = g_pVGuiLocalize->FindSafe( pData->m_pszItemTypeName );
		const wchar_t*  RESTRICT wszUnidentified = g_pVGuiLocalize->FindSafe( "#asw_unidentified" );
		g_pVGuiLocalize->ConstructString( wszLocalized, sizeof( wszLocalized ), L"%s1 %s2 %s3", 3, wszUnidentified, wszMakerName ? wszMakerName : L"", wszName );
	}

	return wszLocalized;
}
#undef WCHARBUFFERSIZE

#define WCHARBUFFERSIZE 100
const wchar_t *CItemDescriptionPanel::GetItemCompanyName( CASWScriptCreatedItem* RESTRICT pItem ) const
{
	// Return value is a pointer into a static wide character buffer. 
	// This is not thread safe, but Jonathan promises we will never have 
	// multiple threads using this function.
	static wchar_t wszLocalized[WCHARBUFFERSIZE] = {0};

	// catch null items and bail
	Assert( pItem );
	if ( !pItem )
	{
		g_pVGuiLocalize->ConstructString( wszLocalized, sizeof(wszLocalized), L"ERROR NULL ITEM", 0 );
		return wszLocalized;
	}

	const asw_item_scriptfile_data * RESTRICT pData = pItem->GetASWStaticData();
	if ( !pData || !pData->m_pszItemBaseName )
	{
		return L"Missing base name";
	}

	char szMakerToken[ 128 ];
	Q_snprintf( szMakerToken, sizeof( szMakerToken ), "%s_maker", pData->m_pszItemBaseName );	
	const wchar_t * RESTRICT wszMakerName = g_pVGuiLocalize->Find( szMakerToken );

	if ( wszMakerName )
	{
		g_pVGuiLocalize->ConstructString( wszLocalized, sizeof( wszLocalized ), L"%s1", 1, wszMakerName );
	}
	else
	{
		return pItem->GetItemName();
	}

	return wszLocalized;
}
#undef WCHARBUFFERSIZE


void CItemDescriptionPanel::SetShowTitle( bool bShowTitle )
{
	if ( m_bShowTitle != bShowTitle )
	{
		m_bShowTitle = bShowTitle;
		//UpdateLabels();
	}
}

void CItemDescriptionPanel::SetAnchor( int x, int y, bool bGrowUpwards )
{
	m_iAnchorX = x;
	m_iAnchorY = y;
	m_bGrowUpwards = bGrowUpwards;

	InvalidateLayout();
}