START_SCHEMA( GC, cbase.h )

INCLUDE_SCHEMA( "..\..\gc\base_gcschema.sch" )
INCLUDE_SCHEMA( "..\econ\econ_gcschema.sch" )

//-----------------------------------------------------------------------------
// DotA Player Hero Data
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, GameHeroStandings, TABLE_PROP_NORMAL )
MEM_FIELD_BIN( unAccountID, AccountID,	uint32 )	// Account Id
MEM_FIELD_BIN( unHeroID, HeroID, uint8 )			// Hero Id
MEM_FIELD_BIN( unWins, Wins, uint16 )				// Number of wins with the hero
MEM_FIELD_BIN( unLosses, Losses, uint16 )			// Number of loses with this hero
PRIMARY_KEYS_CLUSTERED( 80, unAccountID, unHeroID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// DotA Player Summary Data
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, GameAccountClient, TABLE_PROP_NORMAL )
MEM_FIELD_BIN( unAccountID, AccountID,	uint32 )								// Account Id
MEM_FIELD_VAR_CHAR_LEN( szPersonaName, PersonaName, DOTA_PERSONA_NAME_MAX )		// DotA persona name.
MEM_FIELD_BIN( unWins, Wins, uint32 )											// Season's total wins.
MEM_FIELD_BIN( unLosses, Losses, uint32 )										// Season's total losses.
MEM_FIELD_BIN( unRank, Rank, uint32 )											// Rank.
MEM_FIELD_BIN( unKarma, Karma, uint32 )											// Karma points.
MEM_FIELD_BIN( unAvatar, Avatar, uint16 )										// Index of selected avatar
MEM_FIELD_BIN( unAchievementShowcase0, AchievementShowcase0, uint16 )			// 1st Achievement/Award user wants to show off
MEM_FIELD_BIN( unAchievementShowcase1, AchievementShowcase1, uint16 )			// 2nd Achievement/Award user wants to show off
MEM_FIELD_BIN( unAchievementShowcase2, AchievementShowcase2, uint16 )			// 3rd Achievement/Award user wants to show off
MEM_FIELD_VAR_CHAR_LEN( szTagLine, TagLine, DOTA_TAGLINE_MAX )					// Tag line phrase.
PRIMARY_KEY_CLUSTERED( 100, unAccountID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// DotA Matches
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, Matches, TABLE_PROP_NORMAL )
MEM_FIELD_BIN( unMatchID, MatchID,	uint32 )				// Match Id
MEM_FIELD_BIN( unWinningTeam, WinningTeam, uint8 )			// which team won?
MEM_FIELD_BIN( unDuration, Duration, uint16 )				// Match duration in seconds
MEM_FIELD_BIN( unStartTime, StartTime, RTime32 )			// Real time when this match started
MEM_FIELD_BIN( unSeason, Season, uint8 )					// The season this match was part of
PRIMARY_KEY_CLUSTERED( 100, unMatchID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// DotA Player Match History
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, PlayerMatchHistory, TABLE_PROP_NORMAL )
MEM_FIELD_BIN( unAccountID, AccountID,	uint32 )			// Account Id
MEM_FIELD_BIN( unMatchID, MatchID,	uint32 )				// Match Id
MEM_FIELD_BIN( unPlayerSlot, PlayerSlot, uint8 )			// which slot was I in?
MEM_FIELD_BIN( unHeroID, HeroID, uint8 )					// Hero Id
MEM_FIELD_BIN( unItem0, Item0, uint8 )						// Inventory slot 0
MEM_FIELD_BIN( unItem1, Item1, uint8 )						// Inventory slot 1
MEM_FIELD_BIN( unItem2, Item2, uint8 )						// Inventory slot 2
MEM_FIELD_BIN( unItem3, Item3, uint8 )						// Inventory slot 3
MEM_FIELD_BIN( unItem4, Item4, uint8 )						// Inventory slot 4
MEM_FIELD_BIN( unItem5, Item5, uint8 )						// Inventory slot 5
MEM_FIELD_BIN( unLevel, Level, uint8 )						// Level
MEM_FIELD_BIN( unGold, Gold, uint16 )						// Gold
MEM_FIELD_BIN( unKills, Kills, uint8 )						// Kills
MEM_FIELD_BIN( unDeaths, Deaths, uint8 )					// Deaths
MEM_FIELD_BIN( unAssists, Assists, uint8 )					// Assists
MEM_FIELD_BIN( unLeaver, Leaver, uint8 )					// Did the player disconnect and leave the game?
MEM_FIELD_BIN( unLastHits, LastHits, uint16 )				// Last hits on creeps
MEM_FIELD_BIN( unDenies, Denies, uint16 )					// Denies on creeps
MEM_FIELD_BIN( unGoldPerMin, GoldPerMin, uint16 )			// Gold earned per minute
MEM_FIELD_BIN( unXPPerMin, XPPerMin, uint16 )				// XP earned per minute
MEM_FIELD_BIN( unGoldSpent, GoldSpent, uint32 )				// Total gold spent
MEM_FIELD_BIN( unPreviousRank, PreviousRank, uint32 )		// Total gold spent
MEM_FIELD_BIN( unRankChange, RankChange, uint16 )			// Total gold spent
PRIMARY_KEYS_CLUSTERED( 100, unMatchID, unPlayerSlot )
INDEX_FIELDS( AccountLookupMatches, unAccountID, unMatchID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

// NEED A CARRIAGE RETURN HERE!
//-------------------------