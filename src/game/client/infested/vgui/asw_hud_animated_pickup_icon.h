#ifndef ASW_HUD_ANIMATED_PICKUP_ICON_H
#define ASW_HUD_ANIMATED_PICKUP_ICON_H
#ifdef _WIN32
#pragma once
#endif

#include "hudelement.h"
#include <vgui_controls/EditablePanel.h>
#include <vgui_controls/RichText.h>

namespace vgui
{
	class ImagePanel;
};

//---------------------------------------------------------------------------------------------
// Purpose:  Creates an icon that moves across the screen and then fades out
//---------------------------------------------------------------------------------------------

struct animated_pickup_params_t
{
	int iStartX;
	int iStartY;
	int iEndX;
	int iEndY;
	int iTall;
	int iWide;
	int iAmount;
	bool bShowAmount;
	float flDuration;
	vgui::Panel *pParent;
	char *pszIconImage;
	Color rgbColor;
	Color rgbBgColor;

	animated_pickup_params_t( void )
	{
		iStartX = 0;
		iStartY = 0;
		iEndX = 256;
		iEndY = 256;
		iTall = 32;
		iWide = 32;
		iAmount = 1;
		bShowAmount = true;
		flDuration = 1.5f;
		rgbColor = Color( 128, 128, 128, 255 );
		rgbBgColor = Color( 0, 0, 0, 160 );
	}
};

class CASWAnimatedPickupIcon : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASWAnimatedPickupIcon, public vgui::Panel );
public:
	CASWAnimatedPickupIcon( animated_pickup_params_t &params, vgui::Panel* pParent );

	virtual ~CASWAnimatedPickupIcon();

	void Initialize( void );
	
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );
	virtual void PerformLayout();
	virtual void OnThink();

protected:
	vgui::Label *m_pAmountLabel;
	vgui::ImagePanel *m_pIconImage;
	animated_pickup_params_t m_params;
	float m_fStartTime;
	bool m_bAnimating;
};

#endif	// ASW_HUD_ANIMATED_PICKUP_ICON_H