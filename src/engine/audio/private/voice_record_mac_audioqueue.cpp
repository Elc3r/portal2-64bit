//========= Copyright 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//
// This module implements the voice record and compression functions 

#include <Carbon/Carbon.h>
#include <AudioUnit/AudioUnit.h>
#include <AudioToolbox/AudioToolbox.h>

#include "tier0/platform.h"
#include "tier0/threadtools.h"
#include "ivoicerecord.h"


#define kNumSecAudioBuffer	1.0f

int Voice_SamplesPerSec();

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
	
	// Initialize. The format of the data we expect from the provider is
	// 8-bit signed mono at the specified sample rate.
	virtual bool		Init();
	
	virtual void		Idle();
	
	// Get the most recent N samples.
	virtual int			GetRecordedData(short *pOut, int nSamplesWanted );
	
	AudioUnit GetAudioUnit() { return m_AudioUnit; }
	void RenderBuffer( const short *pszBuf, int nSamples );
	bool BRecording() { return m_bRecordingAudio; }
	void ClearThreadHandle() { m_hThread = NULL; }
private:
	bool				InitalizeInterfaces();	// Initialize the openal capture buffers and other interfaces
	void				ReleaseInterfaces();	// Release openal buffers and other interfaces
	void				ClearInterfaces();				// Clear members.
	
	
private:
	AudioUnit m_AudioUnit;
	char *m_SampleBuffer;
	int m_SampleBufferSize;
	int m_nSampleRate;
	int m_nRecorderRate;
	bool m_bRecordingAudio;
	ThreadHandle_t m_hThread;

	CInterlockedUInt m_SampleBufferReadPos;
	CInterlockedUInt m_SampleBufferWritePos;
};



VoiceRecord_AudioQueue::VoiceRecord_AudioQueue() :
m_nSampleRate( 0 ), m_AudioUnit( NULL ), m_SampleBufferSize(0), m_SampleBuffer(NULL),
m_SampleBufferReadPos(0), m_SampleBufferWritePos(0), m_bRecordingAudio(false), m_hThread( NULL )
{	
	ClearInterfaces();
	m_nSampleRate = Voice_SamplesPerSec();
	Init();
}


VoiceRecord_AudioQueue::~VoiceRecord_AudioQueue()
{
	ReleaseInterfaces();
	if ( m_hThread )
		ReleaseThreadHandle( m_hThread );
	m_hThread = NULL;
}


void VoiceRecord_AudioQueue::Release()
{
	ReleaseInterfaces();
}

uintp StartAudio( void *pRecorder )
{
	VoiceRecord_AudioQueue *vr = (VoiceRecord_AudioQueue *)pRecorder;
	if ( vr )
	{
		AudioOutputUnitStart( vr->GetAudioUnit() );
		vr->ClearThreadHandle();
	}
	return 0;
}

bool VoiceRecord_AudioQueue::RecordStart()
{
	if ( !m_AudioUnit )
		return false;
	
	if ( m_hThread )
		return true;
	
	m_hThread = CreateSimpleThread( StartAudio, this );

	m_SampleBufferReadPos = m_SampleBufferWritePos = 0;

	m_bRecordingAudio = true;
//	printf( "AudioOutputUnitStart\n" );
	return m_hThread != NULL;
}


void VoiceRecord_AudioQueue::RecordStop()
{
	// Stop capturing.
	if ( m_AudioUnit && m_bRecordingAudio )
	{
		AudioOutputUnitStop( m_AudioUnit );
//		printf( "AudioOutputUnitStop\n" );
	}

	m_SampleBufferReadPos = m_SampleBufferWritePos = 0;
	m_bRecordingAudio = false;
}

static OSStatus recordingCallback(void *inRefCon, AudioUnitRenderActionFlags *ioActionFlags, const AudioTimeStamp *inTimeStamp, 
                                  UInt32 inBusNumber, UInt32 inNumberFrames, AudioBufferList *ioData) 
{	
	VoiceRecord_AudioQueue *vr = (VoiceRecord_AudioQueue *)inRefCon;
	if ( !vr->BRecording() )
		return noErr;
	
	AudioBufferList list;
	
	// AudioUnitRender can only take 1 buffer that needs to be large enough for all samples, so we need to then copy
	// it into our circular buffer
	list.mNumberBuffers = 1;
	list.mBuffers[0].mData = NULL;
	list.mBuffers[0].mDataByteSize = 0;//sizeof(szRenderBuffer);
	list.mBuffers[0].mNumberChannels = 1;
		
	//printf( "%f %d %d %d sample rate:%g\n", Plat_FloatTime(), (int)inBusNumber, (int)inTimeStamp->mSampleTime, (int)*ioActionFlags, audioFormat.mSampleRate  );
	
	OSStatus err = AudioUnitRender( vr->GetAudioUnit(), ioActionFlags, inTimeStamp, 1, inNumberFrames, &list );
	if ( err == noErr )
		vr->RenderBuffer( (short *)list.mBuffers[0].mData, list.mBuffers[0].mDataByteSize/sizeof(short) );
	else 
	{
		DevMsg( "VoiceRecord_AudioQueue RecordingCallback err %d\n", (int)err );
	}

	return err;
}

void VoiceRecord_AudioQueue::RenderBuffer( const short *pszBuf, int nSamples )
{
	int samplePos = m_SampleBufferWritePos;
	int samplePosBefore = samplePos;
	int readPos = m_SampleBufferReadPos;
	bool bBeforeRead = false;
	if ( samplePos <  readPos )
		bBeforeRead = true;
	short *pOut = (short *)(m_SampleBuffer + samplePos);
	// need to downsample from our 44100 input rate to 11025 output
	for ( int i = 0; i < nSamples; i+=4 )
	{
		*pOut = (( (int)pszBuf[0] + pszBuf[1] + pszBuf[2] + pszBuf[3] ) /4 );
		pOut++;
		samplePos+=2;
		if ( samplePos > m_SampleBufferSize )
		{
			samplePos = 0;
			pOut = (short *)m_SampleBuffer;
		}
			
		pszBuf+= 4;		
	}
	m_SampleBufferWritePos = samplePos%m_SampleBufferSize;
	if ( (bBeforeRead && samplePos > readPos) )
	{
		m_SampleBufferReadPos = (readPos+m_SampleBufferSize/2)%m_SampleBufferSize; // if we crossed the read pointer then bump it forward
		//printf( "Crossed %d %d (%d)\n", (int)samplePosBefore, (int)samplePos, readPos );
	}
}


bool VoiceRecord_AudioQueue::InitalizeInterfaces()
{	
	//printf( "Initializing audio queue recorder\n" );
	// Describe audio component
	ComponentDescription desc;
	desc.componentType = kAudioUnitType_Output;
	desc.componentSubType = kAudioUnitSubType_HALOutput;
	desc.componentManufacturer = kAudioUnitManufacturer_Apple;
    desc.componentFlags = 0;
    desc.componentFlagsMask = 0;
	
	Component comp = FindNextComponent(NULL, &desc);
    if (comp == NULL) 
		return false;
	
	OSStatus status = OpenAComponent(comp, &m_AudioUnit);  
	if ( status != noErr )
		return false;

	// Enable IO for recording
	UInt32 flag = 1;
	status = AudioUnitSetProperty( m_AudioUnit, kAudioOutputUnitProperty_EnableIO, kAudioUnitScope_Input, 
								  1, &flag, sizeof(flag));
	if ( status != noErr )
		return false;

	flag = 0;
	status = AudioUnitSetProperty( m_AudioUnit,kAudioOutputUnitProperty_EnableIO, kAudioUnitScope_Output, 
						 0, &flag,sizeof(flag));
	if ( status != noErr )
		return false;

	UInt32 size = sizeof(AudioDeviceID);	
    AudioDeviceID inputDevice;
    status = AudioHardwareGetProperty(kAudioHardwarePropertyDefaultInputDevice,&size, &inputDevice);
	if ( status != noErr )
		return false;

    status =AudioUnitSetProperty( m_AudioUnit, kAudioOutputUnitProperty_CurrentDevice,  kAudioUnitScope_Global, 
							  0,  &inputDevice, sizeof(inputDevice));
	if ( status != noErr )
		return false;

	// Describe format
	AudioStreamBasicDescription audioFormat;
	audioFormat.mSampleRate			= (double)44100; // audio unit only supports 44100 khz output from mic's, we need to downsample in code
	audioFormat.mFormatID			= kAudioFormatLinearPCM;
	audioFormat.mFormatFlags		= kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
    audioFormat.mBytesPerPacket   = 2; // 16-bit samples * 1 channels
    audioFormat.mFramesPerPacket  = 1;
    audioFormat.mBytesPerFrame    = 2; // 16-bit samples * 1 channels
    audioFormat.mChannelsPerFrame = 1;
    audioFormat.mBitsPerChannel   = 16;
    audioFormat.mReserved         = 0;
	
	// Apply format
	status = AudioUnitSetProperty( m_AudioUnit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 
								  1, &audioFormat, sizeof(audioFormat) );
	if ( status != noErr )
		return false;
	
	status = AudioUnitSetProperty( m_AudioUnit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 
								  0, &audioFormat, sizeof(audioFormat) );
	if ( status != noErr )
		return false;
	
	// Set input callback
	AURenderCallbackStruct callbackStruct;
	callbackStruct.inputProc = recordingCallback;
	callbackStruct.inputProcRefCon = this;
	status = AudioUnitSetProperty( m_AudioUnit, kAudioOutputUnitProperty_SetInputCallback, kAudioUnitScope_Global, 
								  0,  &callbackStruct, sizeof(callbackStruct) );
	if ( status != noErr )
		return false;
	
	UInt32 propertySize = sizeof (audioFormat);
	AudioUnitGetProperty( m_AudioUnit,kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output,
						  1, &audioFormat, &propertySize);
	m_nRecorderRate = audioFormat.mSampleRate;

	if (m_nSampleRate != 11025 && m_nRecorderRate != 44100 )
	{
		DevWarning( "Voice record only supports 11025hz output and 44100khz input from Mic data\n" );
		return false;
	}

	m_SampleBufferReadPos = m_SampleBufferWritePos = 0;
	m_SampleBufferSize = ceil( kNumSecAudioBuffer * m_nSampleRate * audioFormat.mBytesPerPacket );
	m_SampleBuffer = (char *)malloc( m_SampleBufferSize ); 
	memset( m_SampleBuffer, 0x0, m_SampleBufferSize );

	DevMsg( "Initialized AudioQueue record interface\n" );
	return true;
}

bool VoiceRecord_AudioQueue::Init()
{
	// Re-initialize the capture buffer if neccesary (shouldn't be)
	if ( !m_AudioUnit )
	{
		InitalizeInterfaces();
	}

	m_SampleBufferReadPos = m_SampleBufferWritePos = 0;
	
	//printf( "VoiceRecord_AudioQueue::Init()\n" );
	// Initialise
	OSStatus status = AudioUnitInitialize( m_AudioUnit );
	if ( status != noErr )
		return false;	
	
	return true;
}


void VoiceRecord_AudioQueue::ReleaseInterfaces()
{
	AudioOutputUnitStop( m_AudioUnit );
	AudioUnitUninitialize( m_AudioUnit );
}


void VoiceRecord_AudioQueue::ClearInterfaces()
{
	m_AudioUnit = NULL;
	m_SampleBufferReadPos = m_SampleBufferWritePos = 0;
	if ( m_SampleBuffer )
		free( m_SampleBuffer );
	m_SampleBuffer = NULL;
}


void VoiceRecord_AudioQueue::Idle()
{
}


int VoiceRecord_AudioQueue::GetRecordedData(short *pOut, int nSamples )
{
	if ( !m_SampleBuffer )
		return 0;
	
	int cbSamples = nSamples*2; // convert to bytes
	int writePos = m_SampleBufferWritePos;
	int readPos = m_SampleBufferReadPos;
	
	int nOutstandingSamples = ( writePos - readPos );
	if ( readPos > writePos ) // writing has wrapped around
	{
		nOutstandingSamples = writePos + ( m_SampleBufferSize - readPos );
	}
	
	if ( !nOutstandingSamples ) 
		return 0;

	if ( nOutstandingSamples < cbSamples )
		cbSamples = nOutstandingSamples; // clamp to the number of samples we have available
	
	memcpy( (char *)pOut, m_SampleBuffer + readPos, MIN( cbSamples, m_SampleBufferSize - readPos ) );
	if ( cbSamples > ( m_SampleBufferSize - readPos ) )
	{
		int offset = m_SampleBufferSize - readPos;
		cbSamples -= offset;
		readPos = 0;
		memcpy( (char *)pOut + offset, m_SampleBuffer, cbSamples );
	}
	readPos+=cbSamples;
	m_SampleBufferReadPos = readPos%m_SampleBufferSize;
	//printf( "Returning %d samples, %d %d (%d)\n", cbSamples/2, (int)m_SampleBufferReadPos, (int)m_SampleBufferWritePos, m_SampleBufferSize );
	return cbSamples/2;
}


VoiceRecord_AudioQueue g_AudioQueueVoiceRecord;
IVoiceRecord* CreateVoiceRecord_AudioQueue(int sampleRate)
{
	if( g_AudioQueueVoiceRecord.Init() )
	{
		return &g_AudioQueueVoiceRecord;
	}
	else
	{
		g_AudioQueueVoiceRecord.Release();
		return NULL;
	}
}
