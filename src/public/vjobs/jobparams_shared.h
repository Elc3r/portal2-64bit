//========== Copyright © Valve Corporation, All rights reserved. ========
#if !defined( VJOBS_JOBPARAMS_SHARED_HDR ) && defined( _PS3 )
#define VJOBS_JOBPARAMS_SHARED_HDR


#include "ps3/spu_job_shared.h"





// these structure belong in its own headers in public/vjobs, but they're small and I don't want to pollute public with such trivialities
namespace job_ctxflush
{
	struct JobParams_t
	{
		uint32 m_nUsefulCmdBytes;
		uint32 m_nNewPcbringEnd;
	};
	inline JobParams_t * GetJobParams( void *pJob )
	{
		return VjobGetJobParams< JobParams_t, CellSpursJob128 >( pJob );
	}	
}

namespace job_gcmstateflush
{
	typedef CellSpursJob128 JobDescriptor_t;
	struct JobParams_t
	{
		uint32 m_nSpuDrawQueueSignal;
		uint16 m_nSizeofDrawQueueUploadWords; // this may be unaligned, and it counts bytes from the unaligned start
		uint16 m_nSkipDrawQueueWords;
	};
	inline JobParams_t * GetJobParams( void *pJob )
	{
		return VjobGetJobParams< JobParams_t, JobDescriptor_t >( pJob );
	}	
}



namespace job_hello
{
	struct ALIGN128 Exchange_t
	{
		uint32 m_numSpusJoined;
		uint32 m_nStage;
		uint64 m_nIncrementer[2];
	} ALIGN128_POST;
}

namespace job_zpass
{
	typedef CellSpursJob128 JobDescriptor_t;
	
	enum ConstEnum_t
	{
		PHASE_ZPREPASS,
		PHASE_RENDER,
		PHASE_END
	};
	
	struct JobParams_t
	{
		uint8 m_nPhase;
		uint8 m_nDebuggerBreak;
	};

	inline JobParams_t * GetJobParams( void *pJob )
	{
		return VjobGetJobParams< JobParams_t, JobDescriptor_t >( pJob );
	}	
}

struct CellMP3Context;


// Edge Zlib compression job
namespace job_zlibdeflate
{
	typedef CellSpursJob128 JobDescriptor_t;

	struct JobParams_t
	{
		uint16 IsDone()const { return *(volatile uint16*)&m_nStatus; }

		void * m_eaOutputCompressedData;
		uint32 m_nMaxCompressedOutputSize;
		void * m_eaInputUncompressedData;
		uint32 m_nUncompressedSize;

		uint32 m_nError;

		//  0 : compressed data was larger than uncompressed or compression error, store uncompressed
		// the MSB is set when data is compressed
		uint32  m_nCompressedSizeOut; 

		uint16 m_nStatus; // will be non-0 when the job is done
		uint16 m_nDebuggerBreak;
	};


	inline JobParams_t * GetJobParams( void *pJob )
	{
		return VjobGetJobParams< JobParams_t, JobDescriptor_t >( pJob );
	}	
}


// Edge Zlib decompression job
namespace job_zlibinflate
{
	typedef CellSpursJob128 JobDescriptor_t;

	struct JobParams_t
	{
		uint16 IsDone()const { return *(volatile uint16*)&m_nStatus; }

		void *m_eaUncompressedOutput;
		uint32 m_nExpectedUncompressedSize;
		void *m_eaCompressed;
		uint32 m_nCompressedSize;

		// 0 : decompressed without error
		uint32 m_nError;

		uint16 m_nStatus; // will be non-0 when the job is done
		uint16 m_nDebuggerBreak;
	};

	inline JobParams_t * GetJobParams( void *pJob )
	{
		return VjobGetJobParams< JobParams_t, JobDescriptor_t >( pJob );
	}	
}

namespace job_edgemlaa
{
	typedef CellSpursJob128 JobDescriptor_t;

	struct JobParams_t
	{
		uint32 m_nDebuggerBreakMask;
		uint32 *m_eaJts; // patch this with RETURN
	};

	inline JobParams_t * GetJobParams( void *pJob )
	{
		return VjobGetJobParams< JobParams_t, JobDescriptor_t >( pJob );
	}	
}


#endif