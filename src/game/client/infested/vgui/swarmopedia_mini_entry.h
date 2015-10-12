#ifndef _INCLUDED_SWARMOPEDIA_MINI_ENTRY_H
#define _INCLUDED_SWARMOPEDIA_MINI_ENTRY_H

#include <vgui_controls/EditablePanel.h>
#include <vgui/ISurface.h>

namespace vgui
{
	class Label;
	class ImagePanel;
	class PanelListPanel;
};
struct swarmopedia_data_t;
struct swarmopedia_entry_t;

// Shows a small entry in the swarmopedia: the alien's picture, name and short description.

class SwarmopediaMiniEntry : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( SwarmopediaMiniEntry, vgui::EditablePanel );
public:
	SwarmopediaMiniEntry(vgui::Panel *parent, const char *name);

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

	void InitFrom( const swarmopedia_entry_t *pEntry, const swarmopedia_data_t *pData );

private:
	vgui::ImagePanel *m_pImage;
	vgui::Label *m_pNameLabel;
	vgui::Label *m_pLevelLabel;
	vgui::Label *m_pQualityLabel;
	vgui::Label *m_pDescriptionLabel;
};

// shows a list of mini entries

class SwarmopediaMiniList : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( SwarmopediaMiniList, vgui::EditablePanel );
public:
	SwarmopediaMiniList(vgui::Panel *parent, const char *name);

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

	void InitDiscoveredAliens();
	int GetNumEntries();

private:
	vgui::Label *m_TitleLabel;
	vgui::PanelListPanel *m_pList;
};

#endif // _INCLUDED_SWARMOPEDIA_MINI_ENTRY_H