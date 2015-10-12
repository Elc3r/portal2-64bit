#ifndef _LOOTSTATSPANEL_H
#define _LOOTSTATSPANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/EditablePanel.h>


#define LOOT_STATS_MAX_MARINES 4
#define LOOT_STATS_MAX_SWARMOPEDIA_UPDATES 4


namespace vgui
{
	class Label;
	class Button;
	class ImagePanel;
	class PanelListPanel;
};

class CASW_Portrait_Model_Panel;
class PersistentLoadoutItemPanel;
class CItemDescriptionPanel;
class StatsGraph;
class StoryScenePanel;
class SwarmopediaMiniList;

enum StatsType_t
{
	STATS_TYPE_XP_TOTAL,
	STATS_TYPE_MONEY_TOTAL,
	STATS_TYPE_HEALTH,
	STATS_TYPE_DAMAGE_TAKEN,
	STATS_TYPE_KILLS_TOTAL,
	STATS_TYPE_FRIENDLY_FIRE,

	STATS_TYPE_TOTAL
};


struct FoundLoot_t
{
	PersistentLoadoutItemPanel *m_pFoundItemPanel;
	PersistentLoadoutItemPanel *m_pFoundItemIdentifiedPanel;
	CItemDescriptionPanel *m_pItemDescriptionPanel;
	CItemDescriptionPanel *m_pItemDescriptionIdentifiedPanel;
	CUtlVector<vgui::ImagePanel*> m_AttributeImages;
	vgui::ImagePanel *m_ScanningLine;

	float m_flIdentifyTime;
	bool m_bIdentified;

	FoundLoot_t( void )
	{
		m_pFoundItemPanel = NULL;
		m_pItemDescriptionPanel = NULL;
		m_flIdentifyTime = 0.0f;
		m_bIdentified = false;
	}
};


// this shows loot collected and stats from the recently finished mission
class LootStatsPanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( LootStatsPanel, vgui::EditablePanel );
public:
	LootStatsPanel( vgui::Panel *parent, const char *name );
	virtual ~LootStatsPanel();

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnCommand( const char *command );

private:

	bool BreakSplitsTotalIntoCuts( int nPosY, int nCutStart );
	bool SlideCutsIntoPortraits( int nCutStart );

	void ThinkBegin( void );
	void ThinkLoot( void );
	void ThinkLootSlide( void );
	void ThinkXPSplit( void );
	void ThinkXPStats( void );
	void ThinkMoneyStats( void );
	void ThinkAllStats( void );

	void InitStatGraph( int nResource, int nStat );
	void LayoutFoundItems( void );
	void SetDisplayStep( int nDisplayStep );
	void UpdateLootMouseover( void );
	void MakeStatGraphVisible( int nShowStat );
	void SlideFaceToXPos( int nResource, int nXPos );

	void RankStat( int nShowStat, float *flRankValue, int *iRankResource );
	int CalculateMoneyShares( int *nShares, int *iRankResource );

	CSoundPatch	*m_pLoopingSound;
	CSoundPatch	*m_pCountUpSound;

	int m_nResourceIndex[ LOOT_STATS_MAX_MARINES ];
	int m_nResourceCount;

	int m_nLocalPlayerIndex;
	CASW_Portrait_Model_Panel *m_pLocalFaceModelPanel;
	vgui::Panel *m_pLocalFaceModelBG;

	CASW_Portrait_Model_Panel *m_pFaceModelPanel[ LOOT_STATS_MAX_MARINES ];
	vgui::Panel *m_pFaceModelBG[ LOOT_STATS_MAX_MARINES ];
	vgui::Label *m_pPlayerName[ LOOT_STATS_MAX_MARINES ];
	vgui::Label *m_pPlayerRank[ LOOT_STATS_MAX_MARINES ];
	vgui::Label *m_pPlayerMoneyValue[ LOOT_STATS_MAX_MARINES ];
	vgui::Label *m_pPlayerStatValue[ LOOT_STATS_MAX_MARINES ];
	vgui::Panel *m_pPlayerXPBarBG[ LOOT_STATS_MAX_MARINES ];
	vgui::Panel *m_pPlayerXPBarCurrent[ LOOT_STATS_MAX_MARINES ];
	float m_fAwardXP[ LOOT_STATS_MAX_MARINES ];
	int m_nCurrentRank[ LOOT_STATS_MAX_MARINES ];
	float m_fCurrentXP[ LOOT_STATS_MAX_MARINES ];
	float m_fCurrentMoney[ LOOT_STATS_MAX_MARINES ];
	bool m_bAlive[ LOOT_STATS_MAX_MARINES ];

	SwarmopediaMiniList *m_pSwarmopediaList;

	StoryScenePanel *m_pLootStoryScene;
	vgui::Label *m_pLootTitle;
	vgui::Panel *m_pLootBG;
	CUtlVector<FoundLoot_t> m_FoundLoot;

	vgui::Panel *m_pSplitsBG;
	vgui::Label *m_pSplitsTitle;
	vgui::Label *m_pSplitsTotal;
	vgui::Label *m_pSplitsTitle2;
	vgui::Label *m_pSplitsTotal2;
	vgui::Label *m_pSplitsTitle3;
	vgui::Label *m_pSplitsTotal3;
	vgui::ImagePanel *m_pAwardImage[ LOOT_STATS_MAX_MARINES ];
	vgui::Label *m_pSplitsPlayerCut[ LOOT_STATS_MAX_MARINES * 5 ];

	int m_nSplitsTotal;
	int m_nSplitsCurrent;
	int m_nSplitsTotal2;
	int m_nSplitsCurrent2;
	int m_nSplitsTotal3;
	int m_nSplitsCurrent3;

	vgui::Label *m_pGraphsTitle;
	vgui::Panel *m_pGraphsBG;
	vgui::Label *m_pGraphsValueLabel1;
	vgui::Label *m_pGraphsValueLabel2;
	vgui::Label *m_pGraphsValueLabel3;
	vgui::Label *m_pGraphsValueLabel4;
	vgui::Label *m_pGraphsValueLabel5;
	vgui::Label *m_pGraphsValueLabel6;
	vgui::Label *m_pGraphsValueLabel7;

	StatsGraph *m_pStatsGraphs[ LOOT_STATS_MAX_MARINES ][ STATS_TYPE_TOTAL ];
	vgui::ImagePanel *m_pStatsIcons[ STATS_TYPE_TOTAL ];

	int m_nTotalGroupMoney;
	int m_nSurvivors;

	CPanelAnimationVarAliasType( int, m_iPortraitSpacing, "PortraitSpacing", "20", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iFoundItemBorder, "FoundItemBorder", "5", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iStatIconTall, "StatIconTall", "32", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iAttributeIconTall, "AttributeIconTall", "8", "proportional_int" );

	vgui::Button *m_pNextButton;

	int m_nDisplayStep;
	int m_nDisplayStepInternalCount;
	float m_flDisplayStepTime;
};


template <class T>
void InitElements( vgui::Panel *pParent, const char *pchBaseName, T **pPanels, int nPanels );
void InitElements( vgui::Panel *pParent, const char *pchBaseName, vgui::Label **pPanels, int nPanels );


#endif // _INCLUDED_SELECTSUITPANEL_H
