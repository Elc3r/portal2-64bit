//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Purpose:
//
//=============================================================================


#include "stdafx.h"
#include <limits.h>
#include "msgprotobuf.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


namespace GCSDK
{

// Global pool for protobuf header allocations
CProtoBufMsgMemoryPoolMgr g_ProtoBufMsgMemoryPoolMgr;

// Global thread safe ptr for building protobuf messages right before send
CTHREADLOCALPTR( uint8 ) g_TLSSendBuffer;


}