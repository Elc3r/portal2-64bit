#ifndef DOTA_HUD_UNIT_INFO_H
#define DOTA_HUD_UNIT_INFO_H
#ifdef _WIN32
#pragma once
#endif

#include "hud.h"
#include "hudelement.h"
#include "dota_filled_image.h"


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudDOTAUnitInfoElement : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudDOTAUnitInfoElement, vgui::EditablePanel );

public:
	CHudDOTAUnitInfoElement(Panel *parent, const char *panelName);
	~CHudDOTAUnitInfoElement();

	virtual void Paint( void );
	virtual bool IsVisible();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	void SetUnit( CBaseEntity *pUnit, bool bHero );
	CBaseEntity *GetUnit( void ) { return m_hUnit; }

	void PrepareSettings( void );

private:
	EHANDLE m_hUnit;
	CDOTAFilledImage *m_pBackgroundImage;
	CDOTAFilledImage *m_pBackgroundEmptyImage;
	CDOTAFilledImage *m_pHealthBar;
	CDOTAFilledImage *m_pManaBar;

	vgui::Label		*m_pHeroLabel;
	bool m_bHero;
};

class CHudDOTAOverHeadPanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudDOTAOverHeadPanel, vgui::EditablePanel );

public:
	CHudDOTAOverHeadPanel(Panel *parent, const char *panelName);
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
};

struct messageinfo_t
{
	int iMessageType;
	int iValue;
	Vector vPosition;
	Color color;
	float flStartTime;
	wchar_t text[MAX_PATH];
	CHudDOTAOverHeadPanel *pPanel;
};

struct messagetemplate_t
{
	Color color;
	float flDisplayTime;
	const char *prefix;
	const char *postfix;
};


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudUnitInfo : public CHudElement, public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudUnitInfo, vgui::EditablePanel );

public:
	CHudUnitInfo( const char *pElementName );

	virtual bool ShouldDraw( void );
	virtual void Paint( void );
	int GetYOffSet( messageinfo_t *info );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	void AddUnit( CBaseEntity *pNPC )
	{
		if ( m_NPCs.IsValidIndex( m_NPCs.Find( pNPC ) ) == false )
		{
			m_NPCs.AddToTail( pNPC );
		}
	}

	void RemoveUnit( CBaseEntity *pNPC )
	{
		m_NPCs.FindAndRemove( pNPC );

		CHudDOTAUnitInfoElement *pElement = GetElementInList( pNPC );

		if ( pElement )
		{
			m_Elements.FindAndRemove( pElement );
			delete pElement;
		}
	}

	void AddKillInfo( messageinfo_t info  )
	{
		m_Kills.AddToTail( info );
	}

	virtual void LevelInit( void ) 
	{ 
		m_NPCs.RemoveAll();
		m_Kills.RemoveAll();
		m_Elements.PurgeAndDeleteElements();
	};

	CHudDOTAUnitInfoElement *GetElementInList( CBaseEntity *pEntity );

private:

	CUtlVector< EHANDLE >	m_NPCs; 
	CUtlVector< messageinfo_t > m_Kills;
	CUtlVector< CHudDOTAUnitInfoElement * > m_Elements;

	vgui::HFont m_hFont;
};


void DOTA_UnitInfoAdd( C_DOTA_BaseNPC *pUnit );
void DOTA_UnitInfoRemove( C_DOTA_BaseNPC *pUnit );
void DOTA_UnitInfoAddKillInfo( messageinfo_t info );

#endif //DOTA_HUD_UNIT_INFO_H