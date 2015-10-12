#ifndef _INCLUDED_ASW_AUTO_PERF_H
#define _INCLUDED_ASW_AUTO_PERF_H

// this system only exists if VPROF is enabled.
#ifdef VPROF_ENABLED
#include "igamesystem.h"

// A convenience for automating certain kinds of VPROF stat gathering in alien swarm.
// it disables itself if asw_auto_perf is false.
class CASW_Auto_Perf : public CAutoGameSystemPerFrame
{
public:
	CASW_Auto_Perf();

	inline float FPSThreshold(); ///< Get the frames-per-second threshold at which to start recording.

	virtual void Update( float frametime );
	virtual void LevelInitPostEntity();

protected:
	void StartRecording();
	void StopRecording();
	void EmitReport( bool bWithHierarchy ); // also resets vprof for next time.

	float m_flPrevFrame; //< the wall-clock time of the previous frame.
	float m_flRisingEdgeTime; //< last rising edge seen (framerate dipping below threshold)
	float m_flFallingEdgeTime; //< last falling edge seen (framerate rising above threshold)
	float m_flLastReportTime; //< last time we dumped a report. 
	float m_flStartRecordingTime;

	bool m_bIsRecording : 1;
	bool m_bSignalHigh  : 1;

};

extern ConVar asw_auto_perf;

inline float CASW_Auto_Perf::FPSThreshold() 
{
	return asw_auto_perf.GetFloat();
}

#endif // VPROF_ENABLED
#endif // _INCLUDED_ASW_AUTO_PERF_H