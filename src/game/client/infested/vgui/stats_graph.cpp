#include "cbase.h"
#include "stats_graph.h"
#include <vgui/isurface.h>
#include <vgui_controls/ImagePanel.h>
#include "vgui_controls/AnimationController.h"
#include "soundenvelope.h"
#include "BriefingTooltip.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>


#define STATS_GRAPH_PULSE_SPACING 4
#define STATS_GRAPH_PULES_SPEED 1.0f


extern ConVar asw_debug_tooltips;

StatsGraph::StatsGraph( vgui::Panel *parent, const char *name ) :
	vgui::Panel( parent, name )
{
	m_flCrestValue = 0.0f;
	m_flTroughValue = 0.0f;
	m_flAverageValue = 0.0f;

	m_flTimelineValues = NULL;
	m_flMinTimelineValue = FLT_MAX;
	m_flMaxTimelineValue = -FLT_MAX;
	m_flTimelineRange = 1.0f;
	m_nNumTimelineValues = 0;

	m_fStartTime = -1.0f;
	m_fGrowTime = 1.0f;
	m_pLoopingSound = NULL;

	m_TextColor = Color(255,255,255,255);	// white
	m_BarColor = Color(66,142,192,255);	// lightblue
	m_BackgroundColor = Color(65,74,96,0);	// greyblue

	m_bHighlight = false;
}

StatsGraph::~StatsGraph( void )
{
	// Clear values
	if ( m_flTimelineValues )
	{
		delete[] m_flTimelineValues;
		m_flTimelineValues = NULL;
	}
}

void StatsGraph::SetLineColor( Color lineColor )
{
	m_BarColor = lineColor;
}

void StatsGraph::SetHighlight( bool bHighlight )
{
	m_bHighlight = bHighlight;
}

void StatsGraph::SetTitleName( char *pchTitleName )
{
}

bool StatsGraph::HasPresented( void )
{
	return ( m_fStartTime != -1.0f );
}

bool StatsGraph::IsPresenting( void )
{
	float flTimer = ( m_fGrowTime == 0 ? 1.0f : ( gpGlobals->curtime - m_fStartTime ) / m_fGrowTime );
	return ( flTimer > 0.0f && flTimer < 1.0f );
}

void StatsGraph::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	SetPaintBackgroundEnabled(true);
	SetPaintBackgroundType(0);
	SetBgColor(m_BackgroundColor);
}

void StatsGraph::PerformLayout()
{
	BaseClass::PerformLayout();
}

void StatsGraph::SetVisible( bool bVisible )
{
	BaseClass::SetVisible( bVisible );

	if ( m_pLoopingSound )
	{			
		CSoundEnvelopeController::GetController().SoundDestroy( m_pLoopingSound );
		m_pLoopingSound = NULL;
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Teletype3" );
	}
}

void StatsGraph::OnThink()
{
	BaseClass::OnThink();

	if ( m_fStartTime != -1 && gpGlobals->curtime >= m_fStartTime )
	{		
		if ( !m_pLoopingSound && gpGlobals->curtime < m_fStartTime + m_fGrowTime )
		{
			CLocalPlayerFilter filter;
			m_pLoopingSound = CSoundEnvelopeController::GetController().SoundCreate( filter, 0, "ASWInterface.AreaBracketsLoop" );
			CSoundEnvelopeController::GetController().Play( m_pLoopingSound, 1.0, 100 );
		}
		else if ( m_pLoopingSound && gpGlobals->curtime >= m_fStartTime + m_fGrowTime )
		{			
			CSoundEnvelopeController::GetController().SoundDestroy( m_pLoopingSound );
			m_pLoopingSound = NULL;
			CLocalPlayerFilter filter;
			C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Teletype3" );
		}
	}
}

const char *GetStatValueFormatString( TimelineCompression_t type )
{
	return ( type == TIMELINE_COMPRESSION_COUNT_PER_INTERVAL ? "%.1f/s" : "%.1f" );
}

void StatsGraph::SetValuesFromTimeline( const CTimeline &timeline )
{
	// Clear values
	if ( m_flTimelineValues )
	{
		delete[] m_flTimelineValues;
		m_flTimelineValues = NULL;
	}

	m_flMinTimelineValue = FLT_MAX;
	m_flMaxTimelineValue = -FLT_MAX;

	m_flTimelineRange = 1.0f;

	// Get the current count
	m_nNumTimelineValues = timeline.Count();

	if ( m_nNumTimelineValues <= 0 )
	{
		// No values
		return;
	}

	m_nTimelineCompressionType = timeline.GetCompressionType();

	// Allocate memory for the values
	m_flTimelineValues = new float[ m_nNumTimelineValues ];

	m_flCrestValue = timeline.GetValue( 0 );
	m_flTroughValue = timeline.GetValue( 0 );
	m_flAverageValue = 0.0f;

	// Copy them and figure out the range
	for ( int i = 0; i < m_nNumTimelineValues; ++i )
	{
		m_flTimelineValues[ i ] = timeline.GetValue( i );
		m_flAverageValue += m_flTimelineValues[ i ];

		if ( timeline.GetCompressionType() == TIMELINE_COMPRESSION_COUNT_PER_INTERVAL )
		{
			// Convert to per second value
			m_flTimelineValues[ i ] /= timeline.GetInterval();
		}

		if ( m_flTimelineValues[ i ] > m_flMaxTimelineValue )
		{
			m_flMaxTimelineValue = m_flTimelineValues[ i ];
			m_flCrestValue = m_flTimelineValues[ i ];
		}

		if ( m_flTimelineValues[ i ] < m_flMinTimelineValue )
		{
			m_flMinTimelineValue = m_flTimelineValues[ i ];
			m_flTroughValue = m_flTimelineValues[ i ];
		}
	}

	m_flAverageValue /= m_nNumTimelineValues;

	CalculateRange();
}

void StatsGraph::SetRangeMinOnly( float flMinValue )
{
	SetRange( &flMinValue, NULL );
}

void StatsGraph::SetRangeMaxOnly( float flMaxValue )
{
	SetRange( NULL, &flMaxValue );
}

void StatsGraph::SetRangeMinMax( float flMinValue, float flMaxValue )
{
	SetRange( &flMinValue, &flMaxValue );
}

void StatsGraph::Paint()
{
	BaseClass::Paint();

	if ( m_nNumTimelineValues <= 0 || m_fStartTime == -1 || gpGlobals->curtime < m_fStartTime )
	{
		return;
	}

	float flWide = static_cast<float>( GetWide() ) / m_nNumTimelineValues;
	float flTall = GetTall() - 1;
	float flPrevYNormalized = 1.0f - ( ( m_flTimelineValues[ 0 ] - m_flMinTimelineValue ) / m_flTimelineRange );

	// This timer is used figure the current position of where the line is taking shape when it first appears
	float flTimer = ( m_fGrowTime == 0 ? 1.0f : ( gpGlobals->curtime - m_fStartTime ) / m_fGrowTime );

	for ( int i = 1; i < m_nNumTimelineValues; ++i )
	{
		float flXPos = flWide * i;
		float flYNormalized = ( m_flTimelineValues[ i ] - m_flMinTimelineValue ) / m_flTimelineRange;

		float flTimePos = static_cast<float>( i ) / m_nNumTimelineValues;

		if ( flTimePos > flTimer + 0.2f )
		{
			// This part of the line hasn't fully formed yet
			flYNormalized = 0.0f;
		}
		else if ( flTimePos > flTimer )
		{
			// Figure out the actual normalize Y position
			flYNormalized *= ( 1.0f - ( flTimePos - flTimer ) * 5.0f );
		}

		// Invert it
		flYNormalized = 1.0f - flYNormalized;

		// Draw the line
		vgui::surface()->DrawSetColor( m_BarColor );
		vgui::surface()->DrawLine( flXPos, flTall * flPrevYNormalized, flXPos + flWide, flTall * flYNormalized );

		// Figure out if we should draw text
		if ( m_bHighlight )
		{
			// It's being highlighted so draw animating dots and usful values
			float flAnimInterp = gpGlobals->curtime * 0.8f;
			flAnimInterp -= static_cast<int>( flAnimInterp );
			flAnimInterp *= 3;

			flAnimInterp -= ( i % 3 );

			int iRectX = flXPos + flWide * flAnimInterp;
			int iRectY = flTall * flPrevYNormalized * ( 1.0f - flAnimInterp ) + flTall * flYNormalized * flAnimInterp;

			if ( flTimePos <= flTimer + 0.2f )
			{
				// Timer has reached this point so draw the animating dots
				if ( flAnimInterp >= 0 && flAnimInterp <= 1.0f )
				{
					Color dotColor;
					dotColor[0] = MAX( ((int)m_BarColor[0]) - 32, 0 );
					dotColor[1] = MAX( ((int)m_BarColor[1]) - 32, 0 );
					dotColor[2] = MAX( ((int)m_BarColor[2]) - 32, 0 );
					dotColor[3] = m_BarColor[3];
					
					vgui::surface()->DrawSetColor( dotColor );
					vgui::surface()->DrawFilledRect( iRectX - 1, iRectY - 1, iRectX + 2, iRectY + 2 );
				}
			}
		}

		flPrevYNormalized = flYNormalized;
	}
}

void StatsGraph::CalculateRange( void )
{
	m_flTimelineRange = m_flMaxTimelineValue - m_flMinTimelineValue;

	if ( m_flTimelineRange <= 0.0f )
	{
		// Fix invalid ranges
		m_flTimelineRange = 1.0f;
	}
}

void StatsGraph::SetRange( float *pflMinValue, float *pflMaxValue )
{
	float flNewMin = ( pflMinValue ? *pflMinValue : m_flMinTimelineValue );
	float flNewMax = ( pflMaxValue ? *pflMaxValue : m_flMaxTimelineValue );

	if ( flNewMin > flNewMax )
	{
		DevWarning( "StatsGraph range has Min > Max!\n" );
	}

	m_flMinTimelineValue = flNewMin;
	m_flMaxTimelineValue = flNewMax;

	CalculateRange();
}