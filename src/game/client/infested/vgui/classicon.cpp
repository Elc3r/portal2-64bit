#include "cbase.h"
#include <vgui_controls/ImagePanel.h>
#include "ClassIcon.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_debug_tooltips;

ClassIcon::ClassIcon( vgui::Panel *parent, const char *name ) :
	vgui::Panel( parent, name )
{
	m_pClassImage = new vgui::ImagePanel( this, "ClassImage" );
	m_pClassImage->SetShouldScaleImage( true );
}

void ClassIcon::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	UpdateClassImage();
	SetPaintBackgroundEnabled( false );
}

void ClassIcon::PerformLayout()
{
	BaseClass::PerformLayout();

	int w, t;
	GetSize(w, t);
	m_pClassImage->SetBounds(0, 0, w, t);
}

void ClassIcon::SetClass( ASW_Marine_Class marineClass )
{
	if ( m_MarineClass != marineClass )
	{
		m_MarineClass = marineClass;
		UpdateClassImage();
	}
}

void ClassIcon::UpdateClassImage()
{
	switch ( m_MarineClass )
	{
		case MARINE_CLASS_NCO: m_pClassImage->SetImage( "class_icons/officer" ); break;
		case MARINE_CLASS_SPECIAL_WEAPONS: m_pClassImage->SetImage( "class_icons/special_weapons" ); break;
		case MARINE_CLASS_MEDIC: m_pClassImage->SetImage( "class_icons/medic" ); break;
		case MARINE_CLASS_TECH: m_pClassImage->SetImage( "class_icons/tech_engineer" ); break;
	}

	SetVisible( m_MarineClass > MARINE_CLASS_UNDEFINED && m_MarineClass < NUM_MARINE_CLASSES );
}