//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef MSGPROTOBUF_H
#define MSGPROTOBUF_H
#ifdef _WIN32
#pragma once
#endif

#include "msgbase.h"
#include "gcmsg.h"
#include "tier0/tslist.h"

// eliminates a conflict with TYPE_BOOL in OSX
#ifdef TYPE_BOOL
#undef TYPE_BOOL
#endif

#pragma warning(push)
#pragma warning( disable:4512 )
#include <tier0/valve_minmax_off.h>
#include "steammessages.pb.h"
#include <tier0/valve_minmax_on.h>
#pragma warning(pop)

#include "tier0/memdbgon.h"

namespace GCSDK
{

//-----------------------------------------------------------------------------
// CProtoBufNetPacket
// Thin wrapper around raw CNetPacket which implements our IMsgNetPacket interface.
//-----------------------------------------------------------------------------
class CProtoBufNetPacket : public IMsgNetPacket
{
public:
	CProtoBufNetPacket( CNetPacket *pNetPacket, const CSteamID & steamID, MsgType_t msgType )
		: m_msgType( msgType ), m_steamID( steamID )
	{
#ifdef VALVE_BIG_ENDIAN
		ProtoBufMsgHeader_t * pHdr = (ProtoBufMsgHeader_t *)pNetPacket->PubData();
		pHdr->m_EMsgFlagged = LittleDWord( pHdr->m_EMsgFlagged );
		pHdr->m_cubProtoBufExtHdr = LittleDWord( pHdr->m_cubProtoBufExtHdr );
#endif

		m_pHeader = new CMsgProtoBufHeader();

		// Pull the length of the header out of the packet, but then validate it's not longer than the packet itself (ie, corrupt packet)
		uint32 unLenProtoBufHeader = ((ProtoBufMsgHeader_t*)pNetPacket->PubData())->m_cubProtoBufExtHdr;
		if ( unLenProtoBufHeader <= (int64)pNetPacket->CubData() - (int64)sizeof( ProtoBufMsgHeader_t ) )
		{
			m_pHeader->ParseFromArray( pNetPacket->PubData()+sizeof(ProtoBufMsgHeader_t), unLenProtoBufHeader );
		}
		else
		{
			AssertMsg2( false, "Unparseable protobuf message arrived, emsg=%u, size=%u", GetEMsg(), pNetPacket->CubData() );
		}

		m_pNetPacket = pNetPacket;
		m_pNetPacket->AddRef();
	}

	EMsgFormatType GetEMsgFormatType() const { return k_EMsgFormatTypeProtocolBuffer; }
	CNetPacket *GetCNetPacket() const { return m_pNetPacket; }
	uint8 *PubData() const { return m_pNetPacket->PubData(); }
	uint CubData() const { return m_pNetPacket->CubData(); }

	MsgType_t GetEMsg() const { return m_msgType; }
	JobID_t GetSourceJobID() const { return m_pHeader->job_id_source(); }
	JobID_t GetTargetJobID() const { return m_pHeader->job_id_target(); }
	void SetTargetJobID( JobID_t ulJobID ) { m_pHeader->set_job_id_target( ulJobID ); }

	CSteamID GetSteamID() const { return m_steamID; }
	void SetSteamID( CSteamID steamID ) { m_steamID = steamID; }

	AppId_t GetSourceAppID() const { return m_pHeader->source_app_id(); };
	void SetSourceAppID( AppId_t appId ) { m_pHeader->set_source_app_id( appId ); }

	virtual bool BHasTargetJobName() const { return m_pHeader->has_target_job_name(); }
	virtual const char *GetTargetJobName() const { return m_pHeader->target_job_name().c_str(); }

private:

	virtual ~CProtoBufNetPacket()
	{
		delete m_pHeader;
		m_pNetPacket->Release();
	}

	CNetPacket *m_pNetPacket;
	CMsgProtoBufHeader *m_pHeader;
	CSteamID  m_steamID; 
	MsgType_t m_msgType;
};


//-----------------------------------------------------------------------------
// IProtoBufMsgMemoryPool - Interface to allocation pools for each protobufmsg type
//-----------------------------------------------------------------------------
class IProtoBufMsgMemoryPool
{
public:

	virtual ~IProtoBufMsgMemoryPool() {}

	// Methods that need to be exposed out to examine memory
	virtual uint32 GetEstimatedSize() = 0;
	virtual uint32 GetCount() = 0;
	virtual CUtlString GetName() = 0;
	virtual uint32 GetAllocHitCount() = 0;
	virtual uint32 GetAllocMissCount() = 0;

#ifdef DBGFLAG_VALIDATE
	virtual void Validate( CValidator &validator, const char *pchName ) = 0;
#endif
};


//-----------------------------------------------------------------------------
// CProtoBufMsgMemoryPool - Implementation for allocation pools for protobufmsgs.
// We create one of these per protobuf msg type, created on first construction of
// an object of that type.
//-----------------------------------------------------------------------------
template< typename PB_OBJECT_TYPE > 
class CProtoBufMsgMemoryPool : public IProtoBufMsgMemoryPool
{
public:
	CProtoBufMsgMemoryPool( uint32 unTargetLow, uint32 unTargetHigh )
	{
		m_unTargetCountLow = unTargetLow;
		m_unTargetCountHigh = unTargetHigh;
		m_unEstimatedSize = 0;
		m_unAllocHitCounter = 0;
		m_unAllocMissCounter = 0;
		m_pTSQueueFreeObjects = new CTSQueue< PB_OBJECT_TYPE * >();
	}


	~CProtoBufMsgMemoryPool()
	{
		PB_OBJECT_TYPE *pObject;
		while ( m_pTSQueueFreeObjects->PopItem( &pObject ) )
		{
			Destruct( pObject );
			FreePv( pObject );
		}
		m_pTSQueueFreeObjects->Purge();
		delete m_pTSQueueFreeObjects;
	}

	CUtlString GetName() 
	{ 
		return PB_OBJECT_TYPE::default_instance().GetTypeName().c_str(); 
	}

	uint32 GetEstimatedSize()
	{
		return m_pTSQueueFreeObjects->Count()*m_unEstimatedSize;
	}

	uint32 GetCount() 
	{
		return m_pTSQueueFreeObjects->Count();
	}

	uint32 GetAllocHitCount()
	{
		return m_unAllocHitCounter;
	}

	uint32 GetAllocMissCount()
	{
		return m_unAllocMissCounter;
	}


	PB_OBJECT_TYPE * AllocProtoBufHdr()
	{
		PB_OBJECT_TYPE *pObject;
		if ( !m_pTSQueueFreeObjects->PopItem( &pObject ) || !pObject )
		{
			++m_unAllocMissCounter;
			pObject = (PB_OBJECT_TYPE *)malloc( sizeof( PB_OBJECT_TYPE ) );
			Construct( pObject );
		}
		else
		{
			++m_unAllocHitCounter;
			bool bFreeAnother = false;
			uint32 unCount = m_pTSQueueFreeObjects->Count();

			// We'll free an extra cached msg every alloc if we are over the higher limit, and every 6th if we
			// are over the lower limit.  This allows some elasticity to peaks in demand.
			if ( unCount > m_unTargetCountHigh )
				bFreeAnother = true;
			else if ( unCount > m_unTargetCountLow && m_unAllocHitCounter % 6 == 0 )
				bFreeAnother = true;

			if ( bFreeAnother )
			{
				// Pop an extra item, so we can get down to target count over time
				PB_OBJECT_TYPE *pThrowAway;
				if ( m_pTSQueueFreeObjects->PopItem( &pThrowAway ) && pThrowAway )
				{
					Destruct( pThrowAway );
					FreePv( pThrowAway );
				}
			}
		}
		return pObject;
	}

	void Free( PB_OBJECT_TYPE *pObject )
	{
		if ( m_unFreeCounter++ % 1000 == 0 || m_unEstimatedSize == 0 )
		{
			m_unEstimatedSize = pObject->SpaceUsed();
		}

		// We always cache for re-use on free, though we may throw out later on alloc to shrink the pool
		pObject->Clear();
		m_pTSQueueFreeObjects->PushItem( pObject );
	}

#ifdef DBGFLAG_VALIDATE
	void Validate( CValidator &validator, const char *pchName )
	{
		m_pTSQueueFreeObjects->ValidateDataStructureOnly( validator, "m_pTSQueueFreeObjects" );
		validator.ClaimMemory_Aligned( m_pTSQueueFreeObjects );
	}
#endif // DBGFLAG_VALIDATE

private:
	CTSQueue< PB_OBJECT_TYPE * > *m_pTSQueueFreeObjects;

	// Not critical for these to be "right" so they don't need to be thread safe
	uint32 m_unEstimatedSize;
	uint32 m_unFreeCounter;

	// These counters are important to get correct, so interlocked in case of allocating on threads
	CInterlockedInt m_unAllocHitCounter;
	CInterlockedInt m_unAllocMissCounter;

	// Only set at construction, so not needed to be thread safe
	uint32 m_unTargetCountLow;
	uint32 m_unTargetCountHigh;
};


//-----------------------------------------------------------------------------
// CProtoBufMsgMemoryPoolMgr - Manages all the message pools for protobufmsgs.  
// Should have one global singleton instance of this which tracks all the pools
// for individual message types.
//-----------------------------------------------------------------------------
class CProtoBufMsgMemoryPoolMgr
{
public:

	CProtoBufMsgMemoryPoolMgr() : m_PoolHeaders( 128, 1024 )
	{
		m_vecMsgPools.AddToTail( &m_PoolHeaders );
	}

	~CProtoBufMsgMemoryPoolMgr() 
	{
		FOR_EACH_VEC( m_vecMsgPools, i )
		{
			if ( m_vecMsgPools[i] != &m_PoolHeaders )
				delete m_vecMsgPools[i];
		}
	}

	void RegisterPool( IProtoBufMsgMemoryPool * pPool )
	{
		m_vecMsgPools.AddToTail( pPool );
	}

	void DumpPoolInfo()
	{
		uint32 unTotalSize = 0;
		Msg( "CProtoBufMsgMemoryPoolMgr:\n" );
		Msg( "  PoolName                                       Count   Est. Size    Hit Rate\n" );
		Msg( "  ----------------------------------------- ----------- ----------- -----------\n" );
		FOR_EACH_VEC( m_vecMsgPools, i )
		{
			uint32 unHitCount = m_vecMsgPools[i]->GetAllocHitCount();
			uint32 unMissCount = m_vecMsgPools[i]->GetAllocMissCount();
			float flHitRate = 0.0f;
			if ( unHitCount > 0 || unMissCount > 0 )
			{
				flHitRate = (float)unHitCount / (float)(unHitCount+unMissCount);
				flHitRate *= 100.0f;
			}

			uint32 unEstimate = m_vecMsgPools[i]->GetEstimatedSize();
			Msg( "%43s%12d%12s%12s\n", m_vecMsgPools[i]->GetName().String(), m_vecMsgPools[i]->GetCount(), Q_pretifymem( (float)unEstimate, 2, true ), CFmtStr( "%f%%", flHitRate ).Access() );
			unTotalSize += unEstimate;
		}
		Msg( "  -----------------------------------------------------------------------------\n" );
		Msg( "  Total: %s\n", Q_pretifymem( (float)unTotalSize, 2, true ) );
	}

	CMsgProtoBufHeader * Alloc()
	{
		return m_PoolHeaders.AllocProtoBufHdr();
	}

	void FreeProtoBufHdr( CMsgProtoBufHeader *pObject )
	{
		m_PoolHeaders.Free( pObject );
	}

#ifdef DBGFLAG_VALIDATE
	void Validate( CValidator &validator, const char *pchName )
	{
		ValidateObj( m_PoolHeaders );
		ValidateObj( m_vecMsgPools );
		FOR_EACH_VEC( m_vecMsgPools, i )
		{
			if ( m_vecMsgPools[i] != &m_PoolHeaders )
				ValidatePtr( m_vecMsgPools[i] );
		}
	}
#endif // DBGFLAG_VALIDATE

private:
	CProtoBufMsgMemoryPool<CMsgProtoBufHeader> m_PoolHeaders;
	CUtlVector< IProtoBufMsgMemoryPool * > m_vecMsgPools;

};


//-----------------------------------------------------------------------------
// Globals for memory re-use
//-----------------------------------------------------------------------------
extern CProtoBufMsgMemoryPoolMgr g_ProtoBufMsgMemoryPoolMgr;
extern CTHREADLOCALPTR( uint8 ) g_TLSSendBuffer;


//-----------------------------------------------------------------------------
// CProtoBufMsg
// New style steam inter-server message class based on Google Protocol Buffers
// Handles a message with a header of type MsgHdr_t, a body of type T, and optional variable length data
//-----------------------------------------------------------------------------
template< typename PB_OBJECT_TYPE > 
class CProtoBufMsg : public IProtoBufMsg
{
private:
	static CTSQueue< PB_OBJECT_TYPE * > s_TSQueueFreeProtoBufBodies;
	static bool s_bRegisteredWithMemoryPoolMgr;
	static CThreadMutex s_Mutex;
	static CProtoBufMsgMemoryPool< PB_OBJECT_TYPE > *s_pMemoryPool;

public:

	// Called on construction of each object of this type, but only does work
	// once to setup memory pools for the class type.
	static void OneTimeInit()
	{
		// If we haven't done registration do so now
		if ( !s_bRegisteredWithMemoryPoolMgr )
		{
			// Get the lock and make sure we still haven't
			s_Mutex.Lock();
			if ( !s_bRegisteredWithMemoryPoolMgr )
			{
				s_pMemoryPool = new CProtoBufMsgMemoryPool< PB_OBJECT_TYPE >( 512, 4096 );
				g_ProtoBufMsgMemoryPoolMgr.RegisterPool( s_pMemoryPool );
				s_bRegisteredWithMemoryPoolMgr = true;
			}
			s_Mutex.Unlock();
		}
	}


	// Constructor for an empty message
	CProtoBufMsg( MsgType_t eMsg ) 
	{ 
		VPROF_BUDGET( "CProtoBufMsg::CProtoBufMsg( MsgType_t )", VPROF_BUDGETGROUP_OTHER_NETWORKING );
		OneTimeInit();
		m_bAllocatedHeader = true;
		m_pubHdr = (ProtoBufMsgHeader_t*)malloc( sizeof( ProtoBufMsgHeader_t ) ); 
		m_pubHdr->m_EMsgFlagged = eMsg | k_EMsgProtoBufFlag;

		m_pProtoBufHdr = g_ProtoBufMsgMemoryPoolMgr.Alloc();
		m_pProtoBufBody = s_pMemoryPool->AllocProtoBufHdr();
	}


	// Constructor for an empty message responding to a client
	CProtoBufMsg( MsgType_t eMsg, CSteamID steamIDClient, int32 nSessionIDClient ) 
	{ 
		VPROF_BUDGET( "CProtoBufMsg::CProtoBufMsg( MsgType_t, CSteamID, int32 )", VPROF_BUDGETGROUP_OTHER_NETWORKING );
		OneTimeInit();
		m_bAllocatedHeader = true;
		m_pubHdr = new ProtoBufMsgHeader_t; 
		m_pubHdr->m_EMsgFlagged = eMsg | k_EMsgProtoBufFlag;

		m_pProtoBufHdr = g_ProtoBufMsgMemoryPoolMgr.Alloc();
		m_pProtoBufBody = s_pMemoryPool->AllocProtoBufHdr();

		m_pProtoBufHdr->set_client_steam_id( steamIDClient.ConvertToUint64() );
		m_pProtoBufHdr->set_client_session_id( nSessionIDClient );
	}


	// Constructor from an incoming netpacket
	CProtoBufMsg( IMsgNetPacket *pNetPacket )
	{
		InitFromPacket(pNetPacket);
	}

	// constructor for use in catching replies or any other place where you have nothing to stuff in
	// the message at construct time
	CProtoBufMsg()
		: m_bAllocatedHeader( false ),
		m_pubHdr( NULL ),
		m_pProtoBufHdr( NULL ),
		m_pProtoBufBody( NULL )
	{
	}


	// Constructor for replying to another protobuf message
	CProtoBufMsg( MsgType_t eMsg, IProtoBufMsg & msgReplyingTo )
	{
		VPROF_BUDGET( "CProtoBufMsg::CProtoBufMsg( EMsg, IProtoBufMsg )", VPROF_BUDGETGROUP_OTHER_NETWORKING );
		OneTimeInit( );
		m_bAllocatedHeader = true;
		m_pubHdr = (ProtoBufMsgHeader_t*)malloc( sizeof( ProtoBufMsgHeader_t ) ); 
		m_pubHdr->m_EMsgFlagged = eMsg | k_EMsgProtoBufFlag;

		m_pProtoBufHdr = g_ProtoBufMsgMemoryPoolMgr.Alloc();
		m_pProtoBufBody = s_pMemoryPool->AllocProtoBufHdr();

		// set up the actual reply
		SetJobIDTarget( msgReplyingTo.GetJobIDSource() );
	}


	// populates the message from an incoming message packet
	virtual void InitFromPacket( IMsgNetPacket * pNetPacket )
	{
		VPROF_BUDGET( "CProtoBufMsg::InitFromPacket( IMsgNetPacket )", VPROF_BUDGETGROUP_OTHER_NETWORKING );
		OneTimeInit( );
		m_bAllocatedHeader = false;
		m_pubHdr = (ProtoBufMsgHeader_t*)pNetPacket->PubData();

		m_pProtoBufHdr = g_ProtoBufMsgMemoryPoolMgr.Alloc();
		m_pProtoBufBody = s_pMemoryPool->AllocProtoBufHdr();

		if ( m_pubHdr->m_cubProtoBufExtHdr <= (int64)pNetPacket->CubData() - (int64)sizeof( ProtoBufMsgHeader_t ) )
		{
			m_pProtoBufHdr->ParseFromArray( (uint8*)m_pubHdr+sizeof(ProtoBufMsgHeader_t), m_pubHdr->m_cubProtoBufExtHdr );
			if ( m_pProtoBufHdr->IsInitialized() )
			{
				// if we got a steam ID on the packet itself, believe that one instead of whatever was in the message header
				if ( pNetPacket->GetSteamID().IsValid() )
				{
					m_pProtoBufHdr->set_client_steam_id( pNetPacket->GetSteamID().ConvertToUint64() );
				}

				m_pProtoBufHdr->set_source_app_id( pNetPacket->GetSourceAppID() );

				int64 ulRemainingBodyData = (int64)pNetPacket->CubData() - (int64)sizeof( ProtoBufMsgHeader_t ) - (int64)m_pubHdr->m_cubProtoBufExtHdr;
				if ( ulRemainingBodyData >= 0 )
				{
					m_pProtoBufBody->ParseFromArray( (uint8*)m_pubHdr+sizeof(ProtoBufMsgHeader_t)+m_pubHdr->m_cubProtoBufExtHdr, (int)ulRemainingBodyData );
					if ( !m_pProtoBufBody->IsInitialized() )
					{
						AssertMsg3( false, "Failed parsing ProtoBuf body %s out of message: %s(%d)", m_pProtoBufBody->GetTypeName().c_str(), m_pubHdr->PchMsgName(), m_pubHdr->GetEMsg() );
					}
				}
				else
				{
					AssertMsg3( false, "Failed parsing ProtoBuf body %s out of message: %s(%d)", m_pProtoBufBody->GetTypeName().c_str(), m_pubHdr->PchMsgName(), m_pubHdr->GetEMsg() );
				}
			}
			else
			{
				AssertMsg2( false, "Failed parsing ProtoBuf extended header out of message: %s(%d)", m_pubHdr->PchMsgName(), m_pubHdr->GetEMsg() );
			}
		}
		else
		{
			AssertMsg2( false, "Failed parsing ProtoBuf extended header out of message: %s(%d)", m_pubHdr->PchMsgName(), m_pubHdr->GetEMsg() );
		}
	}


	// Destructor
	virtual ~CProtoBufMsg()
	{
		if ( m_bAllocatedHeader && m_pubHdr )
		{
			FreePv( m_pubHdr );
			m_pubHdr = NULL;
		}

		if ( m_pProtoBufHdr )
		{
			g_ProtoBufMsgMemoryPoolMgr.FreeProtoBufHdr( m_pProtoBufHdr );
			m_pProtoBufHdr = NULL;
		}

		if ( m_pProtoBufBody )
		{
			s_pMemoryPool->Free( m_pProtoBufBody );
			m_pProtoBufBody = NULL;
		}
	}


	// Accessors
	CMsgProtoBufHeader &Hdr() { return *m_pProtoBufHdr; }
	const CMsgProtoBufHeader &ConstHdr() const { return *m_pProtoBufHdr; }
	PB_OBJECT_TYPE &Body() { return *m_pProtoBufBody; }
	const PB_OBJECT_TYPE &Body() const { return *m_pProtoBufBody; }
	virtual MsgType_t GetEMsg() const { return m_pubHdr->GetEMsg(); }

	// Called to set the JobID that will be expecting
	// a reply to this message.
	virtual void ExpectingReply( JobID_t jobIDSource )
	{
		Hdr().set_job_id_source( jobIDSource );
	}

	// send this message to any sort of sender
	virtual bool BAsyncSend( IProtoBufMsg::IProtoBufSendHandler & pSender ) const
	{
		VPROF_BUDGET( "CProtoBufMsg::BAsyncSend", VPROF_BUDGETGROUP_OTHER_NETWORKING );
		// Compute message sizes and serialize out to buffer.  Need to work on a more efficient 
		// way to write these to the net without so much copying.

		uint32 cubExtHdrSize = m_pProtoBufHdr->ByteSize();
		m_pubHdr->m_cubProtoBufExtHdr = cubExtHdrSize;
		uint32 cubBodySize = m_pProtoBufBody->ByteSize();
		uint32 cubSize = sizeof( ProtoBufMsgHeader_t ) + cubExtHdrSize + cubBodySize;

		uint8 *pubMsgBytes = NULL;
		bool bAllocated = false;

		if ( cubSize < 2048 )
		{
			if ( g_TLSSendBuffer == NULL )
				g_TLSSendBuffer = (uint8*)malloc( 2048 );

			pubMsgBytes = g_TLSSendBuffer;
		}
		else
		{
			pubMsgBytes = (uint8*)g_MemPoolMsg.Alloc( cubSize );
			bAllocated = true;
		}

		// Copy over basic fixed header


		// We place bytes on the network in little endian to optimize for those platforms, even though network byte order is really big endian.
#if defined(VALVE_BIG_ENDIAN)
		ProtoBufMsgHeader_t hdrByteSwapped = *m_pubHdr;
		hdrByteSwapped.m_EMsgFlagged = DWordSwap( hdrByteSwapped.m_EMsgFlagged );
		hdrByteSwapped.m_cubProtoBufExtHdr = DWordSwap( hdrByteSwapped.m_cubProtoBufExtHdr );
		Q_memcpy( pubMsgBytes, &hdrByteSwapped, sizeof( ProtoBufMsgHeader_t ) );
#else
		Q_memcpy( pubMsgBytes, m_pubHdr, sizeof( ProtoBufMsgHeader_t ) );
#endif

		// Serialize extended pb header, we guarantee we didn't modify the message since the last call to ByteSize above, so use the cached sizes serialize
		uint8 *pEnd = m_pProtoBufHdr->SerializeWithCachedSizesToArray( pubMsgBytes + sizeof( ProtoBufMsgHeader_t ) );
		Assert( pEnd == pubMsgBytes + sizeof( ProtoBufMsgHeader_t ) + cubExtHdrSize );

		pEnd = m_pProtoBufBody->SerializeWithCachedSizesToArray( pubMsgBytes + sizeof( ProtoBufMsgHeader_t ) + cubExtHdrSize );
		Assert( pEnd == pubMsgBytes + cubSize );

		bool bSuccess = pSender.BAsyncSend( m_pubHdr->GetEMsg(), pubMsgBytes, cubSize );

		if ( bAllocated )
			g_MemPoolMsg.Free( pubMsgBytes );

		return bSuccess;
	}

	virtual JobID_t GetJobIDTarget( ) const { return ConstHdr().job_id_target(); }
	virtual JobID_t GetJobIDSource( ) const { return ConstHdr().job_id_source(); }
	virtual AppId_t GetSourceAppID( ) const { return ConstHdr().source_app_id(); }
	virtual void SetJobIDTarget( JobID_t jobId ) { Hdr().set_job_id_target( jobId ); }
	virtual void SetJobIDSource( JobID_t jobId ) { Hdr().set_job_id_source( jobId ); }
	virtual void SetSourceAppID( AppId_t appId ) { Hdr().set_source_app_id( appId ); }

	virtual CSteamID GetClientSteamID() const { return ConstHdr().client_steam_id(); }
private:

	// Pointer to message hdr and whether we allocated it
	bool m_bAllocatedHeader;
	ProtoBufMsgHeader_t *m_pubHdr;	

	// Protobuf objects for extended pb based header and body message
	CMsgProtoBufHeader *m_pProtoBufHdr;
	PB_OBJECT_TYPE *m_pProtoBufBody;

	// Private and unimplemented. Implement these if you want to be able to copy
    // these objects.
    CProtoBufMsg( const CProtoBufMsg& );
    CProtoBufMsg& operator=( const CProtoBufMsg& );
};

// Statics
template< typename PB_OBJECT_TYPE > CTSQueue< PB_OBJECT_TYPE * > CProtoBufMsg< PB_OBJECT_TYPE>::s_TSQueueFreeProtoBufBodies;
template< typename PB_OBJECT_TYPE > bool CProtoBufMsg< PB_OBJECT_TYPE>::s_bRegisteredWithMemoryPoolMgr = false;
template< typename PB_OBJECT_TYPE > CThreadMutex CProtoBufMsg< PB_OBJECT_TYPE>::s_Mutex;
template< typename PB_OBJECT_TYPE > CProtoBufMsgMemoryPool< PB_OBJECT_TYPE > *CProtoBufMsg< PB_OBJECT_TYPE>::s_pMemoryPool = NULL;


} // namespace GCSDK

#include "tier0/memdbgoff.h"

#endif // MSGPROTOBUF_H
