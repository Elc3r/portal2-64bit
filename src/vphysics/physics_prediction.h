#pragma once

#include "utlvector.h"

// Command records are appended in increasing order. Keep indices instead of
// pointers into CUtlVector across growth and acknowledgement.
template <class T>
struct PredictionHistory
{
	CUtlVector<T> frames;
	int index = -1;

	int Find( int command ) const
	{
		for ( int i = frames.Count()-1; i >= 0; --i )
			if ( frames[i].command <= command )
				return i;
		return -1;
	}

	void Prune( int command )
	{
		int n = 0;
		while ( n < frames.Count() && frames[n].command < command )
			++n;
		if ( n && n < frames.Count() && frames[n-1].command != -1 )
		{
			frames.RemoveMultiple( 0, n );
			index = index >= n ? index - n : -1;
		}
	}
};

class IPhysicsObject;
class IPhysicsPlayerController;
class IPhysicsMotionController;
class CPhysicsObject;
void PlayerPredictionCommand( IPhysicsPlayerController *player, int command, bool fresh );
void PrunePlayerPrediction( IPhysicsPlayerController *player, int command );
void ResetPlayerPrediction( IPhysicsPlayerController *player );
void ReplayPlayer( IPhysicsPlayerController *player, float dt );
void ReplayMotion( IPhysicsMotionController *motion, CPhysicsObject *object, float dt );
void ForgetPlayerGround( IPhysicsPlayerController *player, IPhysicsObject *object );
