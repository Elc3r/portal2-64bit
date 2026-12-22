//===== Copyright (c) 1996-2010, Valve Corporation, All rights reserved. ======//
//
// Purpose: macOS AudioQueue sound output device (stereo, quad, 5.1, 7.1).
//
//===========================================================================//

#include "audio_pch.h"
#include <AudioToolbox/AudioQueue.h>
#include <AudioToolbox/AudioFile.h>
#include <AudioToolbox/AudioFormat.h>
#include <CoreAudio/CoreAudio.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern bool snd_firsttime;
extern bool MIX_ScaleChannelVolume( paintbuffer_t *ppaint, channel_t *pChannel, int volume[CCHANVOLUMES], int mixchans );

#define NUM_BUFFERS_SOURCES		128
#define BUFF_MASK				( NUM_BUFFERS_SOURCES - 1 )
#define FRAMES_PER_BUFFER		256

static int g_nOSXSpeakerConfig = 2;

static int DetectOSXSpeakerConfig()
{
	AudioObjectPropertyAddress devAddr = {
		kAudioHardwarePropertyDefaultOutputDevice,
		kAudioObjectPropertyScopeGlobal,
		kAudioObjectPropertyElementMain
	};
	AudioDeviceID deviceID = kAudioObjectUnknown;
	UInt32 dataSize = sizeof( deviceID );
	if ( AudioObjectGetPropertyData( kAudioObjectSystemObject, &devAddr, 0, NULL, &dataSize, &deviceID ) != noErr ||
		 deviceID == kAudioObjectUnknown )
	{
		return 2;
	}

	AudioObjectPropertyAddress streamAddr = {
		kAudioDevicePropertyStreamConfiguration,
		kAudioDevicePropertyScopeOutput,
		kAudioObjectPropertyElementMain
	};
	UInt32 cfgSize = 0;
	if ( AudioObjectGetPropertyDataSize( deviceID, &streamAddr, 0, NULL, &cfgSize ) != noErr || cfgSize < sizeof( AudioBufferList ) )
	{
		return 2;
	}

	AudioBufferList *pBufferList = static_cast<AudioBufferList *>( malloc( cfgSize ) );
	if ( !pBufferList )
	{
		return 2;
	}

	UInt32 totalChannels = 0;
	if ( AudioObjectGetPropertyData( deviceID, &streamAddr, 0, NULL, &cfgSize, pBufferList ) == noErr )
	{
		for ( UInt32 i = 0; i < pBufferList->mNumberBuffers; ++i )
		{
			totalChannels += pBufferList->mBuffers[i].mNumberChannels;
		}
	}
	free( pBufferList );

	if ( totalChannels >= 8 )
		return 7;
	if ( totalChannels >= 6 )
		return 5;
	if ( totalChannels >= 4 )
		return 4;
	return 2;
}

static int NormalizeSurroundMode( int surroundMode, const char **pConfigDesc )
{
	switch ( surroundMode )
	{
	case 0:
		if ( pConfigDesc ) *pConfigDesc = "headphones";
		return 0;
	case 4:
		if ( pConfigDesc ) *pConfigDesc = "4 channel surround";
		return 4;
	case 5:
		if ( pConfigDesc ) *pConfigDesc = "5.1 surround";
		return 5;
	case 7:
		if ( pConfigDesc ) *pConfigDesc = "7.1 surround";
		return 7;
	case 2:
	default:
		if ( pConfigDesc ) *pConfigDesc = "stereo speaker";
		return 2;
	}
}

static AudioChannelLayoutTag ChannelLayoutTagForChannels( int channels )
{
	switch ( channels )
	{
	case 4:
		return kAudioChannelLayoutTag_Quadraphonic;	// L, R, Ls, Rs
	case 6:
		return kAudioChannelLayoutTag_MPEG_5_1_A;	// L, R, C, LFE, Ls, Rs
	case 8:
		return kAudioChannelLayoutTag_MPEG_7_1_C;	// L, R, C, LFE, Ls, Rs, Rls, Rrs
	case 2:
	default:
		return kAudioChannelLayoutTag_Stereo;		// L, R
	}
}

//-----------------------------------------------------------------------------
//
// macOS AudioQueue output device (16-bit PCM: stereo, quad, 5.1, 7.1)
//
//-----------------------------------------------------------------------------
class CAudioDeviceAudioQueue : public CAudioDeviceBase
{
public:
	CAudioDeviceAudioQueue();

	bool		IsActive( void );
	bool		Init( void );
	void		Shutdown( void );
	void		PaintEnd( void );
	int			GetOutputPosition( void );
	void		ChannelReset( int entnum, int channelIndex, float distanceMod );
	void		Pause( void );
	void		UnPause( void );
	float		MixDryVolume( void );
	bool		Should3DMix( void );
	void		StopAllSounds( void );

	int64		PaintBegin( float mixAheadTime, int64 soundtime, int64 paintedtime );
	void		ClearBuffer( void );
	void		UpdateListener( const Vector& position, const Vector& forward, const Vector& right, const Vector& up );

	void		TransferSamples( int end );

	const char *DeviceName( void );
	int			DeviceChannels( void )		{ return m_deviceChannels; }
	int			DeviceSampleBits( void )	{ return 16; }
	int			DeviceSampleBytes( void )	{ return 2; }
	int			DeviceDmaSpeed( void )		{ return SOUND_DMA_SPEED; }
	int			DeviceSampleCount( void )	{ return m_deviceSampleCount; }

	void BufferCompleted() { m_buffersCompleted++; }
	void SetRunning( bool bState ) { m_bRunning = bState ? 1 : 0; }

private:
	void	ConfigureChannelMode( int surroundMode );
	bool	OpenWaveOut( void );
	void	CloseWaveOut( void );
	bool	ValidWaveOut( void ) const;
	bool	BIsPlaying();
	void	TransferSurround16( const portable_samplepair_t *pfront, const portable_samplepair_t *prear, const portable_samplepair_t *pcenter, int64 lpaintedtime, int64 endtime );

	AudioStreamBasicDescription m_DataFormat;
	AudioQueueRef               m_Queue;
	AudioQueueBufferRef         m_Buffers[NUM_BUFFERS_SOURCES];

	int		m_deviceChannels;
	int		m_nBufferSizeBytes;
	int		m_SndBufSize;

	void	*m_sndBuffers;

	CInterlockedInt	m_deviceSampleCount;

	int				m_buffersSent;
	CInterlockedInt	m_buffersCompleted;
	int				m_pauseCount;
	bool			m_bSoundsShutdown;

	bool			m_bFailed;
	CInterlockedInt	m_bRunning;
};

CAudioDeviceAudioQueue *wave = NULL;


CAudioDeviceAudioQueue::CAudioDeviceAudioQueue()
	: m_Queue( NULL )
	, m_deviceChannels( 2 )
	, m_nBufferSizeBytes( 0 )
	, m_SndBufSize( 0 )
	, m_sndBuffers( NULL )
	, m_deviceSampleCount( 0 )
	, m_buffersSent( 0 )
	, m_buffersCompleted( 0 )
	, m_pauseCount( 0 )
	, m_bSoundsShutdown( false )
	, m_bFailed( false )
	, m_bRunning( 0 )
{
	Q_memset( &m_DataFormat, 0, sizeof( m_DataFormat ) );
	Q_memset( m_Buffers, 0, sizeof( m_Buffers ) );
}


static void AudioCallback( void *pContext, AudioQueueRef pQueue, AudioQueueBufferRef pBuffer )
{
	(void)pQueue;
	(void)pBuffer;

	CAudioDeviceAudioQueue *pDevice = static_cast<CAudioDeviceAudioQueue *>( pContext );
	if ( pDevice )
	{
		pDevice->BufferCompleted();
	}
}


IAudioDevice *Audio_CreateMacAudioQueueDevice( void )
{
	wave = new CAudioDeviceAudioQueue;
	if ( wave->Init() )
		return wave;

	delete wave;
	wave = NULL;

	return NULL;
}


void OnSndSurroundCvarChanged2( IConVar *pVar, const char *pOldString, float flOldValue );
void OnSndSurroundLegacyChanged2( IConVar *pVar, const char *pOldString, float flOldValue );


void CAudioDeviceAudioQueue::ConfigureChannelMode( int surroundMode )
{
	m_bHeadphone = false;
	m_bSurround = false;
	m_bSurroundCenter = false;

	switch ( surroundMode )
	{
	case 0:
		m_bHeadphone = true;
		m_deviceChannels = 2;
		break;
	case 4:
		m_bSurround = true;
		m_deviceChannels = 4;
		break;
	case 5:
		m_bSurround = true;
		m_bSurroundCenter = true;
		m_deviceChannels = 6;
		break;
	case 7:
		m_bSurround = true;
		m_bSurroundCenter = true;
		m_deviceChannels = 8;
		break;
	case 2:
	default:
		m_deviceChannels = 2;
		break;
	}
}


const char *CAudioDeviceAudioQueue::DeviceName( void )
{
	if ( m_bSurround )
	{
		if ( m_deviceChannels == 8 )
			return "7.1 Surround (AudioQueue)";
		if ( m_deviceChannels == 6 )
			return "5.1 Surround (AudioQueue)";
		return "4 Channel Surround (AudioQueue)";
	}
	return "AudioQueue";
}


//-----------------------------------------------------------------------------
// Init, shutdown
//-----------------------------------------------------------------------------
bool CAudioDeviceAudioQueue::Init( void )
{
	m_SndBufSize = 0;
	m_nBufferSizeBytes = 0;
	m_sndBuffers = NULL;
	m_pauseCount = 0;

	m_bSurround = false;
	m_bSurroundCenter = false;
	m_bHeadphone = false;
	m_deviceChannels = 2;
	m_buffersSent = 0;
	m_buffersCompleted = 0;
	m_bSoundsShutdown = false;
	m_bFailed = false;
	m_bRunning = 0;

	m_Queue = NULL;
	Q_memset( m_Buffers, 0, sizeof( m_Buffers ) );

	static bool first = true;
	if ( first )
	{
		snd_surround.InstallChangeCallback( &OnSndSurroundCvarChanged2 );
		snd_legacy_surround.InstallChangeCallback( &OnSndSurroundLegacyChanged2 );
		first = false;
	}

	if ( snd_surround.GetInt() == -1 )
	{
		int detected = DetectOSXSpeakerConfig();
		g_nOSXSpeakerConfig = detected;
		snd_surround.SetValue( detected );
	}
	else
	{
		g_nOSXSpeakerConfig = NormalizeSurroundMode( snd_surround.GetInt(), NULL );
	}

	ConfigureChannelMode( g_nOSXSpeakerConfig );

	if ( !OpenWaveOut() && m_deviceChannels > 2 )
	{
		DevWarning( "AudioQueue surround (%d ch) failed; falling back to stereo\n", m_deviceChannels );
		CloseWaveOut();
		m_bFailed = false;
		g_nOSXSpeakerConfig = 2;
		ConfigureChannelMode( 2 );
		OpenWaveOut();
	}

	if ( snd_firsttime && ValidWaveOut() && !m_bFailed )
	{
		DevMsg( "AudioQueue sound initialized (%s, %d ch, %d Hz)\n",
			DeviceName(), DeviceChannels(), DeviceDmaSpeed() );
	}
	return ValidWaveOut() && !m_bFailed;
}

void CAudioDeviceAudioQueue::Shutdown( void )
{
	CloseWaveOut();
	if ( wave == this )
	{
		wave = NULL;
	}
}


//-----------------------------------------------------------------------------
// WAV out device
//-----------------------------------------------------------------------------
inline bool CAudioDeviceAudioQueue::ValidWaveOut( void ) const
{
	return m_sndBuffers != 0 && m_Queue != NULL;
}


//-----------------------------------------------------------------------------
// called by the mac audioqueue code when we run out of playback buffers
//-----------------------------------------------------------------------------
void AudioQueueIsRunningCallback( void* inClientData, AudioQueueRef inAQ, AudioQueuePropertyID inID )
{
	(void)inID;

	CAudioDeviceAudioQueue *audioqueue = static_cast<CAudioDeviceAudioQueue *>( inClientData );
	if ( !audioqueue )
		return;

	UInt32 running = 0;
	UInt32 size = sizeof( running );
	OSStatus err = AudioQueueGetProperty( inAQ, kAudioQueueProperty_IsRunning, &running, &size );
	if ( err == noErr )
	{
		audioqueue->SetRunning( running != 0 );
	}
	else
	{
		DevWarning( "AudioQueueIsRunningCallback: AudioQueueGetProperty failed (%d)\n", (int)err );
	}
}


//-----------------------------------------------------------------------------
// Opens the macOS AudioQueue output device
//-----------------------------------------------------------------------------
bool CAudioDeviceAudioQueue::OpenWaveOut( void )
{
	if ( m_Queue )
		return true;

	m_buffersSent = 0;
	m_buffersCompleted = 0;
	m_bFailed = false;

	const UInt32 bytesPerFrame = static_cast<UInt32>( m_deviceChannels * DeviceSampleBytes() );

	Q_memset( &m_DataFormat, 0, sizeof( m_DataFormat ) );
	m_DataFormat.mSampleRate       = SOUND_DMA_SPEED;
	m_DataFormat.mFormatID         = kAudioFormatLinearPCM;
	m_DataFormat.mFormatFlags      = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
	m_DataFormat.mBytesPerPacket   = bytesPerFrame;
	m_DataFormat.mFramesPerPacket  = 1;
	m_DataFormat.mBytesPerFrame    = bytesPerFrame;
	m_DataFormat.mChannelsPerFrame = static_cast<UInt32>( m_deviceChannels );
	m_DataFormat.mBitsPerChannel   = static_cast<UInt32>( DeviceSampleBits() );
	m_DataFormat.mReserved         = 0;

	// Create the audio queue that manages playback buffers.
	OSStatus err = AudioQueueNewOutput( &m_DataFormat, AudioCallback, this, NULL, NULL, 0, &m_Queue );
	if ( err != noErr || !m_Queue )
	{
		DevMsg( "Failed to create AudioQueue output (%d, %d ch)\n", (int)err, m_deviceChannels );
		m_Queue = NULL;
		m_bFailed = true;
		return false;
	}

	if ( m_deviceChannels > 2 )
	{
		AudioChannelLayout layout;
		Q_memset( &layout, 0, sizeof( layout ) );
		layout.mChannelLayoutTag = ChannelLayoutTagForChannels( m_deviceChannels );
		err = AudioQueueSetProperty( m_Queue, kAudioQueueProperty_ChannelLayout, &layout, sizeof( layout ) );
		if ( err != noErr )
		{
			DevWarning( "Failed to set AudioQueue channel layout (%d, %d ch)\n", (int)err, m_deviceChannels );
			CloseWaveOut();
			m_bFailed = true;
			return false;
		}
	}

	m_nBufferSizeBytes = FRAMES_PER_BUFFER * m_deviceChannels * DeviceSampleBytes();

	for ( int i = 0; i < NUM_BUFFERS_SOURCES; ++i )
	{
		err = AudioQueueAllocateBuffer( m_Queue, static_cast<UInt32>( m_nBufferSizeBytes ), &( m_Buffers[i] ) );
		if ( err != noErr || !m_Buffers[i] )
		{
			DevMsg( "Failed to AudioQueueAllocateBuffer output %d (%i)\n", (int)err, i );
			CloseWaveOut();
			m_bFailed = true;
			return false;
		}

		m_Buffers[i]->mAudioDataByteSize = static_cast<UInt32>( m_nBufferSizeBytes );
		Q_memset( m_Buffers[i]->mAudioData, 0, m_nBufferSizeBytes );
	}

	err = AudioQueuePrime( m_Queue, 0, NULL );
	if ( err != noErr )
	{
		DevMsg( "Failed to AudioQueuePrime output %d\n", (int)err );
		CloseWaveOut();
		m_bFailed = true;
		return false;
	}

	AudioQueueSetParameter( m_Queue, kAudioQueueParam_Volume, 1.0f );

	err = AudioQueueAddPropertyListener( m_Queue, kAudioQueueProperty_IsRunning, AudioQueueIsRunningCallback, this );
	if ( err != noErr )
	{
		DevMsg( "Failed to AudioQueueAddPropertyListener %d\n", (int)err );
		CloseWaveOut();
		m_bFailed = true;
		return false;
	}

	m_SndBufSize = NUM_BUFFERS_SOURCES * m_nBufferSizeBytes;
	m_deviceSampleCount = m_SndBufSize / DeviceSampleBytes();

	if ( !m_sndBuffers )
	{
		m_sndBuffers = malloc( m_SndBufSize );
		if ( !m_sndBuffers )
		{
			CloseWaveOut();
			m_bFailed = true;
			return false;
		}
		memset( m_sndBuffers, 0x0, m_SndBufSize );
	}

	return true;
}


//-----------------------------------------------------------------------------
// Closes the macOS AudioQueue output device
//-----------------------------------------------------------------------------
void CAudioDeviceAudioQueue::CloseWaveOut( void )
{
	if ( m_Queue )
	{
		AudioQueueStop( m_Queue, true );
		m_bRunning = 0;

		AudioQueueRemovePropertyListener( m_Queue, kAudioQueueProperty_IsRunning, AudioQueueIsRunningCallback, this );

		for ( int i = 0; i < NUM_BUFFERS_SOURCES; i++ )
		{
			if ( m_Buffers[i] )
			{
				AudioQueueFreeBuffer( m_Queue, m_Buffers[i] );
				m_Buffers[i] = NULL;
			}
		}

		AudioQueueDispose( m_Queue, true );
		m_Queue = NULL;
	}

	if ( m_sndBuffers )
	{
		free( m_sndBuffers );
		m_sndBuffers = NULL;
	}

	m_SndBufSize = 0;
	m_nBufferSizeBytes = 0;
	m_deviceSampleCount = 0;
}


//-----------------------------------------------------------------------------
// Mixing setup
//-----------------------------------------------------------------------------
int64 CAudioDeviceAudioQueue::PaintBegin( float mixAheadTime, int64 soundtime, int64 paintedtime )
{
	//  soundtime - total samples that have been played out to hardware at dmaspeed
	//  paintedtime - total samples that have been mixed at speed
	//  endtime - target for samples in mixahead buffer at speed

	int64 endtime = soundtime + mixAheadTime * DeviceDmaSpeed();

	int samps = DeviceSampleCount() / DeviceChannels();

	if ( (int)( endtime - soundtime ) > samps )
		endtime = soundtime + samps;

	if ( ( endtime - paintedtime ) & 0x3 )
	{
		// The difference between endtime and painted time should align on
		// boundaries of 4 samples. This is important when upsampling from 11khz -> 44khz.
		endtime -= ( endtime - paintedtime ) & 0x3;
	}

	return endtime;
}


//-----------------------------------------------------------------------------
// Actually performs the mixing
//-----------------------------------------------------------------------------
void CAudioDeviceAudioQueue::PaintEnd( void )
{
	if ( !ValidWaveOut() )
		return;

	int cblocks = 8 << 1;
	//
	// submit a few new sound blocks
	//
	// 44K sound support
	while ( ( ( m_buffersSent - static_cast<int>( m_buffersCompleted ) ) >> SAMPLE_16BIT_SHIFT ) < cblocks )
	{
		int iBuf = m_buffersSent & BUFF_MASK;

		m_Buffers[iBuf]->mAudioDataByteSize = static_cast<UInt32>( m_nBufferSizeBytes );
		Q_memcpy( m_Buffers[iBuf]->mAudioData, static_cast<char *>( m_sndBuffers ) + iBuf * m_nBufferSizeBytes, m_nBufferSizeBytes );

		// Queue the buffer for playback.
		OSStatus err = AudioQueueEnqueueBuffer( m_Queue, m_Buffers[iBuf], 0, NULL );
		if ( err != noErr )
		{
			DevMsg( "Failed to AudioQueueEnqueueBuffer output %d\n", (int)err );
			break;
		}

		m_buffersSent++;
	}

	if ( m_bRunning == 0 )
	{
		DevMsg( "Restarting sound playback\n" );
		m_bRunning = 1;
		OSStatus err = AudioQueueStart( m_Queue, NULL );
		if ( err != noErr )
		{
			m_bRunning = 0;
			DevWarning( "Failed to AudioQueueStart output %d\n", (int)err );
		}
	}
}

int CAudioDeviceAudioQueue::GetOutputPosition( void )
{
	// Return frame index in [0, NUM_BUFFERS_SOURCES * FRAMES_PER_BUFFER).
	return ( m_buffersSent & BUFF_MASK ) * FRAMES_PER_BUFFER;
}


//-----------------------------------------------------------------------------
// Pausing
//-----------------------------------------------------------------------------
void CAudioDeviceAudioQueue::Pause( void )
{
	m_pauseCount++;
	if ( m_pauseCount == 1 && m_Queue )
	{
		m_bRunning = 0;
		AudioQueueStop( m_Queue, true );
	}
}


void CAudioDeviceAudioQueue::UnPause( void )
{
	if ( m_pauseCount > 0 )
	{
		m_pauseCount--;
	}

	if ( m_pauseCount == 0 && m_Queue )
	{
		m_bRunning = 1;
		if ( AudioQueueStart( m_Queue, NULL ) != noErr )
		{
			m_bRunning = 0;
		}
	}
}

bool CAudioDeviceAudioQueue::IsActive( void )
{
	return ( m_pauseCount == 0 );
}

float CAudioDeviceAudioQueue::MixDryVolume( void )
{
	return 0;
}


bool CAudioDeviceAudioQueue::Should3DMix( void )
{
	return m_bSurround;
}


void CAudioDeviceAudioQueue::ClearBuffer( void )
{
	if ( !m_sndBuffers )
		return;

	Q_memset( m_sndBuffers, 0x0, DeviceSampleCount() * DeviceSampleBytes() );
}

void CAudioDeviceAudioQueue::UpdateListener( const Vector& position, const Vector& forward, const Vector& right, const Vector& up )
{
	(void)position;
	(void)forward;
	(void)right;
	(void)up;
}


bool CAudioDeviceAudioQueue::BIsPlaying()
{
	if ( !m_Queue )
		return false;

	UInt32 isRunning = 0;
	UInt32 propSize = sizeof( isRunning );

	OSStatus result = AudioQueueGetProperty( m_Queue, kAudioQueueProperty_IsRunning, &isRunning, &propSize );
	return ( result == noErr ) && ( isRunning != 0 );
}


void CAudioDeviceAudioQueue::ChannelReset( int entnum, int channelIndex, float distanceMod )
{
	(void)entnum;
	(void)channelIndex;
	(void)distanceMod;
}


void CAudioDeviceAudioQueue::TransferSurround16(
	const portable_samplepair_t *pfront,
	const portable_samplepair_t *prear,
	const portable_samplepair_t *pcenter,
	int64 lpaintedtime,
	int64 endtime )
{
	if ( !m_sndBuffers || !pfront || !prear )
		return;

	const int volumeFactor = static_cast<int>( S_GetMasterVolume() * 256.0f );
	const int sampleFrameCount = NUM_BUFFERS_SOURCES * FRAMES_PER_BUFFER;
	const int sampleMask = sampleFrameCount - 1;
	const int channelCount = m_deviceChannels;

	const int *snd_p = reinterpret_cast<const int *>( pfront );
	const int *snd_rp = reinterpret_cast<const int *>( prear );
	const int *snd_cp = reinterpret_cast<const int *>( pcenter );
	short *pOutput = static_cast<short *>( m_sndBuffers );

	while ( lpaintedtime < endtime )
	{
		int lpos = static_cast<int>( lpaintedtime & sampleMask );
		int linearCount = sampleFrameCount - lpos;
		if ( linearCount > endtime - lpaintedtime )
		{
			linearCount = static_cast<int>( endtime - lpaintedtime );
		}

		short *pDst = pOutput + ( lpos * channelCount );

		if ( channelCount == 4 )
		{
			for ( int i = 0, j = 0; i < linearCount; ++i, j += 2, pDst += 4 )
			{
				pDst[0] = static_cast<short>( iclip( ( snd_p[j] * volumeFactor ) >> 8 ) );		// FL
				pDst[1] = static_cast<short>( iclip( ( snd_p[j + 1] * volumeFactor ) >> 8 ) );	// FR
				pDst[2] = static_cast<short>( iclip( ( snd_rp[j] * volumeFactor ) >> 8 ) );		// RL
				pDst[3] = static_cast<short>( iclip( ( snd_rp[j + 1] * volumeFactor ) >> 8 ) );	// RR
			}
		}
		else if ( channelCount == 6 )
		{
			for ( int i = 0, j = 0; i < linearCount; ++i, j += 2, pDst += 6 )
			{
				pDst[0] = static_cast<short>( iclip( ( snd_p[j] * volumeFactor ) >> 8 ) );		// FL
				pDst[1] = static_cast<short>( iclip( ( snd_p[j + 1] * volumeFactor ) >> 8 ) );	// FR
				pDst[2] = snd_cp ? static_cast<short>( iclip( ( snd_cp[j] * volumeFactor ) >> 8 ) ) : 0;	// Center
				pDst[3] = 0;																	// LFE
				pDst[4] = static_cast<short>( iclip( ( snd_rp[j] * volumeFactor ) >> 8 ) );		// RL
				pDst[5] = static_cast<short>( iclip( ( snd_rp[j + 1] * volumeFactor ) >> 8 ) );	// RR
			}
		}
		else if ( channelCount == 8 )
		{
			for ( int i = 0, j = 0; i < linearCount; ++i, j += 2, pDst += 8 )
			{
				short rl = static_cast<short>( iclip( ( snd_rp[j] * volumeFactor ) >> 8 ) );
				short rr = static_cast<short>( iclip( ( snd_rp[j + 1] * volumeFactor ) >> 8 ) );
				pDst[0] = static_cast<short>( iclip( ( snd_p[j] * volumeFactor ) >> 8 ) );		// FL
				pDst[1] = static_cast<short>( iclip( ( snd_p[j + 1] * volumeFactor ) >> 8 ) );	// FR
				pDst[2] = snd_cp ? static_cast<short>( iclip( ( snd_cp[j] * volumeFactor ) >> 8 ) ) : 0;	// Center
				pDst[3] = 0;																	// LFE
				pDst[4] = rl;																	// Ls
				pDst[5] = rr;																	// Rs
				pDst[6] = rl;																	// Rls
				pDst[7] = rr;																	// Rrs
			}
		}

		snd_p += linearCount << 1;
		snd_rp += linearCount << 1;
		if ( snd_cp )
		{
			snd_cp += linearCount << 1;
		}
		lpaintedtime += linearCount;
	}
}


void CAudioDeviceAudioQueue::TransferSamples( int end )
{
	int64 lpaintedtime = g_paintedtime;
	int64 endtime = end;

	if ( !m_sndBuffers )
		return;

	if ( m_bSurround && m_deviceChannels > 2 )
	{
		TransferSurround16( PAINTBUFFER, REARPAINTBUFFER, CENTERPAINTBUFFER, lpaintedtime, endtime );
	}
	else
	{
		S_TransferStereo16( m_sndBuffers, PAINTBUFFER, lpaintedtime, endtime );
	}
}


void CAudioDeviceAudioQueue::StopAllSounds( void )
{
	m_bSoundsShutdown = true;
	m_bRunning = 0;
	if ( m_Queue )
	{
		AudioQueueStop( m_Queue, true );
	}
}


void OnSndSurroundCvarChanged2( IConVar *pVar, const char *pOldString, float flOldValue )
{
	(void)pOldString;

	// If the old value is -1, we're setting this from the detect routine for the first time.
	if ( flOldValue == -1 )
		return;

	ConVarRef var( pVar );
	const char *speakerConfigDesc = "";
	int newSpeakerConfig = NormalizeSurroundMode( var.GetInt(), &speakerConfigDesc );

	if ( newSpeakerConfig == g_nOSXSpeakerConfig )
		return;

	g_nOSXSpeakerConfig = newSpeakerConfig;
	Msg( "Speaker configuration has been changed to %s.\n", speakerConfigDesc );

	if ( g_pSoundServices )
	{
		g_pSoundServices->RestartSoundSystem();
	}
}

void OnSndSurroundLegacyChanged2( IConVar *pVar, const char *pOldString, float flOldValue )
{
	(void)pVar;
	(void)pOldString;
	(void)flOldValue;
}
