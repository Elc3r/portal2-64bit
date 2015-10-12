//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: DOTA camera
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "dota_camera.h"
#include "c_dota_player.h"
#include "debugoverlay_shared.h"

CDOTA_Camera g_DOTACamera;

ConVar dota_camera_distance( "dota_camera_distance", "1334", FCVAR_CHEAT |FCVAR_REPLICATED );
ConVar dota_camera_pitch( "dota_camera_pitch", "65", FCVAR_DEVELOPMENTONLY | FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar dota_camera_yaw( "dota_camera_yaw", "90", FCVAR_DEVELOPMENTONLY | FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar dota_camera_accelerate( "dota_camera_accelerate", "5", FCVAR_REPLICATED );
ConVar dota_camera_speed_bonus( "dota_camera_speedbonus", "5", FCVAR_REPLICATED );
ConVar dota_camera_speed( "dota_camera_speed", "450", FCVAR_REPLICATED );


CDOTA_Camera::CDOTA_Camera()
{
	m_vCameraPosition = vec3_origin;
	m_vCameraVelocity = vec3_origin;
	m_ReportPositionToServerTimer.Start( 0.1f );
}

void CDOTA_Camera::MoveCameraToPosition( Vector vPosition )
{
	m_vCameraPosition = vPosition;
}

Vector CDOTA_Camera::GetCameraPosition( void )
{
	return m_vCameraPosition;
}

const QAngle &CDOTA_Camera::GetCameraAngles( void )
{
	static QAngle DOTAEyeAngles;

	DOTAEyeAngles = QAngle( dota_camera_pitch.GetFloat(), dota_camera_yaw.GetFloat() , 0 );

	return DOTAEyeAngles;
}

int CDOTA_Camera::GetCameraHeight( void )
{
	return dota_camera_distance.GetInt();
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : wishdir - 
//			wishspeed - 
//			accel - 
//-----------------------------------------------------------------------------
void CDOTA_Camera::Accelerate( Vector& wishdir, float wishspeed, float accel )
{
	int i;
	float addspeed, accelspeed, currentspeed;

	// See if we are changing direction a bit
	currentspeed = m_vCameraVelocity.Dot(wishdir);

	// Reduce wishspeed by the amount of veer.
	addspeed = wishspeed - currentspeed;

	// If not going to add any speed, done.
	if (addspeed <= 0)
		return;

	// Determine amount of accleration.
	accelspeed = accel * gpGlobals->frametime * wishspeed;

	// Cap at addspeed
	if (accelspeed > addspeed)
		accelspeed = addspeed;

	// Adjust velocity.
	for (i=0 ; i<3 ; i++)
	{
		m_vCameraVelocity[i] += accelspeed * wishdir[i];	
	}
}

//-----------------------------------------------------------------------------
// Traces player movement + position
//-----------------------------------------------------------------------------
inline void CDOTA_Camera::TraceCameraBBox( const Vector& start, const Vector& end, trace_t& pm )
{
	VPROF( "CDOTA_Camera::TraceCameraBBox" );

	Ray_t ray;
	ray.Init( start, end, VEC_HULL_MIN, VEC_HULL_MAX );
	
	CTraceFilterSkipTwoEntities filter;
	filter.SetPassEntity( C_DOTAPlayer::GetLocalPlayer() );
	filter.SetCollisionGroup( COLLISION_GROUP_PLAYER_MOVEMENT );

	enginetrace->TraceRay( ray, MASK_PLAYERSOLID_BRUSHONLY, &filter, &pm );
}


ConVar dota_camera_smooth_distance( "dota_camera_smooth_distance", "32" );
ConVar dota_camera_smooth_hull_size( "dota_camera_smooth_hull_size", "32" );
ConVar dota_camera_lock( "dota_camera_lock", "0" );
ConVar dota_camera_smooth_enable( "dota_camera_smooth_enable", "1" );

Vector FindWorldPosition( Vector &CameraLocation, const QAngle &CameraAngle, float screenx, float screeny )
{
	Vector X, Y, Z, projected;	
	Vector traceEnd;
	Vector CamResult, TraceDirection;

	C_DOTAPlayer *pPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();
	if (!pPlayer)
		return vec3_origin;

	float fRatio = float( ScreenHeight() ) / float( ScreenWidth() );
	AngleVectors(CameraAngle, &X, &Y, &Z);
	float FOVAngle = pPlayer->GetFOV();
	projected = X 
		- tanf(FOVAngle*M_PI/180*0.5) * 2 * Y * (screenx) * ( 0.75f / fRatio )
		+ tanf(FOVAngle*M_PI/180*0.5) * 2 * Z * (screeny) * 0.75f;

	TraceDirection = projected;
	TraceDirection.NormalizeInPlace();
	Vector traceStart = CameraLocation;
	traceEnd = traceStart + TraceDirection * MAX_TRACE_LENGTH;

	// do a trace into the world to see what we've pointing directly at
	trace_t tr;

	CTraceFilterSimple traceFilter( NULL, COLLISION_GROUP_NONE );
	int iHullSize = dota_camera_smooth_hull_size.GetInt();

	UTIL_TraceHull(traceStart, traceEnd, -Vector( iHullSize,  iHullSize,  iHullSize ), Vector( iHullSize, iHullSize, iHullSize ), MASK_SOLID_BRUSHONLY, &traceFilter, &tr);

	return tr.endpos;
}

Vector CDOTA_Camera::AlignCameraToTerrain( void )
{
	if ( dota_camera_smooth_enable.GetBool() == false )
		return GetCameraPosition();
 
	int x, y;
	engine->GetScreenSize( x, y );
	x = x >> 1;
	y = y >> 1;

	Vector vNewPosition = vec3_origin;
	int iLoops = 0;

	for( int i = -4; i <= 4; i++ )
	{
		for ( int j = -4; j <= 4; j++ )
		{
			int iTraceX, iTraceY;

			iTraceX = x  + ( i * XRES( dota_camera_smooth_distance.GetInt() ) );
			iTraceY = y  + ( j * YRES( dota_camera_smooth_distance.GetInt() ) );

			float mx, my;
			mx = iTraceX - x;
			my = iTraceY - y;
			float mx_ratio =((float) mx) / ((float) x);
			float my_ratio =((float) my) / ((float) y);

			Vector vOrigin = GetCameraPosition();

			if ( dota_camera_lock.GetBool() )
			{
				Vector vforward;
				AngleVectors( GetCameraAngles(), &vforward );

				Vector vEnd = GetLocalPlayerSelectedUnit()->GetAbsOrigin() - vforward * dota_camera_distance.GetInt();
				vOrigin = vEnd;
			}

			Vector vVector;
			vVector = FindWorldPosition( vOrigin, GetCameraAngles(), -mx_ratio * 0.5f, -my_ratio * 0.5f );

			Vector vDirection = vVector - vOrigin;
			VectorNormalize( vDirection );

			vNewPosition += vVector - vDirection * dota_camera_distance.GetInt();

			//int iHullSize = dota_camera_smooth_hull_size.GetInt();
			//debugoverlay->AddBoxOverlay( vVector, -Vector( iHullSize, iHullSize, iHullSize ), Vector( iHullSize, iHullSize, iHullSize ) , vec3_angle, 255, 0, 0, 255, 0.1 );

			iLoops++;
		}
	}

	return vNewPosition / iLoops;
}

void CDOTA_Camera::PerformCameraMovement( void )
{
	float maxacceleration = dota_camera_accelerate.GetFloat();

	float factor = dota_camera_speed_bonus.GetFloat();
	Vector wishvel;
	Vector forward, right, up;
	Vector wishdir;
	float wishspeed;
	float maxspeed = dota_camera_speed.GetFloat() * factor;

	QAngle vecViewAngles = GetCameraAngles();
	vecViewAngles[PITCH] = 0;
	vecViewAngles[ROLL] = 0;
	AngleVectors (vecViewAngles, &forward, &right, &up);  // Determine movement angles

	// Copy movement amounts
	float fmove = m_flForwardMove * factor;
	float smove = m_flSideMove * factor;

	VectorNormalize (forward);  // Normalize remainder of vectors
	VectorNormalize (right);    // 

	wishvel = forward * fmove + right * smove;
	wishvel[2] = 0.0f;

	VectorCopy (wishvel, wishdir);   // Determine maginitude of speed of move
	wishspeed = VectorNormalize(wishdir);

	//
	// Clamp to server defined max speed
	//
	if (wishspeed > maxspeed )
	{
		VectorScale (wishvel, maxspeed/wishspeed, wishvel);
		wishspeed = maxspeed;
	}

	if ( maxacceleration > 0.0 )
	{
		// Set pmove velocity
		Accelerate ( wishdir, wishspeed, maxacceleration );

		float spd = VectorLength( m_vCameraVelocity );
		if (spd < 1.0f)
		{
			m_vCameraVelocity.Init();
			return;
		}

		// Bleed off some speed, but if we have less than the bleed
		//  threshhold, bleed the theshold amount.
		float control = (spd < maxspeed/4.0) ? maxspeed/4.0 : spd;

		float friction = 6;

		// Add the amount to the drop amount.
		float drop = control * friction * gpGlobals->frametime;

		// scale the velocity
		float newspeed = spd - drop;
		if (newspeed < 0)
			newspeed = 0;

		// Determine proportion of old speed we are using.
		newspeed /= spd;
		VectorScale( m_vCameraVelocity, newspeed, m_vCameraVelocity );
	}
	else
	{
		VectorCopy( wishvel, m_vCameraVelocity );
	}

	// Just move ( don't clip or anything )
	Vector out;
	Vector vOrigins = g_DOTACamera.GetCameraPosition();

	VectorMA( vOrigins, gpGlobals->frametime, m_vCameraVelocity, out );


	trace_t pm;
	TraceCameraBBox(  vOrigins, out, pm );

	if ( pm.fraction == 1.0f )
	{
		MoveCameraToPosition( pm.endpos );
	}
	else
	{
		Vector vecToTarget =  m_vCameraVelocity.Normalized();
		//VectorNormalize( vecToTarget );

		Vector vecUp, vecDeflect;
		CrossProduct( vecToTarget, pm.plane.normal, vecUp );
		CrossProduct( pm.plane.normal, vecUp, vecDeflect );
		VectorNormalize( vecDeflect );

//		NDebugOverlay::Line( vOrigins, vOrigins + vecDeflect * 1000, 255, 255, 0, false, 10 );

		VectorMA( vOrigins, gpGlobals->frametime, vecDeflect * m_vCameraVelocity.Length(), out );

		trace_t pm;
		TraceCameraBBox(  vOrigins, out, pm );

		MoveCameraToPosition( pm.endpos );
	}
}


void CDOTA_Camera::UpdateServer()
{
	// client will report its camera position
	if ( m_ReportPositionToServerTimer.IsElapsed() )
	{			
		KeyValues *kv = new KeyValues( "CameraPosition" );
		kv->SetFloat( "x", m_vCameraPosition.x );
		kv->SetFloat( "y", m_vCameraPosition.y );
		engine->ServerCmdKeyValues( kv );

		m_ReportPositionToServerTimer.Start( 0.25f );
	}
}