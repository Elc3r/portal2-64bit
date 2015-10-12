//-----------------------------------------------------------------------------
// MOTDEntry
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, MOTDEntry, TABLE_PROP_NORMAL )
MEM_FIELD_INT( ulID,		ID,			uint32 )	// entry ID
MEM_FIELD_INT( unChangeTime, ChangeTime,	uint32 )	// last time the entry was changed
MEM_FIELD_INT( unPostTime,	PostTime,	uint32 )	// The post time to show on the client
MEM_FIELD_VAR_CHAR_LEN( URL,	URL,	1024 )	// The URL to open for this event
PRIMARY_KEY_CLUSTERED( 100, ulID )
END_TABLE


//-----------------------------------------------------------------------------
// MOTDEntryText
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, MOTDEntryText, TABLE_PROP_NORMAL )
MEM_FIELD_INT( ulEntryID,	EntryID,		uint32 )	// MOTD entry ID
MEM_FIELD_INT( unLanguage, Language,		uint16 )	// Language enum for this text
MEM_FIELD_VAR_CHAR_LEN( Title,	Title,	1024 )	// The title text for this language
MEM_FIELD_VAR_CHAR_LEN( Body,	Body,	8000 )	// The body text for this languge
PRIMARY_KEYS_CLUSTERED( 80, ulEntryID, unLanguage )
FOREIGN_KEY_CONSTRAINT( FKItemID, EntryID, MOTDEntry, ID, GCSDK::k_EForeignKeyActionCascade, GCSDK::k_EForeignKeyActionCascade )
END_TABLE


//-----------------------------------------------------------------------------
// ScheduledSystemMessage
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, ScheduledSystemMessage, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unDisplayTime,	DisplayTime,		uint32 )	// The time when this system message should be displayed
MEM_FIELD_INT( unAccountID, AccountID,	uint32 ) // account ID of the account that added the message
MEM_FIELD_VAR_CHAR_LEN( Message,	Message,	1000 )	// The text for this message
PRIMARY_KEY_CLUSTERED( 100, unDisplayTime )
END_TABLE

//-----------------------------------------------------------------------------
// ReplayYouTubeVideos
// 
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, ReplayYouTubeVideos, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountID,		AccountID,	uint32 )		// Owner
MEM_FIELD_INT( RTime32Stamp,	TimeStamp,	RTime32 )		// Time the video was uploaded
MEM_FIELD_VAR_CHAR_LEN( youTubeURL, YouTubeURL,	256 )		// URL of the YouTube video
MEM_FIELD_INT( ulSessionID,		SessionID,		uint64 )	// session ID for the game
PRIMARY_KEYS_CLUSTERED( 80, unAccountID, RTime32Stamp )
INDEX_FIELD( ReplayYouTubeVideoSessionIDIndex, ulSessionID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE
