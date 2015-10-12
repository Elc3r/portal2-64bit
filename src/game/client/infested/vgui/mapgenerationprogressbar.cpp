#include "cbase.h"
#include <vgui_controls/ImagePanel.h>
#include "vgui_controls/AnimationController.h"
#include <vgui_controls/ProgressBar.h>
#include <vgui_controls/Label.h>
#include "c_asw_player.h"
#include "soundenvelope.h"
#include "MapGenerationProgressBar.h"
#include "c_asw_game_resource.h"
#include "c_playerresource.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_client_build_maps;

MapGenerationProgressBar::MapGenerationProgressBar(vgui::Panel *parent, const char *name) :
	vgui::Panel(parent, name)
{
	m_pStatusLabel = new vgui::Label(this, "StatusLabel", "Initializing...");
	m_pStatusLabel->SetContentAlignment(vgui::Label::a_northwest);

	m_pProgressBar[0] = new vgui::ProgressBar(this, "ProgressBar");
	m_pProgressBar[0]->SetProgress(0.0f);	
	m_pProgressLabel[0] = new vgui::Label( this, "ProgressLabel", "Host" );
	for ( int i=1;i<ASW_MAX_READY_PLAYERS;i++ )
	{
		m_pProgressBar[i] = new vgui::ProgressBar(this, "ProgressBar");
		m_pProgressLabel[i] = new vgui::Label(this, "ProgressLabel", "Player" );
	}
}

void MapGenerationProgressBar::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	m_pStatusLabel->SetFgColor(pScheme->GetColor("LightBlue", Color(128,128,128,255)));
	m_pStatusLabel->SetContentAlignment(vgui::Label::a_northwest);
	m_pStatusLabel->SetBgColor(pScheme->GetColor("GreyBlue", Color(128,128,128,255)));
	m_pStatusLabel->SetPaintBackgroundEnabled(true);
	m_pStatusLabel->SetPaintBackgroundType(2);
}

void MapGenerationProgressBar::PerformLayout()
{
	BaseClass::PerformLayout();

	int width = ScreenWidth();
	int height = ScreenHeight();

	int border = height * 0.0125;
	int font_tall = height * 0.04f;
	int progress_window_top = height * 0.4f;
	m_pStatusLabel->SetTextInset( border, border );	
	float cursor_y = font_tall;
	int progress_bar_height = height * 0.1f - ( (border * 2) + font_tall );
	for (int i=0;i<ASW_MAX_READY_PLAYERS;i++)
	{
		if ( !m_pProgressBar[i] )
			continue;

		m_pProgressBar[i]->SetBounds( border, cursor_y, width * 0.30f - (border * 2), progress_bar_height );

		if ( m_pProgressLabel[i] )
		{
			m_pProgressLabel[i]->SetContentAlignment(vgui::Label::a_east);
			m_pProgressLabel[i]->SetBounds( border, cursor_y, width * 0.45f - (border * 2), progress_bar_height );
		}

		cursor_y += progress_bar_height + border;
	}
	int w = width * 0.45f;
	int t = font_tall + progress_bar_height + border;
	if ( asw_client_build_maps.GetBool() )
	{
		t = cursor_y - progress_window_top;
	}

	SetSize( w, t );
	m_pStatusLabel->SetBounds( 0, 0, w, t );
}

void MapGenerationProgressBar::OnThink()
{
	BaseClass::OnThink();

	UpdateMapGenerationStatus();
}

void MapGenerationProgressBar::UpdateMapGenerationStatus()
{
	if ( !ASWGameResource() )
		return;

	if ( Q_strlen( ASWGameResource()->m_szMapGenerationStatus ) <= 0 )
	{
		for ( int i=0;i<ASW_MAX_READY_PLAYERS;i++ )
		{
			if ( m_pProgressBar[i] )
			{
				m_pProgressBar[i]->SetVisible( false );
			}
			if ( m_pProgressLabel[i] )
			{
				m_pProgressLabel[i]->SetVisible( false );
			}
		}
		m_pStatusLabel->SetVisible( false );
	}
	else
	{		
		m_pStatusLabel->SetVisible( true );
		m_pStatusLabel->SetText( Q_strlen( ASWGameResource()->m_szMapGenerationStatus ) > 0 ? ASWGameResource()->m_szMapGenerationStatus : "Generating map..." );

		m_pProgressBar[0]->SetVisible( true );
		m_pProgressBar[0]->SetProgress( ASWGameResource()->m_fMapGenerationProgress );
		m_pProgressLabel[0]->SetVisible( true );

		if ( asw_client_build_maps.GetBool() )
		{
			for ( int i = 1; i<= gpGlobals->maxClients; i++)
			{
				C_ASW_Player *pPlayer = dynamic_cast<C_ASW_Player*>( UTIL_PlayerByIndex( i ) );
				bool bListenServerPlayer = false; //!engine->IsDedicatedServer() && ( i==1 ); // TODO
				if ( pPlayer && g_PR && g_PR->IsConnected(i) && !bListenServerPlayer )
				{
					if ( m_pProgressBar[i] )
					{
						m_pProgressBar[i]->SetVisible( true );
						m_pProgressBar[i]->SetProgress( pPlayer->m_fMapGenerationProgress );
					}

					if ( m_pProgressLabel[i] )
					{
						m_pProgressLabel[i]->SetVisible( true );
						m_pProgressLabel[i]->SetText( g_PR->GetPlayerName( i ) );
					}
				}
				else
				{
					if ( m_pProgressBar[i] )
					{
						m_pProgressBar[i]->SetVisible( false );
					}
					if ( m_pProgressLabel[i] )
					{
						m_pProgressLabel[i]->SetVisible( false );
					}
				}
			}
		}
		else
		{
			for ( int i = 1; i < ASW_MAX_READY_PLAYERS; i++)
			{
				if ( m_pProgressBar[i] )
				{
					m_pProgressBar[i]->SetVisible( false );
				}
				if ( m_pProgressLabel[i] )
				{
					m_pProgressLabel[i]->SetVisible( false );
				}
			}
		}
	}	
}