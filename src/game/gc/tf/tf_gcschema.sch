START_SCHEMA( GC, cbase.h )


INCLUDE_SCHEMA( "..\econ\econ_gcschema.sch" )
INCLUDE_SCHEMA( "..\..\gc\base_gcschema.sch" )

//-----------------------------------------------------------------------------
// WarDeaths
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, WarDeaths, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unVictimID,	VictimID,	uint32 )	// Player who was killed by the opposite side
MEM_FIELD_INT( RTime32Stamp,TimeStamp,	RTime32 )	// Time this player's session ended
PRIMARY_KEYS_CLUSTERED( 80, unVictimID, RTime32Stamp )
MEM_FIELD_INT( unSessionDuration, SessionDuration, uint32)// Length of this player's session in seconds
MEM_FIELD_INT( unSoldierDeaths,	SoldierDeaths,	uint32 )	// Number of times this player died as a solder to a demoman
MEM_FIELD_INT( unDemomanDeaths,	DemomanDeaths,	uint32 )	// Number of times this player died as a demoman to a solder 
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// GoldenWrench
// Keeps track of who has crafted Golden Wrenches
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, GoldenWrench, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountID,		AccountID,	uint32 )		// Owner
MEM_FIELD_INT( RTime32Stamp,	TimeStamp,	RTime32 )		// Time the item was granted
MEM_FIELD_INT( ulItemID,		ItemID,		uint64 )		// ID of the item in the item system
MEM_FIELD_INT( unWrenchNumber,	WrenchNumber,	uint32 )	// Wrench number
PRIMARY_KEY_CLUSTERED( 80, unAccountID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// DuelHistory
// Keeps track of the duels
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, DuelHistory, TABLE_PROP_NORMAL )
MEM_FIELD_INT( RTime32Stamp,			TimeStamp,			RTime32 )	// Time the duel was started or completed
MEM_FIELD_INT( unAccountIDInitiator,	AccountIDInitiator,	uint32 )	// Player who started the duel
MEM_FIELD_INT( unAccountIDTarget,		AccountIDTarget,	uint32 )	// Player who accepted the duel
MEM_FIELD_INT( unScoreInitiator,		ScoreInitiator,		uint32 )	// final score of the initiator
MEM_FIELD_INT( unScoreTarget,			ScoreTarget,		uint32 )	// final score of thet target
MEM_FIELD_INT( eDuelEndReason,			EndReason,		uint8 )			// why the duel ended
PRIMARY_KEYS_CLUSTERED( 80, unAccountIDInitiator, unAccountIDTarget, RTime32Stamp )
INDEX_FIELD( DuelHistoryTargetIndex, unAccountIDTarget )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// DuelSummary
// Keeps track of the duels per user
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, DuelSummary, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountID, AccountID,	uint32 )	// Owner
PRIMARY_KEY_CLUSTERED( 80, unAccountID )
MEM_FIELD_INT( unDuelWins,		DuelWins,	uint32 )	// Number of times this player has won a duel
MEM_FIELD_INT( unDuelLosses,	DuelLosses,	uint32 )	// Number of times this player has lost a duel
MEM_FIELD_INT( unLastDuelAccountID, LastDuelAccountID,	uint32 )	// Account id of the person we last dueled with
MEM_FIELD_INT( rtLastDuelTimestamp, LastDuelTimeStamp,	RTime32 )	// Time of this player's last duel
MEM_FIELD_INT( eLastDuelStatus, LastDuelStatus,	uint8 )				// Status of the last duel ( 0 = loss, 1 = tie, 2 = win )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// BlacklistServer
// Stores blacklist entries and server abuse reports
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, BlacklistServer, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountID, 	AccountID,		uint32 )	// Steam ID of user who is doing the blacklisting, or reporting the abuse
MEM_FIELD_INT( unIP,			IP,				uint32 )	// IP address of server (at the time of the report!)
MEM_FIELD_INT( usPort,			Port,			uint16 )	// Port of server
MEM_FIELD_INT( ubSource,		Source,			uint8 )		// 0=serverbrowser, 1=auto-ask dialog, 2=abuse report
//MEM_FIELD_INT( ubAbuseType,		AbuseType,		uint8 )		// EGameServerAbuseType
MEM_FIELD_INT( RTime32Stamp,	TimeStamp,		RTime32 )	// Time
MEM_FIELD_VAR_CHAR_LEN( description, Description,	1024 )	// Narrative (for abuse report)

PRIMARY_KEYS_CLUSTERED( 60, unAccountID, unIP, usPort )

// Keep an index on IP:port, so we can search by IP:port, and also aggregate
// based on all all servers with the same IP.
INDEX_FIELDS( BlackListServerIPPortIndex, unIP, usPort )

// Keep an index on the server account, so we can search by server account.
//INDEX_FIELD( BlackListServerGSAccountIDIndex, unGSAccountID )

WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// FavoriteServer
// Reports when a server is favorited by a player
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, FavoriteServer, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountID, 	AccountID,		uint32 )	// Owner
MEM_FIELD_INT( unIP,			IP,				uint32 )	// IP address of server
MEM_FIELD_INT( usPort,			Port,			uint16 )	// Port of server
MEM_FIELD_INT( ubSource,		Source,			uint8 )		// 0=serverbrowser, 1=auto-ask dialog
MEM_FIELD_INT( RTime32Stamp,	TimeStamp,		RTime32 )	// Time
PRIMARY_KEYS_CLUSTERED( 80, unAccountID, unIP, usPort )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// MapContribution
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, MapContribution, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountID, AccountID,	uint32 )					// Contributor
MEM_FIELD_INT( unDefIndex,	DefIndex,	uint16 )					// Item definition index
MEM_FIELD_INT( unContributionLevel,	ContributionLevel,	uint16 )	// Contribution level
PRIMARY_KEYS_CLUSTERED( 80, unAccountID, unDefIndex )
INDEX_FIELD( MapContributionUserLookup, unAccountID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// GameServerAccount
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, GameServerAccount, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountID, AccountID,	uint32 )				// Account ID of the server
MEM_FIELD_INT( unOwnerAccountID, OwnerAccountID,	uint32 )	// Account ID of the user who owns this server
MEM_FIELD_VAR_CHAR_LEN( identityToken, IdentityToken,	16 )	// Identity Token
MEM_FIELD_INT( unFlags, Flags, uint32 )							// General bitfield of flags
MEM_FIELD_INT( eOrigin, Origin, uint8 )										// What creaetd this record
MEM_FIELD_INT( rtime32Created, Created,	RTime32 )							// When this record was created
MEM_FIELD_INT( iScoreIndex, ScoreIndex, int32 )									// Index into which column to populate (0-6)
MEM_FIELD_INT( iScoreSun, ScoreSun, int32 )										// Server Score
MEM_FIELD_INT( iScoreMon, ScoreMon, int32 )										// Server Score
MEM_FIELD_INT( iScoreTue, ScoreTue, int32 )										// Server Score
MEM_FIELD_INT( iScoreWed, ScoreWed, int32 )										// Server Score
MEM_FIELD_INT( iScoreThu, ScoreThu, int32 )										// Server Score
MEM_FIELD_INT( iScoreFri, ScoreFri, int32 )										// Server Score
MEM_FIELD_INT( iScoreSat, ScoreSat, int32 )										// Server Score
MEM_FIELD_INT( unValveIP, ValveIP, uint32 )										// IP (for Valve servers only)
MEM_FIELD_INT( unValvePort, ValvePort, uint16 )									// Port (for Valve servers only)
MEM_FIELD_INT( iScoreTotal, ScoreTotal, int64 )										// Longer running server Score (does not roll over each week)
PRIMARY_KEY_CLUSTERED( 100, unAccountID )
INDEX_FIELD( UserAccountIDLookup, unOwnerAccountID )
INDEX_FIELDS( ValveAddressLookup, unValveIP, unValvePort ) // index so we can locate valve server by IP:port quickly
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// BannedGameServer
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, BannedGameServer, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unIPAddress, IPAddress,	uint32 )				// IP address that the ban applies to (maybe zero if not an IP ban)
MEM_FIELD_INT( unAccountID, AccountID,	uint32 )				// Account ID of the server --- at the time of the ban!
MEM_FIELD_VAR_CHAR_LEN( description, Description,	256 )				// Message describing reason for ban

// Most lookups will be by IP
PRIMARY_KEY_CLUSTERED( 60, unIPAddress )

// But we might also want to lookup by account ID
INDEX_FIELD( AccountIDLookup, unAccountID )

WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// VoteToBan
// Votes to ban a player
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, VoteToBan, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountIDSubject, 	AccountIDSubject,	uint32 )	// Subject
MEM_FIELD_INT( unAccountIDInitiator, 	AccountIDInitiator,	uint32 )	// Initiator
MEM_FIELD_INT( RTime32Stamp,		TimeStamp,		RTime32 )	// Time
MEM_FIELD_INT( eReason,			Reason,			uint8 )		// Reason
PRIMARY_KEYS_CLUSTERED( 80, unAccountIDSubject, unAccountIDInitiator, RTime32Stamp )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// VoteToBanResult
// Result of votes to ban a player
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, VoteToBanResult, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountIDSubject, 	AccountIDSubject,	uint32 )	// Subject
MEM_FIELD_INT( unAccountIDInitiator, 	AccountIDInitiator,	uint32 )	// Initiator
MEM_FIELD_INT( RTime32Stamp,		TimeStamp,		RTime32 )	// Time
MEM_FIELD_INT( unIP,			IP,			uint32 )	// IP address of server
MEM_FIELD_INT( usPort,			Port,			uint16 )	// Port of server
MEM_FIELD_INT( eReason,			Reason,			uint8 )		// Reason
MEM_FIELD_INT( bKickSuccessful,		Successful,		uint8 )		// Kick Success
MEM_FIELD_INT( usNumYesVotes,		YesVotes,		uint8 )		// Yes Votes
MEM_FIELD_INT( usNumNoVotes,		NoVotes,		uint8 )		// No Votes
MEM_FIELD_INT( usNumPossibleVotes,	NumPossibleVotes,		uint8 )		// Num Possible Votes
MEM_FIELD_INT( usConfidence,		Confidence,		uint8 )		// 0 = unknown, 1 = both logged on, but at least one not in game server, 2 = both players logged on and in game server
PRIMARY_KEYS_CLUSTERED( 80, unAccountIDSubject, unAccountIDInitiator, RTime32Stamp )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// HelpedNewUserAudit
// Audit table to keep track of users who helped other users
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, HelpedNewUserAudit, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountIDNewUser, 	AccountIDNewUser,	uint32 )	// New User
MEM_FIELD_INT( unAccountIDHelper, 	AccountIDHelper,	uint32 )	// Helper
MEM_FIELD_INT( RTime32Stamp,		TimeStamp,		RTime32 )	// Time
PRIMARY_KEYS_CLUSTERED( 80, unAccountIDNewUser, unAccountIDHelper, RTime32Stamp )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// ReplayContestYouTubeVideos
// 
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, ReplayContestYouTubeVideos, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountID,				AccountID,			uint32 )		// Owner
MEM_FIELD_INT( RTime32Stamp,			TimeStamp,			RTime32 )		// Time the video was submitted
MEM_FIELD_INT( usCategory,				Category,			uint8 )			// Category
MEM_FIELD_VAR_CHAR_LEN( youTubeVideoID, YouTubeVideoID,	256 )				// URL of the YouTube video
MEM_FIELD_INT( unEntryID, 				EntryID, uint32 )					// autoincrement entry ID
MEM_FIELD_INT( unNumRatings,			NumRatings,			uint32 )		// Number of ratings
MEM_FIELD_INT( unNumPositiveRatings,	NumPositiveRatings,	uint32 )		// Number of positive
MEM_FIELD_INT( usActive,				Active,				uint8 )			// Is Active
MEM_FIELD_INT( unNumTimesFlagged,		NumTimesFlagged,	uint32)			// number of times flagged
PRIMARY_KEYS_CLUSTERED( 80, unAccountID, usCategory, RTime32Stamp )	
INDEX_FIELDS( ReplayContestYouTubeVideosIndex, usActive, usCategory )		
INDEX_FIELD( ReplayContestYouTubeVideosEntryIndex, unEntryID )
INDEX_FIELDS( ReplayContestYouTubeVideosStatsIndex, unNumRatings, unNumPositiveRatings )
INDEX_FIELDS( ReplayContestYouTubeVideosFlaggedIndex, unNumRatings, unNumTimesFlagged )
AUTOINCREMENT_FIELD( unEntryID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// ReplayContestVotes
// 
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, ReplayContestVotes, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountID,				AccountID,			uint32 )		// Vote
MEM_FIELD_INT( unEntryID, 				EntryID, uint32 )					// id of the entry in ReplayContestYouTubeVideos
MEM_FIELD_INT( RTime32Stamp,			TimeStamp,			RTime32 )		// Time of the vote
PRIMARY_KEYS_CLUSTERED( 80, unAccountID, unEntryID, RTime32Stamp )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// ReplayContestFlags
// 
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, ReplayContestFlags, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountID,				AccountID,			uint32 )		// Vote
MEM_FIELD_INT( unEntryID, 				EntryID, uint32 )					// id of the entry in ReplayContestYouTubeVideos
MEM_FIELD_INT( RTime32Stamp,			TimeStamp,			RTime32 )		// Time of the flag
PRIMARY_KEYS_CLUSTERED( 80, unAccountID, unEntryID, RTime32Stamp )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// CoachVolunteer
// Volunteers for coach volunteers
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, CoachVolunteer, TABLE_PROP_NORMAL )
MEM_FIELD_INT( RTime32Stamp,	TimeStamp,	RTime32 )
MEM_FIELD_INT( unAccountID,		AccountID,	uint32 )
MEM_FIELD_INT( eAction,		Action,	uint8 )
PRIMARY_KEYS_CLUSTERED( 80, unAccountID, RTime32Stamp, eAction )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// CoachRequest
// Keeps track of coach requests
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, CoachRequest, TABLE_PROP_NORMAL )
MEM_FIELD_INT( RTime32Stamp,		TimeStamp,	RTime32 )
MEM_FIELD_INT( unAccountIDStudent,	AccountIDStudent,	uint32 )
MEM_FIELD_INT( unAccountIDCoach,	AccountIDCoach,	uint32 )
MEM_FIELD_INT( unCoachIsFriend,		CoachIsFriend,	uint8 )
PRIMARY_KEYS_CLUSTERED( 80, unAccountIDStudent, unAccountIDCoach, RTime32Stamp )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// CoachingHistory
// Keeps track of coaching sessions
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, CoachHistory, TABLE_PROP_NORMAL )
MEM_FIELD_INT( RTime32Stamp,		TimeStamp,			RTime32 )
MEM_FIELD_INT( unAccountIDStudent,	AccountIDStudent,	uint32 )
MEM_FIELD_INT( unAccountIDCoach,	AccountIDCoach,	uint32 )
PRIMARY_KEYS_CLUSTERED( 80, unAccountIDStudent, unAccountIDCoach, RTime32Stamp )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// CoachKick
// Keeps track of when a coach is kicked
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, CoachKick, TABLE_PROP_NORMAL )
MEM_FIELD_INT( RTime32Stamp,		TimeStamp,	RTime32 )
MEM_FIELD_INT( unAccountIDStudent,	AccountIDStudent,	uint32 )
MEM_FIELD_INT( unAccountIDCoach,	AccountIDCoach,	uint32 )
PRIMARY_KEYS_CLUSTERED( 80, unAccountIDStudent, unAccountIDCoach, RTime32Stamp )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// CoachRating
// Keeps track of ratings for a coach
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, CoachRating, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountIDCoach, 	AccountIDCoach,		uint32 ) // Coach
MEM_FIELD_INT( unAccountIDStudent, 	AccountIDStudent,	uint32 ) // Student
MEM_FIELD_INT( RTime32Stamp,		TimeStamp,		RTime32 ) // Time
MEM_FIELD_INT( eRating,				Rating,	uint8 )
PRIMARY_KEYS_CLUSTERED( 80, unAccountIDCoach, unAccountIDStudent )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// CraftCount
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, CraftCount, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unDefIndex, DefIndex,	uint16 )	// item def index
MEM_FIELD_INT( unCraftCounter, CraftCounter,	uint32 )	// number of times this def index has been crafted
PRIMARY_KEY_CLUSTERED( 100, unDefIndex )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


// NEED A CARRIAGE RETURN HERE!
//-------------------------
