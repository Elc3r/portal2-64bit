#ifndef DOTA_CAMERA_H
#define DOTA_CAMERA_H
#ifdef _WIN32
#pragma once
#endif


class CDOTA_Camera
{
public:
	CDOTA_Camera();

	void MoveCameraToPosition( Vector vPosition );
	Vector GetCameraPosition( void );

	int GetCameraHeight( void );

	const QAngle &GetCameraAngles( void );
	void Accelerate( Vector& wishdir, float wishspeed, float accel );
	inline void TraceCameraBBox( const Vector& start, const Vector& end, trace_t& pm );
	void PerformCameraMovement( void );
	void UpdateServer( void );

	void SetCameraForwardMove( float flMove ) { m_flForwardMove = flMove; }
	void SetCameraSideMove( float flMove ) { m_flSideMove = flMove; }
	Vector AlignCameraToTerrain( void );
private:

	Vector m_vCameraPosition;
	Vector m_vCameraVelocity;
	
	float m_flForwardMove;
	float m_flSideMove;

	CountdownTimer m_ReportPositionToServerTimer;
};

extern CDOTA_Camera g_DOTACamera;

#endif // DOTA_CAMERA_H

