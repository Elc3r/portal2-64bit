//================ Copyright (c) 2010 Valve Corporation. All Rights Reserved. =================
//
// PS3 ShaderAPI Configuration
//

#ifndef PS3_GCM_CONFIG
#define PS3_GCM_CONFIG

#if defined( _DEBUG ) && defined( __PPU__ )
#define CELL_GCM_MEMCPY memcpy
#endif 

#ifdef SPU
#include "cell/gcm_spu.h"
#else
#include "cell/gcm.h"
#endif
#include "cell/gcm/gcm_method_data.h"


#define GCM_CTX_UNSAFE_MODE 0

#define SPUGCM_USE_SET_REFERENCE_FOR_SYSRING_SIGNAL 0

#define SPUGCM_DEFAULT_PCBRING_SIZE ( 64 * 1024 )  // must be power of 2 
// we need 8 bytes to write a SetReference gcm command in the end of the command buffer, but we may want to align them
#define SPUGCM_SIZEOF_SYSRING_ENDOFSEGMENT_SIGNAL_COMMAND 16  // we need 16 bytes to write a SetWriteTextureLabel gcm command in the beginning of the command buffer, but not in the end
#define SPUGCM_DEBUG_MODE 0
#define SPUGCM_LSRING_SIZE ( 64 * 1024 ) // max size of the command buffer in local store
#define DRAWQUEUE_LSRING_SIZE ( IsDebug() ? 1024 : 32 * 1024 )

#define SPUGCM_MAX_PCBRING_SEGMENT_SIZE ( 32 * 1024 ) // this limits the number of DMA elements to transfer PCBRING segment

#define SYSTEM_CMD_BUFFER_RESERVED_AREA 4096

#define PS3_TEX_CANONICAL_FORMAT_COUNT 19
#define PS3_TEX_MAX_FORMAT_COUNT 48

#define SPUGCM_SYSRING_GAPSLACK 0x10 // this is how much gap there must be between the end and put pointers in SYSring fifo, to avoid RSX put==get condition and skipping the whole SYSring

#define MAX_FPCP_VIRTUAL_CONST_COUNT 96

#define SPUGCM_ENABLE_NOTIFY_RSX_GET 0  // debug feature

#if ( SPUGCM_DEBUG_MODE || SPUGCM_ENABLE_NOTIFY_RSX_GET ) && defined( _CERT )
#error "are you debugging in Cert?"
#endif


#endif