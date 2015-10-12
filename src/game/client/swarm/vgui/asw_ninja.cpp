
#include "cbase.h"
#include "asw_ninja.h"

#include "vgui_controls/Label.h"
#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/TextEntry.h"




// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CASW_Ninja::CASW_Ninja( vgui::Panel *parent, const char *name ) : BaseClass( parent, name )
{
	// == MANAGED_MEMBER_CREATION_START: Do not edit by hand ==
	m_pTitle = new vgui::Label( this, "Title", "" );
	m_pSubTitle = new vgui::Label( this, "SubTitle", "" );
	m_pWord = new vgui::Label( this, "Word", "" );
	m_pStuff = new vgui::Label( this, "Stuff", "" );
	m_pIcon = new vgui::ImagePanel( this, "Icon" );
	m_pNameBox = new vgui::TextEntry( this, "NameBox" );
	m_pTest = new vgui::Label( this, "Test", "" );
	m_pTezor = new vgui::Label( this, "Tezor", "" );
	m_pImportant = new vgui::Label( this, "Important", "" );
	m_pRoboStyle = new vgui::ImagePanel( this, "RoboStyle" );
	// == MANAGED_MEMBER_CREATION_END ==
}

CASW_Ninja::~CASW_Ninja()
{

}

void CASW_Ninja::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	
	LoadControlSettings( "resource/ui/asw_ninja.res" );
}

void CASW_Ninja::PerformLayout()
{
	BaseClass::PerformLayout();
}

void CASW_Ninja::OnThink()
{
	BaseClass::OnThink();
}












