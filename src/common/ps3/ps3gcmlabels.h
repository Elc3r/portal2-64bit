//================ Copyright (c) 1996-2009 Valve Corporation. All Rights Reserved. =================
#ifndef PS3_GCM_LABELS_HDR
#define PS3_GCM_LABELS_HDR

enum GcmLabelEnum_t
{
	GCM_LABEL_QUERY_FIRST = 64,   // GCM reserves the first 64 labels, do not use them
	GCM_LABEL_QUERY_LAST  = GCM_LABEL_QUERY_FIRST + 99, // the last query label, inclusive

	GCM_LABEL_EDGEPOSTMLAA = 243,

	GCM_LABEL_LAST_INTERRUPT_GET = 244,

	GCM_LABEL_REPLAY = 245,

	GCM_LABEL_DEBUG_FPCP_RING = 246,

	GCM_LABEL_EDGEGEOMRING = 247,

	GCM_LABEL_DEBUG0       = 248,
	GCM_LABEL_DEBUG1       = 249,
	GCM_LABEL_DEBUG2       = 250,
	
	GCM_LABEL_SYSRING_SIGNAL       = 251,
	GCM_LABEL_BUFFER_DATA_TRANSFER = 252,
	GCM_LABEL_GLOBAL_CMD_BUFFER_BEGIN = 253,
	GCM_LABEL_SPUGCM_FINISH = 254,

	GCM_LABEL_MEMORY_FREE = 255   // 255 is the very last possible index of a label
};

enum GcmReportEnum_t
{
	// Used for occlusion queries
	GCM_REPORT_QUERY_FIRST = 0,
	GCM_REPORT_QUERY_LAST = GCM_REPORT_QUERY_FIRST + 99,

	// Used for RSX perf monitoring
	GCM_REPORT_TIMESTAMP_FRAME_FIRST,
	GCM_REPORT_TIMESTAMP_FRAME_LAST = GCM_REPORT_TIMESTAMP_FRAME_FIRST + 5,
	
	// Used for Zcull stats
	GCM_REPORT_ZCULL_STATS_0 = 200,
	GCM_REPORT_ZCULL_STATS_1 = 201,
};

enum GcmUserCommandEnum_t
{
	GCM_USERCMD_POSTPROCESS		  = 1, // this frame ready for post processing (only happens 1 frame during transition between non-MLAA to MLAA scene)
	GCM_USERCMD_FLIPREADY		  = 2, // this frame ready for immediate flip
	//GCM_USERCMD_FLIPSKIP          = 3, // this frame ready for immediate flip, but advice to skip it because it may be incomplete or incorrect (as in switching between MLAA modes)
	//GCM_USERCMD_FRAMEANDFLIPREADY = 0x30000000, // this frame ready for post processing, and previous frame ready for immediate flip, conditional on whether MLAA is finished
	//GCM_USERCMD_FLIPANDFLIPREADY  = 0x40000000, // this and previous frames are ready for immediate flip (transition MLAA to non-MLAA frame)
	//GCM_USERCMD_MASK			  = 0xF0000000
};

#endif
