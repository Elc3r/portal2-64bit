//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef DOTA_FILLED_IMAGE_H
#define DOTA_FILLED_IMAGE_H

#include "dota_shareddefs.h"
#include <vgui_controls/EditablePanel.h>

class CDOTAFilledImage : public vgui::EditablePanel
{
private:
	DECLARE_CLASS_SIMPLE( CDOTAFilledImage, vgui::EditablePanel );

public:
	CDOTAFilledImage(vgui::Panel *parent, const char *panelName );

	virtual void Paint( void );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void ApplySettings( KeyValues *inResourceData );

	void Reset( void );
	void SetTexture( const char *pszTextureName );
	void SetBackgroundTexture( const char *pszTextureName );
	void SetFraction( float flFraction );
	float GetFraction( void ) { return m_flPercent; }

	void PaintCircular();
	void PaintHorizontalOrVertical();

	void SetTeam( int iTeam ) { m_iTeam = iTeam; }
	void SetColor( Color color ) { m_RenderColor = color; }
	void SetBackgroundColor( Color color ) { m_BackgroundRenderColor = color; }
	
private:

	int m_iMaterial;
	int m_iBackgroundMaterial;

	float m_flPercent;
	bool m_bHorizontal;
	bool m_bVertical;

	int m_iTeam;

	Color m_RenderColor;
	Color m_BackgroundRenderColor;

	float m_flProgressBarMin;
	float m_flProgressBarMax;
};


#endif // DOTA_FILLED_IMAGE_H
