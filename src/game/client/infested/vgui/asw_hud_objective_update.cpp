#include "cbase.h"
#include "asw_input.h"
#include "hud.h"
#include "asw_hud_objective_update.h"
#include "asw_hud_objective.h"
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
#include "c_asw_marine.h"
#include "asw_persistent_marines.h"
#include "asw_gamerules.h"
#include "game_timescale_shared.h"
#include "tier0/vprof.h"
#include <vgui/IVgui.h>
#include "usermessages.h"
#include <vgui/ILocalize.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar asw_draw_hud;
extern ConVar asw_hud_alpha;

using namespace vgui;

#define LETTER_INTERVAL 0.05f

DECLARE_HUDELEMENT( CASWHudObjectiveUpdate );



void HudScaleChanged( IConVar *var, char const *pOldString, float flOldValue );


extern ConVar asw_hud_scale;

CASWHudObjectiveUpdate::CASWHudObjectiveUpdate( const char *pElementName ) :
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
	m_iPlayMissionCompleteSequence = MISSION_COMPLETE_SEQUENCE_NONE;
	m_hObjectiveComplete = NULL;

	m_wszCompleteLabelBuffer[ 0 ] = L'\0';
	
	wchar_t *text = L" ";
	
	m_pCompleteLabel = new vgui::Label( this, "ASWHudObjectiveComplete", text );
	m_pCompleteLabel->SetContentAlignment( Label::a_west );
	m_pCompleteLabel->SetMouseInputEnabled( false );	

	m_pCompleteLabelBD = new vgui::Label( this, "ASWHudObjectiveCompleteBD", text );
	m_pCompleteLabelBD->SetContentAlignment( Label::a_west );
	m_pCompleteLabelBD->SetMouseInputEnabled( false );

	m_pObjectiveLabel = new vgui::Label( this, "ASWHudObjectiveName", text );
	m_pObjectiveLabel->SetContentAlignment( Label::a_center );
	m_pObjectiveLabel->SetMouseInputEnabled( false );	

	m_pObjectiveLabelBD = new vgui::Label( this, "ASWHudObjectiveNameBD", text );
	m_pObjectiveLabelBD->SetContentAlignment( Label::a_center );
	m_pObjectiveLabelBD->SetMouseInputEnabled( false );

	m_pRewardLabel = new vgui::Label( this, "ASWHudRewardLabel", text );
	m_pRewardLabel->SetContentAlignment( Label::a_center );
	m_pRewardLabel->SetMouseInputEnabled( false );	

	m_pRewardLabelBD = new vgui::Label( this, "ASWHudRewardLabelBD", text );
	m_pRewardLabelBD->SetContentAlignment( Label::a_center );
	m_pRewardLabelBD->SetMouseInputEnabled( false );

	m_pCompletorLabel = new vgui::Label( this, "ASWHudObjectiveCompletor", text );
	m_pCompletorLabel->SetContentAlignment( Label::a_center );
	m_pCompletorLabel->SetMouseInputEnabled( false );	

	m_pCompletorLabelBD = new vgui::Label( this, "ASWHudObjectiveCompletorBD", text );
	m_pCompletorLabelBD->SetContentAlignment( Label::a_center );
	m_pCompletorLabelBD->SetMouseInputEnabled( false );

	vgui::ivgui()->AddTickSignal( GetVPanel() );
}

void CASWHudObjectiveUpdate::Init()
{
	CASW_HudElement::Init();
}


void CASWHudObjectiveUpdate::ApplySchemeSettings( IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );

	// Making the backgroung always invisible for now
	SetPaintBackgroundEnabled( true );
	SetPaintBackgroundType( 2 );
	SetBgColor( Color( 65, 74, 96, 64 ) );
	
	SetDefaultHUDFonts();
	m_font = ASW_GetDefaultFont();
	m_hExtraLargeFont = scheme->GetFont( "DefaultExtraLarge" );

	m_pCompleteLabel->SetPaintBackgroundEnabled( false );
	m_pCompleteLabel->SetFgColor( Color(255,255,255,255) );
	m_pCompleteLabel->SetFont( m_hLargeFont );
	
	m_pCompleteLabelBD->SetPaintBackgroundEnabled( false );
	m_pCompleteLabelBD->SetFgColor( Color(0,0,0,255) );
	m_pCompleteLabelBD->SetZPos( -1 );
	m_pCompleteLabelBD->SetFont( m_hLargeFont );

	m_pObjectiveLabel->SetPaintBackgroundEnabled( false );
	m_pObjectiveLabel->SetFgColor( Color(255,192,0,255) );
	m_pObjectiveLabel->SetFont( m_hExtraLargeFont );

	m_pObjectiveLabelBD->SetPaintBackgroundEnabled( false );
	m_pObjectiveLabelBD->SetFgColor( Color(0,0,0,255) );
	m_pObjectiveLabelBD->SetZPos( -1 );
	m_pObjectiveLabelBD->SetFont( m_hExtraLargeFont );

	m_pRewardLabel->SetPaintBackgroundEnabled( false );
	m_pRewardLabel->SetFgColor( Color(255,255,255,255) );
	m_pRewardLabel->SetFont( m_hLargeFont );

	m_pRewardLabelBD->SetPaintBackgroundEnabled( false );
	m_pRewardLabelBD->SetFgColor( Color(0,0,0,255) );
	m_pRewardLabelBD->SetZPos( -1 );
	m_pRewardLabelBD->SetFont( m_hLargeFont );

	m_pCompletorLabel->SetPaintBackgroundEnabled( false );
	m_pCompletorLabel->SetFgColor( Color(255,255,255,255) );
	m_pCompletorLabel->SetFont( m_hLargeFont );

	m_pCompletorLabelBD->SetPaintBackgroundEnabled( false );
	m_pCompletorLabelBD->SetFgColor( Color(0,0,0,255) );
	m_pCompletorLabelBD->SetZPos( -1 );
	m_pCompletorLabelBD->SetFont( m_hLargeFont );

	SetAlpha( 0 );
}


void CASWHudObjectiveUpdate::Paint( void )
{
	VPROF_BUDGET( "CASWHudObjectiveUpdate::Paint", VPROF_BUDGETGROUP_ASW_CLIENT );

	// update the mission complete sequence if necessary
	if ( m_iNumLetters != m_iLastNumLetters )
	{		
		m_iLastNumLetters = m_iNumLetters;
		if ( m_iNumLetters > 0 )
		{
			const wchar_t *pwchLocalizedString = NULL;

			switch ( m_iPlayMissionCompleteSequence )
			{
			case MISSION_COMPLETE_SEQUENCE_UPDATE:
				pwchLocalizedString = g_pVGuiLocalize->Find( "#asw_objectives_updated" );
				if ( pwchLocalizedString )
				{
					Q_wcsncpy( m_wszCompleteLabelBuffer, pwchLocalizedString, sizeof( m_wszCompleteLabelBuffer ) );
				}
				else
				{
					g_pVGuiLocalize->ConvertANSIToUnicode( "#asw_objectives_updated", m_wszCompleteLabelBuffer, sizeof( m_wszCompleteLabelBuffer ) );
				}
				break;

			case MISSION_COMPLETE_SEQUENCE_NEW:
				pwchLocalizedString = g_pVGuiLocalize->Find( "#asw_new_objective" );
				if ( pwchLocalizedString )
				{
					Q_wcsncpy( m_wszCompleteLabelBuffer, pwchLocalizedString, sizeof( m_wszCompleteLabelBuffer ) );
				}
				else
				{
					g_pVGuiLocalize->ConvertANSIToUnicode( "#asw_new_objective", m_wszCompleteLabelBuffer, sizeof( m_wszCompleteLabelBuffer ) );
				}
				break;

			case MISSION_COMPLETE_SEQUENCE_COMPLETED:
				pwchLocalizedString = g_pVGuiLocalize->Find( "#asw_objective_complete" );
				if ( pwchLocalizedString )
				{
					Q_wcsncpy( m_wszCompleteLabelBuffer, pwchLocalizedString, sizeof( m_wszCompleteLabelBuffer ) );
				}
				else
				{
					g_pVGuiLocalize->ConvertANSIToUnicode( "#asw_objective_complete", m_wszCompleteLabelBuffer, sizeof( m_wszCompleteLabelBuffer ) );
				}
				break;
			}

			int iLen = Q_wcslen( m_wszCompleteLabelBuffer );

			int k = MIN( m_iNumLetters, iLen );

			if ( m_iNumLetters <= iLen )
			{
				m_wszCompleteLabelBuffer[ k ] = L'_';
				m_wszCompleteLabelBuffer[ k + 1 ] = L'\0';
			}

			m_pCompleteLabel->SetText( m_wszCompleteLabelBuffer );
			m_pCompleteLabelBD->SetText( m_wszCompleteLabelBuffer );

			// grab the position of the last objective
			int nWide, nTall;
			surface()->GetTextSize( m_pCompleteLabel->GetFont(), m_wszCompleteLabelBuffer, nWide, nTall );

			float fScale = (ScreenHeight() / 768.0f) * asw_hud_scale.GetFloat();

			int nPosX = ( GetWide() / 2 ) - ( nWide / 2 );
			int nPosY = fScale * 15.0f;
			m_pCompleteLabel->SetPos( nPosX, nPosY );
			m_pCompleteLabelBD->SetPos( nPosX + 1, nPosY + 1 );
			m_pCompleteLabel->SetWide( nWide );
			m_pCompleteLabelBD->SetWide( nWide );

			const wchar *pszObjectiveName = g_pVGuiLocalize->Find( "#asw_no_objective_name" );
			if ( !pszObjectiveName )
			{
				pszObjectiveName = L"#asw_no_objective_name";
			}

			C_ASW_Objective *pObjective = m_hObjectiveComplete.Get();
			if ( !pObjective )
			{
				return;
			}

			pszObjectiveName = pObjective->GetObjectiveTitle();

			m_pObjectiveLabel->SetText( pszObjectiveName );
			m_pObjectiveLabelBD->SetText( pszObjectiveName );

			int nObjectivePosY = nPosY + nTall + fScale * 5;
			m_pObjectiveLabel->SetPos( 0, nPosY + nTall + fScale * 5 );
			m_pObjectiveLabelBD->SetPos( 1, nObjectivePosY + 1 );

			if ( m_iPlayMissionCompleteSequence == MISSION_COMPLETE_SEQUENCE_COMPLETED )
			{
				char szRewardText[ 256 ];
				Q_snprintf( szRewardText, sizeof(szRewardText), "Reward: %.0f XP", pObjective->GetXPRewardForObjective() ); // FIXME: Localize this!

				m_pRewardLabel->SetText( szRewardText );
				m_pRewardLabelBD->SetText( szRewardText );

				int nRewardPosY = nPosY + nTall + m_pObjectiveLabel->GetTall() + fScale;
				m_pRewardLabel->SetPos( 0, nRewardPosY );
				m_pRewardLabelBD->SetPos( 1, nRewardPosY + 1 );
			}

			C_ASW_Marine *pMarine = dynamic_cast<C_ASW_Marine*>( m_hObjectiveComplete->m_hCompletor.Get() );

			if ( pMarine )
			{
				char szBuff[ 256 ];
				Q_snprintf( szBuff, sizeof(szBuff), "(Completed by %s)", pMarine->GetPlayerName() );

				m_pCompletorLabel->SetText( szBuff );	// TODO: Localize
				m_pCompletorLabelBD->SetText( szBuff );
			}
			else
			{
				m_pCompletorLabel->SetText( "" );
				m_pCompletorLabelBD->SetText( "" );
			}

			int nCompletorPosY = nPosY - m_pCompletorLabel->GetTall() / 2;
			m_pCompletorLabel->SetPos( 0, nCompletorPosY );
			m_pCompletorLabelBD->SetPos( 1, nCompletorPosY + 1 );
		}
	}

	BaseClass::Paint();
}

void CASWHudObjectiveUpdate::PerformLayout()
{
	BaseClass::PerformLayout();

	float fScale = (ScreenHeight() / 768.0f) * asw_hud_scale.GetFloat();

	SetSize( 550 * fScale, 100 * fScale );

	int nX, nY;
	nX = ( ScreenWidth() / 2 ) - ( GetWide() / 2 );
	nY = ScreenHeight() / 4;

	SetPos( nX, nY );

	int nTall = fScale * 30;
	m_pObjectiveLabel->SetSize( GetWide(), nTall );
	m_pObjectiveLabelBD->SetSize( GetWide(), nTall );
	m_pRewardLabel->SetSize( GetWide(), nTall );
	m_pRewardLabelBD->SetSize( GetWide(), nTall );
	m_pCompletorLabel->SetSize( GetWide(), nTall );
	m_pCompletorLabelBD->SetSize( GetWide(), nTall );
}

void CASWHudObjectiveUpdate::OnThink()
{
	if ( !ASWGameRules() || ASWGameRules()->GetGameState() != ASW_GS_INGAME )
		return;

	if ( m_iPlayMissionCompleteSequence == MISSION_COMPLETE_SEQUENCE_NONE )
	{
		ObjectiveUpdateMessage_t *pObjectiveUpdateMessage = NULL;
		int nObjectiveUsed = 0;

		for ( int nObjective = 0; nObjective < m_PendingMessages.Count(); ++nObjective )
		{
			ObjectiveUpdateMessage_t *pObjectiveUpdateMessageTemp = &(m_PendingMessages[ nObjective ]);
			if ( pObjectiveUpdateMessageTemp->fShowTime < gpGlobals->curtime )
			{
				pObjectiveUpdateMessage = pObjectiveUpdateMessageTemp;
				nObjectiveUsed = nObjective;
				break;
			}
		}

		if ( pObjectiveUpdateMessage )
		{
			if ( pObjectiveUpdateMessage->hObjective.Get() )
			{
				// We're only going to show this message if the objective is still around
				m_hObjectiveComplete = pObjectiveUpdateMessage->hObjective;
				ShowObjectivesMessage( pObjectiveUpdateMessage->nType );
			}

			// Pop it!
			m_PendingMessages.Remove( nObjectiveUsed );
		}
	}
}

void CASWHudObjectiveUpdate::OnTick()
{
	VPROF_BUDGET( "CASWHudObjectiveUpdate::OnTick", VPROF_BUDGETGROUP_ASW_CLIENT );

	C_ASW_Game_Resource *pGameResource = ASWGameResource();
	if ( !pGameResource )
		return;

	if ( m_iPlayMissionCompleteSequence != MISSION_COMPLETE_SEQUENCE_NONE )
	{
		//Msg("m_bPlayMissionCompleteSequence is true, num letters is %d\n", m_iNumLetters);
		if ( m_iNumLetters == 0 )
		{
			// initialize the played complete sequence
			m_fNextLetterTime = gpGlobals->realtime + LETTER_INTERVAL;
			m_iNumLetters = 1;
		}

		// increase the number of visible letters over time
		if ( gpGlobals->realtime >= m_fNextLetterTime )
		{
			m_fNextLetterTime = gpGlobals->realtime + LETTER_INTERVAL;
			m_iNumLetters++;
		}

		if ( m_iNumLetters == 70 )  // 19 for objective complete! + 50 for delay
		{
			// fade out
			int nHudObjectiveX, nHudObjectiveY;
			CASWHudObjective *pHudObjective = GET_HUDELEMENT( CASWHudObjective );
			pHudObjective->GetPos( nHudObjectiveX, nHudObjectiveY );

			if ( m_iPlayMissionCompleteSequence == MISSION_COMPLETE_SEQUENCE_NEW )
			{
				// Make it fly toward the minimap and objective display
				GetAnimationController()->RunAnimationCommand( this, "xpos", nHudObjectiveX, 0.0f, 0.6f, AnimationController::INTERPOLATOR_DEACCEL );
				GetAnimationController()->RunAnimationCommand( this, "ypos", nHudObjectiveY + pHudObjective->GetTall() / 2, 0.0f, 0.6f, AnimationController::INTERPOLATOR_DEACCEL );
			}

			GetAnimationController()->RunAnimationCommand( this, "Alpha", 0, 0.5f, 0.5f, AnimationController::INTERPOLATOR_LINEAR );
			GetAnimationController()->RunAnimationCommand( m_pCompleteLabel, "Alpha", 0, 0.0f, 0.5f, AnimationController::INTERPOLATOR_LINEAR );
			GetAnimationController()->RunAnimationCommand( m_pCompleteLabelBD, "Alpha", 0, 0.0f, 0.5f, AnimationController::INTERPOLATOR_LINEAR );
			GetAnimationController()->RunAnimationCommand( m_pObjectiveLabel, "Alpha", 0, 0.0f, 0.5f, AnimationController::INTERPOLATOR_LINEAR );
			GetAnimationController()->RunAnimationCommand( m_pObjectiveLabelBD, "Alpha", 0, 0.0f, 0.5f, AnimationController::INTERPOLATOR_LINEAR );
			GetAnimationController()->RunAnimationCommand( m_pRewardLabel, "Alpha", 0, 0.0f, 0.5f, AnimationController::INTERPOLATOR_LINEAR );
			GetAnimationController()->RunAnimationCommand( m_pRewardLabelBD, "Alpha", 0, 0.0f, 0.5f, AnimationController::INTERPOLATOR_LINEAR );
			GetAnimationController()->RunAnimationCommand( m_pCompletorLabel, "Alpha", 0, 0.0f, 0.5f, AnimationController::INTERPOLATOR_LINEAR );
			GetAnimationController()->RunAnimationCommand( m_pCompletorLabelBD, "Alpha", 0, 0.0f, 0.5f, AnimationController::INTERPOLATOR_LINEAR );
		}

		if ( m_iNumLetters >= 90 )
		{
			// finished the play complete sequence, we can fade out
			m_iPlayMissionCompleteSequence = MISSION_COMPLETE_SEQUENCE_NONE;

			//GetAnimationController()->CancelAllAnimations();

			int nX, nY;
			nX = ( ScreenWidth() / 2 ) - ( GetWide() / 2 );
			nY = ScreenHeight() / 4;

			SetPos( nX, nY );
		}
	}
}

void CASWHudObjectiveUpdate::ShowObjectivesMessage( int nMessage )
{
	if ( nMessage == MISSION_COMPLETE_SEQUENCE_NONE )
	{
		return;
	}

	int iScreenWide, iScreenTall;
	GetHudSize( iScreenWide, iScreenTall );

	int nCompleteXPos, nCompleteYPos;
	m_pCompleteLabel->GetPos( nCompleteXPos, nCompleteYPos );

	GetAnimationController()->RunAnimationCommand( this, "Alpha", 255, 0.0f, 0.2f, AnimationController::INTERPOLATOR_LINEAR );
	GetAnimationController()->RunAnimationCommand( m_pCompleteLabel, "Alpha", 255, 0.2f, 0.2f, AnimationController::INTERPOLATOR_LINEAR );
	GetAnimationController()->RunAnimationCommand( m_pCompleteLabelBD, "Alpha", 255, 0.2f, 0.2f, AnimationController::INTERPOLATOR_LINEAR );
	GetAnimationController()->RunAnimationCommand( m_pObjectiveLabel, "Alpha", 255, 0.2f, 0.2f, AnimationController::INTERPOLATOR_LINEAR );
	GetAnimationController()->RunAnimationCommand( m_pObjectiveLabelBD, "Alpha", 255, 0.2f, 0.2f, AnimationController::INTERPOLATOR_LINEAR );

	if ( nMessage == MISSION_COMPLETE_SEQUENCE_COMPLETED )
	{
		GetAnimationController()->RunAnimationCommand( m_pRewardLabel, "Alpha", 255, 1.75f, 0.2f, AnimationController::INTERPOLATOR_LINEAR );
		GetAnimationController()->RunAnimationCommand( m_pRewardLabelBD, "Alpha", 255, 1.75f, 0.2f, AnimationController::INTERPOLATOR_LINEAR );
		GetAnimationController()->RunAnimationCommand( m_pCompletorLabel, "Alpha", 255, 0.5f, 0.2f, AnimationController::INTERPOLATOR_LINEAR );
		GetAnimationController()->RunAnimationCommand( m_pCompletorLabelBD, "Alpha", 255, 0.5f, 0.2f, AnimationController::INTERPOLATOR_LINEAR );
	}

	m_iPlayMissionCompleteSequence = nMessage;
	m_iNumLetters = 0;
}

void CASWHudObjectiveUpdate::CreateObjectiveMessage( int nType, C_ASW_Objective *pObjective )
{
	for ( int nMessage = 0; nMessage < m_PendingMessages.Count(); ++nMessage )
	{
		ObjectiveUpdateMessage_t *pMessage = &(m_PendingMessages[ nMessage ]);

		if ( pMessage->hObjective.Get() == pObjective )
		{
			if ( pMessage->nType == nType || 
				 ( pMessage->nType == MISSION_COMPLETE_SEQUENCE_COMPLETED && ( nType == MISSION_COMPLETE_SEQUENCE_NEW || nType == MISSION_COMPLETE_SEQUENCE_UPDATE ) ) )
			{
				// We don't want duplicates
				return;
			}

			if ( ( pMessage->nType == MISSION_COMPLETE_SEQUENCE_NEW || pMessage->nType == MISSION_COMPLETE_SEQUENCE_UPDATE ) && nType == MISSION_COMPLETE_SEQUENCE_COMPLETED )
			{
				// We must have completed an objective that hadn't been displayed yet... remove the old message
				m_PendingMessages.Remove( nMessage );
				break;
			}
		}
	}

	int nNewMessage = m_PendingMessages.AddToTail();

	ObjectiveUpdateMessage_t *pMessage = &(m_PendingMessages[ nNewMessage ]);
	pMessage->hObjective = pObjective;
	pMessage->nType = nType;
	pMessage->fShowTime = gpGlobals->curtime + ( nType == MISSION_COMPLETE_SEQUENCE_COMPLETED ? 0.4f : 0.8f );
}

void CASWHudObjectiveUpdate::LevelShutdown()
{
	m_iNumLetters = 0;
	m_fNextLetterTime = 0;
	m_iPlayMissionCompleteSequence = MISSION_COMPLETE_SEQUENCE_NONE;
}

static const char* s_FontNamesUpdate[]={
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

static const char* s_BlurFontNamesUpdate[]={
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
void CASWHudObjectiveUpdate::SetDefaultHUDFonts()
{
	vgui::IScheme *pScheme = vgui::scheme()->GetIScheme( GetScheme() );
	if (!pScheme)
		return;

	float fScale = ( ScreenHeight() / 768.0f ) * asw_hud_scale.GetFloat();

	// see which is the biggest font that'll fit for the marine's name
	int labelw = 65.0f * fScale;
	int labelt = 21.0f * fScale;

	// make more use of the space at low resolution
	if (ScreenHeight() < 600)
	{
		labelw = 75.0f * fScale;
	}

	m_iLastHeight = ScreenHeight();
	
	int num_fonts = NELEMS(s_FontNamesUpdate);
	m_hLargeFont = vgui::INVALID_FONT;
	m_hLargeGlowFont = vgui::INVALID_FONT;
	m_hDefaultFont = vgui::INVALID_FONT;
	m_hDefaultGlowFont = vgui::INVALID_FONT;
	m_hSmallFont = vgui::INVALID_FONT;
	m_hSmallGlowFont = vgui::INVALID_FONT;

	for ( int i = num_fonts - 1; i >= 0; i-- )
	{
		m_hLargeFont = pScheme->GetFont( s_FontNamesUpdate[i], false );
		int tw, tt;
		vgui::surface()->GetTextSize( m_hLargeFont, L"Bastille", tw, tt );

		if ( tw < labelw && tt < labelt )
		{
			//Msg("standard hud font is %s\n", s_FontNames[i]);
			m_hLargeGlowFont = pScheme->GetFont( s_FontNamesUpdate[i], false );

			int iDefaultFont = MAX( 0, i - 1 );
			m_hDefaultFont = pScheme->GetFont( s_FontNamesUpdate[iDefaultFont], false );
			m_hDefaultGlowFont = pScheme->GetFont( s_BlurFontNamesUpdate[iDefaultFont], false );

			int iSmallFont = MAX( 0, i - 2 );
			m_hSmallFont = pScheme->GetFont( s_FontNamesUpdate[iSmallFont], false );
			m_hSmallGlowFont = pScheme->GetFont( s_BlurFontNamesUpdate[iSmallFont], false );
			break;
		}
	}
}

// ====== Standard fonts =======
vgui::HFont ASW_GetLargeFont( bool bGlow );
vgui::HFont ASW_GetDefaultFont( bool bGlow );
vgui::HFont ASW_GetSmallFont( bool bGlow );
