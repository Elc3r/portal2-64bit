#include "cbase.h"
#include "hud.h"
#include "asw_hud_speech.h"
#include "iclientmode.h"
#include "view.h"
#include "vgui_controls/controls.h"
#include "vgui/ISurface.h"
#include "vgui/Cursor.h"
#include "IVRenderView.h"
#include "iinput.h"
#include "vgui_controls/AnimationController.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/ImagePanel.h"
#include "c_asw_player.h"
#include "c_asw_game_resource.h"
#include "c_asw_client_speech_menu.h"
#include "tier0/vprof.h"
#include "vgui/ILocalize.h"
#include "ImageButton.h"
#include "controller_focus.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar asw_draw_hud;
extern ConVar asw_hud_alpha;

using namespace vgui;

DECLARE_HUDELEMENT( CASWHudSpeech );

CASWHudSpeech::CASWHudSpeech( const char *pElementName ) :
  CASW_HudElement( pElementName ), BaseClass( NULL, "ASWHudSpeech" )
{
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);
	
	//SetHiddenBits( HIDEHUD_PLAYERDEAD );

	m_font = INVALID_FONT;

	m_pHeaderGlowLabel = new vgui::Label(this, "HeaderLabelGlow", "#asw_comms");	
	m_pHeaderLabel = new vgui::Label(this, "HeaderLabel", "#asw_comms");
	m_pHeaderGlowLabel->SetContentAlignment(vgui::Label::a_west);
	m_pHeaderLabel->SetContentAlignment(vgui::Label::a_west);
			
	for (int i=0;i<ASW_SPEECH_PER_PAGE;i++)
	{
		m_pSpeechLabel[i] = new ImageButton(this, "SpeechLabel", "");
		m_pSpeechLabel[i]->SetVisible(true);

		if ( GetControllerFocus() )
		{
			GetControllerFocus()->AddToFocusList( m_pSpeechLabel[i] );
			if (i==0)
			{
				GetControllerFocus()->SetFocusPanel( m_pSpeechLabel[i], false );
			}
		}
	}
}

CASWHudSpeech::~CASWHudSpeech()
{
	if (GetControllerFocus())
	{
		for (int i=0;i<ASW_SPEECH_PER_PAGE;i++)
		{
			GetControllerFocus()->RemoveFromFocusList(m_pSpeechLabel[i]);
		}
	}
}

void CASWHudSpeech::ApplySchemeSettings( IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );
	SetPaintBackgroundEnabled( false );
	m_font = scheme->GetFont("Default");

	m_pHeaderLabel->SetFont(m_font);
	m_pHeaderLabel->SetFgColor(Color(255,255,255,255));
	m_pHeaderGlowLabel->SetFont(scheme->GetFont("DefaultBlur"));	
	m_pHeaderGlowLabel->SetFgColor(Color(35,214,250,255));
	Color white(255,255,255,255);
	for (int i=0;i<ASW_SPEECH_PER_PAGE;i++)
	{
		//m_pSpeechLabel[i]->SetFgColor(Color(255,255,255,255));		
		m_pSpeechLabel[i]->SetColors(white, white, white, white, white);
		m_pSpeechLabel[i]->SetBorders("TitleButtonBorder", "TitleButtonBorder");
	}
}


void CASWHudSpeech::Paint( void )
{
	VPROF_BUDGET( "CASWHudSpeech::Paint", VPROF_BUDGETGROUP_ASW_CLIENT );
	// paint black backdrop
	if (m_nBlackBarTexture != -1)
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
		vgui::Vertex_t( Vector2D(left_side, top),	Vector2D(0,0) ), 
		vgui::Vertex_t( Vector2D(left_side + width, top),		Vector2D(1,0) ), 
		vgui::Vertex_t( Vector2D(left_side + width - height, top + height),		Vector2D(1,1) ), 
		vgui::Vertex_t( Vector2D(left_side, top + height),	Vector2D(0,1) )
		}; 
		vgui::surface()->DrawTexturedPolygon( 4, points );
	}

	BaseClass::Paint();
}

void CASWHudSpeech::PerformLayout()
{
	BaseClass::PerformLayout();
	LayoutSpeech();
}

void CASWHudSpeech::LayoutSpeech()
{	
	float fScale = ScreenHeight() / 768.0f;	
	int border = 20.0f * fScale;
	int label_x = border;
	int font_tall = vgui::surface()->GetFontTall(m_font);
	int header_y = 10 * fScale;
	int header_height = font_tall * 1.2f;
	int row_height = font_tall;
	int label_y = header_y + header_height + 4.0f * fScale;
	int label_width = 384.0f * fScale;

	m_pHeaderLabel->SetBounds(border, header_y, label_width, header_height);
	m_pHeaderGlowLabel->SetBounds(border, header_y, label_width, header_height);	

	for (int i=0;i<ASW_SPEECH_PER_PAGE;i++)
	{		
		m_pSpeechLabel[i]->SetBounds(label_x, label_y + i * row_height, label_width, row_height);				
	}
}

void CASWHudSpeech::OnThink()
{
	VPROF_BUDGET( "CASWHudSpeech::OnThink", VPROF_BUDGETGROUP_ASW_CLIENT );

	// hide/show this hud element when the speech menu is active
	bool bHidden = (!ClientSpeechMenu() || !ClientSpeechMenu()->IsActive());

	if (bHidden)
		SetAlpha(0);
	else
		SetAlpha(255);
}

void CASWHudSpeech::UpdateLabels()
{
	if (!ClientSpeechMenu())
		return;

	// update our 10 labels with the lines from client speech menu
	int index = -1;
	for (int i=0;i<ASW_SPEECH_PER_PAGE;i++)
	{
		index = ClientSpeechMenu()->m_iCurrentPage * ASW_SPEECH_PER_PAGE + i;
		const char *msg = "";
		if (index >= 0 && index < ClientSpeechMenu()->m_Descriptions[ (int) ClientSpeechMenu()->m_CurrentVoice ].Count())
			msg = ClientSpeechMenu()->m_Descriptions[ (int) ClientSpeechMenu()->m_CurrentVoice ][index];
		else
		{		
			m_pSpeechLabel[i]->SetText("");
			continue;		
		}

		//Msg(" msg is %s\n", msg);
		char buffer[8];
		Q_snprintf(buffer, sizeof(buffer), "%d", (i+1) % 10);

		wchar_t wnumber[8];
		g_pVGuiLocalize->ConvertANSIToUnicode(buffer, wnumber, sizeof( wnumber ));

		wchar_t *wmsg = g_pVGuiLocalize->Find(msg);
		if (!wmsg)
		{			
			m_pSpeechLabel[i]->SetText("");
			continue;
		}
		wchar_t wbuffer[96];
		g_pVGuiLocalize->ConstructString( wbuffer, sizeof(wbuffer),
			g_pVGuiLocalize->Find("#asw_speech_menu"), 2,
				wnumber, wmsg);
		m_pSpeechLabel[i]->SetText(wbuffer);
	}
}