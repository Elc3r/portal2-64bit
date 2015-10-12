//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef DOTA_BUTTON_H
#define DOTA_BUTTON_H

#include "dota_shareddefs.h"
#include <vgui_controls/Button.h>

class CDOTA_Model_Panel;

class CDOTAButton : public vgui::Button
{
private:
	DECLARE_CLASS_SIMPLE( CDOTAButton, vgui::Button );

public:
	CDOTAButton(vgui::Panel *parent, const char *panelName );

	void Reset( void );
	void SetTexture( const char *pszTextureName );

	virtual void Paint( void );
	virtual void OnTick( void );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void DoClick( void );

	//COOLDOWN
	void SetUsesCooldown( bool bToggle ) { m_bUsesCooldown = bToggle; }
	void SetCooldownLength( float flLength );
	void SetCooldownEnd( float flEnd ) { m_flCooldownEnd = flEnd; }
	bool IsCooldownReady( void ) { return gpGlobals->curtime >= m_flCooldownEnd; }
	void ManageCooldownTimer( void );

	void ApplySettings( KeyValues *inResourceData );

	//MANA
	void SetManaState( bool bMana ) { m_bHasEnoughMana = bMana; }
	void SetUsesMana( bool bToggle ) { m_bUsesMana = bToggle; }

	//BEHAVIORS
	void SetButtonIsPassive( bool bPassive ) { m_bIsPassive = bPassive; }

	//TOOLTIP
	void SetTooltipText( const char *pText );

	//Use a model image
	void SetModelImage( const char *pszModel, float fDistance = 32.0f );
	void SetModelAnim( const char *pszName );
	
private:

	//COOLDOWN
	bool m_bUsesCooldown;
	float m_flCooldownLength;
	float m_flCooldownEnd;

	//MANA
	bool m_bUsesMana;
	bool m_bHasEnoughMana;

	//BEHAVIORS
	bool m_bIsPassive;

	int m_nMaterial;
	int m_nWhiteMaterial;
	int m_nPassiveMaterial;

	bool m_bModelImage;
	
	CDOTA_Model_Panel *m_pModelPanel;
};


#endif // DOTA_BUTTON_H
