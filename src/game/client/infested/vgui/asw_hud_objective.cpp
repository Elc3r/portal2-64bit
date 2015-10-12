#include "cbase.h"
#include "asw_input.h"
#include "hud.h"
#include "asw_hud_objective.h"
#include "asw_hud_objective_update.h"
#include "iclientmode.h"
#include "clientmode_shared.h"
#include "view.h"
#include "vgui_controls/controls.h"
#include "vgui/ISurface.h"
#include "vgui/Cursor.h"
#include "IVRenderView.h"
#include "iinput.h"
#include "vgui_controls/AnimationController.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/ImagePanel.h"
#include "c_asw_objective.h"
#include "c_asw_game_resource.h"
#include "asw_gamerules.h"
#include "tier0/vprof.h"
#include <vgui/IVgui.h>
#include "usermessages.h"
#include <vgui/ILocalize.h>
#include "asw_hud_minimap.h"
#include "story_scene_panel.h"
#include "asw_shareddefs.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar asw_draw_hud;
extern ConVar asw_hud_alpha;

using namespace vgui;

#define LETTER_INTERVAL 0.05f

DECLARE_HUDELEMENT( CASWHudObjective );


ConVar asw_scanner_xpos("asw_scanner_xpos", "260", FCVAR_CHEAT, "Position of the objectives panel and scanner.");


static void MsgFunc_ShowObjectives( bf_read &msg )
{
	CASWHudObjective *pObjectives = GET_HUDELEMENT( CASWHudObjective );
	if ( !pObjectives )
		return;

	pObjectives->ShowObjectives( msg.ReadFloat() );
}

static void MsgFunc_ShowObjectivesMessage( bf_read &msg )
{
	CASWHudObjectiveUpdate *pObjectiveUpdate = GET_HUDELEMENT( CASWHudObjectiveUpdate );
	if ( !pObjectiveUpdate )
		return;

	C_ASW_Objective *pObjective = ( C_ASW_Objective *)( UTIL_EntityFromUserMessageEHandle( msg.ReadLong() ) );
	pObjectiveUpdate->CreateObjectiveMessage( msg.ReadShort(), pObjective );
}

static void MsgFunc_ShowStoryScene( bf_read &msg )
{
	StoryScenePanel *pStoryScenePanel = g_pStoryScenePanel;

	if ( !pStoryScenePanel )
	{
		pStoryScenePanel = new StoryScenePanel( GetClientMode()->GetViewport(), "StoryScenePanel" );
		pStoryScenePanel->SetSelfDelete( true );
	}

	char szBuff[ 256 ];
	msg.ReadString( szBuff, sizeof( szBuff ) );

	pStoryScenePanel->PlayScene( szBuff );
}

void HudScaleChanged( IConVar *var, char const *pOldString, float flOldValue )
{
	ClientModeShared *mode = ( ClientModeShared * )GetClientModeNormal();
	if ( !mode )
		return;

	mode->ReloadScheme();
	mode->ReloadScheme();
}

ConVar asw_hud_scale("asw_hud_scale", "0.8", FCVAR_NONE, "Scale of the HUD overall", true, 0.7f, true, 1.0f, HudScaleChanged);

CASWHudObjective::CASWHudObjective( const char *pElementName ) :
  CASW_HudElement( pElementName ), BaseClass( NULL, "ASWHudObjective" )
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);
	
	SetHiddenBits( HIDEHUD_REMOTE_TURRET );

	m_hLargeFont = INVALID_FONT;
	m_hLargeGlowFont = INVALID_FONT;
	m_hDefaultFont = INVALID_FONT;
	m_hDefaultGlowFont = INVALID_FONT;
	m_hSmallFont = INVALID_FONT;	
	m_hSmallGlowFont = INVALID_FONT;
	m_font = INVALID_FONT;
	m_iNumLetters = 0;
	m_iLastNumLetters = -1;
	m_fNextLetterTime = 0;
	m_iLastHeight = 0;
	m_hObjectiveComplete = NULL;
	m_fLastVisibleTime = 0;
	m_flShowObjectivesTime = 0;

	wszCompleteLabelBuffer[ 0 ] = L'\0';

	m_pHeaderGlowLabel = new vgui::Label(this, "HeaderLabelGlow", "#asw_objectives");
	m_pHeaderLabel = new vgui::Label(this, "HeaderLabel", "#asw_objectives");
	m_pHeaderGlowLabel->SetContentAlignment(vgui::Label::a_west);
	m_pHeaderLabel->SetContentAlignment(vgui::Label::a_west);

	// Invisible for now
	m_pHeaderLabel->SetVisible( 0 );
	m_pHeaderGlowLabel->SetVisible( 0 );

	for ( int i = 0; i < ASW_MAX_OBJECTIVES; i++ )
	{
		m_hObjectives[i] = NULL;
		m_pTickBox[i] = new vgui::ImagePanel(this, "ObjectiveTickBox");
		m_pTickBox[i]->SetVisible(false);
		m_pObjectiveIcon[i] = new vgui::ImagePanel(this, "ObjectiveIcon");
		m_pObjectiveIcon[i]->SetVisible(false);
		m_pObjectiveLabel[i] = new vgui::Label(this, "ObjectiveLabel", "");
		m_pObjectiveLabel[i]->SetVisible(false);
		m_bObjectiveTitleEmpty[i] = true;
	}

	vgui::ivgui()->AddTickSignal( GetVPanel() );

	m_pMinimap = new CASWHudMinimap( this, "CASWHudMinimap" );

	m_bShowObjectives = true;
	m_bInventoryMode = false;
}

void CASWHudObjective::Init()
{
	CASW_HudElement::Init();
	usermessages->HookMessage( "ShowObjectives", MsgFunc_ShowObjectives );
	usermessages->HookMessage( "ShowObjectivesMessage", MsgFunc_ShowObjectivesMessage );
	usermessages->HookMessage( "ShowStoryScene", MsgFunc_ShowStoryScene );
}


void CASWHudObjective::ApplySchemeSettings( IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );

	// Making the backgroung always invisible for now
	SetPaintBackgroundEnabled( true );
	SetPaintBackgroundType( 2 );
	SetBgColor( Color( 65, 74, 96, 0 ) );
	
	SetDefaultHUDFonts();
	m_font = ASW_GetDefaultFont();
	m_hExtraLargeFont = scheme->GetFont( "DefaultExtraLarge" );

	m_pHeaderLabel->SetFont(m_font);
	m_pHeaderLabel->SetFgColor(Color(255,255,255,255));
	m_pHeaderGlowLabel->SetFont(ASW_GetDefaultFont(true));	
	m_pHeaderGlowLabel->SetFgColor(Color(35,214,250,255));
	
	for ( int i = 0; i < ASW_MAX_OBJECTIVES; i++ )
	{
		m_pObjectiveLabel[i]->SetFgColor( Color(255,255,255,255) );
		m_pObjectiveLabel[i]->SetFont( ASW_GetDefaultFont() );
		m_pTickBox[i]->SetShouldScaleImage(true);
	}

	SetAlpha( 255 );

	m_pMinimap->SetPaintBackgroundType( 1 );
}


void CASWHudObjective::Paint( void )
{
	VPROF_BUDGET( "CASWHudObjective::Paint", VPROF_BUDGETGROUP_ASW_CLIENT );
	// paint black backdrop
	if ( m_nBlackBarTexture != -1 && m_pHeaderLabel->IsVisible() )
	{
		vgui::surface()->DrawSetColor(Color(0,0,0,asw_hud_alpha.GetInt()));
		vgui::surface()->DrawSetTexture(m_nBlackBarTexture);
		int tw, th, tx, ty;
		m_pHeaderLabel->GetContentSize(tw, th);
		m_pHeaderLabel->GetPos(tx, ty);
		float fScale = ScreenWidth() / 1024.0f;
		int width = 213 * fScale;
		int left_side = tx - 4.0f * fScale;
		int top = ty - 4.0f * fScale;
		int height = th + 8.0f * fScale;
		vgui::Vertex_t points[4] = 
		{ 
			vgui::Vertex_t( Vector2D( left_side, top ),								Vector2D(0,0) ), 
			vgui::Vertex_t( Vector2D( left_side + width, top ),						Vector2D(1,0) ), 
			vgui::Vertex_t( Vector2D( left_side + width - height, top + height ),	Vector2D(1,1) ), 
			vgui::Vertex_t( Vector2D( left_side, top + height ),					Vector2D(0,1) )
		}; 
		vgui::surface()->DrawTexturedPolygon( 4, points );
	}

	BaseClass::Paint();

	// allow custom painting
	int ob_x = 0;
	int ob_y = 0;
	for ( int i = 0; i < ASW_MAX_OBJECTIVES; i++ )
	{
		if (m_hObjectives[i].Get() != NULL && m_pObjectiveLabel[i])
		{
			m_pObjectiveLabel[i]->GetPos(ob_x, ob_y);
			float f = ob_y;
			m_hObjectives[i]->PaintObjective( f );
		}
	}
}

void CASWHudObjective::UpdateObjectiveList()
{
	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if ( !pGameResource )
		return;

	bool bObjectivesChanged = false;

	C_ASW_Objective *pObjectiveCompleted = NULL;

	for ( int i = 0; i < ASW_MAX_OBJECTIVES; i++ )
	{
		C_ASW_Objective *pObjective = m_hObjectives[i].Get();

		if ( pObjective && !pObjective->IsObjectiveDummy() && !pObjective->IsObjectiveHidden() )			
		{
			// already have this objective in our list, but check if it's become complete
			if ( !m_bObjectiveComplete[i] && pObjective->IsObjectiveComplete() )
			{
				pObjectiveCompleted = pObjective;
			}
			else if ( m_bObjectiveComplete[i] != pObjective->IsObjectiveComplete() )
			{
				bObjectivesChanged = true;
			}

			m_bObjectiveComplete[i] = pObjective->IsObjectiveComplete();
		}
	}

	float flSoonestVisibleStartTime = 0.0f;
	m_nActiveObjective = -1;

	int iCurrent = 0;
	bool bNeedsLayout = false;
	for ( int i = 0; i < ASW_MAX_OBJECTIVES; i++ )
	{
		C_ASW_Objective *pObjective = pGameResource->GetObjective(i);
		bool bUpdatedTitle = false;
		if ( pObjective && !pObjective->IsObjectiveDummy() && !pObjective->IsObjectiveHidden() )			
		{
			// Reset color and font
			m_pObjectiveLabel[ iCurrent ]->SetFont( ASW_GetDefaultFont() );
			m_pObjectiveLabel[ iCurrent ]->SetFgColor( Color(255,255,255,255) );

			// Check if this is the first available objective in the list
			if ( m_nActiveObjective == -1 && !pObjective->IsObjectiveComplete() && !pObjective->IsObjectiveFailed() )
			{
				m_nActiveObjective = iCurrent;
			}

			// Check if item in list has changed
			if ( m_hObjectives[iCurrent].Get() != pObjective || pObjective->NeedsTitleUpdate() || m_bObjectiveTitleEmpty[iCurrent] )
			{
				if ( m_hObjectives[iCurrent].Get() != pObjective )
				{
					m_bObjectiveComplete[iCurrent] = pObjective->IsObjectiveComplete();

					if ( pObjective->GetObjectiveIconName()[0] != '\0' )
					{
						m_pObjectiveIcon[iCurrent]->SetImage( pObjective->GetObjectiveIconName() );
						//Msg("Set objective icon %d to %s\n", iCurrent, pObjective->GetObjectiveIconName());
					}

					if ( pObjective->IsObjectiveComplete() )
					{
						m_pTickBox[iCurrent]->SetImage("swarm/HUD/TickBoxTicked");
					}
					else
					{
						m_pTickBox[iCurrent]->SetImage("swarm/HUD/TickBoxEmpty");
					}

					m_hObjectives[iCurrent] = pObjective;

					bObjectivesChanged = true;
				}

				// set the content for this objective
				const wchar_t *pTitle = pObjective->GetObjectiveTitle();
				bUpdatedTitle = true;
				m_bObjectiveTitleEmpty[iCurrent] = (pTitle[0] == '\0');
				m_pObjectiveLabel[iCurrent]->SetText(pTitle);
				m_pObjectiveLabel[iCurrent]->SizeToContents();
				
				// make sure they're visible
				if ( !m_pObjectiveLabel[iCurrent]->IsVisible() )
					m_pObjectiveLabel[iCurrent]->SetVisible(true);
				if ( pObjective->GetObjectiveIconName()[0] != '\0' && !m_pObjectiveIcon[iCurrent]->IsVisible() )
				{
					//Msg("setting objective icon %d visible\n", iCurrent);
					m_pObjectiveIcon[iCurrent]->SetVisible(true);
				}
				else
				{	
					m_pObjectiveIcon[iCurrent]->SetVisible(false);
				}
				if ( !m_pTickBox[iCurrent]->IsVisible() )
					m_pTickBox[iCurrent]->SetVisible(true);

				bNeedsLayout = true;
			}

			// already have this objective in our list, but check if it's become complete
			if ( pObjectiveCompleted == pObjective )
			{
				//Msg("Objective %d is now complete!\n", iCurrent);
				m_bObjectiveComplete[iCurrent] = pObjective->IsObjectiveComplete();

				if ( pObjective->IsObjectiveComplete() )
				{
					m_pTickBox[iCurrent]->SetImage("swarm/HUD/TickBoxTicked");
				}
				else
				{
					m_pTickBox[iCurrent]->SetImage("swarm/HUD/TickBoxEmpty");
				}

				if ( ASWGameRules() && ASWGameRules()->GetGameState() == ASW_GS_INGAME )//  && !ASWGameRules()->IsTutorialMap()
				{
					m_iObjectiveCompleteSequencePos = iCurrent;
					m_hObjectiveComplete = pObjective;

					ShowObjectives( 10.0f );
				}

				bObjectivesChanged = true;
			}

			if ( m_hObjectiveComplete.Get() != NULL && m_hObjectiveComplete.Get() == pObjective )
			{
				if ( iCurrent != m_iObjectiveCompleteSequencePos )
				{
					m_iObjectiveCompleteSequencePos = iCurrent;
					bNeedsLayout = true;
				}
			}

			if ( m_hObjectives[ iCurrent ].Get() && m_hObjectives[ iCurrent ]->m_flVisibleStartTime > flSoonestVisibleStartTime )
			{
				flSoonestVisibleStartTime = m_hObjectives[ iCurrent ]->m_flVisibleStartTime;
				m_nNewObjective = iCurrent;
			}

			iCurrent++;			
		}
	}

	if ( bObjectivesChanged )
	{
		ShowObjectives( 10.0f );
	}

	if ( m_nActiveObjective >= 0 )
	{
		m_pObjectiveLabel[ m_nActiveObjective ]->SetFont( ASW_GetLargeFont() );
		m_pObjectiveLabel[ m_nActiveObjective ]->SizeToContents();
		m_pObjectiveLabel[ m_nActiveObjective ]->SetFgColor( Color(255,192,0,255) );
	}

	if ( m_iNumObjectivesListed != iCurrent )
	{
		ShowObjectives( 10.0f );

		m_iNumObjectivesListed = iCurrent;
		bNeedsLayout = true;
	}
	
	for ( int i = iCurrent; i < ASW_MAX_OBJECTIVES; i++ )
	{
		m_hObjectives[i] = NULL;
		if (m_pObjectiveLabel[i]->IsVisible())
			m_pObjectiveLabel[i]->SetVisible(false);
		if (m_pObjectiveIcon[i]->IsVisible())
			m_pObjectiveIcon[i]->SetVisible(false);
		if (m_pTickBox[i]->IsVisible())
			m_pTickBox[i]->SetVisible(false);
	}

	if ( bNeedsLayout )
	{
		LayoutObjectives();
	}
}

void CASWHudObjective::UpdatePanelPos()
{
	int nX, nY;
	//nX = YRES( asw_scanner_xpos.GetInt() );
	nX = (ScreenWidth()/2) - (GetWide()/2);
	// bad hard-coding: the XP bar is YRES(10) and we want a buffer of YRES(2) = 12 
	nY = ScreenHeight() - GetTall() - YRES(12);

	GetAnimationController()->RunAnimationCommand( this, "xpos", nX, 0.0f, 0.1f, AnimationController::INTERPOLATOR_LINEAR );
	GetAnimationController()->RunAnimationCommand( this, "ypos", nY, 0.0f, 0.1f, AnimationController::INTERPOLATOR_LINEAR );
}

void CASWHudObjective::PerformLayout()
{
	BaseClass::PerformLayout();

	float fScale = (ScreenHeight() / 768.0f) * asw_hud_scale.GetFloat();
	SetSize( fScale * 840.0f, fScale * 400.0f );

	int nMiniMapWidth = fScale * ASW_MINIMAP_WIDTH;
	m_pMinimap->m_flDesiredZoom = 1.0f;

	int nMiniMapPosY = GetTall() - nMiniMapWidth;
	m_pMinimap->SetBounds( GetWide()/2-m_pMinimap->GetWide()/2, nMiniMapPosY, nMiniMapWidth, nMiniMapWidth );

	LayoutObjectives();
}

void CASWHudObjective::LayoutObjectives( bool bOnlyActive )
{
	float fScale = (ScreenHeight() / 768.0f) * asw_hud_scale.GetFloat();
	int icon_size = 16.0f * fScale;
	int tick_size = 16.0f * fScale;
	int border = 14.0f * fScale;
	int label_x = border + tick_size + icon_size;
	int font_tall = vgui::surface()->GetFontTall(m_font);
	int row_height = MAX(font_tall, tick_size);

	int nMiniMapX, nMiniMapY;
	m_pMinimap->GetPos( nMiniMapX, nMiniMapY );

	//int label_y = nMiniMapY - 4.0f * fScale - row_height;
	int label_y = nMiniMapY + 62.0f * fScale - row_height;
	int label_width = 840.0f * fScale;

	int iCurrent = 0;

	for ( int i = ASW_MAX_OBJECTIVES - 1; i >= 0; i-- )
	{
		bool bIsActiveObjective = ( m_nActiveObjective == i );
		if ( m_hObjectives[i].Get() != NULL && ( !bOnlyActive || bIsActiveObjective ) )
		{
			int nNewObjectiveY = label_y - iCurrent * row_height;

			if ( bIsActiveObjective )
			{
				int nObjectiveX, nObjectiveY;
				m_pObjectiveLabel[i]->GetPos( nObjectiveX, nObjectiveY );

				m_pObjectiveLabel[i]->SetPos( label_x, nObjectiveY );
				m_pTickBox[i]->SetPos( border, nObjectiveY );
				m_pObjectiveIcon[i]->SetPos( border + tick_size, nObjectiveY );

				GetAnimationController()->RunAnimationCommand( m_pObjectiveLabel[i], "ypos", nNewObjectiveY, 0.0f, 0.2f, AnimationController::INTERPOLATOR_LINEAR );
				GetAnimationController()->RunAnimationCommand( m_pTickBox[i], "ypos", nNewObjectiveY, 0.0f, 0.2f, AnimationController::INTERPOLATOR_LINEAR );
				GetAnimationController()->RunAnimationCommand( m_pObjectiveIcon[i], "ypos", nNewObjectiveY, 0.0f, 0.2f, AnimationController::INTERPOLATOR_LINEAR );
			}
			else
			{
				m_pObjectiveLabel[i]->SetPos( label_x, nNewObjectiveY );
				m_pTickBox[i]->SetPos( border, nNewObjectiveY );
				m_pObjectiveIcon[i]->SetPos( border + tick_size, nNewObjectiveY );
			}

			m_pObjectiveLabel[i]->SizeToContents();
			m_pTickBox[i]->SetSize( tick_size, tick_size );
			m_pObjectiveIcon[i]->SetSize( icon_size, icon_size );

			iCurrent++;
		}		
	}

	int nHeaderX, nHeaderY;
	m_pHeaderLabel->GetPos( nHeaderX, nHeaderY );
	m_pHeaderLabel->SetPos( border, nHeaderY );
	m_pHeaderGlowLabel->SetPos( border, nHeaderY );

	int header_height = font_tall * 1.2f;
	int header_y = label_y - ( iCurrent - 1 ) * row_height - header_height;
	GetAnimationController()->RunAnimationCommand( m_pHeaderLabel, "ypos", header_y, 0.0f, 0.2f, AnimationController::INTERPOLATOR_LINEAR );
	GetAnimationController()->RunAnimationCommand( m_pHeaderGlowLabel, "ypos", header_y, 0.0f, 0.2f, AnimationController::INTERPOLATOR_LINEAR );
	m_pHeaderLabel->SetSize( label_width, header_height );
	m_pHeaderGlowLabel->SetSize( label_width, header_height );

	UpdatePanelPos();
}

void CASWHudObjective::OnThink()
{

}

void CASWHudObjective::OnTick()
{
	VPROF_BUDGET( "CASWHudObjective::OnTick", VPROF_BUDGETGROUP_ASW_CLIENT );

	C_ASW_Game_Resource *pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	UpdateObjectiveList();

	bool bInventoryMode = ASWInput()->InventoryModeActive();

	bool bShowObjectives = ( m_flShowObjectivesTime > gpGlobals->curtime || bInventoryMode );

	if ( m_bShowObjectives != bShowObjectives )
	{
		m_bShowObjectives = bShowObjectives;

		LayoutObjectives( !bShowObjectives );

		if ( !bShowObjectives && !(ASWGameRules() && ASWGameRules()->IsTutorialMap()) )
		{
			for ( int i = 0; i < ASW_MAX_OBJECTIVES; ++i )
			{
				if ( i != m_nActiveObjective )
				{
					GetAnimationController()->RunAnimationCommand( m_pObjectiveLabel[ i ], "Alpha", 0, 0.0f, 0.25f, AnimationController::INTERPOLATOR_LINEAR );
					GetAnimationController()->RunAnimationCommand( m_pObjectiveIcon[ i ], "Alpha", 0, 0.0f, 0.25f, AnimationController::INTERPOLATOR_LINEAR );
					GetAnimationController()->RunAnimationCommand( m_pTickBox[ i ], "Alpha", 0, 0.0f, 0.25f, AnimationController::INTERPOLATOR_LINEAR );
				}
			}
		}
		else
		{
			for ( int i = 0; i < ASW_MAX_OBJECTIVES; ++i )
			{
				GetAnimationController()->RunAnimationCommand( m_pObjectiveLabel[ i ], "Alpha", 255, 0.25f, 0.25f, AnimationController::INTERPOLATOR_LINEAR );
				GetAnimationController()->RunAnimationCommand( m_pObjectiveIcon[ i ], "Alpha", 255, 0.25f, 0.25f, AnimationController::INTERPOLATOR_LINEAR );
				GetAnimationController()->RunAnimationCommand( m_pTickBox[ i ], "Alpha", 255, 0.25f, 0.25f, AnimationController::INTERPOLATOR_LINEAR );
			}
		}
	}

	if ( bShowObjectives )
	{
		m_fLastVisibleTime = gpGlobals->curtime;
	}

	if ( m_bInventoryMode != bInventoryMode )
	{
		m_bInventoryMode = bInventoryMode;

		UpdatePanelPos();
	}
}

void CASWHudObjective::ShowObjectives( float fDuration )
{
	m_flShowObjectivesTime = gpGlobals->curtime + fDuration;
}

void CASWHudObjective::LevelShutdown()
{
	m_iNumLetters = 0;
	m_fNextLetterTime = 0;
	m_flShowObjectivesTime = 0;
}

static const char* s_FontNames[]={
	"Sansman8",
	//"Sansman9",
	"Sansman10",
	//"Sansman11",
	"Sansman12",
	//"Sansman13",
	"Sansman14",
	"Sansman16",
	//"Sansman17",
	"Sansman18",
	//"Sansman19",
	"Sansman20"
};

static const char* s_BlurFontNames[]={
	"Sansman8Blur",
	//"Sansman9Blur",
	"Sansman10Blur",
	//"Sansman11Blur",
	"Sansman12Blur",
	//"Sansman13Blur",
	"Sansman14Blur",
	"Sansman16Blur",
	//"Sansman17Blur",
	"Sansman18Blur",
	//"Sansman19Blur",
	"Sansman20Blur"
};

// finds a medium and a small font
void CASWHudObjective::SetDefaultHUDFonts()
{
	vgui::IScheme *pScheme = vgui::scheme()->GetIScheme( GetScheme() );
	if (!pScheme)
		return;

	float fScale = (ScreenHeight() / 768.0f) * asw_hud_scale.GetFloat();

	// see which is the biggest font that'll fit for the marine's name
	int labelw = 65.0f * fScale;
	int labelt = 21.0f * fScale;

	// make more use of the space at low resolution
	if (ScreenHeight() < 600)
	{
		labelw = 75.0f * fScale;
	}

	m_iLastHeight = ScreenHeight();
	
	int num_fonts = NELEMS(s_FontNames);
	m_hLargeFont = vgui::INVALID_FONT;
	m_hLargeGlowFont = vgui::INVALID_FONT;
	m_hDefaultFont = vgui::INVALID_FONT;
	m_hDefaultGlowFont = vgui::INVALID_FONT;
	m_hSmallFont = vgui::INVALID_FONT;
	m_hSmallGlowFont = vgui::INVALID_FONT;

	for ( int i = num_fonts - 1; i >= 0; i-- )
	{
		m_hLargeFont = pScheme->GetFont( s_FontNames[i], false );
		int tw, tt;
		vgui::surface()->GetTextSize( m_hLargeFont, L"Bastille", tw, tt );

		if ( tw < labelw && tt < labelt )
		{
			//Msg("standard hud font is %s\n", s_FontNames[i]);
			m_hLargeGlowFont = pScheme->GetFont( s_FontNames[i], false );

			int iDefaultFont = MAX( 0, i - 1 );
			m_hDefaultFont = pScheme->GetFont( s_FontNames[iDefaultFont], false );
			m_hDefaultGlowFont = pScheme->GetFont( s_BlurFontNames[iDefaultFont], false );

			int iSmallFont = MAX( 0, i - 2 );
			m_hSmallFont = pScheme->GetFont( s_FontNames[iSmallFont], false );
			m_hSmallGlowFont = pScheme->GetFont( s_BlurFontNames[iSmallFont], false );
			break;
		}
	}
}

// ====== Standard fonts =======

vgui::DHANDLE<CASWHudObjective> g_hObjectivesHUD;

vgui::HFont ASW_GetLargeFont(bool bGlow)
{
	if ( !g_hObjectivesHUD.Get() )
	{
		g_hObjectivesHUD = GET_HUDELEMENT( CASWHudObjective );
	}

	if ( !g_hObjectivesHUD.Get() )
	{
		return vgui::INVALID_FONT;
	}

	if ( g_hObjectivesHUD->m_iLastHeight != ScreenHeight() )
		g_hObjectivesHUD->SetDefaultHUDFonts();

	if ( bGlow )
		return g_hObjectivesHUD->m_hLargeGlowFont;

	return g_hObjectivesHUD->m_hLargeFont;
}

vgui::HFont ASW_GetDefaultFont( bool bGlow )
{
	if ( !g_hObjectivesHUD.Get() )
	{
		g_hObjectivesHUD = GET_HUDELEMENT( CASWHudObjective );
	}

	if ( !g_hObjectivesHUD.Get( ))
	{
		return vgui::INVALID_FONT;
	}

	if ( g_hObjectivesHUD->m_iLastHeight != ScreenHeight() )
		g_hObjectivesHUD->SetDefaultHUDFonts();

	if (bGlow)
		return g_hObjectivesHUD->m_hDefaultGlowFont;

	return g_hObjectivesHUD->m_hDefaultFont;
}

vgui::HFont ASW_GetSmallFont(bool bGlow)
{
	if ( !g_hObjectivesHUD.Get() )
	{
		g_hObjectivesHUD = GET_HUDELEMENT( CASWHudObjective );
	}

	if ( !g_hObjectivesHUD.Get() )
	{
		return vgui::INVALID_FONT;
	}

	if ( g_hObjectivesHUD->m_iLastHeight != ScreenHeight() )
		g_hObjectivesHUD->SetDefaultHUDFonts();

	if ( bGlow )
		return g_hObjectivesHUD->m_hSmallGlowFont;

	return g_hObjectivesHUD->m_hSmallFont;
}