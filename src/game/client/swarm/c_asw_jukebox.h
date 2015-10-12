//====== Copyright © 1996-2006, Valve Corporation, All rights reserved. =======//
//
// Purpose: Handles construction of a user defined music playlist.
//
//=============================================================================//
#ifndef _DEFINED_C_ASW_JUKEBOX_H
#define _DEFINED_C_ASW_JUKEBOX_H

#include "igamesystem.h"
#include "GameEventListener.h"
#include "utlvector.h"
#include "platform.h"

//-----------------------------------------------------------------------------
// Purpose: Lets a client define a playlist to use for various music events in game.
//-----------------------------------------------------------------------------
class CASWJukeboxPlaylist : public CGameEventListener, public CAutoGameSystem
{
public:
	void AddMusicToPlaylist( const char *fullpath );
	void RemoveMusicFromPlaylist( const char *path );

	// CAutoGameSystem methods
	virtual bool Init( void );
	virtual void Shutdown( void );
	virtual void LevelShutdownPostEntity( void );

	// CGameEventListener methods
	virtual void FireGameEvent( IGameEvent *event );
	void StopTrack( bool immediate = true, float fadeOutTime = 1.0f );

private:
	void LoadPlaylistKV( void );
	void PlayRandomTrack( float fadeInTime = 1.0f );
	
	typedef CUtlVector< string_t > TrackList_t;

	TrackList_t		m_CombatMusicPlaylist;
	CSoundPatch		*m_pCombatMusic; // The current combat music that's playing
	int				m_iCurrentTrack; // The index of the current track being played
};

extern CASWJukeboxPlaylist g_ASWJukebox;

#endif // #ifndef _DEFINED_C_ASW_JUKEBOX_H