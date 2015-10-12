#ifndef _STATS_GRAPH_H
#define _STATS_GRAPH_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>


namespace vgui
{
	class Label;
};


// this class shows a number over a bar
//   both number and bar tick up from zero at the specified rate

class StatsGraph : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( StatsGraph, vgui::Panel );
public:
	StatsGraph( vgui::Panel *parent, const char *name );
	virtual ~StatsGraph( void );
	
	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void SetVisible( bool bVisible );
	void SetValuesFromTimeline( const CTimeline &timeline );
	void SetRangeMinOnly( float flMinValue );
	void SetRangeMaxOnly( float flMaxValue );
	void SetRangeMinMax( float flMinValue, float flMaxValue );
	void SetStartCountingTime( float fStartTime, float fGrowTime ) { m_fStartTime = fStartTime; m_fGrowTime = fGrowTime; }
	void SetLineColor( Color lineColor );
	void SetHighlight( bool bHighlight );
	void SetTitleName( char *pchTitleName );

	bool HasPresented( void );
	bool IsPresenting( void );

	float GetRangeMin( void ) { return m_flMinTimelineValue; }
	float GetRangeMax( void ) { return m_flMaxTimelineValue; }

	TimelineCompression_t GetTimelineCompressionType( void ) { return m_nTimelineCompressionType; }
	float GetLastValue( void ) { return ( m_nNumTimelineValues == 0 ? 0.0f : m_flTimelineValues[ m_nNumTimelineValues - 1 ] ); }
	float GetCrestValue( void ) { return m_flCrestValue; }
	float GetTroughValue( void ) { return m_flTroughValue; }
	float GetAverageValue( void ) { return m_flAverageValue; }

	virtual void Paint();

private:
	void CalculateRange( void );
	void SetRange( float *pflMinValue = NULL, float *pflMaxValue = NULL );

	TimelineCompression_t m_nTimelineCompressionType;

	float m_flCrestValue;
	float m_flTroughValue;
	float m_flAverageValue;

	CSoundPatch	*m_pLoopingSound;

	float *m_flTimelineValues;
	float m_flMinTimelineValue;
	float m_flMaxTimelineValue;
	float m_flTimelineRange;
	int m_nNumTimelineValues;
	
	float m_fStartTime;
	float m_fGrowTime;

	// colors
	Color m_TextColor;
	Color m_BarColor;
	Color m_BackgroundColor;

	bool m_bHighlight;
};

#endif // _STATS_GRAPH_H