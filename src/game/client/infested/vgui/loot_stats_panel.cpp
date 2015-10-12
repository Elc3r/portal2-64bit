#include "cbase.h"

#include "loot_stats_panel.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/Button.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/PanelListPanel.h>
#include "BriefingPropertySheet.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "c_asw_marine.h"
#include "asw_persistent_marines.h"
#include "c_asw_weapon.h"
#include "c_asw_ammo.h"
#include "controller_focus.h"
#include "asw_portrait_model_panel.h"
#include "PersistentLoadoutItemPanel.h"
#include "ItemDescriptionPanel.h"
#include "stats_graph.h"
#include "story_scene_panel.h"
#include "soundenvelope.h"
#include "vprof.h"
#include "swarmopedia_mini_entry.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>


#define LOOT_STATS_REVEAL_TIME 1.2f


#define LOOT_STATS_DELAY_IN_STEP( fSeconds, nNextStep )			\
	if ( gpGlobals->curtime >= m_flDisplayStepTime + fSeconds )	\
	{															\
		m_flDisplayStepTime = gpGlobals->curtime;				\
		m_nDisplayStepInternalCount = nNextStep;				\
	}															\
	else														\
	{															\
		return;													\
	}

#define LOOT_STATS_NEXT_STEP( nNextStep )		\
	m_flDisplayStepTime = gpGlobals->curtime;	\
	m_nDisplayStepInternalCount = nNextStep;


enum LootStatsDisplayStep_t
{
	LOOT_STATS_DISPLAY_STEP_BEGIN,
	LOOT_STATS_DISPLAY_STEP_LOOT,
	LOOT_STATS_DISPLAY_STEP_LOOT_SLIDE,
	LOOT_STATS_DISPLAY_STEP_XP_SPLIT,
	LOOT_STATS_DISPLAY_STEP_XP_STATS,
	LOOT_STATS_DISPLAY_STEP_MONEY_STATS,
	LOOT_STATS_DISPLAY_STEP_ALL_STATS,

	LOOT_STATS_DISPLAY_STEP_TOTAL
};


struct StatsGraphInfo_t
{
	char *m_pchName;
	char *m_pchDescription;
	char *m_pchImage;
	float m_flMaxValue;
};


StatsGraphInfo_t g_StatsGraphInfo[ STATS_TYPE_TOTAL ] = 
{
	{ "#asw_stats_xp",			"#asw_stats_xp_desc",			"swarm/Briefing/statheal", 1.0f },
	{ "#asw_stats_money",		"#asw_stats_money_desc",		"swarm/Briefing/statheal", 1.0f },
	{ "#asw_stats_health",		"#asw_stats_health_desc",		"swarm/Briefing/statheal", 1.0f },
	{ "#asw_stats_damage",		"#asw_stats_damage_desc",		"swarm/Briefing/statdamage", 1.0f },
	{ "#asw_stats_tkills",		"#asw_stats_tkills_desc",		"swarm/Briefing/statkilled", 1.0f },
	{ "#asw_stats_ff",			"#asw_stats_ff_desc",			"swarm/Briefing/statfriendly", 1.0f },
};


using namespace vgui;

extern ConVar asw_portrait_3D_face;


template <class T>
void InitElements( vgui::Panel *pParent, const char *pchBaseName, T **pPanels, int nPanels )
{
	char szPanelName[ 64 ];
	Q_strncpy( szPanelName, pchBaseName, sizeof( szPanelName ) );
	int nIndexChar = Q_strlen( szPanelName ) - 1;

	for ( int i = 0; i < nPanels; ++i )
	{
		char chNumber = '1' + i;

		szPanelName[ nIndexChar ] = chNumber;
		pPanels[ i ] = new T( pParent, szPanelName );
	}
}

void InitElements( vgui::Panel *pParent, const char *pchBaseName, vgui::Label **pPanels, int nPanels )
{
	char szPanelName[ 64 ];
	Q_strncpy( szPanelName, pchBaseName, sizeof( szPanelName ) );
	int nIndexChar = Q_strlen( szPanelName ) - 1;

	for ( int i = 0; i < nPanels; ++i )
	{
		char chNumber = '1' + i;

		szPanelName[ nIndexChar ] = chNumber;
		pPanels[ i ] = new vgui::Label( pParent, szPanelName, "" );
	}
}


LootStatsPanel::LootStatsPanel( Panel *parent, const char *name ) : EditablePanel( parent, name )
{
	VPROF("LootStatsPanel ctor");

	// This looping sound causes all the game sounds to duck
	CLocalPlayerFilter filter;
	m_pLoopingSound = CSoundEnvelopeController::GetController().SoundCreate( filter, 0, "asw_song.StatsScreenMusic" );
	CSoundEnvelopeController::GetController().Play( m_pLoopingSound, 1.0, 100 );

	m_pCountUpSound = NULL;

	// Splits
	m_pSplitsBG = new vgui::Panel( this, "SplitsBG" );
	m_pSplitsTitle = new vgui::Label( this, "SplitsTitle", "" );
	m_pSplitsTotal = new vgui::Label( this, "SplitsTotal", "" );
	m_pSplitsTitle2 = new vgui::Label( this, "SplitsTitle2", "" );
	m_pSplitsTotal2 = new vgui::Label( this, "SplitsTotal2", "" );
	m_pSplitsTitle3 = new vgui::Label( this, "SplitsTitle3", "" );
	m_pSplitsTotal3 = new vgui::Label( this, "SplitsTotal3", "" );

	InitElements<vgui::ImagePanel>( this, "AwardImage1", m_pAwardImage, LOOT_STATS_MAX_MARINES );

	InitElements( this, "SplitsPlayerCut1", m_pSplitsPlayerCut, LOOT_STATS_MAX_MARINES * 5 );

	// Graphs
	m_pGraphsTitle = new vgui::Label( this, "GraphsTitle", "" );
	m_pGraphsBG = new vgui::Panel( this, "GraphsBG" );

	m_pGraphsValueLabel1 = new vgui::Label( this, "GraphsValueLabel1", "" );
	m_pGraphsValueLabel2 = new vgui::Label( this, "GraphsValueLabel2", "" );
	m_pGraphsValueLabel3 = new vgui::Label( this, "GraphsValueLabel3", "" );
	m_pGraphsValueLabel4 = new vgui::Label( this, "GraphsValueLabel4", "" );
	m_pGraphsValueLabel5 = new vgui::Label( this, "GraphsValueLabel5", "" );
	m_pGraphsValueLabel6 = new vgui::Label( this, "GraphsValueLabel6", "" );
	m_pGraphsValueLabel7 = new vgui::Label( this, "GraphsValueLabel7", "" );

	for ( int iStat = 0; iStat < STATS_TYPE_TOTAL; iStat++ )
	{
		m_pStatsIcons[ iStat ] = new vgui::ImagePanel( this, "BarIcon" );
		m_pStatsIcons[ iStat ]->SetShouldScaleImage( true );
		m_pStatsIcons[ iStat ]->SetDrawColor( Color( 255, 255, 255, 255 ) );
		m_pStatsIcons[ iStat ]->SetImage( g_StatsGraphInfo[ iStat ].m_pchImage );
	}

	m_pLocalFaceModelPanel = new CASW_Portrait_Model_Panel( this, "FaceModelPanelLocal" );
	m_pLocalFaceModelBG = new vgui::Panel( this, "FaceModelBGLocal" );

	InitElements<CASW_Portrait_Model_Panel>( this, "FaceModelPanel1", m_pFaceModelPanel, LOOT_STATS_MAX_MARINES );
	InitElements<vgui::Panel>( this, "FaceModelBG1", m_pFaceModelBG, LOOT_STATS_MAX_MARINES );
	InitElements( this, "PlayerName1", m_pPlayerName, LOOT_STATS_MAX_MARINES );
	InitElements( this, "PlayerRank1", m_pPlayerRank, LOOT_STATS_MAX_MARINES );
	InitElements( this, "PlayerMoneyValue1", m_pPlayerMoneyValue, LOOT_STATS_MAX_MARINES );
	InitElements( this, "PlayerStatValue1", m_pPlayerStatValue, LOOT_STATS_MAX_MARINES );
	InitElements<vgui::Panel>( this, "PlayerXPBarBG1", m_pPlayerXPBarBG, LOOT_STATS_MAX_MARINES );
	InitElements<vgui::Panel>( this, "PlayerXPBarCurrent1", m_pPlayerXPBarCurrent, LOOT_STATS_MAX_MARINES );

	for ( int i = 0; i < LOOT_STATS_MAX_MARINES; ++i )
	{
		for ( int iStat = 0; iStat < STATS_TYPE_TOTAL; iStat++ )
		{
			m_pStatsGraphs[ i ][ iStat ] = NULL;
		}
	}

	m_nResourceCount = 0;

	// Clear out max chart values
	for ( int nStat = 0; nStat < STATS_TYPE_TOTAL; nStat++ )
	{
		g_StatsGraphInfo[ nStat ].m_flMaxValue = 1.0f;
	}

	// Init data from all the players
	m_nSurvivors = 0;
	m_nLocalPlayerIndex = -1;

	for ( int i = 0; i < ASWGameResource()->GetNumMarineResources() && m_nResourceCount < LOOT_STATS_MAX_MARINES; ++i )
	{
		CASW_Marine_Resource *pMR = ASWGameResource()->GetMarineResource( i );
		if ( !pMR )
			continue;

		CASW_Marine_Profile *pProfile = pMR->GetProfile();
		if ( !pProfile )
			continue;

		C_ASW_Player *pPlayer = pMR->GetCommander();
		if ( !pPlayer )
			continue;

		bool bIsLocalPlayer = ( pPlayer == C_BasePlayer::GetLocalPlayer() );

		if ( bIsLocalPlayer )
		{
			m_nLocalPlayerIndex = m_nResourceCount;
		}

		m_nResourceIndex[ m_nResourceCount ] = i;

		m_nCurrentRank[ m_nResourceCount ] = pProfile->GetLevel();

		m_pPlayerName[ m_nResourceCount ]->SetText( pPlayer->GetPlayerName() );
		m_pPlayerRank[ m_nResourceCount ]->SetText( VarArgs( "Rank: %i", m_nCurrentRank[ m_nResourceCount ] ) ); // TODO: Localize

		for ( int nStat = 0; nStat < STATS_TYPE_TOTAL; nStat++ )
		{
			m_pStatsGraphs[ m_nResourceCount ][ nStat ] = new StatsGraph( m_pGraphsBG, "StatsGraph" );
			InitStatGraph( m_nResourceCount, nStat );
			m_pStatsGraphs[ m_nResourceCount ][ nStat ]->SetHighlight( bIsLocalPlayer );
		}

		C_ASW_Marine *pMarine = pMR->GetMarineEntity();
		m_bAlive[ m_nResourceCount ] = pMarine && !pMarine->m_bKnockedOut && pMarine->IsAlive();

		if ( m_bAlive[ m_nResourceCount ] )
		{
			m_nSurvivors++;
		}

		m_nResourceCount++;
	}

	// Get new swarmopedia entries
	m_pSwarmopediaList = new SwarmopediaMiniList( this, "SwarmopediaList" );
	m_pSwarmopediaList->InitDiscoveredAliens();

	// Get all the unidentified items
	m_pLootStoryScene = new StoryScenePanel( this, "StoryScenePanel" );

	m_pLootTitle = new vgui::Label( this, "LootTitle", "#asw_loot_scavenged" );
	m_pLootBG = new vgui::Panel( this, "LootBG" );

	if ( m_nLocalPlayerIndex != -1 )
	{
		CASW_Marine_Resource *pMR = ASWGameResource()->GetMarineResource( m_nResourceIndex[ m_nLocalPlayerIndex ] );
		if ( pMR )
		{
			// Get the found items
			for ( int i = 0; i < pMR->m_hScavengedLoot.Count(); i++ )
			{
				CASW_Weapon *pWeapon = dynamic_cast<CASW_Weapon*>( pMR->m_hScavengedLoot[ i ].Get() );
				if ( pWeapon && !pWeapon->IsIdentified() && !dynamic_cast<CASW_Ammo*>( pWeapon ) )
				{
					int nLoot = m_FoundLoot.AddToTail();
					FoundLoot_t *pLoot = &(m_FoundLoot[ nLoot ]);

					pLoot->m_pFoundItemPanel = new PersistentLoadoutItemPanel( m_pLootBG, "FoundItemPanel" );
					pLoot->m_pFoundItemPanel->SetItemEntity( pWeapon );

					pLoot->m_pFoundItemIdentifiedPanel = new PersistentLoadoutItemPanel( m_pLootBG, "FoundItemPanel" );
					pLoot->m_pFoundItemIdentifiedPanel->SetForceIdentified( true );
					pLoot->m_pFoundItemIdentifiedPanel->SetItemEntity( pWeapon );
					pLoot->m_pFoundItemIdentifiedPanel->SetVisible( false );

					pLoot->m_pItemDescriptionPanel = new CItemDescriptionPanel( m_pLootBG, "FoundItemDescriptionPanel" );
					pLoot->m_pItemDescriptionPanel->SetWeapon( pWeapon );

					pLoot->m_pItemDescriptionIdentifiedPanel = new CItemDescriptionPanel( m_pLootBG, "FoundItemDescriptionPanel" );
					pLoot->m_pItemDescriptionIdentifiedPanel->SetForceIdentified( true );
					pLoot->m_pItemDescriptionIdentifiedPanel->SetWeapon( pWeapon );
					pLoot->m_pItemDescriptionIdentifiedPanel->SetVisible( false );

					int nCompareLine = 0;
					CCompareLineLabel *pCompareLine = pLoot->m_pItemDescriptionIdentifiedPanel->GetAttributeLine( nCompareLine );
					while ( pCompareLine )
					{
						if ( pCompareLine->IsVisible() )
						{
							vgui::ImagePanel *pIcon = pCompareLine->GetAttributeIcon();
							if ( pIcon )
							{
								vgui::ImagePanel *pNewIcon = new vgui::ImagePanel( pLoot->m_pFoundItemPanel, "AttribIcon" );
								pNewIcon->SetShouldScaleImage( true );
								pNewIcon->SetImage( pIcon->GetImageName() );
								pNewIcon->SetDrawColor( pIcon->GetDrawColor() );
								pNewIcon->SetVisible( false );

								pLoot->m_AttributeImages.AddToTail( pNewIcon );
							}
						}

						nCompareLine++;
						pCompareLine = pLoot->m_pItemDescriptionIdentifiedPanel->GetAttributeLine( nCompareLine );
					}

					pLoot->m_ScanningLine = new vgui::ImagePanel( pLoot->m_pFoundItemPanel, "ScanningLine" );
					pLoot->m_ScanningLine->SetShouldScaleImage( true );
					pLoot->m_ScanningLine->SetImage( "hud/loot_scanner" );
					pLoot->m_ScanningLine->SetVisible( false );
				}
			}
		}
	}
	
	m_pNextButton = new vgui::Button( this, "NextButton", "#asw_mission_grid", this, "MissionGrid" );

	m_nDisplayStep = LOOT_STATS_DISPLAY_STEP_TOTAL;
	SetDisplayStep( LOOT_STATS_DISPLAY_STEP_BEGIN );

	if ( GetControllerFocus() )
	{
		GetControllerFocus()->AddToFocusList( m_pNextButton );
	}
}
	
LootStatsPanel::~LootStatsPanel()
{
	if ( GetControllerFocus() )
	{
		GetControllerFocus()->RemoveFromFocusList( m_pNextButton );
	}

	if ( m_pLoopingSound )
	{			
		CSoundEnvelopeController::GetController().SoundDestroy( m_pLoopingSound );
		m_pLoopingSound = NULL;
	}

	if ( m_pCountUpSound )
	{			
		CSoundEnvelopeController::GetController().SoundDestroy( m_pCountUpSound );
		m_pCountUpSound = NULL;
	}
}

void LootStatsPanel::OnThink()
{
	BaseClass::OnThink();

	if ( !ASWGameResource() || !ASWPersistentMarines() )
		return;

	for ( int i = 0; i < m_nResourceCount; ++i )
	{
		CASW_Marine_Resource *pMR = ASWGameResource()->GetMarineResource( m_nResourceIndex[ i ] );
		if ( !pMR )
			continue;

		CASW_Marine_Profile *pProfile = pMR->GetProfile();
		if ( !pProfile )
			continue;

		if ( i == m_nLocalPlayerIndex )
		{
			m_pLocalFaceModelPanel->InitFromProfile( pProfile );
		}
		else
		{
			m_pFaceModelPanel[ i ]->InitFromProfile( pProfile );
		}
	}

	switch ( m_nDisplayStep )
	{
	case LOOT_STATS_DISPLAY_STEP_BEGIN:
		ThinkBegin();
		break;
	case LOOT_STATS_DISPLAY_STEP_LOOT:
		ThinkLoot();
		break;
	case LOOT_STATS_DISPLAY_STEP_LOOT_SLIDE:
		ThinkLootSlide();
		break;
	case LOOT_STATS_DISPLAY_STEP_XP_SPLIT:
		ThinkXPSplit();
		break;
	case LOOT_STATS_DISPLAY_STEP_XP_STATS:
		ThinkXPStats();
		break;
	case LOOT_STATS_DISPLAY_STEP_MONEY_STATS:
		ThinkMoneyStats();
		break;
	case LOOT_STATS_DISPLAY_STEP_ALL_STATS:
		ThinkAllStats();
		break;
	}
}

void LootStatsPanel::PerformLayout()
{
	SetSize( ScreenWidth(), ScreenHeight() );

	for ( int i = 0; i < m_FoundLoot.Count(); ++i )
	{
		FoundLoot_t *pLoot = &(m_FoundLoot[ i ]);
		if ( pLoot )
		{
			pLoot->m_pFoundItemPanel->SetAlpha( 0 );
		}
	}

	LayoutFoundItems();

	int nGraphBGX, nGraphBGY;
	m_pGraphsBG->GetPos( nGraphBGX, nGraphBGY );

	for ( int iStat = 0; iStat < STATS_TYPE_TOTAL; iStat++ )
	{
		m_pStatsIcons[ iStat ]->SetPos( nGraphBGX + m_iStatIconTall * iStat, 
										nGraphBGY - m_iFoundItemBorder - m_iStatIconTall );
		m_pStatsIcons[ iStat ]->SetWide( m_iStatIconTall );
		m_pStatsIcons[ iStat ]->SetTall( m_iStatIconTall );
		m_pStatsIcons[ iStat ]->SetAlpha( m_nDisplayStep >= LOOT_STATS_DISPLAY_STEP_LOOT_SLIDE ? 255 : 0 );
	}

	int nStatsGraphsWide = m_pGraphsBG->GetWide() - m_iFoundItemBorder * 3;
	int nStatsGraphsTall = m_pGraphsBG->GetTall() - m_iFoundItemBorder * 2;

	for ( int iResource = 0; iResource < m_nResourceCount; ++iResource )
	{
		for ( int iStat = 0; iStat < STATS_TYPE_TOTAL; iStat++ )
		{
			StatsGraph *pStatsGraph = m_pStatsGraphs[ iResource ][ iStat ];
			if ( !pStatsGraph )
				continue;

			pStatsGraph->SetZPos( 2 + ( m_nResourceCount - iResource ) );
			pStatsGraph->SetPos( m_iFoundItemBorder, m_iFoundItemBorder );
			pStatsGraph->SetWide( nStatsGraphsWide );
			pStatsGraph->SetTall( nStatsGraphsTall );
			pStatsGraph->SetLineColor( m_pFaceModelBG[ iResource ]->GetBgColor() );
			pStatsGraph->SetRangeMaxOnly( g_StatsGraphInfo[ iStat ].m_flMaxValue );
		}
	}
}

void LootStatsPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	LoadControlSettings( "resource/UI/LootStatsPanel.res" );
}

void LootStatsPanel::OnCommand( const char* command )
{
	if ( !Q_stricmp( command, "MissionGrid" ) )
	{
		BriefingPropertySheet *pParent = dynamic_cast<BriefingPropertySheet*>( GetParent() );
		if ( pParent )
		{
			pParent->SetActivePage( pParent->GetPage( pParent->FindPage( this ) + 1 ) );
		}
	}
}

bool LootStatsPanel::BreakSplitsTotalIntoCuts( int nPosY, int nCutStart )
{
	for ( int nCut = 0; nCut < 4; ++nCut )
	{
		vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsPlayerCut[ nCutStart + nCut ], "Alpha", 255, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
	}

	int nTotalPosX, nTotalPosY;
	m_pSplitsTotal->GetPos( nTotalPosX, nTotalPosY );

	int nCenterCutPosX = nTotalPosX + ( m_pSplitsTotal->GetWide() / 2 ) - ( m_pSplitsPlayerCut[ nCutStart ]->GetWide() / 2 );

	for ( int nCut = 0; nCut < 4; ++nCut )
	{
		m_pSplitsPlayerCut[ nCutStart + nCut ]->SetPos( nCenterCutPosX, nPosY );
	}

	int nPortraitPosX, nPortraitPosY;
	vgui::Panel *pFaceModelBG = ( m_nLocalPlayerIndex == 0 ? m_pLocalFaceModelBG : m_pFaceModelBG[ 0 ] );
	pFaceModelBG->GetPos( nPortraitPosX, nPortraitPosY );
	vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsPlayerCut[ nCutStart + 0 ], "xpos", nPortraitPosX, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
	vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsPlayerCut[ nCutStart + 0 ], "ypos", nPosY + m_pSplitsTotal->GetTall(), 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );

	pFaceModelBG = ( m_nLocalPlayerIndex == 1 ? m_pLocalFaceModelBG : m_pFaceModelBG[ 1 ] );
	pFaceModelBG->GetPos( nPortraitPosX, nPortraitPosY );
	vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsPlayerCut[ nCutStart + 1 ], "xpos", nPortraitPosX, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
	vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsPlayerCut[ nCutStart + 1 ], "ypos", nPosY + m_pSplitsTotal->GetTall(), 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );

	pFaceModelBG = ( m_nLocalPlayerIndex == 2 ? m_pLocalFaceModelBG : m_pFaceModelBG[ 2 ] );
	pFaceModelBG->GetPos( nPortraitPosX, nPortraitPosY );
	vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsPlayerCut[ nCutStart + 2 ], "xpos", nPortraitPosX, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
	vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsPlayerCut[ nCutStart + 2 ], "ypos", nPosY + m_pSplitsTotal->GetTall(), 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );

	pFaceModelBG = ( m_nLocalPlayerIndex == 3 ? m_pLocalFaceModelBG : m_pFaceModelBG[ 3 ] );
	pFaceModelBG->GetPos( nPortraitPosX, nPortraitPosY );
	vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsPlayerCut[ nCutStart + 3 ], "xpos", nPortraitPosX, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
	vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsPlayerCut[ nCutStart + 3 ], "ypos", nPosY + m_pSplitsTotal->GetTall(), 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );

	return true;
}

bool LootStatsPanel::SlideCutsIntoPortraits( int nCutStart )
{
	if ( m_pSplitsPlayerCut[ nCutStart + 0 ]->GetAlpha() == 255 )
	{
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASW_Loot.Swish" );

		int nStatPosX, nStatPosY;
		m_pPlayerStatValue[ 0 ]->GetPos( nStatPosX, nStatPosY );

		for ( int nCut = 0; nCut < 4; ++nCut )
		{
			m_pSplitsPlayerCut[ nCutStart + nCut ]->SetAlpha( 254 );
			vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsPlayerCut[ nCutStart + nCut ], "Alpha", 0, 0.0, 0.5f, AnimationController::INTERPOLATOR_ACCEL );
			vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsPlayerCut[ nCutStart + nCut ], "ypos", nStatPosY, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
		}

		return true;
	}

	return false;
}

void LootStatsPanel::ThinkBegin( void )
{
	if ( gpGlobals->curtime < m_flDisplayStepTime + 7.0f )
	{
		// Wait 7 seconds before moving on
		return;
	}

	SetDisplayStep( LOOT_STATS_DISPLAY_STEP_XP_SPLIT );
}

void LootStatsPanel::ThinkLoot( void )
{
	bool bAllItemsIdentified = true;

	const float flIDTimePerLoot = 13.0f / MAX( m_FoundLoot.Count(), 1 );

	for ( int i = 0; i < m_FoundLoot.Count(); ++i )
	{
		FoundLoot_t *pLoot = &(m_FoundLoot[ i ]);
		if ( !pLoot )
		{
			continue;
		}

		if ( !pLoot->m_bIdentified || pLoot->m_pItemDescriptionIdentifiedPanel->GetAlpha() > 0 )
		{
			bAllItemsIdentified = false;
		}

		if ( pLoot->m_pFoundItemPanel->IsVisible() && pLoot->m_pFoundItemPanel->GetAlpha() == 0 && gpGlobals->curtime > m_flDisplayStepTime + 1.5f + static_cast<float>( i ) * flIDTimePerLoot )
		{
			pLoot->m_pFoundItemPanel->SetAlpha( 1 );

			vgui::GetAnimationController()->RunAnimationCommand( m_FoundLoot[ i ].m_pFoundItemPanel, "Alpha", 255, 0, 0.15f, AnimationController::INTERPOLATOR_LINEAR );
			vgui::GetAnimationController()->RunAnimationCommand( m_FoundLoot[ i ].m_pItemDescriptionPanel, "Alpha", 255, 0, 0.15f, AnimationController::INTERPOLATOR_LINEAR );

			m_FoundLoot[ i ].m_pFoundItemPanel->DisplaySelectOverlay();

			CLocalPlayerFilter filter;
			C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASW_Loot.Appear" );

			m_pLootStoryScene->PlayScene( "loot_found" );

			C_ASW_Weapon *pWeapon = static_cast<C_ASW_Weapon*>( pLoot->m_pFoundItemIdentifiedPanel->m_hEntity.Get() );
			CASWScriptCreatedItem *pItem = static_cast<CASWScriptCreatedItem*>( pWeapon->GetAttributeContainer()->GetItem() );

			switch ( pItem->GetItemQuality() )
			{
			case AE_RARITY1: 
					m_pLootStoryScene->SetSceneTitle( "#asw_debrief_uncommon_loot" );
					m_pLootStoryScene->SetActorAnimation( 0, "taunt01" );
					break;

			case AE_RARITY2: 
					m_pLootStoryScene->SetSceneTitle( "#asw_debrief_rare_loot" );
					m_pLootStoryScene->SetActorAnimation( 0, "taunt02" );
					break;

			case AE_UNIQUE: 
					m_pLootStoryScene->SetSceneTitle( "#asw_debrief_unique_loot" );
					m_pLootStoryScene->SetActorAnimation( 0, "taunt03" );
					break;
			default: 
					m_pLootStoryScene->SetSceneTitle( "#asw_debrief_normal_loot" );
					m_pLootStoryScene->SetActorAnimation( 0, "SelectionMenu_Anim01" );
					break;
			}
		}

		if ( !pLoot->m_bIdentified && pLoot->m_flIdentifyTime == 0.0f )
		{
			if ( gpGlobals->curtime > m_flDisplayStepTime + 1.5f + static_cast<float>( i ) * flIDTimePerLoot + 0.5f )
			{
				CLocalPlayerFilter filter;
				C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASW_Loot.Identify" );

				pLoot->m_flIdentifyTime = gpGlobals->curtime + LOOT_STATS_REVEAL_TIME;
				pLoot->m_ScanningLine->SetVisible( true );
			}
		}
			
		if ( pLoot->m_bIdentified || pLoot->m_flIdentifyTime == 0.0f )
		{
			// No need to do this if we've already identified it
			continue;
		}

		float flRelativeRevealTime = 1.0f - ( ( pLoot->m_flIdentifyTime - gpGlobals->curtime ) / LOOT_STATS_REVEAL_TIME );

		for ( int iIcon = 0; iIcon < pLoot->m_AttributeImages.Count(); ++iIcon )
		{
			vgui::ImagePanel *pIcon = pLoot->m_AttributeImages[ iIcon ];

			if ( !pIcon || pIcon->IsVisible() )
			{
				// This one has already appeared
				continue;
			}

			if ( gpGlobals->curtime >= pLoot->m_flIdentifyTime )
			{
				pIcon->SetVisible( false );
			}
			else
			{
				int nIconX, nIconY;
				pIcon->GetPos( nIconX, nIconY );

				float flRelativeIconX = static_cast<float>( nIconX + m_iAttributeIconTall / 2 ) / pLoot->m_pFoundItemPanel->GetWide();

				if ( flRelativeRevealTime > flRelativeIconX )
				{
					CLocalPlayerFilter filter;
					C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASW_Loot.FoundAttribute" );

					pIcon->SetVisible( true );
				}
			}
		}

		if ( gpGlobals->curtime >= pLoot->m_flIdentifyTime )
		{
			CLocalPlayerFilter filter;
			C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASW_Loot.Identified" );

			pLoot->m_flIdentifyTime = 0.0f;
			pLoot->m_bIdentified = true;

			pLoot->m_pFoundItemPanel->SetVisible( false );
			pLoot->m_pFoundItemIdentifiedPanel->SetVisible( true );
			pLoot->m_pItemDescriptionPanel->SetVisible( false );
			pLoot->m_pItemDescriptionIdentifiedPanel->SetVisible( true );
			pLoot->m_ScanningLine->SetVisible( false );

			vgui::GetAnimationController()->RunAnimationCommand( pLoot->m_pFoundItemIdentifiedPanel, "Alpha", 0, 2.0f, 0.25f, AnimationController::INTERPOLATOR_LINEAR );
			vgui::GetAnimationController()->RunAnimationCommand( pLoot->m_pItemDescriptionIdentifiedPanel, "Alpha", 0, 2.0f, 0.25f, AnimationController::INTERPOLATOR_LINEAR );

			//LayoutFoundItems();
		}
		else
		{
			pLoot->m_ScanningLine->SetPos( ( pLoot->m_pFoundItemPanel->GetWide() * flRelativeRevealTime ) - ( pLoot->m_pFoundItemPanel->GetTall() / 2 ), 0 );
		}
	}

	if ( bAllItemsIdentified && gpGlobals->curtime > m_flDisplayStepTime + 1.5f + 15.0f )
	{
		if ( m_pNextButton->GetAlpha() == 0 )
		{
			m_pNextButton->SetAlpha( 255 );
			m_pLootStoryScene->SetSelfDelete( true );
			m_pLootStoryScene = NULL;
			OnCommand( "MissionGrid" );
		}
	}
}

void LootStatsPanel::ThinkLootSlide( void )
{
	if ( gpGlobals->curtime < m_flDisplayStepTime + 2.0f )
	{
		// Wait 2 seconds before moving on
		return;
	}

	SetDisplayStep( LOOT_STATS_DISPLAY_STEP_XP_SPLIT );
}

void LootStatsPanel::ThinkXPSplit( void )
{
	for ( int nResource = 0; nResource < m_nResourceCount; ++nResource )
	{
		CASW_Marine_Resource *pMR = ASWGameResource()->GetMarineResource( m_nResourceIndex[ nResource ] );
		if ( !pMR )
			continue;

		CASW_Marine_Profile *pProfile = pMR->GetProfile();
		if ( !pProfile )
			continue;

		float fPrevXPLevel = CASW_Marine_Profile::GetRequiredXPForLevel( m_nCurrentRank[ nResource ] - 1 );
		float fNextXPLevel = CASW_Marine_Profile::GetRequiredXPForLevel( m_nCurrentRank[ nResource ] );

		m_pPlayerMoneyValue[ nResource ]->SetText( VarArgs( "Money: %.0f", m_fCurrentMoney[ nResource ] ) );									// TODO: Localize
		m_pPlayerStatValue[ nResource ]->SetText( VarArgs( "XP: %.0f / %.0f", m_fCurrentXP[ nResource ], fNextXPLevel ) );	// TODO: Localize
		m_pPlayerRank[ nResource ]->SetText( VarArgs( "Rank: %i", m_nCurrentRank[ nResource ] ) ); // TODO: Localize

		m_pPlayerXPBarCurrent[ nResource ]->SetWide( m_pPlayerXPBarBG[ nResource ]->GetWide() * ( ( m_fCurrentXP[ nResource ] - fPrevXPLevel ) / ( fNextXPLevel - fPrevXPLevel ) ) );
	}

	if ( m_nDisplayStepInternalCount == 0 )
	{
		LOOT_STATS_DELAY_IN_STEP( 2.0f, 5 );
	}

	if ( m_nDisplayStepInternalCount == 5 )
	{
		vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsTitle, "Alpha", 255, 0.0f, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
		vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsTotal, "Alpha", 255, 0.15, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );

		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASW_Loot.Appear" );

		LOOT_STATS_NEXT_STEP( 10 );
	}

	if ( m_nDisplayStepInternalCount == 10 )
	{
		LOOT_STATS_DELAY_IN_STEP( 0.4f, 15 );
	}

	if ( m_nDisplayStepInternalCount == 15 )
	{
		vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsTitle2, "Alpha", 255, 0.0f, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
		vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsTotal2, "Alpha", 255, 0.0f, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );

		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASW_Loot.Appear" );

		LOOT_STATS_NEXT_STEP( 20 );
	}

	if ( m_nDisplayStepInternalCount == 20 )
	{
		LOOT_STATS_DELAY_IN_STEP( 0.4f, 25 );
	}

	if ( m_nDisplayStepInternalCount == 25 )
	{
		vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsTitle3, "Alpha", 255, 0.0f, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
		vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsTotal3, "Alpha", 255, 0.0f, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );

		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASW_Loot.Appear" );

		LOOT_STATS_NEXT_STEP( 30 );
	}

	if ( m_nDisplayStepInternalCount == 30 )
	{
		LOOT_STATS_DELAY_IN_STEP( 0.4f, 35 );
	}

	if ( m_nDisplayStepInternalCount == 35 )
	{
		// FIXME: Need real awards that aren't totally random
		const char *(szAwardNames[]) =
		{
			"Multikiller",
			"Best Dance Moves",
			"Super Accurate",
			"Mad Style",
			"Most Kills",
			"Coolest Armor",
			"Team Player",
			"Very Steady",
			"Dependable",
			"A+++ Would Swarm Again",
			"Good Marining",
			"Sticky Fingers",
			"Money Collector",
			"Close Call",
			"Savior",
			"Expert Defense",
			"Awesome Combos",

			NULL
		};

		int nAwards = 0;
		while ( szAwardNames[ nAwards ] )
		{
			nAwards++;
		}

		for ( int nAwardImage = 0; nAwardImage < m_nResourceCount; ++nAwardImage )
		{
#ifdef SHOW_AWARDS
			int nAwardImagePosX, nAwardImagePosY;
			m_pAwardImage[ nAwardImage ]->GetPos( nAwardImagePosX, nAwardImagePosY );

			int nFaceModelBGPosX, nFaceModelBGPosY;
			vgui::Panel *pFaceModelBG = ( nAwardImage == m_nLocalPlayerIndex ? m_pLocalFaceModelBG : m_pFaceModelBG[ nAwardImage ] );
			pFaceModelBG->GetPos( nFaceModelBGPosX, nFaceModelBGPosY );

			m_pAwardImage[ nAwardImage ]->SetPos( nFaceModelBGPosX, nAwardImagePosY );
			m_pAwardImage[ nAwardImage ]->SetImage( g_StatsGraphInfo[ RandomInt( 2, 5 ) ].m_pchImage );

			vgui::GetAnimationController()->RunAnimationCommand( m_pAwardImage[ nAwardImage ], "Alpha", 255, 0.0f, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );

			int nRandomAward = RandomInt( 0, nAwards - 1 );
			m_fAwardXP[ nAwardImage ] = RandomInt( 50, 100 ) * 10;

			m_pSplitsPlayerCut[ LOOT_STATS_MAX_MARINES * 3 + nAwardImage ]->SetPos( nFaceModelBGPosX, nAwardImagePosY + m_pAwardImage[ nAwardImage ]->GetTall() );
			m_pSplitsPlayerCut[ LOOT_STATS_MAX_MARINES * 3 + nAwardImage ]->SetText( szAwardNames[ nRandomAward ] );
			m_pSplitsPlayerCut[ LOOT_STATS_MAX_MARINES * 3 + nAwardImage ]->SizeToContents();
			vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsPlayerCut[ LOOT_STATS_MAX_MARINES * 3 + nAwardImage ], "Alpha", 255, 0.0f, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );

			m_pSplitsPlayerCut[ LOOT_STATS_MAX_MARINES * 4 + nAwardImage ]->SetPos( nFaceModelBGPosX, nAwardImagePosY + m_pAwardImage[ nAwardImage ]->GetTall() + m_pSplitsPlayerCut[ LOOT_STATS_MAX_MARINES * 3 + nAwardImage ]->GetTall() );
			m_pSplitsPlayerCut[ LOOT_STATS_MAX_MARINES * 4 + nAwardImage ]->SetText( VarArgs( "%.0f", m_fAwardXP[ nAwardImage ] ) );
			m_pSplitsPlayerCut[ LOOT_STATS_MAX_MARINES * 4 + nAwardImage ]->SizeToContents();
			m_pSplitsPlayerCut[ LOOT_STATS_MAX_MARINES * 4 + nAwardImage ]->SetText( "" );
			vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsPlayerCut[ LOOT_STATS_MAX_MARINES * 4 + nAwardImage ], "Alpha", 255, 0.0f, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );

			szAwardNames[ nRandomAward ] = szAwardNames[ nAwards - 1 ];
			nAwards--;
#else
			m_pAwardImage[ nAwardImage ]->SetVisible( false );
			m_pSplitsPlayerCut[ LOOT_STATS_MAX_MARINES * 3 + nAwardImage ]->SetVisible( false );
			m_pSplitsPlayerCut[ LOOT_STATS_MAX_MARINES * 4 + nAwardImage ]->SetVisible( false );
#endif
		}

		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASW_Loot.Appear" );

		LOOT_STATS_NEXT_STEP( 40 );
	}

	if ( m_nDisplayStepInternalCount == 40 )
	{
		float fInterp = 4.0f * MIN( 0.25f, gpGlobals->curtime - m_flDisplayStepTime );
		m_nSplitsCurrent = m_nSplitsTotal * fInterp;

		if ( m_nSurvivors > 0 )
		{
			m_pSplitsTotal->SetText( VarArgs( "%i x %i survivors = %i", ASWGameResource()->GetTeamMoney(), m_nSurvivors, m_nSplitsCurrent ) );
		}
		else
		{
			m_pSplitsTotal->SetText( VarArgs( "%i x no survivor bonus = %i", ASWGameResource()->GetTeamMoney(), m_nSurvivors, m_nSplitsCurrent ) );
		}

		if ( !m_pCountUpSound )
		{
			CLocalPlayerFilter filter;
			m_pCountUpSound = CSoundEnvelopeController::GetController().SoundCreate( filter, 0, "ASWInterface.AreaBracketsLoop" );
			CSoundEnvelopeController::GetController().Play( m_pCountUpSound, 1.0, 100 );
			CSoundEnvelopeController::GetController().SoundChangePitch( m_pCountUpSound, 200, 3.0f );
		}

		LOOT_STATS_DELAY_IN_STEP( 0.25f, 45 );
	}

	if ( m_nDisplayStepInternalCount == 45 )
	{
		m_nSplitsCurrent = m_nSplitsTotal;

		if ( m_nSurvivors > 0 )
		{
			m_pSplitsTotal->SetText( VarArgs( "%i x %i survivors = %i", ASWGameResource()->GetTeamMoney(), m_nSurvivors, m_nSplitsCurrent ) );
		}
		else
		{
			m_pSplitsTotal->SetText( VarArgs( "%i x no survivor bonus = %i", ASWGameResource()->GetTeamMoney(), m_nSurvivors, m_nSplitsCurrent ) );
		}

		if ( m_pCountUpSound )
		{
			CSoundEnvelopeController::GetController().SoundDestroy( m_pCountUpSound );
			m_pCountUpSound = NULL;
		}

		LOOT_STATS_NEXT_STEP( 50 );
	}

	if ( m_nDisplayStepInternalCount == 50 )
	{
		LOOT_STATS_DELAY_IN_STEP( 0.25f, 55 );
	}

	if ( m_nDisplayStepInternalCount == 55 )
	{
		float fInterp = 4.0f * MIN( 0.25f, gpGlobals->curtime - m_flDisplayStepTime );
		m_nSplitsCurrent2 = m_nSplitsTotal2 * fInterp;
		m_pSplitsTotal2->SetText( VarArgs( "%i", m_nSplitsCurrent2 ) );

		if ( !m_pCountUpSound )
		{
			CLocalPlayerFilter filter;
			m_pCountUpSound = CSoundEnvelopeController::GetController().SoundCreate( filter, 0, "ASWInterface.AreaBracketsLoop" );
			CSoundEnvelopeController::GetController().Play( m_pCountUpSound, 1.0, 100 );
			CSoundEnvelopeController::GetController().SoundChangePitch( m_pCountUpSound, 200, 3.0f );
		}

		LOOT_STATS_DELAY_IN_STEP( 0.25f, 60 );
	}

	if ( m_nDisplayStepInternalCount == 60 )
	{
		m_nSplitsCurrent2 = m_nSplitsTotal2;
		m_pSplitsTotal2->SetText( VarArgs( "%i", m_nSplitsCurrent2 ) );

		if ( m_pCountUpSound )
		{
			CSoundEnvelopeController::GetController().SoundDestroy( m_pCountUpSound );
			m_pCountUpSound = NULL;
		}

		LOOT_STATS_NEXT_STEP( 65 );
	}

	if ( m_nDisplayStepInternalCount == 65 )
	{
		LOOT_STATS_DELAY_IN_STEP( 0.25f, 70 );
	}

	if ( m_nDisplayStepInternalCount == 70 )
	{
		float fInterp = 4.0f * MIN( 0.25f, gpGlobals->curtime - m_flDisplayStepTime );
		m_nSplitsCurrent3 = m_nSplitsTotal3 * fInterp;
		m_pSplitsTotal3->SetText( VarArgs( "%i", m_nSplitsCurrent3 ) );

		if ( !m_pCountUpSound )
		{
			CLocalPlayerFilter filter;
			m_pCountUpSound = CSoundEnvelopeController::GetController().SoundCreate( filter, 0, "ASWInterface.AreaBracketsLoop" );
			CSoundEnvelopeController::GetController().Play( m_pCountUpSound, 1.0, 100 );
			CSoundEnvelopeController::GetController().SoundChangePitch( m_pCountUpSound, 200, 3.0f );
		}

		LOOT_STATS_DELAY_IN_STEP( 0.25f, 75 );
	}

	if ( m_nDisplayStepInternalCount == 75 )
	{
		m_nSplitsCurrent3 = m_nSplitsTotal3;
		m_pSplitsTotal3->SetText( VarArgs( "%i", m_nSplitsCurrent3 ) );

		if ( m_pCountUpSound )
		{
			CSoundEnvelopeController::GetController().SoundDestroy( m_pCountUpSound );
			m_pCountUpSound = NULL;
		}

		LOOT_STATS_NEXT_STEP( 76 );
	}

	if ( m_nDisplayStepInternalCount == 76 )
	{
		LOOT_STATS_DELAY_IN_STEP( 0.25f, 77 );
	}

	if ( m_nDisplayStepInternalCount == 77 )
	{
		for ( int nAwardImage = 0; nAwardImage < m_nResourceCount; ++nAwardImage )
		{
			float fInterp = 4.0f * MIN( 0.25f, gpGlobals->curtime - m_flDisplayStepTime );
			int nCurrent = m_fAwardXP[ nAwardImage ] * fInterp;
			m_pSplitsPlayerCut[ LOOT_STATS_MAX_MARINES * 4 + nAwardImage ]->SetText( VarArgs( "%i", nCurrent ) );
		}

		if ( !m_pCountUpSound )
		{
			CLocalPlayerFilter filter;
			m_pCountUpSound = CSoundEnvelopeController::GetController().SoundCreate( filter, 0, "ASWInterface.AreaBracketsLoop" );
			CSoundEnvelopeController::GetController().Play( m_pCountUpSound, 1.0, 100 );
			CSoundEnvelopeController::GetController().SoundChangePitch( m_pCountUpSound, 200, 3.0f );
		}

		LOOT_STATS_DELAY_IN_STEP( 0.25f, 78 );
	}

	if ( m_nDisplayStepInternalCount == 78 )
	{
		for ( int nAwardImage = 0; nAwardImage < m_nResourceCount; ++nAwardImage )
		{
			int nCurrent = m_fAwardXP[ nAwardImage ];
			m_pSplitsPlayerCut[ LOOT_STATS_MAX_MARINES * 4 + nAwardImage ]->SetText( VarArgs( "%i", nCurrent ) );
		}

		if ( m_pCountUpSound )
		{
			CSoundEnvelopeController::GetController().SoundDestroy( m_pCountUpSound );
			m_pCountUpSound = NULL;
		}

		LOOT_STATS_NEXT_STEP( 80 );
	}

	if ( m_nDisplayStepInternalCount == 80 )
	{
		LOOT_STATS_DELAY_IN_STEP( 2.0f, 85 );
	}

	if ( m_nDisplayStepInternalCount == 85 )
	{
		int nTotalPosX, nTotalPosY;

		int nCut = m_nSplitsTotal / MAX( 1, m_nResourceCount );
		char *pchCut = VarArgs( "%i", nCut );
		m_pSplitsPlayerCut[ 0 ]->SetText( m_nResourceCount > 0 ? pchCut : "" );
		m_pSplitsPlayerCut[ 0 ]->SizeToContents();
		m_pSplitsPlayerCut[ 1 ]->SetText( m_nResourceCount > 1 ? pchCut : "" );
		m_pSplitsPlayerCut[ 1 ]->SizeToContents();
		m_pSplitsPlayerCut[ 2 ]->SetText( m_nResourceCount > 2 ? pchCut : "" );
		m_pSplitsPlayerCut[ 2 ]->SizeToContents();
		m_pSplitsPlayerCut[ 3 ]->SetText( m_nResourceCount > 3 ? pchCut : "" );
		m_pSplitsPlayerCut[ 3 ]->SizeToContents();
		m_pSplitsTotal->GetPos( nTotalPosX, nTotalPosY );
		BreakSplitsTotalIntoCuts( nTotalPosY, 0 );
		vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsTotal, "Alpha", 0, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );

		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASW_Loot.Swish" );

		LOOT_STATS_NEXT_STEP( 110 );
	}

	if ( m_nDisplayStepInternalCount == 110 )
	{
		LOOT_STATS_DELAY_IN_STEP( 2.0f, 115 );
	}

	if ( m_nDisplayStepInternalCount == 115 )
	{
		SlideCutsIntoPortraits( 0 );

		if ( m_nLocalPlayerIndex != -1 )
		{
			ASWPersistentMarines()->AwardMoney( m_nSplitsTotal / m_nResourceCount );
		}

		LOOT_STATS_NEXT_STEP( 90 );
	}

	bool bDoneIncreasingMoney = true;

	for ( int nResource = 0; nResource < m_nResourceCount; ++nResource )
	{
		CASW_Marine_Resource *pMR = ASWGameResource()->GetMarineResource( m_nResourceIndex[ nResource ] );
		if ( !pMR )
			continue;

		CASW_Marine_Profile *pProfile = pMR->GetProfile();
		if ( !pProfile )
			continue;

		if ( m_fCurrentMoney[ nResource ] < pProfile->GetMoney() )
		{
			bDoneIncreasingMoney = false;

			m_fCurrentMoney[ nResource ] = Approach( pProfile->GetMoney(), m_fCurrentMoney[ nResource ], gpGlobals->frametime * 0.5f * pProfile->GetMoney() );

			if ( !m_pCountUpSound )
			{
				CLocalPlayerFilter filter;
				m_pCountUpSound = CSoundEnvelopeController::GetController().SoundCreate( filter, 0, "ASWInterface.AreaBracketsLoop" );
				CSoundEnvelopeController::GetController().Play( m_pCountUpSound, 1.0, 100 );
				CSoundEnvelopeController::GetController().SoundChangePitch( m_pCountUpSound, 200, 3.0f );
			}
		}
	}

	if ( m_nDisplayStepInternalCount == 90 )
	{
		LOOT_STATS_DELAY_IN_STEP( 2.0f, 95 );
	}

	if ( m_nDisplayStepInternalCount == 95 )
	{
		int nTotalPosX, nTotalPosY;

		int nCut = m_nSplitsTotal2 / MAX( 1, m_nResourceCount );
		char *pchCut = VarArgs( "%i", nCut );
		m_pSplitsPlayerCut[ 4 ]->SetText( m_nResourceCount > 0 ? pchCut : "" );
		m_pSplitsPlayerCut[ 4 ]->SizeToContents();
		m_pSplitsPlayerCut[ 5 ]->SetText( m_nResourceCount > 1 ? pchCut : "" );
		m_pSplitsPlayerCut[ 5 ]->SizeToContents();
		m_pSplitsPlayerCut[ 6 ]->SetText( m_nResourceCount > 2 ? pchCut : "" );
		m_pSplitsPlayerCut[ 6 ]->SizeToContents();
		m_pSplitsPlayerCut[ 7 ]->SetText( m_nResourceCount > 3 ? pchCut : "" );
		m_pSplitsPlayerCut[ 7 ]->SizeToContents();
		m_pSplitsTotal2->GetPos( nTotalPosX, nTotalPosY );
		BreakSplitsTotalIntoCuts( nTotalPosY, 4 );
		vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsTotal2, "Alpha", 0, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );

		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASW_Loot.Swish" );

		LOOT_STATS_NEXT_STEP( 100 );
	}

	if ( m_nDisplayStepInternalCount == 100 )
	{
		LOOT_STATS_DELAY_IN_STEP( 0.1f, 105 );
	}

	if ( m_nDisplayStepInternalCount == 105 )
	{
		int nTotalPosX, nTotalPosY;

		int nCut = m_nSplitsTotal3 / MAX( 1, m_nResourceCount );
		char *pchCut = VarArgs( "%i", nCut );
		m_pSplitsPlayerCut[ 8 ]->SetText( m_nResourceCount > 0 ? pchCut : "" );
		m_pSplitsPlayerCut[ 8 ]->SizeToContents();
		m_pSplitsPlayerCut[ 9 ]->SetText( m_nResourceCount > 1 ? pchCut : "" );
		m_pSplitsPlayerCut[ 9 ]->SizeToContents();
		m_pSplitsPlayerCut[ 10 ]->SetText( m_nResourceCount > 2 ? pchCut : "" );
		m_pSplitsPlayerCut[ 10 ]->SizeToContents();
		m_pSplitsPlayerCut[ 11 ]->SetText( m_nResourceCount > 3 ? pchCut : "" );
		m_pSplitsPlayerCut[ 11 ]->SizeToContents();
		m_pSplitsTotal3->GetPos( nTotalPosX, nTotalPosY );
		BreakSplitsTotalIntoCuts( nTotalPosY, 8 );
		vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsTotal3, "Alpha", 0, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );

		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASW_Loot.Swish" );

		LOOT_STATS_NEXT_STEP( 116 );
	}

	if ( m_nDisplayStepInternalCount == 116 )
	{
		LOOT_STATS_DELAY_IN_STEP( 0.5f, 117 );
	}

	if ( m_nDisplayStepInternalCount == 117 )
	{
		if ( bDoneIncreasingMoney )
		{
			if ( m_pCountUpSound )
			{
				CSoundEnvelopeController::GetController().SoundDestroy( m_pCountUpSound );
				m_pCountUpSound = NULL;
			}

			LOOT_STATS_NEXT_STEP( 120 );
		}
	}

	if ( m_nDisplayStepInternalCount == 120 )
	{
		LOOT_STATS_DELAY_IN_STEP( 2.0f, 125 );
	}

	if ( m_nDisplayStepInternalCount == 125 )
	{
		SlideCutsIntoPortraits( 4 );

		if ( m_nLocalPlayerIndex != -1 )
		{
			ASWPersistentMarines()->AwardXP( m_nSplitsTotal2 / m_nResourceCount );
		}

		LOOT_STATS_NEXT_STEP( 130 );
	}

	bool bDoneIncreasingXP = true;

	for ( int nResource = 0; nResource < m_nResourceCount; ++nResource )
	{
		CASW_Marine_Resource *pMR = ASWGameResource()->GetMarineResource( m_nResourceIndex[ nResource ] );
		if ( !pMR )
			continue;

		CASW_Marine_Profile *pProfile = pMR->GetProfile();
		if ( !pProfile )
			continue;

		float fPrevXPLevel = CASW_Marine_Profile::GetRequiredXPForLevel( m_nCurrentRank[ nResource ] - 1 );
		float fNextXPLevel = CASW_Marine_Profile::GetRequiredXPForLevel( m_nCurrentRank[ nResource ] );

		if ( m_nCurrentRank[ nResource ] < pProfile->GetLevel() )
		{
			bDoneIncreasingXP = false;

			if ( m_fCurrentXP[ nResource ] < fNextXPLevel )
			{
				m_fCurrentXP[ nResource ] += gpGlobals->frametime * 0.5f * ( fNextXPLevel - fPrevXPLevel );
			}

			if ( m_fCurrentXP[ nResource ] >= fNextXPLevel )
			{
				m_fCurrentXP[ nResource ] = fNextXPLevel;
				m_nCurrentRank[ nResource ]++;

				fPrevXPLevel = CASW_Marine_Profile::GetRequiredXPForLevel( m_nCurrentRank[ nResource ] - 1 );
				fNextXPLevel = CASW_Marine_Profile::GetRequiredXPForLevel( m_nCurrentRank[ nResource ] );

				CLocalPlayerFilter filter;
				C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASW_XP.LevelUp" );
			}

			if ( !m_pCountUpSound )
			{
				CLocalPlayerFilter filter;
				m_pCountUpSound = CSoundEnvelopeController::GetController().SoundCreate( filter, 0, "ASWInterface.AreaBracketsLoop" );
				CSoundEnvelopeController::GetController().Play( m_pCountUpSound, 1.0, 100 );
				CSoundEnvelopeController::GetController().SoundChangePitch( m_pCountUpSound, 200, 3.0f );
			}
		}
		else if ( m_fCurrentXP[ nResource ] < pProfile->GetXP() )
		{
			bDoneIncreasingXP = false;

			m_fCurrentXP[ nResource ] = Approach( pProfile->GetXP(), m_fCurrentXP[ nResource ], gpGlobals->frametime * 0.5f * ( fNextXPLevel - fPrevXPLevel ) );

			if ( !m_pCountUpSound )
			{
				CLocalPlayerFilter filter;
				m_pCountUpSound = CSoundEnvelopeController::GetController().SoundCreate( filter, 0, "ASWInterface.AreaBracketsLoop" );
				CSoundEnvelopeController::GetController().Play( m_pCountUpSound, 1.0, 100 );
				CSoundEnvelopeController::GetController().SoundChangePitch( m_pCountUpSound, 200, 3.0f );
			}
		}
		else
		{
			if ( m_pCountUpSound )
			{
				CSoundEnvelopeController::GetController().SoundDestroy( m_pCountUpSound );
				m_pCountUpSound = NULL;
			}
		}
	}

	if ( m_nDisplayStepInternalCount == 130 )
	{
		LOOT_STATS_DELAY_IN_STEP( 0.1f, 135 );
	}

	if ( m_nDisplayStepInternalCount == 135 )
	{
		SlideCutsIntoPortraits( 8 );

		if ( m_nLocalPlayerIndex != -1 )
		{
			ASWPersistentMarines()->AwardXP( m_nSplitsTotal3 / m_nResourceCount );
		}

		LOOT_STATS_NEXT_STEP( 136 );
	}

	if ( m_nDisplayStepInternalCount == 136 )
	{
		LOOT_STATS_DELAY_IN_STEP( 0.1f, 137 );
	}

	if ( m_nDisplayStepInternalCount == 137 )
	{
		SlideCutsIntoPortraits( 16 );

		if ( m_nLocalPlayerIndex != -1 )
		{
			//ASWPersistentMarines()->AwardXP( m_fAwardXP[ m_nLocalPlayerIndex ] );
		}

		LOOT_STATS_NEXT_STEP( 138 );
	}

	if ( m_nDisplayStepInternalCount == 138 )
	{
		LOOT_STATS_DELAY_IN_STEP( 1.0f, 140 );
	}

	if ( m_nDisplayStepInternalCount == 140 )
	{
		if ( bDoneIncreasingXP )
		{
			if ( m_pCountUpSound )
			{
				CSoundEnvelopeController::GetController().SoundDestroy( m_pCountUpSound );
				m_pCountUpSound = NULL;
			}

			LOOT_STATS_NEXT_STEP( 145 );
		}
	}

	if ( m_nDisplayStepInternalCount == 145 )
	{
		LOOT_STATS_DELAY_IN_STEP( 1.0f, 150 );
	}

	if ( m_nDisplayStepInternalCount == 150 )
	{
		SetDisplayStep( LOOT_STATS_DISPLAY_STEP_LOOT );
		return;
	}
}

void LootStatsPanel::ThinkXPStats( void )
{
	if ( gpGlobals->curtime > m_flDisplayStepTime + 1.0f )
	{
		if ( m_pStatsIcons[ STATS_TYPE_XP_TOTAL ]->GetAlpha() == 0 )
		{
			m_pStatsIcons[ STATS_TYPE_XP_TOTAL ]->SetAlpha( 1 );

			vgui::GetAnimationController()->RunAnimationCommand( m_pStatsIcons[ STATS_TYPE_XP_TOTAL ], "Alpha", 255, 0, 0.15f, AnimationController::INTERPOLATOR_LINEAR );

			MakeStatGraphVisible( STATS_TYPE_XP_TOTAL );
		}
	}

	if ( gpGlobals->curtime > m_flDisplayStepTime + 4.0f )
	{
		SetDisplayStep( LOOT_STATS_DISPLAY_STEP_MONEY_STATS );
	}
}

void LootStatsPanel::ThinkMoneyStats( void )
{
	if ( gpGlobals->curtime > m_flDisplayStepTime + 1.0f )
	{
		if ( m_pStatsIcons[ STATS_TYPE_MONEY_TOTAL ]->GetAlpha() == 0 )
		{
			m_pStatsIcons[ STATS_TYPE_MONEY_TOTAL ]->SetAlpha( 1 );

			vgui::GetAnimationController()->RunAnimationCommand( m_pStatsIcons[ STATS_TYPE_MONEY_TOTAL ], "Alpha", 255, 0, 0.15f, AnimationController::INTERPOLATOR_LINEAR );

			MakeStatGraphVisible( STATS_TYPE_MONEY_TOTAL );
		}
	}

	if ( gpGlobals->curtime > m_flDisplayStepTime + 4.0f )
	{
		SetDisplayStep( LOOT_STATS_DISPLAY_STEP_ALL_STATS );
	}
}

void LootStatsPanel::ThinkAllStats( void )
{
	UpdateLootMouseover();

	for ( int iStat = 0; iStat < STATS_TYPE_TOTAL; iStat++ )
	{
		if ( m_pStatsIcons[ iStat ]->GetAlpha() == 0 && gpGlobals->curtime > m_flDisplayStepTime + static_cast<float>( iStat ) * 0.3f )
		{
			m_pStatsIcons[ iStat ]->SetAlpha( 1 );

			vgui::GetAnimationController()->RunAnimationCommand( m_pStatsIcons[ iStat ], "Alpha", 96, 0, 0.15f, AnimationController::INTERPOLATOR_LINEAR );

			CLocalPlayerFilter filter;
			C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASW_Loot.Swish" );
		}
	}
}

void LootStatsPanel::InitStatGraph( int nResource, int nStat )
{
	CASW_Marine_Resource *pMR = ASWGameResource()->GetMarineResource( m_nResourceIndex[ nResource ] );
	StatsGraph *pStatGraph = m_pStatsGraphs[ nResource ][ nStat ];

	if ( !pMR || !pStatGraph )
		return;

	CTimeline *pTimeLine = NULL;

	switch ( nStat )
	{
	case STATS_TYPE_XP_TOTAL:
		pTimeLine = &(pMR->m_TimelineXPTotal);
		break;
	case STATS_TYPE_MONEY_TOTAL:
		pTimeLine = &(pMR->m_TimelineMoneyTotal);
		break;
	case STATS_TYPE_HEALTH:
		pTimeLine = &(pMR->m_TimelineHealth);
		break;
	case STATS_TYPE_DAMAGE_TAKEN:
		pTimeLine = &(pMR->m_TimelineDamageTaken);
		break;
	case STATS_TYPE_KILLS_TOTAL:
		pTimeLine = &(pMR->m_TimelineKillsTotal);
		break;
	case STATS_TYPE_FRIENDLY_FIRE:
		pTimeLine = &(pMR->m_TimelineFriendlyFire);
		break;
	}

	if ( !pTimeLine )
		return;

	pStatGraph->SetValuesFromTimeline( *pTimeLine );
	pStatGraph->SetRangeMinOnly( 0.0f );

	if ( g_StatsGraphInfo[ nStat ].m_flMaxValue < pStatGraph->GetRangeMax() )
	{
		g_StatsGraphInfo[ nStat ].m_flMaxValue = pStatGraph->GetRangeMax();
	}
}

void LootStatsPanel::LayoutFoundItems( void )
{
	int nLootPanelX = m_iFoundItemBorder;
	int nLootPanelY = m_iFoundItemBorder;

	int nPanelTall = 0;

	for ( int i = 0; i < m_FoundLoot.Count(); ++i )
	{
		FoundLoot_t *pLoot = &(m_FoundLoot[ i ]);
		if ( pLoot )
		{
			pLoot->m_pFoundItemPanel->SetPos( nLootPanelX, nLootPanelY );
			pLoot->m_pFoundItemIdentifiedPanel->SetPos( nLootPanelX, nLootPanelY );

			int nTall = pLoot->m_pFoundItemPanel->GetTall() + m_iFoundItemBorder;

			for ( int iIcon = 0; iIcon < pLoot->m_AttributeImages.Count(); ++iIcon )
			{
				vgui::ImagePanel *pIcon = pLoot->m_AttributeImages[ iIcon ];
				if ( pIcon )
				{
					pIcon->SetSize( m_iAttributeIconTall * 2, m_iAttributeIconTall * 2 );
					vgui::GetAnimationController()->RunAnimationCommand( pIcon, "wide", m_iAttributeIconTall, 0, 0.1f, AnimationController::INTERPOLATOR_LINEAR );
					vgui::GetAnimationController()->RunAnimationCommand( pIcon, "tall", m_iAttributeIconTall, 0, 0.1f, AnimationController::INTERPOLATOR_LINEAR );

					pIcon->SetPos( RandomInt( 0, pLoot->m_pFoundItemPanel->GetWide() * 0.75 - m_iAttributeIconTall ), 
								   RandomInt( 0, pLoot->m_pFoundItemPanel->GetTall() - m_iAttributeIconTall ) );
					pIcon->SetZPos( 2 );
				}
			}

			pLoot->m_ScanningLine->SetSize( pLoot->m_pFoundItemPanel->GetTall(), pLoot->m_pFoundItemPanel->GetTall() );

			pLoot->m_pItemDescriptionPanel->SetAlpha( 0 );

			int nDescriptionX = nLootPanelX + pLoot->m_pFoundItemPanel->GetWide() + m_iFoundItemBorder;
			int nDescriptionY = nLootPanelY;
			
			if ( m_nDisplayStep >= LOOT_STATS_DISPLAY_STEP_LOOT_SLIDE )
			{
				nDescriptionX = nLootPanelX + m_iFoundItemBorder;
			}

			if ( m_nDisplayStep >= LOOT_STATS_DISPLAY_STEP_LOOT_SLIDE )
			{
				nDescriptionY = nLootPanelY + m_iFoundItemBorder;
			}

			pLoot->m_pItemDescriptionPanel->SetAnchor( nDescriptionX, nDescriptionY, false );
			pLoot->m_pItemDescriptionIdentifiedPanel->SetAnchor( nDescriptionX, nDescriptionY, false );

			nTall = MAX( nTall, pLoot->m_pItemDescriptionIdentifiedPanel->GetTall() + m_iFoundItemBorder );
			nTall = MAX( nTall, pLoot->m_pItemDescriptionPanel->GetTall() + m_iFoundItemBorder );

			if ( nPanelTall < nTall )
			{
				nPanelTall = nTall;
			}
		}
	}

	m_pLootBG->SetTall( nLootPanelY + nPanelTall );
}

void LootStatsPanel::SetDisplayStep( int nDisplayStep )
{
	if ( m_nDisplayStep == nDisplayStep )
		return;

	// Do stuff for leaving state
	switch ( m_nDisplayStep )
	{
		case LOOT_STATS_DISPLAY_STEP_BEGIN:
			if ( m_nLocalPlayerIndex != -1 )
			{
				vgui::GetAnimationController()->RunAnimationCommand( m_pLocalFaceModelBG, "Alpha", 255, 0.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
				vgui::GetAnimationController()->RunAnimationCommand( m_pLocalFaceModelPanel, "Alpha", 255, 0.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
				vgui::GetAnimationController()->RunAnimationCommand( m_pPlayerName[ m_nLocalPlayerIndex ], "Alpha", 255, 0.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
				vgui::GetAnimationController()->RunAnimationCommand( m_pPlayerRank[ m_nLocalPlayerIndex ], "Alpha", 255, 0.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
				vgui::GetAnimationController()->RunAnimationCommand( m_pPlayerMoneyValue[ m_nLocalPlayerIndex ], "Alpha", 255, 0.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
				vgui::GetAnimationController()->RunAnimationCommand( m_pPlayerStatValue[ m_nLocalPlayerIndex ], "Alpha", 255, 0.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
				vgui::GetAnimationController()->RunAnimationCommand( m_pPlayerXPBarBG[ m_nLocalPlayerIndex ], "Alpha", 255, 0.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
				vgui::GetAnimationController()->RunAnimationCommand( m_pPlayerXPBarCurrent[ m_nLocalPlayerIndex ], "Alpha", 255, 0.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );

				m_pLocalFaceModelBG->SetBgColor( m_pFaceModelBG[ m_nLocalPlayerIndex ]->GetBgColor() );

				int nLootBGX, nLootBGY;
				m_pLootBG->GetPos( nLootBGX, nLootBGY );

				SlideFaceToXPos( m_nLocalPlayerIndex, nLootBGX );
			}
			break;

		case LOOT_STATS_DISPLAY_STEP_LOOT:
			break;

		case LOOT_STATS_DISPLAY_STEP_LOOT_SLIDE:
		{
			int nLootSmallWide = m_iFoundItemBorder * 2;

			for ( int i = 0; i < m_FoundLoot.Count(); ++i )
			{
				FoundLoot_t *pLoot = &(m_FoundLoot[ i ]);

				int nItemX, nItemY;
				pLoot->m_pFoundItemIdentifiedPanel->GetPos( nItemX, nItemY );

				vgui::GetAnimationController()->RunAnimationCommand( pLoot->m_pItemDescriptionIdentifiedPanel, "xpos", nItemX + m_iFoundItemBorder, 0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
				vgui::GetAnimationController()->RunAnimationCommand( pLoot->m_pItemDescriptionIdentifiedPanel, "ypos", nItemY + m_iFoundItemBorder, 0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );

				int iNeededWidth = pLoot->m_pItemDescriptionIdentifiedPanel->GetWide() + m_iFoundItemBorder * 7;
				if ( iNeededWidth > nLootSmallWide )
				{
					nLootSmallWide = iNeededWidth;
				}
			}

			int nGraphsBGX, nGraphsBGY;
			m_pGraphsBG->GetPos( nGraphsBGX, nGraphsBGY );
			vgui::GetAnimationController()->RunAnimationCommand( m_pLootTitle, "xpos", nGraphsBGX + m_pGraphsBG->GetWide() + m_iFoundItemBorder, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
			vgui::GetAnimationController()->RunAnimationCommand( m_pLootBG, "xpos", nGraphsBGX + m_pGraphsBG->GetWide() + m_iFoundItemBorder, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
			vgui::GetAnimationController()->RunAnimationCommand( m_pLootBG, "wide", nLootSmallWide, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );

			CLocalPlayerFilter filter;
			C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASW_Loot.Swish" );
			break;
		}

		case LOOT_STATS_DISPLAY_STEP_XP_SPLIT:
			//vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsBG, "Alpha", 0, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
			vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsTitle, "Alpha", 0, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
			vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsTotal, "Alpha", 0, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
			vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsTitle2, "Alpha", 0, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
			vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsTotal2, "Alpha", 0, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
			vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsTitle3, "Alpha", 0, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
			vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsTotal3, "Alpha", 0, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );

			for ( int nAwardImage = 0; nAwardImage < m_nResourceCount; ++nAwardImage )
			{
				int nAwardImagePosX, nAwardImagePosY;
				m_pAwardImage[ nAwardImage ]->GetPos( nAwardImagePosX, nAwardImagePosY );

				int nFaceModelBGPosX, nFaceModelBGPosY;
				vgui::Panel *pFaceModelBG = ( nAwardImage == m_nLocalPlayerIndex ? m_pLocalFaceModelBG : m_pFaceModelBG[ nAwardImage ] );
				pFaceModelBG->GetPos( nFaceModelBGPosX, nFaceModelBGPosY );

				m_pAwardImage[ nAwardImage ]->SetPos( nFaceModelBGPosX, nAwardImagePosY );

				vgui::GetAnimationController()->RunAnimationCommand( m_pAwardImage[ nAwardImage ], "Alpha", 0, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
			}

			for ( int nCut = 0; nCut < LOOT_STATS_MAX_MARINES * 5; ++nCut )
			{
				vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsPlayerCut[ nCut ], "Alpha", 0, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
			}
			break;

		case LOOT_STATS_DISPLAY_STEP_XP_STATS:
			break;

		case LOOT_STATS_DISPLAY_STEP_MONEY_STATS:
			break;

		case LOOT_STATS_DISPLAY_STEP_ALL_STATS:
			break;
	}

	m_nDisplayStep = nDisplayStep;
	m_flDisplayStepTime = gpGlobals->curtime;
	m_nDisplayStepInternalCount = 0;

	// Do stuff for entering state
	switch ( m_nDisplayStep )
	{
	case LOOT_STATS_DISPLAY_STEP_BEGIN:
		break;

	case LOOT_STATS_DISPLAY_STEP_LOOT:
		vgui::GetAnimationController()->RunAnimationCommand( m_pLootTitle, "Alpha", 255, 0.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
		vgui::GetAnimationController()->RunAnimationCommand( m_pLootBG, "Alpha", 255, 0.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );

		if ( m_pSwarmopediaList->GetNumEntries() > 0 )
		{
			vgui::GetAnimationController()->RunAnimationCommand( m_pSwarmopediaList, "Alpha", 255, 0.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
		}

		vgui::GetAnimationController()->RunAnimationCommand( m_pLootStoryScene, "Alpha", 255, 0.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );

		m_pLootStoryScene->PlayScene( "loot_found" );
		m_pLootStoryScene->SetSceneTitle( "#asw_debrief_no_loot" );

		break;

	case LOOT_STATS_DISPLAY_STEP_LOOT_SLIDE:
		break;

	case LOOT_STATS_DISPLAY_STEP_XP_SPLIT:
	{
		m_nSplitsTotal = ASWGameResource()->GetTeamMoney() * MAX( 1, m_nSurvivors );
		m_nSplitsCurrent = 0;
		m_pSplitsTotal->SetText( "" );
		m_nSplitsTotal2 = ASWGameResource()->GetObjectiveXP();
		m_nSplitsCurrent2 = 0;
		m_pSplitsTotal2->SetText( "" );
		m_nSplitsTotal3 = ASWGameResource()->GetTeamXP();
		m_nSplitsCurrent3 = 0;
		m_pSplitsTotal3->SetText( "" );

		vgui::GetAnimationController()->RunAnimationCommand( m_pSplitsBG, "Alpha", 255, 0.5, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );

		int nSplitsBGX, nSplitsBGY;
		m_pSplitsBG->GetPos( nSplitsBGX, nSplitsBGY );

		int nPosX = nSplitsBGX;

		if ( m_nLocalPlayerIndex != -1 )
		{
			// We leave the local player at the top of the list so they feel all cool
			nPosX += m_pLocalFaceModelBG->GetWide() + m_iPortraitSpacing;
		}

		for ( int nResource = 0; nResource < m_nResourceCount; ++nResource )
		{
			if ( m_nLocalPlayerIndex != nResource )
			{
				// If it's not the local player, slide them below in order
				vgui::GetAnimationController()->RunAnimationCommand( m_pFaceModelBG[ nResource ], "Alpha", 255, 1.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
				vgui::GetAnimationController()->RunAnimationCommand( m_pFaceModelPanel[ nResource ], "Alpha", 255, 1.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
				vgui::GetAnimationController()->RunAnimationCommand( m_pPlayerName[ nResource ], "Alpha", 255, 1.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
				vgui::GetAnimationController()->RunAnimationCommand( m_pPlayerRank[ nResource ], "Alpha", 255, 1.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
				vgui::GetAnimationController()->RunAnimationCommand( m_pPlayerMoneyValue[ nResource ], "Alpha", 255, 1.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
				vgui::GetAnimationController()->RunAnimationCommand( m_pPlayerStatValue[ nResource ], "Alpha", 255, 1.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
				vgui::GetAnimationController()->RunAnimationCommand( m_pPlayerXPBarBG[ nResource ], "Alpha", 255, 1.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
				vgui::GetAnimationController()->RunAnimationCommand( m_pPlayerXPBarCurrent[ nResource ], "Alpha", 255, 1.0, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );

				SlideFaceToXPos( nResource, nPosX );

				nPosX += m_pFaceModelBG[ nResource ]->GetWide() + m_iPortraitSpacing;
			}

			CASW_Marine_Resource *pMR = ASWGameResource()->GetMarineResource( m_nResourceIndex[ nResource ] );
			if ( !pMR )
				continue;

			CASW_Marine_Profile *pProfile = pMR->GetProfile();
			if ( !pProfile )
				continue;

			m_fCurrentXP[ nResource ] = pProfile->GetXP();
			m_fCurrentMoney[ nResource ] = pProfile->GetMoney();

			vgui::Panel *pFaceModelBG = ( nResource == m_nLocalPlayerIndex ? m_pLocalFaceModelBG : m_pFaceModelBG[ nResource ] );
			m_pPlayerXPBarBG[ nResource ]->SetWide( pFaceModelBG->GetWide() );
			m_pPlayerStatValue[ nResource ]->SetWide( pFaceModelBG->GetWide() );
		}

		break;
	}

	case LOOT_STATS_DISPLAY_STEP_XP_STATS:
		vgui::GetAnimationController()->RunAnimationCommand( m_pGraphsTitle, "Alpha", 255, 0.5, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
		vgui::GetAnimationController()->RunAnimationCommand( m_pGraphsBG, "Alpha", 255, 0.5, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
		vgui::GetAnimationController()->RunAnimationCommand( m_pGraphsValueLabel1, "Alpha", 255, 0.5, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
		vgui::GetAnimationController()->RunAnimationCommand( m_pGraphsValueLabel2, "Alpha", 255, 0.5, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
		vgui::GetAnimationController()->RunAnimationCommand( m_pGraphsValueLabel3, "Alpha", 255, 0.5, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
		vgui::GetAnimationController()->RunAnimationCommand( m_pGraphsValueLabel4, "Alpha", 255, 0.5, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
		vgui::GetAnimationController()->RunAnimationCommand( m_pGraphsValueLabel5, "Alpha", 255, 0.5, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
		vgui::GetAnimationController()->RunAnimationCommand( m_pGraphsValueLabel6, "Alpha", 255, 0.5, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
		vgui::GetAnimationController()->RunAnimationCommand( m_pGraphsValueLabel7, "Alpha", 255, 0.5, 1.0f, AnimationController::INTERPOLATOR_DEACCEL );
		break;

	case LOOT_STATS_DISPLAY_STEP_MONEY_STATS:
		break;

	case LOOT_STATS_DISPLAY_STEP_ALL_STATS:
		m_pNextButton->SetAlpha( 255 );
		break;
	}
}

void LootStatsPanel::UpdateLootMouseover( void )
{
	BriefingPropertySheet *pParent = dynamic_cast<BriefingPropertySheet*>( GetParent() );
	if ( pParent )
	{
		if ( pParent->GetActivePage() != this )
		{
			return;
		}
	}

	for ( int nStat = 0; nStat < STATS_TYPE_TOTAL; ++nStat )
	{
		StatsGraph *pStatsGraph = m_pStatsGraphs[ 0 ][ nStat ];
		if ( !pStatsGraph )
			continue;

		if ( m_pStatsIcons[ nStat ]->IsCursorOver() && !pStatsGraph->IsVisible() )
		{
			MakeStatGraphVisible( nStat );
			break;
		}
	}

	bool bOtherPlayerHighlighted = false;
	for ( int nResource = m_nResourceCount - 1; nResource >= 0; --nResource )
	{
		Color rgbaLine = m_pFaceModelBG[ nResource ]->GetBgColor();

		if ( ( nResource == 0 && !bOtherPlayerHighlighted ) || 
			  m_pFaceModelBG[ nResource ]->IsCursorOver() || m_pPlayerName[ nResource ]->IsCursorOver() || m_pPlayerRank[ nResource ]->IsCursorOver() || 
			  m_pPlayerMoneyValue[ nResource ]->IsCursorOver() || m_pPlayerStatValue[ nResource ]->IsCursorOver() )
		{
			bOtherPlayerHighlighted = true;
			rgbaLine[ 3 ] = 255;
		}
		else
		{
			rgbaLine[ 3 ] = ( nResource == m_nLocalPlayerIndex ? 160 : 96 );
		}

		for ( int iStat = 0; iStat < STATS_TYPE_TOTAL; iStat++ )
		{
			StatsGraph *pStatsGraph = m_pStatsGraphs[ nResource ][ iStat ];
			if ( !pStatsGraph )
				continue;

			pStatsGraph->SetLineColor( rgbaLine );
		}
	}
}

void LootStatsPanel::MakeStatGraphVisible( int nShowStat )
{
	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASW_Loot.Swish" );

	m_pGraphsTitle->SetText( g_StatsGraphInfo[ nShowStat ].m_pchName );

	for ( int nResource = 0; nResource < m_nResourceCount; ++nResource )
	{
		for ( int iStat = 0; iStat < STATS_TYPE_TOTAL; iStat++ )
		{
			StatsGraph *pStatsGraph = m_pStatsGraphs[ nResource ][ iStat ];
			if ( !pStatsGraph )
				continue;

			if ( nShowStat == iStat )
			{
				pStatsGraph->SetVisible( true );

				if ( !pStatsGraph->HasPresented() )
				{
					pStatsGraph->SetStartCountingTime( gpGlobals->curtime, 0.75f );
				}
			}
			else
			{
				pStatsGraph->SetVisible( false );
			}

			if ( m_pStatsIcons[ iStat ]->GetAlpha() > 0 )
			{
				m_pStatsIcons[ iStat ]->SetAlpha( nShowStat == iStat ? 255 : 64 );
			}
		}
	}

	float flRankValue[ LOOT_STATS_MAX_MARINES ];
	int iRankResource[ LOOT_STATS_MAX_MARINES ];

	RankStat( nShowStat, flRankValue, iRankResource );

	// Calculate shares for money
	int nShares[ LOOT_STATS_MAX_MARINES ];
	CalculateMoneyShares( nShares, iRankResource );

	// Move face positions based on rank
	int nGraphsBGX, nGraphsBGY;
	m_pGraphsBG->GetPos( nGraphsBGX, nGraphsBGY );

	int nPosX = nGraphsBGX;

	for ( int nResource = 0; nResource < m_nResourceCount; ++nResource )
	{
		SlideFaceToXPos( iRankResource[ nResource ], nPosX );

		vgui::Panel *pFaceModelBG = ( nResource == m_nLocalPlayerIndex ? m_pLocalFaceModelBG : m_pFaceModelBG[ iRankResource[ nResource ] ] );

		nPosX += pFaceModelBG->GetWide() + m_iPortraitSpacing;
	}

	//m_pGraphsBG->SetWide( nPosX - nGraphsBGX );

	m_pGraphsValueLabel1->SetText( VarArgs( "%.1f", g_StatsGraphInfo[ nShowStat ].m_flMaxValue ) );
	m_pGraphsValueLabel2->SetText( VarArgs( "%.1f", g_StatsGraphInfo[ nShowStat ].m_flMaxValue * ( 5.0f / 6.0f ) ) );
	m_pGraphsValueLabel3->SetText( VarArgs( "%.1f", g_StatsGraphInfo[ nShowStat ].m_flMaxValue * ( 4.0f / 6.0f ) ) );
	m_pGraphsValueLabel4->SetText( VarArgs( "%.1f", g_StatsGraphInfo[ nShowStat ].m_flMaxValue * ( 3.0f / 6.0f ) ) );
	m_pGraphsValueLabel5->SetText( VarArgs( "%.1f", g_StatsGraphInfo[ nShowStat ].m_flMaxValue * ( 2.0f / 6.0f ) ) );
	m_pGraphsValueLabel6->SetText( VarArgs( "%.1f", g_StatsGraphInfo[ nShowStat ].m_flMaxValue * ( 1.0f / 6.0f ) ) );
	m_pGraphsValueLabel7->SetText( "0" );
}

void LootStatsPanel::SlideFaceToXPos( int nResource, int nXPos )
{
	vgui::Panel *pFaceModelBG = ( nResource == m_nLocalPlayerIndex ? m_pLocalFaceModelBG : m_pFaceModelBG[ nResource ] );
	CASW_Portrait_Model_Panel *pFaceModelPanel = ( nResource == m_nLocalPlayerIndex ? m_pLocalFaceModelPanel : m_pFaceModelPanel[ nResource ] );

	int nFaceModelBGX, nFaceModelBGY;
	pFaceModelBG->GetPos( nFaceModelBGX, nFaceModelBGY );

	int nFaceModelPanelX, nFaceModelPanelY;
	pFaceModelPanel->GetPos( nFaceModelPanelX, nFaceModelPanelY );

	int nModelPanelDiff = nFaceModelPanelX - nFaceModelBGX;

	vgui::GetAnimationController()->RunAnimationCommand( pFaceModelBG, "xpos", nXPos, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
	vgui::GetAnimationController()->RunAnimationCommand( pFaceModelPanel, "xpos", nXPos + nModelPanelDiff, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
	vgui::GetAnimationController()->RunAnimationCommand( m_pPlayerName[ nResource ], "xpos", nXPos, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
	vgui::GetAnimationController()->RunAnimationCommand( m_pPlayerRank[ nResource ], "xpos", nXPos, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
	vgui::GetAnimationController()->RunAnimationCommand( m_pPlayerMoneyValue[ nResource ], "xpos", nXPos, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
	vgui::GetAnimationController()->RunAnimationCommand( m_pPlayerStatValue[ nResource ], "xpos", nXPos, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
	vgui::GetAnimationController()->RunAnimationCommand( m_pPlayerXPBarBG[ nResource ], "xpos", nXPos, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
	vgui::GetAnimationController()->RunAnimationCommand( m_pPlayerXPBarCurrent[ nResource ], "xpos", nXPos, 0.0, 0.5f, AnimationController::INTERPOLATOR_DEACCEL );
}

void LootStatsPanel::RankStat( int nShowStat, float *flRankValue, int *iRankResource )
{
	for ( int nResource = 0; nResource < m_nResourceCount; ++nResource )
	{
		iRankResource[ nResource ] = 0;

		StatsGraph *pStatsGraph = m_pStatsGraphs[ nResource ][ nShowStat ];
		if ( !pStatsGraph )
			continue;

		switch ( pStatsGraph->GetTimelineCompressionType() )
		{
		case TIMELINE_COMPRESSION_SUM:
		case TIMELINE_COMPRESSION_AVERAGE:
		case TIMELINE_COMPRESSION_AVERAGE_BLEND:
			flRankValue[ nResource ] = pStatsGraph->GetLastValue();
			break;

		case TIMELINE_COMPRESSION_COUNT_PER_INTERVAL:
			flRankValue[ nResource ] = pStatsGraph->GetAverageValue();
			break;
		}

		iRankResource[ nResource ] = nResource;
	}

	for ( int i = 0; i < m_nResourceCount - 1; ++i )
	{
		for ( int j = 0; j < m_nResourceCount - i - 1; ++j )
		{
			if ( flRankValue[ j ] < flRankValue[ j + 1 ] )
			{
				float flTemp = flRankValue[ j ];
				flRankValue[ j ] = flRankValue[ j + 1 ];
				flRankValue[ j + 1 ] = flTemp;

				int iTemp = iRankResource[ j ];
				iRankResource[ j ] = iRankResource[ j + 1 ];
				iRankResource[ j + 1 ] = iTemp;
			}
		}
	}
}

int LootStatsPanel::CalculateMoneyShares( int *nShares, int *iRankResource )
{
	int nTotalShares = 0;

	for ( int nResource = 0; nResource < m_nResourceCount; ++nResource )
	{
		// We're going to try giving even shares instead of awarding most shares to highest ranked
		//nShares[ nResource ] = ( m_bAlive[ iRankResource[ nResource ] ] ? m_nResource - nResource : 1 );
		nShares[ nResource ] = 1;
		nTotalShares += nShares[ nResource ];
	}
	
	return nTotalShares;
}