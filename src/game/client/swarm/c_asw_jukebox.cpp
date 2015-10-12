#include "cbase.h"
#include "c_asw_jukebox.h"
#include "soundenvelope.h"
#include "filesystem.h"
#include "KeyValues.h"
#include "gamestringpool.h"
#include "fmtstr.h"

const char *sz_PlaylistFilename = "scripts/jukebox_playlist.txt";
CASWJukeboxPlaylist g_ASWJukebox;

static void PlayRandomTrackFromJukebox( void )
{
	Msg( "Playing random track from jukebox..." );

	IGameEvent * event = gameeventmanager->CreateEvent( "jukebox_play_random" );
	if ( event )
	{
		//gameeventmanager->FireEventClientSide( event );
		gameeventmanager->FireEvent( event );
	}
}

static void StopJukebox( void )
{
	Msg( "Stopping jukebox..." );

	IGameEvent * event = gameeventmanager->CreateEvent( "jukebox_stop" );
	if ( event )
	{
		gameeventmanager->FireEvent( event );
	}
}

static ConCommand ASW_StopJukebox( "ASW_StopJukebox", StopJukebox, "Stop the jukebox music", FCVAR_DEVELOPMENTONLY );
static ConCommand ASW_PlayRandomTrackFromJukebox( "ASW_PlayRandomTrackFromJukebox", PlayRandomTrackFromJukebox, "Play a random track from the user's jukebox", FCVAR_DEVELOPMENTONLY );
static ConVar ASW_JukeboxFadeOutTime( "ASW_JukeboxFadeOutTime", "1.0" );

void CASWJukeboxPlaylist::AddMusicToPlaylist( const char *fullpath )
{
	//@TODO: Add select tracks to the playlist and export them to the playlist keyvalue file.
}

void CASWJukeboxPlaylist::LoadPlaylistKV()
{
	KeyValues *pKV = new KeyValues( "playlist" );
	if( pKV->LoadFromFile( filesystem, sz_PlaylistFilename ) )
	{
		// If the load succeeded, create the playlist
		for( KeyValues *sub = pKV->FindKey( "combat" )->GetFirstValue(); sub != NULL; sub = sub->GetNextValue() )
		{
			const char* sz_TrackName = sub->GetString();
			m_CombatMusicPlaylist.AddToTail( AllocPooledString( CFmtStr( "%s%s", "*#_mp3/", sz_TrackName ) ) );
		}
	}
	else
	{
		// Add the original music to the playlist
		m_CombatMusicPlaylist.AddToTail( "asw_song.elevatorMusic" );
	}
}

bool CASWJukeboxPlaylist::Init()
{
	m_pCombatMusic = NULL;
	m_iCurrentTrack = -1;

	// Load the saved playlist
	LoadPlaylistKV();

	ListenForGameEvent( "jukebox_play_random" );
	ListenForGameEvent( "jukebox_stop" );


	return true;
}

void CASWJukeboxPlaylist::Shutdown()
{
	StopListeningForAllEvents();
}

void CASWJukeboxPlaylist::FireGameEvent( IGameEvent *event )
{
	if( !event )
		return;

	if( FStrEq( event->GetName(), "jukebox_play_random") )
	{
		// Play some random music
		float fadeInTime = event->GetFloat( "fadeintime" );
		PlayRandomTrack( fadeInTime );
	}
	else if( FStrEq( event->GetName(), "jukebox_stop" ) )
	{
		// Always fade the music from the stop event
		float fadeOutTime = event->GetFloat( "fadeouttime" );
		StopTrack( false, fadeOutTime );
	}
}

void CASWJukeboxPlaylist::PlayRandomTrack( float fadeInTime /*= 1.0f */ )
{
	// Choose a random track to play
	int count = m_CombatMusicPlaylist.Count();
	int index = 0;
	if( count == 0 )
		return;
	else if( count > 1 )
	{
		do {
			index = rand() % (count );
		} while( index == m_iCurrentTrack );
	}

	CLocalPlayerFilter filter;
	CSoundPatch* pNewSound = CSoundEnvelopeController::GetController().SoundCreate( filter, 0, CHAN_STATIC, m_CombatMusicPlaylist[index], SNDLVL_NONE );

	if( !pNewSound )
	{
		Msg( CFmtStr( "ERROR: Jukebox cannot play track %s.\n", m_CombatMusicPlaylist[index] ) );
		return;
	}

	// If combat music is playing, fade it out and play the new music once it's done
	if( m_pCombatMusic )
	{
		StopTrack( false, fadeInTime );
		CSoundEnvelopeController::GetController().Play( pNewSound, 0.0f, 100, 1.0f );	
	}
	else
	{
		CSoundEnvelopeController::GetController().Play( pNewSound, 0.0f, 100 );	
	}
	CSoundEnvelopeController::GetController().SoundChangeVolume( pNewSound, 1.0f, fadeInTime );

	m_pCombatMusic = pNewSound;
	m_iCurrentTrack = index;
}

void CASWJukeboxPlaylist::StopTrack( bool immediate /*= true*/, float fadeOutTime /*= 1.0f */ )
{
	if( m_pCombatMusic )
	{
		if( immediate )
			CSoundEnvelopeController::GetController().SoundDestroy( m_pCombatMusic );
		else
			CSoundEnvelopeController::GetController().SoundFadeOut( m_pCombatMusic, fadeOutTime, true );

		m_pCombatMusic = NULL;
		m_iCurrentTrack = -1;
	}
}

void CASWJukeboxPlaylist::LevelShutdownPostEntity( void )
{
	// Stop music
	StopTrack( true );
}