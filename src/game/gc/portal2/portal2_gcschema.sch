START_SCHEMA( GC, cbase.h )

INCLUDE_SCHEMA( "..\econ\econ_gcschema.sch" )
INCLUDE_SCHEMA( "..\..\gc\base_gcschema.sch" )

//-----------------------------------------------------------------------------
// CommunityMapFollowList
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, CommunityMapFollowList, TABLE_PROP_NORMAL )

MEM_FIELD_INT( unID,				ID,			uint32 )	// Primary key for table
MEM_FIELD_INT( unAuthorID,			AuthorID,	uint32 )	// Author's ID
MEM_FIELD_INT( unFollowerID,		FollowerID,	uint32 )	// Follower's ID

PRIMARY_KEY_CLUSTERED( 100, unID )
AUTOINCREMENT_FIELD( unID )
INDEX_FIELD( AuthorIDLookup, unAuthorID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// PlaytestAuthorDemoList
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, PlaytestAuthorDemoList, TABLE_PROP_NORMAL )

MEM_FIELD_INT( unID,					ID,						uint32 )	// Primary key for table
MEM_FIELD_INT( unMapAuthorAccountID,	MapAuthorAccountID,		uint32 )	// Account ID of the map author
MEM_FIELD_INT( unPlayerAccountID,		PlayerAccountID,		uint32 )    // Account ID of the player
MEM_FIELD_INT( unCloudOwnerAccountID,	CloudOwnerAccountID,	uint32 )	// Account ID of Cloud Owner where demo is stored
MEM_FIELD_INT( unDemoUGCHandle,			DemoUGCHandle,			uint64 )	// UGC Handle of the demo file
MEM_FIELD_INT( unMapID,					MapID,					uint64 )	// The ID of the published map, not the file ID of the specific map version
MEM_FIELD_INT( unMapFileID,				MapFileID,				uint64 )	// Specific map ID to get the correct .bsp version
MEM_FIELD_INT( unMarkedForDelete,		MarkedForDelete,		uint8  )    // Has this demo been marked for deletion
MEM_FIELD_INT( unMarkedAsNew,			MarkedAsNew,			uint8  )	// Is this demo marked as new

PRIMARY_KEY_CLUSTERED( 100, unID )
AUTOINCREMENT_FIELD( unID )
INDEX_FIELD( AuthorIDLookup, unMapAuthorAccountID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// CommunityMapQueueHistoryList
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, CommunityMapQueueHistoryList, TABLE_PROP_NORMAL )

MEM_FIELD_INT( unID,				ID,				uint32 )	// Primary key for table
MEM_FIELD_INT( unUserID,			UserID,			uint32 )	// Author's ID
MEM_FIELD_INT( unMapID,				MapID,			uint64 )	// Map's file ID
MEM_FIELD_INT( unPlayTime,			PlayTime,		uint32 )	// Epoch timestamp of when the map was marked completed
MEM_FIELD_INT( unCompletionTime,	CompletionTime,	uint32 )	// Epoch timestamp of when the map was marked completed

PRIMARY_KEY_CLUSTERED( 100, unID )
AUTOINCREMENT_FIELD( unID )
INDEX_FIELD( UserIDLookup, unUserID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE



//-----------------------------------------------------------------------------
// PlaytestMapData
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, PlaytestMapData, TABLE_PROP_NORMAL )

MEM_FIELD_INT( unID,					ID,						uint32 )	// Primary key for table
MEM_FIELD_INT( unMapID,					MapID,					uint64 )	// The ID of the published map, not the file ID of the specific map version
MEM_FIELD_INT( unMapFileID,				MapFileID,				uint64 )	// Specific map ID to get the correct .bsp version
MEM_FIELD_INT( unMapAuthorAccountID,	MapAuthorAccountID,		uint32 )	// Account ID of the map author

PRIMARY_KEY_CLUSTERED( 100, unID )
AUTOINCREMENT_FIELD( unID )
INDEX_FIELD( AuthorIDLookup, unMapAuthorAccountID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// PlaytestDemoData
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, PlaytestDemoData, TABLE_PROP_NORMAL )

MEM_FIELD_INT( unID,					ID,						uint32 )	// Primary key for table
MEM_FIELD_INT( unDemoUGCHandle,			DemoUGCHandle,			uint64 )	// UGC Handle of the demo file
MEM_FIELD_INT( unMapDataIndex,			MapDataIndex,			uint32 )	// Foreign Key into PlaytestMapData
MEM_FIELD_INT( unPlayerAccountID,		PlayerAccountID,		uint32 )    // Account ID of the player
MEM_FIELD_INT( unCloudOwnerAccountID,	CloudOwnerAccountID,	uint32 )	// Account ID of Cloud Owner where demo is stored
MEM_FIELD_INT( unSessionNumber,			SessionNumber,			uint32 )	// Groups demo files into play sessions
MEM_FIELD_INT( unDemoNumInSession,		DemoNumInSession,		uint8  )	// Orders demos within a play session
MEM_FIELD_INT( unMarkedForDelete,		MarkedForDelete,		uint8  )    // Has this demo been marked for deletion
MEM_FIELD_INT( unMarkedAsNew,			MarkedAsNew,			uint8  )	// Is this demo marked as new

PRIMARY_KEY_CLUSTERED( 100, unID )
FOREIGN_KEY_CONSTRAINT( FKMapDataIndex, MapDataIndex, PlaytestMapData, ID, GCSDK::k_EForeignKeyActionCascade, GCSDK::k_EForeignKeyActionCascade )
AUTOINCREMENT_FIELD( unID )
//INDEX_FIELD( AuthorIDLookup, unMapAuthorAccountID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


// NEED A CARRIAGE RETURN HERE!
//-------------------------
