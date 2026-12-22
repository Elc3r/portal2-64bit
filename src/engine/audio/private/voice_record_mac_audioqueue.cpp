//========= Copyright 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
// $NoKeywords: $
//
//=============================================================================//
// This module implements the voice record and capture functions on macOS.

#include <AudioUnit/AudioUnit.h>
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>

#include <cmath>
#include <cstdlib>
#include <cstring>

#include "tier0/platform.h"
#include "tier0/threadtools.h"
#include "ivoicerecord.h"

#define kNumSecAudioBuffer	1.0f

int Voice_SamplesPerSec();

namespace
{

const OSStatus kNoMoreConverterInputData = 'nmid';

struct ConverterInputContext_t
{
	const uint8 *m_pData;
	UInt32 m_nBytesRemaining;
	UInt32 m_nBytesPerFrame;
	UInt32 m_nChannels;
};

static OSStatus VoiceConverterInputProc(
	AudioConverterRef inAudioConverter,
	UInt32 *ioNumberDataPackets,
	AudioBufferList *ioData,
	AudioStreamPacketDescription **outDataPacketDescription,
	void *inUserData )
{
	(void)inAudioConverter;
	(void)outDataPacketDescription;

	ConverterInputContext_t *pCtx = static_cast<ConverterInputContext_t *>( inUserData );
	if ( !pCtx || pCtx->m_nBytesRemaining < pCtx->m_nBytesPerFrame )
	{
		*ioNumberDataPackets = 0;
		ioData->mBuffers[0].mData = NULL;
		ioData->mBuffers[0].mDataByteSize = 0;
		return kNoMoreConverterInputData;
	}

	UInt32 availFrames = pCtx->m_nBytesRemaining / pCtx->m_nBytesPerFrame;
	UInt32 framesToSupply = ( *ioNumberDataPackets < availFrames ) ? *ioNumberDataPackets : availFrames;
	UInt32 bytesToSupply = framesToSupply * pCtx->m_nBytesPerFrame;

	ioData->mBuffers[0].mNumberChannels = pCtx->m_nChannels;
	ioData->mBuffers[0].mData = const_cast<uint8 *>( pCtx->m_pData );
	ioData->mBuffers[0].mDataByteSize = bytesToSupply;
	*ioNumberDataPackets = framesToSupply;

	pCtx->m_pData += bytesToSupply;
	pCtx->m_nBytesRemaining -= bytesToSupply;
	return noErr;
}

} // namespace

// ------------------------------------------------------------------------------
// VoiceRecord_AudioQueue
// ------------------------------------------------------------------------------

class VoiceRecord_AudioQueue : public IVoiceRecord
{
public:
	VoiceRecord_AudioQueue();
	virtual	~VoiceRecord_AudioQueue();

	// IVoiceRecord.
	virtual void		Release();

	virtual bool		RecordStart();
	virtual void		RecordStop();

	// Initialize for 16-bit signed mono capture at the specified sample rate.
	virtual bool		Init( int sampleRate );

	virtual void		Idle();

	// Get the most recent N samples.
	virtual int			GetRecordedData( short *pOut, int nSamplesWanted );

	AudioUnit			GetAudioUnit() const { return m_AudioUnit; }
	UInt32				GetRecorderChannels() const { return m_nRecorderChannels; }
	UInt32				GetBytesPerFrame() const { return m_nBytesPerFrame; }
	void				*EnsureRenderBuffer( UInt32 nBytesNeeded );
	void				RenderBuffer( const short *pSamples, int nFrames );
	bool				BRecording() const { return m_bRecordingAudio != 0; }
	void				StartAudioThreadProc();

private:
	bool				InitializeInterfaces();
	void				ReleaseInterfaces();
	void				ClearInterfaces();
	void				JoinStartThread();
	void				ResetSampleBuffer();
	void				PushConvertedSamples( const short *pSamples, int nSamples );

private:
	AudioUnit			m_AudioUnit;
	AudioConverterRef	m_AudioConverter;
	bool				m_bAudioUnitInitialized;

	short				*m_pSampleBuffer;
	int					m_nSampleBufferCapacity;
	int					m_nReadIndex;
	int					m_nWriteIndex;
	int					m_nAvailableSamples;

	uint8				*m_pRenderBuffer;
	UInt32				m_nRenderBufferBytes;

	short				*m_pConvertBuffer;
	UInt32				m_nConvertBufferFrames;

	int					m_nSampleRate;
	double				m_flRecorderRate;
	UInt32				m_nRecorderChannels;
	UInt32				m_nBytesPerFrame;

	CInterlockedInt		m_bRecordingAudio;
	CInterlockedInt		m_bStopRequested;
	ThreadHandle_t		m_hThread;

	CThreadMutex		m_StartStopMutex;
	CThreadFastMutex	m_BufferMutex;
};


VoiceRecord_AudioQueue::VoiceRecord_AudioQueue()
	: m_AudioUnit( NULL )
	, m_AudioConverter( NULL )
	, m_bAudioUnitInitialized( false )
	, m_pSampleBuffer( NULL )
	, m_nSampleBufferCapacity( 0 )
	, m_nReadIndex( 0 )
	, m_nWriteIndex( 0 )
	, m_nAvailableSamples( 0 )
	, m_pRenderBuffer( NULL )
	, m_nRenderBufferBytes( 0 )
	, m_pConvertBuffer( NULL )
	, m_nConvertBufferFrames( 0 )
	, m_nSampleRate( 0 )
	, m_flRecorderRate( 0.0 )
	, m_nRecorderChannels( 1 )
	, m_nBytesPerFrame( sizeof( short ) )
	, m_bRecordingAudio( 0 )
	, m_bStopRequested( 0 )
	, m_hThread( NULL )
{
}


VoiceRecord_AudioQueue::~VoiceRecord_AudioQueue()
{
	ReleaseInterfaces();
}


void VoiceRecord_AudioQueue::Release()
{
	delete this;
}


static uintp StartAudio( void *pRecorder )
{
	VoiceRecord_AudioQueue *vr = static_cast<VoiceRecord_AudioQueue *>( pRecorder );
	if ( vr )
	{
		vr->StartAudioThreadProc();
	}
	return 0;
}


void VoiceRecord_AudioQueue::StartAudioThreadProc()
{
	AUTO_LOCK( m_StartStopMutex );
	if ( m_bStopRequested != 0 || !m_AudioUnit )
		return;

	OSStatus err = AudioOutputUnitStart( m_AudioUnit );
	if ( err != noErr )
	{
		DevWarning( "VoiceRecord_AudioQueue: AudioOutputUnitStart failed (%d)\n", (int)err );
		m_bRecordingAudio = 0;
	}
}


void VoiceRecord_AudioQueue::JoinStartThread()
{
	if ( m_hThread )
	{
		ThreadJoin( m_hThread );
		ReleaseThreadHandle( m_hThread );
		m_hThread = NULL;
	}
}


void VoiceRecord_AudioQueue::ResetSampleBuffer()
{
	AUTO_LOCK( m_BufferMutex );
	m_nReadIndex = 0;
	m_nWriteIndex = 0;
	m_nAvailableSamples = 0;
}


bool VoiceRecord_AudioQueue::RecordStart()
{
	if ( !m_AudioUnit || !m_bAudioUnitInitialized )
		return false;

	if ( m_bRecordingAudio != 0 )
		return true;

	// Reap any previous start thread before launching a new one.
	JoinStartThread();

	ResetSampleBuffer();
	if ( m_AudioConverter )
	{
		AudioConverterReset( m_AudioConverter );
	}

	m_bStopRequested = 0;
	m_bRecordingAudio = 1;

	m_hThread = CreateSimpleThread( StartAudio, this );
	if ( !m_hThread )
	{
		m_bRecordingAudio = 0;
		return false;
	}

	return true;
}


void VoiceRecord_AudioQueue::RecordStop()
{
	m_bRecordingAudio = 0;
	m_bStopRequested = 1;

	// Ensure any in-flight AudioOutputUnitStart completes and release the thread handle.
	JoinStartThread();

	if ( m_AudioUnit )
	{
		AudioOutputUnitStop( m_AudioUnit );
	}

	ResetSampleBuffer();
}


void *VoiceRecord_AudioQueue::EnsureRenderBuffer( UInt32 nBytesNeeded )
{
	if ( nBytesNeeded == 0 )
		return NULL;

	if ( nBytesNeeded > m_nRenderBufferBytes )
	{
		uint8 *pNewBuf = static_cast<uint8 *>( realloc( m_pRenderBuffer, nBytesNeeded ) );
		if ( !pNewBuf )
			return NULL;

		m_pRenderBuffer = pNewBuf;
		m_nRenderBufferBytes = nBytesNeeded;
	}

	return m_pRenderBuffer;
}


static OSStatus recordingCallback(
	void *inRefCon,
	AudioUnitRenderActionFlags *ioActionFlags,
	const AudioTimeStamp *inTimeStamp,
	UInt32 inBusNumber,
	UInt32 inNumberFrames,
	AudioBufferList *ioData )
{
	(void)inBusNumber;
	(void)ioData;

	VoiceRecord_AudioQueue *vr = static_cast<VoiceRecord_AudioQueue *>( inRefCon );
	if ( !vr || !vr->BRecording() || inNumberFrames == 0 )
		return noErr;

	AudioUnit audioUnit = vr->GetAudioUnit();
	if ( !audioUnit )
		return noErr;

	UInt32 bytesPerFrame = vr->GetBytesPerFrame();
	UInt32 bytesNeeded = inNumberFrames * bytesPerFrame;
	void *pRenderBuf = vr->EnsureRenderBuffer( bytesNeeded );
	if ( !pRenderBuf )
		return kAudio_MemFullError;

	AudioBufferList list;
	list.mNumberBuffers = 1;
	list.mBuffers[0].mNumberChannels = vr->GetRecorderChannels();
	list.mBuffers[0].mData = pRenderBuf;
	list.mBuffers[0].mDataByteSize = bytesNeeded;

	OSStatus err = AudioUnitRender( audioUnit, ioActionFlags, inTimeStamp, 1, inNumberFrames, &list );
	if ( err == noErr )
	{
		if ( list.mBuffers[0].mData && list.mBuffers[0].mDataByteSize >= bytesPerFrame )
		{
			int nRenderedFrames = static_cast<int>( list.mBuffers[0].mDataByteSize / bytesPerFrame );
			vr->RenderBuffer( static_cast<const short *>( list.mBuffers[0].mData ), nRenderedFrames );
		}
	}
	else
	{
		DevMsg( "VoiceRecord_AudioQueue RecordingCallback err %d\n", (int)err );
	}

	return err;
}


void VoiceRecord_AudioQueue::PushConvertedSamples( const short *pSamples, int nSamples )
{
	if ( !pSamples || nSamples <= 0 || !m_pSampleBuffer || m_nSampleBufferCapacity <= 0 )
		return;

	AUTO_LOCK( m_BufferMutex );

	if ( nSamples >= m_nSampleBufferCapacity )
	{
		// Keep only the most recent m_nSampleBufferCapacity samples.
		const short *pTail = pSamples + ( nSamples - m_nSampleBufferCapacity );
		memcpy( m_pSampleBuffer, pTail, static_cast<size_t>( m_nSampleBufferCapacity ) * sizeof( short ) );
		m_nReadIndex = 0;
		m_nWriteIndex = 0;
		m_nAvailableSamples = m_nSampleBufferCapacity;
		return;
	}

	int nFirstChunk = m_nSampleBufferCapacity - m_nWriteIndex;
	if ( nFirstChunk > nSamples )
		nFirstChunk = nSamples;

	memcpy( m_pSampleBuffer + m_nWriteIndex, pSamples, static_cast<size_t>( nFirstChunk ) * sizeof( short ) );

	int nSecondChunk = nSamples - nFirstChunk;
	if ( nSecondChunk > 0 )
	{
		memcpy( m_pSampleBuffer, pSamples + nFirstChunk, static_cast<size_t>( nSecondChunk ) * sizeof( short ) );
	}

	m_nWriteIndex = ( m_nWriteIndex + nSamples ) % m_nSampleBufferCapacity;

	if ( m_nAvailableSamples + nSamples > m_nSampleBufferCapacity )
	{
		// Buffer overflow: advance read pointer to oldest retained sample.
		m_nReadIndex = m_nWriteIndex;
		m_nAvailableSamples = m_nSampleBufferCapacity;
	}
	else
	{
		m_nAvailableSamples += nSamples;
	}
}


void VoiceRecord_AudioQueue::RenderBuffer( const short *pSamples, int nFrames )
{
	if ( !pSamples || nFrames <= 0 || !m_pSampleBuffer )
		return;

	if ( !m_AudioConverter )
	{
		// Native format already matches target mono PCM sample rate.
		PushConvertedSamples( pSamples, nFrames );
		return;
	}

	if ( !m_pConvertBuffer || m_nConvertBufferFrames == 0 )
		return;

	ConverterInputContext_t ctx;
	ctx.m_pData = reinterpret_cast<const uint8 *>( pSamples );
	ctx.m_nBytesRemaining = static_cast<UInt32>( nFrames ) * m_nBytesPerFrame;
	ctx.m_nBytesPerFrame = m_nBytesPerFrame;
	ctx.m_nChannels = m_nRecorderChannels;

	while ( true )
	{
		AudioBufferList outList;
		outList.mNumberBuffers = 1;
		outList.mBuffers[0].mNumberChannels = 1;
		outList.mBuffers[0].mData = m_pConvertBuffer;
		outList.mBuffers[0].mDataByteSize = m_nConvertBufferFrames * sizeof( short );

		UInt32 outFrames = m_nConvertBufferFrames;
		OSStatus status = AudioConverterFillComplexBuffer(
			m_AudioConverter,
			VoiceConverterInputProc,
			&ctx,
			&outFrames,
			&outList,
			NULL );

		if ( outFrames > 0 )
		{
			PushConvertedSamples( m_pConvertBuffer, static_cast<int>( outFrames ) );
		}

		if ( status == kNoMoreConverterInputData )
			break;

		if ( status != noErr )
		{
			DevMsg( "VoiceRecord_AudioQueue: AudioConverterFillComplexBuffer err %d\n", (int)status );
			break;
		}

		if ( outFrames == 0 )
			break;
	}
}


bool VoiceRecord_AudioQueue::InitializeInterfaces()
{
	AudioComponentDescription desc;
	desc.componentType = kAudioUnitType_Output;
	desc.componentSubType = kAudioUnitSubType_HALOutput;
	desc.componentManufacturer = kAudioUnitManufacturer_Apple;
	desc.componentFlags = 0;
	desc.componentFlagsMask = 0;

	AudioComponent comp = AudioComponentFindNext( NULL, &desc );
	if ( !comp )
		return false;

	OSStatus status = AudioComponentInstanceNew( comp, &m_AudioUnit );
	if ( status != noErr || !m_AudioUnit )
	{
		m_AudioUnit = NULL;
		return false;
	}

	// Enable IO for input bus (element 1) and disable output bus (element 0).
	UInt32 flag = 1;
	status = AudioUnitSetProperty(
		m_AudioUnit,
		kAudioOutputUnitProperty_EnableIO,
		kAudioUnitScope_Input,
		1,
		&flag,
		sizeof( flag ) );
	if ( status != noErr )
		return false;

	flag = 0;
	status = AudioUnitSetProperty(
		m_AudioUnit,
		kAudioOutputUnitProperty_EnableIO,
		kAudioUnitScope_Output,
		0,
		&flag,
		sizeof( flag ) );
	if ( status != noErr )
		return false;

	AudioObjectPropertyAddress propAddr;
	propAddr.mSelector = kAudioHardwarePropertyDefaultInputDevice;
	propAddr.mScope = kAudioObjectPropertyScopeGlobal;
	propAddr.mElement = kAudioObjectPropertyElementMain;

	AudioDeviceID inputDevice = kAudioObjectUnknown;
	UInt32 size = sizeof( inputDevice );
	status = AudioObjectGetPropertyData( kAudioObjectSystemObject, &propAddr, 0, NULL, &size, &inputDevice );
	if ( status != noErr || inputDevice == kAudioObjectUnknown )
		return false;

	status = AudioUnitSetProperty(
		m_AudioUnit,
		kAudioOutputUnitProperty_CurrentDevice,
		kAudioUnitScope_Global,
		0,
		&inputDevice,
		sizeof( inputDevice ) );
	if ( status != noErr )
		return false;

	// Query the hardware input device's native format so we work at any sample rate
	// (48 kHz, 44.1 kHz, 24 kHz, 16 kHz, etc.) rather than hardcoding 44100 Hz.
	AudioStreamBasicDescription hwFormat;
	memset( &hwFormat, 0, sizeof( hwFormat ) );
	UInt32 propSize = sizeof( hwFormat );
	status = AudioUnitGetProperty(
		m_AudioUnit,
		kAudioUnitProperty_StreamFormat,
		kAudioUnitScope_Input,
		1,
		&hwFormat,
		&propSize );
	if ( status != noErr || hwFormat.mSampleRate <= 0.0 || hwFormat.mChannelsPerFrame == 0 )
		return false;

	// Request 16-bit signed packed PCM at the hardware's native sample rate.
	// Prefer mono from AUHAL; fall back to the device's native channel count and let
	// AudioConverter downmix to mono if the device refuses single-channel output.
	AudioStreamBasicDescription captureFormat;
	memset( &captureFormat, 0, sizeof( captureFormat ) );
	captureFormat.mSampleRate = hwFormat.mSampleRate;
	captureFormat.mFormatID = kAudioFormatLinearPCM;
	captureFormat.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
	captureFormat.mFramesPerPacket = 1;
	captureFormat.mChannelsPerFrame = 1;
	captureFormat.mBitsPerChannel = 16;
	captureFormat.mBytesPerFrame = sizeof( short );
	captureFormat.mBytesPerPacket = sizeof( short );

	status = AudioUnitSetProperty(
		m_AudioUnit,
		kAudioUnitProperty_StreamFormat,
		kAudioUnitScope_Output,
		1,
		&captureFormat,
		sizeof( captureFormat ) );
	if ( status != noErr && hwFormat.mChannelsPerFrame > 1 )
	{
		captureFormat.mChannelsPerFrame = hwFormat.mChannelsPerFrame;
		captureFormat.mBytesPerFrame = captureFormat.mChannelsPerFrame * sizeof( short );
		captureFormat.mBytesPerPacket = captureFormat.mBytesPerFrame;
		status = AudioUnitSetProperty(
			m_AudioUnit,
			kAudioUnitProperty_StreamFormat,
			kAudioUnitScope_Output,
			1,
			&captureFormat,
			sizeof( captureFormat ) );
	}
	if ( status != noErr )
		return false;

	propSize = sizeof( captureFormat );
	status = AudioUnitGetProperty(
		m_AudioUnit,
		kAudioUnitProperty_StreamFormat,
		kAudioUnitScope_Output,
		1,
		&captureFormat,
		&propSize );
	if ( status != noErr || captureFormat.mSampleRate <= 0.0 || captureFormat.mChannelsPerFrame == 0 || captureFormat.mBytesPerFrame == 0 )
		return false;

	m_flRecorderRate = captureFormat.mSampleRate;
	m_nRecorderChannels = captureFormat.mChannelsPerFrame;
	m_nBytesPerFrame = captureFormat.mBytesPerFrame;

	// Build an AudioConverter whenever the hardware rate or channel count differs
	// from the engine's requested mono voice sample rate.
	if ( fabs( m_flRecorderRate - static_cast<double>( m_nSampleRate ) ) > 0.5 || m_nRecorderChannels != 1 )
	{
		AudioStreamBasicDescription outputFormat;
		memset( &outputFormat, 0, sizeof( outputFormat ) );
		outputFormat.mSampleRate = static_cast<double>( m_nSampleRate );
		outputFormat.mFormatID = kAudioFormatLinearPCM;
		outputFormat.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
		outputFormat.mFramesPerPacket = 1;
		outputFormat.mChannelsPerFrame = 1;
		outputFormat.mBitsPerChannel = 16;
		outputFormat.mBytesPerFrame = sizeof( short );
		outputFormat.mBytesPerPacket = sizeof( short );

		status = AudioConverterNew( &captureFormat, &outputFormat, &m_AudioConverter );
		if ( status != noErr || !m_AudioConverter )
		{
			m_AudioConverter = NULL;
			DevWarning( "VoiceRecord_AudioQueue: AudioConverterNew failed (%d) for %.0f Hz (%u ch) -> %d Hz mono\n",
				(int)status, m_flRecorderRate, (unsigned)m_nRecorderChannels, m_nSampleRate );
			return false;
		}
	}

	// Pre-allocate render and converter buffers to avoid allocations on the realtime audio thread.
	UInt32 maxFramesPerSlice = 4096;
	UInt32 maxFramesSize = sizeof( maxFramesPerSlice );
	if ( AudioUnitGetProperty( m_AudioUnit, kAudioUnitProperty_MaximumFramesPerSlice,
			kAudioUnitScope_Global, 0, &maxFramesPerSlice, &maxFramesSize ) != noErr || maxFramesPerSlice < 4096 )
	{
		maxFramesPerSlice = 4096;
	}

	m_nRenderBufferBytes = maxFramesPerSlice * m_nBytesPerFrame;
	m_pRenderBuffer = static_cast<uint8 *>( malloc( m_nRenderBufferBytes ) );
	if ( !m_pRenderBuffer )
		return false;

	m_nConvertBufferFrames = 4096;
	m_pConvertBuffer = static_cast<short *>( malloc( static_cast<size_t>( m_nConvertBufferFrames ) * sizeof( short ) ) );
	if ( !m_pConvertBuffer )
		return false;

	m_nSampleBufferCapacity = static_cast<int>( ceil( kNumSecAudioBuffer * m_nSampleRate ) );
	if ( m_nSampleBufferCapacity < 1024 )
		m_nSampleBufferCapacity = 1024;

	m_pSampleBuffer = static_cast<short *>( calloc( static_cast<size_t>( m_nSampleBufferCapacity ), sizeof( short ) ) );
	if ( !m_pSampleBuffer )
		return false;

	ResetSampleBuffer();

	// Set input callback last so buffers and converter are ready before any callback can fire.
	AURenderCallbackStruct callbackStruct;
	callbackStruct.inputProc = recordingCallback;
	callbackStruct.inputProcRefCon = this;
	status = AudioUnitSetProperty(
		m_AudioUnit,
		kAudioOutputUnitProperty_SetInputCallback,
		kAudioUnitScope_Global,
		0,
		&callbackStruct,
		sizeof( callbackStruct ) );
	if ( status != noErr )
		return false;

	DevMsg( "Initialized macOS voice capture: %.0f Hz (%u ch) -> %d Hz mono\n",
		m_flRecorderRate, (unsigned)m_nRecorderChannels, m_nSampleRate );
	return true;
}


bool VoiceRecord_AudioQueue::Init( int sampleRate )
{
	ReleaseInterfaces();

	m_nSampleRate = ( sampleRate > 0 ) ? sampleRate : Voice_SamplesPerSec();
	if ( m_nSampleRate <= 0 )
		return false;

	if ( !InitializeInterfaces() )
	{
		ReleaseInterfaces();
		return false;
	}

	OSStatus status = AudioUnitInitialize( m_AudioUnit );
	if ( status != noErr )
	{
		DevWarning( "VoiceRecord_AudioQueue: AudioUnitInitialize failed (%d)\n", (int)status );
		ReleaseInterfaces();
		return false;
	}

	m_bAudioUnitInitialized = true;
	return true;
}


void VoiceRecord_AudioQueue::ReleaseInterfaces()
{
	RecordStop();

	if ( m_AudioUnit )
	{
		if ( m_bAudioUnitInitialized )
		{
			AudioUnitUninitialize( m_AudioUnit );
			m_bAudioUnitInitialized = false;
		}
		AudioComponentInstanceDispose( m_AudioUnit );
		m_AudioUnit = NULL;
	}

	if ( m_AudioConverter )
	{
		AudioConverterDispose( m_AudioConverter );
		m_AudioConverter = NULL;
	}

	ClearInterfaces();
}


void VoiceRecord_AudioQueue::ClearInterfaces()
{
	AUTO_LOCK( m_BufferMutex );

	m_nReadIndex = 0;
	m_nWriteIndex = 0;
	m_nAvailableSamples = 0;
	m_nSampleBufferCapacity = 0;

	if ( m_pSampleBuffer )
	{
		free( m_pSampleBuffer );
		m_pSampleBuffer = NULL;
	}

	if ( m_pRenderBuffer )
	{
		free( m_pRenderBuffer );
		m_pRenderBuffer = NULL;
	}
	m_nRenderBufferBytes = 0;

	if ( m_pConvertBuffer )
	{
		free( m_pConvertBuffer );
		m_pConvertBuffer = NULL;
	}
	m_nConvertBufferFrames = 0;
}


void VoiceRecord_AudioQueue::Idle()
{
}


int VoiceRecord_AudioQueue::GetRecordedData( short *pOut, int nSamplesWanted )
{
	if ( !pOut || nSamplesWanted <= 0 || !m_pSampleBuffer || m_nSampleBufferCapacity <= 0 )
		return 0;

	AUTO_LOCK( m_BufferMutex );

	if ( m_nAvailableSamples <= 0 )
		return 0;

	// Honor IVoiceRecord contract: if more samples are available than requested,
	// discard the oldest ones and return the most recent nSamplesWanted samples.
	if ( m_nAvailableSamples > nSamplesWanted )
	{
		int nDiscard = m_nAvailableSamples - nSamplesWanted;
		m_nReadIndex = ( m_nReadIndex + nDiscard ) % m_nSampleBufferCapacity;
		m_nAvailableSamples -= nDiscard;
	}

	int nToCopy = m_nAvailableSamples;
	int nFirstChunk = m_nSampleBufferCapacity - m_nReadIndex;
	if ( nFirstChunk > nToCopy )
		nFirstChunk = nToCopy;

	memcpy( pOut, m_pSampleBuffer + m_nReadIndex, static_cast<size_t>( nFirstChunk ) * sizeof( short ) );

	int nSecondChunk = nToCopy - nFirstChunk;
	if ( nSecondChunk > 0 )
	{
		memcpy( pOut + nFirstChunk, m_pSampleBuffer, static_cast<size_t>( nSecondChunk ) * sizeof( short ) );
	}

	m_nReadIndex = ( m_nReadIndex + nToCopy ) % m_nSampleBufferCapacity;
	m_nAvailableSamples -= nToCopy;

	return nToCopy;
}


IVoiceRecord *CreateVoiceRecord_AudioQueue( int sampleRate )
{
	VoiceRecord_AudioQueue *pRecord = new VoiceRecord_AudioQueue();
	if ( pRecord && pRecord->Init( sampleRate ) )
	{
		return pRecord;
	}

	if ( pRecord )
	{
		pRecord->Release();
	}

	return NULL;
}
