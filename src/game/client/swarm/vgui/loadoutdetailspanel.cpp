#include "cbase.h"
#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/TextImage.h"
#include "WrappedLabel.h"
#include "c_asw_game_resource.h"
#include "LoadoutDetailsPanel.h"
#include "c_asw_player.h"
#include "c_asw_objective.h"
#include "vgui_controls/AnimationController.h"
#include "asw_equipment_list.h"
#include "asw_weapon_parse.h"
#include <vgui/ISurface.h>
#include "ImageButton.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

#define TEXT_BORDER_X 0.01f
#define TEXT_BORDER_Y 0.012f

#define ASW_WEAPON_DETAILS_MAX 5

// todo:

// show full weapon name
// show an image (the icon? or a render of each weapon?  could use the renders from the website, monochrome/blue/additive
//   style.


// show other stats?
//   description
//   slot type
//   ammo type (and pic of the ammo?)
//   class restrictions  (or is this in description?)
//   

CLoadoutWeaponDetailLabel::CLoadoutWeaponDetailLabel(vgui::Panel *pParent, const char *szPanelName ) : BaseClass( pParent, szPanelName )
{
	SetMouseInputEnabled( false );

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);	

	m_pTitleLabel = new vgui::Label( this, "TitleLabel", "" );
	m_pNumberLabel = new vgui::Label( this, "NumberLabel", "" );
	wchar_t *text = L" ";
	m_pDetailsLabel = new vgui::WrappedLabel( this, "DetailsLabel", text );

	m_pTitleLabel->SetMouseInputEnabled( false );
	m_pNumberLabel->SetMouseInputEnabled( false );
	m_pDetailsLabel->SetMouseInputEnabled( false );

	m_flCurrentPercent = 0.0f;

	//vgui::ivgui()->AddTickSignal( GetVPanel() );
}

void CLoadoutWeaponDetailLabel::PerformLayout()
{
	BaseClass::PerformLayout();

	m_pTitleLabel->SetPos( 0, 0 );

	int iTotalTall = m_pTitleLabel->GetTall() * 1.75; 

	if ( m_flCurrentPercent > 0 )
	{
		m_pNumberLabel->SetPos( 0, 0 );
		m_pNumberLabel->SetWide( GetWide() );
		m_pNumberLabel->SetTall( m_pTitleLabel->GetTall() );

	}
	else
	{
		int iDetailsWide = GetWide() - YRES(4);
		m_pDetailsLabel->SetPos( YRES(4), m_pTitleLabel->GetTall() );
		m_pDetailsLabel->SetWide( iDetailsWide );
		m_pDetailsLabel->InvalidateLayout( true );
		int texwide, texttall;	
		m_pDetailsLabel->GetTextImage()->GetContentSize(texwide, texttall);
		m_pDetailsLabel->SetSize( texwide, texttall );

		iTotalTall = m_pTitleLabel->GetTall() + m_pDetailsLabel->GetTall();
	}

	m_pNumberLabel->SetVisible( m_flCurrentPercent > 0 );
	m_pDetailsLabel->SetVisible( m_flCurrentPercent < 0 );

	SetTall( iTotalTall );
}

void CLoadoutWeaponDetailLabel::ApplySchemeSettings( vgui::IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );
	SetPaintBackgroundEnabled( false );

	m_pTitleLabel->SetFgColor(Color(255,255,255,255));
	m_pNumberLabel->SetFgColor(Color(200,200,200,255));
	m_pNumberLabel->SetFont( scheme->GetFont( "DefaultSmall", IsProportional() ) );//VerdanaSmall
	m_pNumberLabel->SetContentAlignment( vgui::Label::a_east );
	m_pDetailsLabel->SetFgColor(Color(200,200,200,255));
	m_pDetailsLabel->SetFont( scheme->GetFont( "DefaultSmall", IsProportional() ) );//VerdanaSmall
}

void CLoadoutWeaponDetailLabel::Paint()
{
	if ( m_flCurrentPercent > 0 )
	{
		int iXpos = 0;
		int iYpos = m_pTitleLabel->GetTall();
		int iWide = GetWide();
		int iTall = m_pTitleLabel->GetTall() / 3;

		// draw the BG first
		vgui::surface()->DrawSetColor( Color( 50, 50, 50, 255 ) );
		vgui::surface()->DrawFilledRect( iXpos, iYpos, iXpos+iWide, iYpos+iTall );

		// then main bar
		vgui::surface()->DrawSetColor(Color(255,255,255,255));
		vgui::surface()->DrawSetTexture( m_nDetailBarFG );
		vgui::Vertex_t mainpoints[4] = 
		{ 

			vgui::Vertex_t( Vector2D(iXpos,									iYpos),					Vector2D(0, 0) ), 
			vgui::Vertex_t( Vector2D(iXpos+(iWide*m_flCurrentPercent),		iYpos),					Vector2D(m_flCurrentPercent, 0) ),
			vgui::Vertex_t( Vector2D(iXpos+(iWide*m_flCurrentPercent),		iYpos+iTall),			Vector2D(m_flCurrentPercent, 1) ), 
			vgui::Vertex_t( Vector2D(iXpos,									iYpos+iTall),			Vector2D(0, 1) )
		}; 
		vgui::surface()->DrawTexturedPolygon( 4, mainpoints );
	}
}

void CLoadoutWeaponDetailLabel::SetDetails( const wchar *pwchName, float flCurrent, const wchar *pwchValue, bool bHighlightText )
{
	m_pTitleLabel->SetText( pwchName );
	m_pTitleLabel->SizeToContents();

	/*
	int iValue = flRawValue;
	bool bInteger = ( iValue == flRawValue );

	wchar_t wzValue[10];
	// print the string to our output buffer
	if ( bInteger )
		_snwprintf( wzValue, ARRAYSIZE( wzValue ), L"%d", iValue );
	else
		_snwprintf( wzValue, ARRAYSIZE( wzValue ), L"%.2f", flRawValue );
	*/

	m_pNumberLabel->SetText( pwchValue );
	m_pDetailsLabel->SetText( pwchValue );
	if ( bHighlightText )
		m_pDetailsLabel->SetFgColor(Color(0,255,32,255));
	else
		m_pDetailsLabel->SetFgColor(Color(200,200,200,255));
		

	m_flCurrentPercent = flCurrent;

	InvalidateLayout( true );
}

LoadoutDetailsPanel::LoadoutDetailsPanel(Panel *parent, const char *name) : Panel(parent, name)
{		
	// create the text boxes for our various description lines
	wchar_t *text = L" ";
	for (int i=0;i<4;i++)
	{		
		m_pDescription[i] = new vgui::WrappedLabel(this, "LoadoutDetailsPanelLabel", text);
		m_pDescription[i]->SetContentAlignment(vgui::Label::a_northwest);
		m_pDescription[i]->SetMouseInputEnabled(false);
	}
	m_pWeaponImage = new vgui::ImagePanel(this, "WeaponImage");
	m_pWeaponImage->SetShouldScaleImage(true);

	m_pItemModelPanel = new CASW_Model_Panel( this, "ItemModelPanel" );
	m_pItemModelPanel->SetMDL( "models/weapons/autogun/autogun.mdl" );
	//m_pItemModelPanel->SetMDL( MDLHANDLE_INVALID );
	m_pItemModelPanel->m_bShouldPaint = false;
	m_pItemModelPanel->SetMouseInputEnabled( false );

	for ( int i=0; i<ASW_WEAPON_DETAILS_MAX; i++ )
	{
		m_WeaponDetail.AddToTail(new CLoadoutWeaponDetailLabel( this, "LoadoutWeaponDetailLabel" ) );
	}

	m_pCloseButton = new ImageButton(this, "CloseButton", "#asw_close");
	m_pCloseButton->SetButtonTexture("swarm/Briefing/ShadedButton");
	m_pCloseButton->SetButtonOverTexture("swarm/Briefing/ShadedButton_over");
	m_pCloseButton->SetContentAlignment(vgui::Label::a_center);
	m_pCloseButton->AddActionSignalTarget( this );
	KeyValues *closemsg = new KeyValues("Command");
	closemsg->SetString("command", "CloseDetails");
	m_pCloseButton->SetCommand(closemsg);

	// current item we're showing
	m_bRegular = false;
	m_bShowDetails = false;
	m_bSetAlpha=false;
	m_iEquipIndex = -1;

	m_bQueued = false;
	m_bQueuedRegular = false;
	m_iQueuedEquipIndex = -1;
	SetMouseInputEnabled(false);
}
	
LoadoutDetailsPanel::~LoadoutDetailsPanel()
{

}

void LoadoutDetailsPanel::ShowWeaponInfo(bool bRegular, int iEquipIndex)
{
	// already queued up
	if (m_bQueued && m_bQueuedRegular == bRegular && m_iQueuedEquipIndex == iEquipIndex)
		return;

	// UPDATE:  don't hide panels if you switch from mousing over one weapons of the same type to another
	// already showing this weapon
	/*
	if (!m_bQueued && m_bRegular == bRegular && m_iEquipIndex == iEquipIndex)
	{
		// fade out
		m_bRegular = false;
		m_bShowDetails = false;
		m_iEquipIndex = -1;
		SlideOutPanel();
		return;
	}
	*/
	
	m_bQueuedRegular = bRegular;
	m_iQueuedEquipIndex = iEquipIndex;

	if (!m_bQueued)
	{
		if (GetAlpha() <= 0)
		{
			m_bQueued = 0;
			m_bRegular = m_bQueuedRegular;
			m_iEquipIndex = m_iQueuedEquipIndex;		
			m_bQueuedRegular = false;
			m_iQueuedEquipIndex = -1;
			SlideInPanel();
			UpdateText();
		}
		else
		{
			m_bQueued = true;
			SlideOutPanel();
		}
	}
}

void LoadoutDetailsPanel::SlideOutPanel()
{	
	//int out_x_pos = ScreenWidth() * 0.3f;
	float fDelay = 0.3f;
	SetMouseInputEnabled(false);
	vgui::GetAnimationController()->RunAnimationCommand(this, "Alpha", 0, 0, fDelay, vgui::AnimationController::INTERPOLATOR_LINEAR);
	//vgui::GetAnimationController()->RunAnimationCommand(this, "xpos", out_x_pos, 0, fDelay, vgui::AnimationController::INTERPOLATOR_ACCEL);				
	
	//CLocalPlayerFilter filter;
	//C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.WeaponSlideOff" );
}

void LoadoutDetailsPanel::SlideInPanel()
{
	int in_x_pos = ScreenWidth() * 0.25f;
	//int out_x_pos = ScreenWidth() * 0.3f;
	float fDelay = 0.3f;
	SetBounds(in_x_pos, ScreenHeight() - ScreenHeight() * 0.5f, ScreenWidth() * 0.5f, ScreenHeight() * 0.4f);
	vgui::GetAnimationController()->RunAnimationCommand(this, "Alpha", 255, 0, fDelay, vgui::AnimationController::INTERPOLATOR_LINEAR);
	SetVisible(true);
	SetMouseInputEnabled(true);
	//vgui::GetAnimationController()->RunAnimationCommand(this, "xpos", in_x_pos, 0, fDelay, vgui::AnimationController::INTERPOLATOR_ACCEL);				
	
	//CLocalPlayerFilter filter;
	//C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.WeaponSlideOn" );
}

void LoadoutDetailsPanel::PerformLayout()
{
	int w = GetPanelWidth();
	int h = GetPanelHeight();
	SetSize(w, h);

	//int out_x_pos = ScreenWidth() * 0.3f;
	int in_x_pos = ScreenWidth() * 0.25f;
	int in_y_pos = ScreenHeight() - ScreenHeight() * 0.575f;
	SetPos(in_x_pos, in_y_pos);

	int button_wide = 0.11f * ScreenWidth();
	int button_tall = 0.03f * ScreenHeight();
	int padding = GetPanelPadding();
	
	m_pCloseButton->SetBounds(w - (button_wide + padding), h - button_tall * 1.5f, button_wide, button_tall);

	m_pDescription[0]->SetBounds(padding, padding, w - (padding*2), YRES(10));
	int iFirstIndent = padding + m_pDescription[0]->GetTall() + YRES(3);
	//if ( m_bShowDetails )
		m_pDescription[1]->SetBounds((padding*3) + w/3.0f, iFirstIndent, w - (padding * 3) - (w/3.0f), h * 0.8f - (padding));
	//else
	//	m_pDescription[1]->SetBounds(padding, iFirstIndent, w - (padding * 2), h * 0.8f - (padding));

	KeyValues *pKV = new KeyValues( "ItemModelPanel" );
	pKV->SetInt( "fov", 20 );
	pKV->SetInt( "start_framed", 0 );
	pKV->SetInt( "disable_manipulation", 1 );
	m_pItemModelPanel->ApplySettings( pKV );
	if ( m_bShowDetails )
		m_pItemModelPanel->SetBounds( padding, iFirstIndent, w/3.0f, YRES(40) );
	else
		m_pItemModelPanel->SetBounds( padding, iFirstIndent, w/3.0f, h - iFirstIndent - padding );

	int iDetail_YPos = 0;
	for ( int i=0; i<ASW_WEAPON_DETAILS_MAX; i++ )
	{
		if ( m_WeaponDetail[i]->GetValue() == 0 )
		{
			m_WeaponDetail[i]->SetVisible( false );
			continue;
		}
		int iTall = m_WeaponDetail[i]->GetTall();
		m_WeaponDetail[i]->SetBounds( padding, YRES(40) + iFirstIndent + iDetail_YPos, w/3.0f, iTall );
		iDetail_YPos += iTall;
	}
}

int	LoadoutDetailsPanel::GetPanelWidth()
{
	return ScreenWidth() * 0.5f;
}

int LoadoutDetailsPanel::GetPanelHeight()
{
	return ScreenHeight() * 0.35f;
}

int LoadoutDetailsPanel::GetPanelPadding()
{
	return 10 * (ScreenWidth() / 1024.0f);
}

void LoadoutDetailsPanel::OnThink()
{
	BaseClass::OnThink();

	// check if it's time to show the queued weapon info
	if (GetAlpha() <=0)
	{
		if (m_bQueued)
		{
			m_bQueued = 0;
			m_bRegular = m_bQueuedRegular;
			m_iEquipIndex = m_iQueuedEquipIndex;		
			m_bQueuedRegular = false;
			m_iQueuedEquipIndex = -1;
			SlideInPanel();
			UpdateText();
		}
		else
		{
			//SetVisible(false);
		}
	}

	if ( m_pItemModelPanel )
	{
		Vector vecPos = Vector( -275.0, 0.0, 170.0 );
		QAngle angRot = QAngle( 32.0, 0.0, 0.0 );

		Vector vecBoundsMins, vecBoundsMax;
		m_pItemModelPanel->GetBoundingBox( vecBoundsMins, vecBoundsMax );
		int iMaxBounds = -vecBoundsMins.x + vecBoundsMax.x;
		iMaxBounds = MAX( iMaxBounds, -vecBoundsMins.y + vecBoundsMax.y );
		iMaxBounds = MAX( iMaxBounds, -vecBoundsMins.z + vecBoundsMax.z );
		vecPos *= (float)iMaxBounds/64.0f;

		m_pItemModelPanel->SetCameraPositionAndAngles( vecPos, angRot );
		m_pItemModelPanel->SetModelAnglesAndPosition( QAngle( 0.0f, gpGlobals->curtime * 45.0f , 0.0f ), vec3_origin );
	}
}


void LoadoutDetailsPanel::UpdateText()
{
	CASW_EquipItem* pItem = NULL;
	
	if (m_iEquipIndex != -1)
	{
		if (m_bRegular)
			pItem = ASWEquipmentList()->GetRegular(m_iEquipIndex);
		else
			pItem = ASWEquipmentList()->GetExtra(m_iEquipIndex);

		if (pItem)
		{
			CASW_WeaponInfo* pWeaponData = ASWEquipmentList()->GetWeaponDataFor(pItem->m_EquipClass);	

			m_bShowDetails = ( m_bRegular && pWeaponData->m_flBaseDamage > 0 );

			m_pDescription[0]->SetText(pWeaponData->szEquipLongName);
			m_pDescription[1]->SetText(pWeaponData->szEquipDescription1);
			//m_pDescription[2]->SetText(pWeaponData->szEquipDescription2);
			//m_pDescription[2]->SetText(pWeaponData->szEquipDescription3);

			for ( int i=0; i<ASW_WEAPON_DETAILS_MAX; i++ )
			{
				m_WeaponDetail[i]->SetVisible( m_bShowDetails );
			}

			// fire power
			static wchar_t wszPowerLine[32];
			_snwprintf( wszPowerLine, sizeof( wszPowerLine ), g_pVGuiLocalize->Find( "#asw_weapon_details_firepower" ) );
			int iDamValue = pWeaponData->m_flBaseDamage*pWeaponData->m_iNumPellets;
			wchar_t wzDamValue[10];
			_snwprintf( wzDamValue, ARRAYSIZE( wzDamValue ), L"%d", iDamValue );
			m_WeaponDetail[0]->SetDetails( wszPowerLine, MAX( ((pWeaponData->m_flBaseDamage*pWeaponData->m_iNumPellets)-5.0f)/45.0f, 0.05f ), wzDamValue );

			// fire rate
			static wchar_t wszRateLine[32];
			_snwprintf( wszRateLine, sizeof( wszRateLine ), g_pVGuiLocalize->Find( "#asw_weapon_details_firerate" ) );
			float flRate = pWeaponData->m_flFireRate;
			wchar_t wzFireValue[32];
			if ( flRate <= 0 )
			{
				_snwprintf( wzFireValue, ARRAYSIZE( wzFireValue ), L"" );
				m_WeaponDetail[1]->SetDetails( wszRateLine, 0, wzFireValue );
			}
			else
			{
				_snwprintf( wzFireValue, ARRAYSIZE( wzFireValue ), L"%.1f / %s", (1.0f/flRate), g_pVGuiLocalize->Find( "#asw_weapon_details_seconds" ) );
				if ( flRate <= 0.125f )
					m_WeaponDetail[1]->SetDetails( wszRateLine, 1.0f - MIN( ((pWeaponData->m_flFireRate-0.03f)/0.125f)*0.5f, 0.48f ), wzFireValue );
				else
					m_WeaponDetail[1]->SetDetails( wszRateLine, 1.0f - MIN( ((pWeaponData->m_flFireRate-0.6f)/0.6f)+0.5f, 0.98f ), wzFireValue );
			}

			// reload time
			static wchar_t wszReloadLine[32];
			_snwprintf( wszReloadLine, sizeof( wszReloadLine ), g_pVGuiLocalize->Find( "#asw_weapon_details_reload" ) );
			float flReload = pWeaponData->flReloadTime;
			wchar_t wzReloadValue[10];
			_snwprintf( wzReloadValue, ARRAYSIZE( wzReloadValue ), L"%.1f %s", flReload, g_pVGuiLocalize->Find( "#asw_weapon_details_seconds" ) );
			m_WeaponDetail[2]->SetDetails( wszReloadLine, 1.0f - MIN( (pWeaponData->flReloadTime-1.0f)/1.2f, 0.98f ), wzReloadValue );

			// clip capacity
			static wchar_t wszClipLine[32];
			_snwprintf( wszClipLine, sizeof( wszClipLine ), g_pVGuiLocalize->Find( "#asw_weapon_details_clipsize" ) );
			int iClipValue = pWeaponData->iMaxClip1;
			wchar_t wzClipValue[10];
			_snwprintf( wzClipValue, ARRAYSIZE( wzClipValue ), L"%d", iClipValue );
			m_WeaponDetail[3]->SetDetails( wszClipLine, MIN( (float)pWeaponData->iMaxClip1/200.0f, 1.0f ), wzClipValue );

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

			m_WeaponDetail[4]->SetDetails( wszAltLine, -1, wzAltValue, bHighlightText );
	
			m_pItemModelPanel->ClearMergeMDLs();
			if ( Q_stricmp( pWeaponData->szDisplayModel, "" ) )
			{
				m_pItemModelPanel->SetMDL( pWeaponData->szDisplayModel );
				if ( Q_stricmp( pWeaponData->szDisplayModel2, "" ) )
					m_pItemModelPanel->SetMergeMDL( pWeaponData->szDisplayModel2 );
			}
			else
			{
				m_pItemModelPanel->SetMDL( pWeaponData->szWorldModel );
			}
			
			//m_pItemModelPanel->SetSkin( pScriptCreatedItem->GetInventoryModelSkin() );
			m_pItemModelPanel->SetModelAnim( m_pItemModelPanel->FindAnimByName( "idle" ) );
			m_pItemModelPanel->m_bShouldPaint = true;
			m_pItemModelPanel->SetVisible( true );
		}	
	}
	else
	{
		m_bShowDetails = false;

		m_pDescription[0]->SetText("");
		m_pDescription[1]->SetText("");
		//m_pDescription[2]->SetText("");
		//m_pDescription[3]->SetText("");

		m_pItemModelPanel->m_bShouldPaint = false;
		m_pItemModelPanel->SetVisible( false );

		for ( int i=0; i<ASW_WEAPON_DETAILS_MAX; i++ )
		{
			m_WeaponDetail[i]->SetVisible( false );
		}
	}
	m_pDescription[2]->SetText("");
	m_pDescription[3]->SetText("");
}


void LoadoutDetailsPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetBgColor(Color(30,66,89,192));
	vgui::HFont hSmallFont;
	if (ScreenHeight() < 600)
		hSmallFont = pScheme->GetFont( "VerdanaSmall", IsProportional() );
	else
		hSmallFont = pScheme->GetFont( "Sansman8", IsProportional() );

	for (int i=0;i<4;i++)
	{
		if (m_pDescription[i])
		{
			m_pDescription[i]->SetFgColor(pScheme->GetColor("LightBlue", Color(255,255,255,255)));
			m_pDescription[i]->SetFont(hSmallFont);
		}
	}
	m_pDescription[0]->SetFgColor(Color(255,255,255,255));
	if (!m_bSetAlpha)
	{
		SetAlpha(0);
		//SetVisible(false);
		m_bSetAlpha = true;
	}
}


void LoadoutDetailsPanel::OnCommand( char const *cmd )
{
	if ( !Q_stricmp( cmd, "CloseDetails" ) )
	{
		m_bRegular = false;
		m_iEquipIndex = -1;
		SlideOutPanel();
	}
}