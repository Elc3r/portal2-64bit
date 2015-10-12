#include "cbase.h"
#include "location_details_panel.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>
#include "story_scene_panel.h"
#include "asw_persistent_marines.h"
#include "ImageButton.h"
#include "c_asw_game_resource.h"
#include "missionchooser/iasw_random_missions.h"
#include "vgui/ILocalize.h"
#include "asw_shareddefs.h"
#include "c_asw_player.h"
#include "c_asw_game_resource.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

LocationDetailsPanelRewards::LocationDetailsPanelRewards( Panel *parent, const char *name ) : vgui::EditablePanel( parent, name )
{
	m_pCompensationLabel = new vgui::Label( this, "CompensationLabel", "" );
	for ( int i=0; i<ASW_MISSION_LOCATION_REWARDS_MAX; i++ )
	{
		m_Icons.AddToTail( new vgui::ImagePanel( this, "RewardIconImage" ) );
		m_Icons[i]->SetShouldScaleImage( true );
		m_Labels.AddToTail( new vgui::Label( this, "RewardLabel", "" ) );
	}
}

void LocationDetailsPanelRewards::PerformLayout()
{
	BaseClass::PerformLayout();
	LayoutRewards();
}

void LocationDetailsPanelRewards::LayoutRewards( void )
{
	int iLeftPadding = YRES( 5 );
	int iTopPadding = YRES( 14 );
	int iIconWidth = YRES( 14 );
	int iRowHeight = YRES( 14 );
	int iLabelWidth = YRES( 80 );
	for ( int i=0; i<ASW_MISSION_LOCATION_REWARDS_MAX; i++ )
	{
		int iRowPos = iTopPadding + iRowHeight * i;
		m_Icons[i]->SetBounds( iLeftPadding, iRowPos, iIconWidth, iRowHeight );
		m_Labels[i]->SetBounds( iLeftPadding + YRES( 2 ) + iIconWidth, iRowPos, iLabelWidth, iRowHeight );
	}
	/*
	m_pCompensationLabel->InvalidateLayout( true );
	int x, y;
	m_pCompensationLabel->GetPos( x, y );
	int iHeight = YRES(14); //m_pCompensationLabel->GetTall();
	int iPanelHeight = 0;
	int iLabWidth = 0;
	int iIconWidth = YRES(14);
	for ( int i=0; i<ASW_MISSION_LOCATION_REWARDS_MAX; i++ )
	{
		m_Icons[i]->SetBounds( x, (iHeight+YRES(1))*i, iIconWidth, iHeight );
		m_Labels[i]->SetBounds( iIconWidth+YRES(2), (iHeight+YRES(1))*i, YRES(32), iHeight );
		m_Labels[i]->SizeToContents();
		if ( m_Labels[i]->IsVisible() )
		{
			iPanelHeight += iHeight+YRES(1);
			int w, h;
			m_Labels[i]->GetSize( w, h );
			iLabWidth = MAX( iLabWidth, w );
		}
	}
	*/

	//SetSize( x+YRES(2)+iLabWidth, iPanelHeight );
}

void LocationDetailsPanelRewards::ApplySchemeSettings(vgui::IScheme *scheme)
{
	LoadControlSettings( "resource/UI/LocationDetailsRewardsPanel.res" );

	BaseClass::ApplySchemeSettings(scheme);

	for ( int i=0; i<ASW_MISSION_LOCATION_REWARDS_MAX; i++ )
	{
		m_Labels[i]->SetFgColor(Color(160,160,160,255));
		m_Labels[i]->SetFont( scheme->GetFont( "VerdanaVerySmall", IsProportional()) );//VerdanaSmall
		m_Labels[i]->SetContentAlignment( vgui::Label::a_west );
	}
}

void LocationDetailsPanelRewards::SetRewards( IASW_Location *pLocation )
{
	if ( !pLocation )
		return;

	for ( int i=0; i<ASW_MISSION_LOCATION_REWARDS_MAX; i++ )
	{
		m_Icons[i]->SetVisible( false );
		m_Labels[i]->SetVisible( false );
	}

	int iRewardSlot = 0;

	int iMoney = pLocation->GetMoneyReward();
	if ( iMoney > 0 )
	{
		m_Icons[iRewardSlot]->SetImage( "hud/attributes/attrib_icon_money.vmt" );
		m_Icons[iRewardSlot]->SetDrawColor( Color( 0, 176, 80, 255 ) );
		m_Labels[iRewardSlot]->SetText( VarArgs( "%d", iMoney ) );
		m_Icons[iRewardSlot]->SetVisible( true );
		m_Labels[iRewardSlot]->SetVisible( true );
		iRewardSlot++;
	}

	int iXP = pLocation->GetXPReward();
	if ( iXP > 0 )
	{
		m_Icons[iRewardSlot]->SetImage( "hud/attributes/attrib_icon_xp.vmt" );
		m_Icons[iRewardSlot]->SetDrawColor( Color( 165, 92, 226, 255 ) );
		m_Labels[iRewardSlot]->SetText( VarArgs( "%d", iXP ) );
		m_Icons[iRewardSlot]->SetVisible( true );
		m_Labels[iRewardSlot]->SetVisible( true );
		iRewardSlot++;
	}

	if ( iRewardSlot == 0 )
	{
		m_Labels[iRewardSlot]->SetText( "None" ); // TODO - localize!!
		m_Labels[iRewardSlot]->SetVisible( true );
	}
}

////////////
LocationDetailsPanelDifficulty::LocationDetailsPanelDifficulty( Panel *parent, const char *name ) : BaseClass( parent, name )
{
	m_pDifficultyLabel = new vgui::Label( this, "DifficultyLabel", "" );
	m_pLevelLabel = new vgui::Label( this, "LevelLabel", "" );
	for ( int i=0; i<ASW_MISSION_LOCATION_DIFFICULTY_MAX; i++ )
	{
		m_Stars.AddToTail( new vgui::ImagePanel( this, VarArgs( "StarImage%d", i + 1 ) ) );
		//m_Stars[i]->SetShouldScaleImage( true );
	}
}

void LocationDetailsPanelDifficulty::PerformLayout()
{
	BaseClass::PerformLayout();

	//LayoutStars();
}

void LocationDetailsPanelDifficulty::LayoutStars()
{
	int h, w;
	GetSize( w, h );
	int iBuffer = YRES(2);
	int iStarWidth = (w / ASW_MISSION_LOCATION_DIFFICULTY_MAX) - (iBuffer*(ASW_MISSION_LOCATION_DIFFICULTY_MAX-1))/ASW_MISSION_LOCATION_DIFFICULTY_MAX;
	for ( int i=0; i<ASW_MISSION_LOCATION_DIFFICULTY_MAX; i++ )
	{
		int iGap = iBuffer;
		if ( i == 0 )
			iGap = 0;

		m_Stars[i]->SetBounds( (iStarWidth*i)+(iBuffer*i), 0, iStarWidth, iStarWidth );
		m_Stars[i]->SetBgColor( Color( 0, 0, 0, 0 ) );
	}
}

void LocationDetailsPanelDifficulty::ApplySchemeSettings(vgui::IScheme *scheme)
{	
	BaseClass::ApplySchemeSettings(scheme);

	LoadControlSettings( "resource/UI/LocationDetailsPanelDifficulty.res" );

	SetDifficulty( 1, 1 );
}

void LocationDetailsPanelDifficulty::SetDifficulty( int iDifficulty, int iRelativeDifficulty )
{
	clamp( iRelativeDifficulty, 0, ASW_MISSION_LOCATION_DIFFICULTY_MAX );
	//if ( iDifficulty > ASW_MISSION_LOCATION_DIFFICULTY_MAX )
	//{
	//	Msg( "Trying to set a difficulty of %i in LocationDetailsPanelDifficulty.  Minimum is 0 and maximum is %i\n", iDifficulty, ASW_MISSION_LOCATION_DIFFICULTY_MAX );
	//	return;
	//}

	for ( int i=0; i<ASW_MISSION_LOCATION_DIFFICULTY_MAX; i++ )
	{
		if ( iRelativeDifficulty > ASW_MISSION_LOCATION_DIFFICULTY_MAX )
		{
			m_Stars[i]->SetImage( "hud/lock_icon_alpha.vmt" );
			m_Stars[i]->SetDrawColor( Color( 200, 200, 200, 255 ) );
		}
		else if ( i < iRelativeDifficulty )
		{
			m_Stars[i]->SetImage( "hud/star_icon_alpha.vmt" );
			m_Stars[i]->SetDrawColor( GetColorForDifficulty( iDifficulty ) );
		}
		else
		{
			m_Stars[i]->SetImage( "hud/star_icon_outline_alpha.vmt" );
			m_Stars[i]->SetDrawColor( Color( 128, 128, 128, 255 ) );
		}
	}
	wchar_t wzLevel[6];
	_snwprintf( wzLevel, ARRAYSIZE( wzLevel ), L"%d", iDifficulty );
	wchar_t unicode[64];
	g_pVGuiLocalize->ConstructString( unicode, sizeof( unicode ), g_pVGuiLocalize->Find( "#asw_difficulty_level" ), 1, wzLevel );
	m_pLevelLabel->SetText( unicode );
}

Color LocationDetailsPanelDifficulty::GetColorForDifficulty( int iRelativeDifficulty )
{
	Color color = Color( 0, 0, 192, 225 );
	if ( iRelativeDifficulty <= 1 )
		color = Color( 0, 255, 0, 255 );
	else if ( iRelativeDifficulty == 2 )
		color = Color( 128, 245, 32, 255 );
	else if ( iRelativeDifficulty == 3 )
		color = Color( 200, 200, 128, 255 );
	else if ( iRelativeDifficulty == 4 )
		color = Color( 225, 128, 0, 255 );
	else if ( iRelativeDifficulty >= 5 )
		color = Color( 255, 0, 0, 255 );

	return color;
}

/////////////////// Tooltip
LocationDetailsTooltipPanel::LocationDetailsTooltipPanel( Panel *parent, const char *name ) : BaseClass( parent, name )
{
	m_pBackgroundPanel = new vgui::Panel( this, "Background" );
	m_pContractorBackground = new vgui::Panel( this, "ContractorBackground" );
	m_pDifficultyBackground = new vgui::Panel( this, "DifficultyBackground" );
	m_pRewardBackground = new vgui::Panel( this, "RewardBackground" );
	m_pRewardBackgroundSquare = new vgui::Panel( this, "RewardBackgroundSquare" );
	m_pMissionNameLabel = new vgui::Label( this, "MissionNameTitle", "" );
	m_pDifficultyStarPanel = new LocationDetailsPanelDifficulty( this, "MissionDifficultyStarPanel" );
	m_pRewardsPanel = new LocationDetailsPanelRewards( this, "MissionRewardsPanel" );
	m_pContractOwnerLabel = new vgui::Label( this, "ContractOwnerLabel", "" );
	m_pContractorImage = new vgui::ImagePanel( this, "ContractorImage" );	

	m_pMission = NULL;
}

void LocationDetailsTooltipPanel::PerformLayout()
{
	BaseClass::PerformLayout();
	m_pDifficultyStarPanel->InvalidateLayout( true );
	m_pRewardsPanel->InvalidateLayout( true );

	/*
	int iBuffer = YRES(2);

	int iSizeY = iBuffer;
	int iSizeX = 0;
	
	m_pMissionNameLabel->SizeToContents();
	m_pMissionNameLabel->SetPos( iBuffer, iSizeY );
	m_pMissionNameLabel->InvalidateLayout(true);
	int w, h;	
	m_pMissionNameLabel->GetSize( w, h );
	iSizeY += h + iBuffer;
	iSizeX = MAX( iSizeX, w + iBuffer*2 );

	int iDiffWidthMin = h*5;
	int iDiffPosX = MAX( iSizeX/2 - iDiffWidthMin/2, iBuffer );
	m_pDifficultyStarPanel->SetBounds( iDiffPosX, iSizeY, iDiffWidthMin, h );
	m_pDifficultyStarPanel->LayoutStars();
	iSizeY += h + iBuffer;
	iSizeX = MAX( iSizeX, iDiffWidthMin + iBuffer*2 );

	m_pRewardsPanel->SetVisible( false );
	
// 	m_pRewardsPanel->LayoutRewards();
// 	int w2, h2;	
// 	m_pRewardsPanel->GetSize( w2, h2 );
// 	//int iRewWidthMin = h*4;
// 	int iRewPosX = MAX( iSizeX/2 - w2/2, iBuffer);
// 	m_pRewardsPanel->SetPos( iRewPosX, iSizeY );	
// 	iSizeY += h2 + iBuffer;
	
	SetSize( iSizeX, iSizeY );

	*/
}

void LocationDetailsTooltipPanel::ApplySchemeSettings(vgui::IScheme *scheme)
{
	LoadControlSettings( "resource/UI/LocationDetailsTooltipPanel.res" );

	BaseClass::ApplySchemeSettings(scheme);	

	SetLocation( m_pMission );
	if ( !m_pMission )
	{
		SetVisible( false );	
	}

	//m_pMissionNameLabel->SetFgColor(Color(255,255,255,255));
	//m_pMissionNameLabel->SetFont( scheme->GetFont( "VerdanaSmall", IsProportional()) );//VerdanaSmall
	//m_pMissionNameLabel->SetContentAlignment( vgui::Label::a_center );

	//SetBgColor( Color( 0, 0, 0, 240 ) );
	//SetPaintBackgroundEnabled( true );
	//SetPaintBackgroundType( 2 );
}

void LocationDetailsTooltipPanel::SetLocation( IASW_Location *pLocation )
{	
	if ( m_pMission != pLocation )
	{
		InvalidateLayout();
	}
	m_pMission = pLocation;
	if ( pLocation && pLocation->GetMissionSettings() )
	{
		m_pMissionNameLabel->SetText( pLocation->GetMissionSettings()->GetString( "MissionName" ) );			

		int iMarineLevel = ASWPersistentMarines()->GetCurrentPersistentMarine()->GetLevel();
		int iGridLevel = pLocation->GetDifficulty();
		int iRelativeDifficulty = (iGridLevel - iMarineLevel) + 3;
		m_pDifficultyStarPanel->SetDifficulty( iGridLevel, iRelativeDifficulty );
		m_pRewardsPanel->SetRewards( pLocation );

		m_pContractOwnerLabel->SetText( "#asw_contract_owner" );
		m_pContractorImage->SetImage( pLocation->GetCompanyImage() );
	}
}

///////////////////
LocationDetailsPanel::LocationDetailsPanel( Panel *parent, const char *name ) : BaseClass( parent, name )
{
	//m_pMissionNameLabel = new vgui::Label( this, "MissionNameTitle", "" );
	m_pBackground = new vgui::Panel( this, "Background" );
	m_pLeftBackground = new vgui::Panel( this, "LeftBackground" );
	m_pLeftSquareBackground = new vgui::Panel( this, "LeftSquareBackground" );
	m_pMiddleBackground = new vgui::Panel( this, "MiddleBackground" );
	m_pMiddleSquareBackground = new vgui::Panel( this, "MiddleSquareBackground" );
	m_pLowerRightBackground = new vgui::Panel( this, "LowerRightBackground" );
	
	m_pMissionDescriptionLabel = new vgui::Label( this, "MissionDescriptionLabel", "" );

	m_pStoryScenePanel = new StoryScenePanel( this, "StoryScenePanel" );

	m_pTooltip = new LocationDetailsTooltipPanel( this, "LocationTooltipPanel" );	
	
	//m_pLocationNameLabel = new vgui::Label( this, "LocationNameLabel", "" );
	//m_pLocationDescriptionLabel = new vgui::Label( this, "LocationDescriptionLabel", "" );

	//m_pCompanyNameLabel = new vgui::Label( this, "CompanyNameLabel", "" );

	//m_pDifficultyStarPanel = new LocationDetailsPanelDifficulty( this, "MissionDifficultyStarPanel" );
	//m_pDifficultyLabel = new vgui::Label( this, "MissionDifficultyLabel", "" );
	//m_pOptionsLabel = new vgui::Label( this, "MissionOptionsLabel", "" );
	//m_pSizeLabel = new vgui::Label( this, "MissionSizeLabel", "" );
	//m_pRewardsPanel = new LocationDetailsPanelRewards( this, "MissionRewardsPanel" );
	//m_pTooDifficultLabel = new vgui::Label( this, "MissionTooDifficultyLabel", "" );

	//m_pOptionsTitle = new vgui::Label( this, "MissionOptionsTitle", "" );
	//m_pDifficultyTitle = new vgui::Label( this, "MissionDifficultyTitle", "" );
	//m_pSizeTitle = new vgui::Label( this, "MissionSizeTitle", "" );			

	m_pLocationImage = new vgui::ImagePanel( this, "LocationImage" );
	m_pLocationImage->SetMouseInputEnabled( false );

	m_pLaunchMissionButton = new ImageButton( this, "LaunchButton", "#asw_button_launch_mission" );
	m_pLaunchMissionButton->AddActionSignalTarget( parent );
	KeyValues *LaunchCommand = new KeyValues( "Command" );	
	LaunchCommand->SetString( "command", "LaunchMission" );
	m_pLaunchMissionButton->SetCommand( LaunchCommand );
	m_pLaunchMissionButton->SetVisible( false );	// hidden until you click a mission
	m_pLaunchMissionButton->SetZPos( 50 );
	m_pLaunchMissionButton->SetContentAlignment(vgui::Label::a_center);
	m_pLaunchMissionButton->SetButtonTexture("swarm/Briefing/ShadedButton");
	m_pLaunchMissionButton->SetButtonOverTexture("swarm/Briefing/ShadedButton_over");

	m_pCancelButton = new ImageButton( this, "CancelButton", "#asw_button_cancel" );
	m_pCancelButton->AddActionSignalTarget( parent );
	KeyValues *CancelLocationDetailsPanelCommand = new KeyValues( "Command" );	
	CancelLocationDetailsPanelCommand->SetString( "command", "CancelLocationDetailsPanel" );
	m_pCancelButton->SetCommand( CancelLocationDetailsPanelCommand );//CancelLocationDetailsPanel
	m_pCancelButton->SetVisible( false );	// hidden until you click a mission
	m_pCancelButton->SetZPos( 50 );
	m_pCancelButton->SetContentAlignment(vgui::Label::a_center);
	m_pCancelButton->SetButtonTexture("swarm/Briefing/ShadedButton");
	m_pCancelButton->SetButtonOverTexture("swarm/Briefing/ShadedButton_over");

	m_pMission = NULL;
}

LocationDetailsPanel::~LocationDetailsPanel()
{

}

void LocationDetailsPanel::PerformLayout()
{
	BaseClass::PerformLayout();
}

void LocationDetailsPanel::ApplySchemeSettings(vgui::IScheme *scheme)
{
	LoadControlSettings( "resource/UI/LocationDetailsPanel.res" );

	BaseClass::ApplySchemeSettings(scheme);

	SetLocation( m_pMission );
}

void LocationDetailsPanel::SetLocation( IASW_Location *pLocation )
{	
	SetVisible( false );
	m_pStoryScenePanel->PlayScene( NULL );

	m_pMission = pLocation;
	bool bMissionTooDifficult = false;
	if ( pLocation )
	{
		//m_pMissionNameLabel->SetText( pLocation->GetMapName() );			
		//m_pDifficultyLabel->SetText( VarArgs( "%d", pLocation->GetDifficulty() ) );

		int iMarineLevel = ASWPersistentMarines()->GetCurrentPersistentMarine()->GetLevel();
		int iGridLevel = pLocation->GetDifficulty();
		int iDifficulty = (iGridLevel - iMarineLevel) + 3;
		if ( iDifficulty > ASW_MISSION_LOCATION_DIFFICULTY_MAX )
			bMissionTooDifficult = true;

		//m_pDifficultyStarPanel->SetDifficulty( iGridLevel, iDifficulty );
		//m_pRewardsPanel->SetRewards( pLocation );
		//m_pRewardsPanel->LayoutRewards();

		//m_pCompanyNameLabel->SetText( g_pVGuiLocalize->FindSafe( pLocation->GetCompanyName() ) );

		if ( ASWPersistentMarines()->IsLocationLocked( pLocation->GetID() ) )
		{
			//m_pMissionNameLabel->SetText( g_pVGuiLocalize->FindSafe( "#asw_mission_details_locked" ) );
			//m_pLocationDescriptionLabel->SetText( "" );
			m_pMissionDescriptionLabel->SetText( g_pVGuiLocalize->FindSafe( "#asw_unknown" ) );
			//m_pOptionsLabel->SetText( "" );
			//m_pOptionsTitle->SetVisible( false );
			//m_pSizeLabel->SetText( "?" );
			//m_pDifficultyLabel->SetText( "?" );
			//m_pDifficultyStarPanel->SetDifficulty( 0 );
			m_pLocationImage->SetImage( "swarm/missionpics/unknownmissionpic.vmt" );
			SetVisible( true );
			//"swarm\MissionPics\PlantMissionPic.vmt"
		}
		else if ( pLocation->GetMissionSettings() && pLocation->GetMissionDefinition() )
		{
			SetVisible( true );
			m_pStoryScenePanel->PlayScene( pLocation->GetStoryScene() );
			//m_pLocationNameLabel->SetText( pLocation->GetGroup()->GetTitleText() );
			//m_pLocationDescriptionLabel->SetText( pLocation->GetMissionSettings()->GetString( "MissionDescription" ) );
			//m_pMissionNameLabel->SetText( pLocation->GetMissionSettings()->GetString( "MissionName" ) );
			m_pMissionDescriptionLabel->SetText( pLocation->GetMissionSettings()->GetString( "MissionDescription" ) );

			m_pLocationImage->SetImage( pLocation->GetImageName() );

			// If this is the last mission they played the button will actually restart instead of rebuilding
			int nLastGridLocationID = -1;

			IASW_Random_Missions *pRandomMissions = missionchooser ? missionchooser->RandomMissions() : NULL;
			if ( pRandomMissions )
			{
				KeyValues *pGenerationOptions = pRandomMissions->GetGenerationOptions();
				if ( pGenerationOptions )
				{
					nLastGridLocationID = pGenerationOptions->GetInt( "GridLocationID", -1 );
				}
			}

			m_pLaunchMissionButton->SetText( pLocation->GetID() == nLastGridLocationID ? "#asw_button_restart_mis" :"#asw_button_launch_mission" );
		}
		else
		{
			//m_pLocationDescriptionLabel->SetText( "" );
			m_pMissionDescriptionLabel->SetText( "" );
			//m_pOptionsLabel->SetText( "" );
			//m_pSizeLabel->SetText( "" );
			//m_pOptionsTitle->SetVisible( false );
			m_pLocationImage->SetImage( "swarm/missionpics/unknownmissionpic.vmt" );
		}
	}
	m_pTooltip->SetLocation( pLocation );
	m_pTooltip->SetVisible( true );

	int iLeaderIndex = ASWGameResource() ? ASWGameResource()->GetLeaderEntIndex() : -1;
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	bool bLeader = ( pPlayer && (pPlayer->entindex() == iLeaderIndex ) );

	//m_pTooDifficultLabel->SetVisible( pLocation && !ASWPersistentMarines()->IsLocationLocked( pLocation->GetID() ) && bMissionTooDifficult );
	m_pLaunchMissionButton->SetVisible( pLocation && !ASWPersistentMarines()->IsLocationLocked( pLocation->GetID() ) && !bMissionTooDifficult && bLeader );
	m_pCancelButton->SetVisible( bLeader );
}
