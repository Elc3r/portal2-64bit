START_SCHEMA( GC, cbase.h )

// --------------------------------------------------------
// WARNING!  All new tables need to be added to the end of the file
// if you expect to deploy the GC without deploying new clients.
// --------------------------------------------------------

//-----------------------------------------------------------------------------
// Item
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, Item, TABLE_PROP_NORMAL )
MEM_FIELD_INT( ulID,		ID,			uint64 )	// Item ID
MEM_FIELD_INT( ulOriginalID, OriginalID, uint64 )	// Item ID of the item in its original incarnation
MEM_FIELD_INT( unAccountID, AccountID,	uint32 )	// Item Owner
MEM_FIELD_INT( unDefIndex,	DefIndex,	uint16 )	// Item definition index
MEM_FIELD_INT( unLevel,		Level,		uint8 )	// Item Level
MEM_FIELD_INT( nQuality,	EQuality,	uint8 )		// Item quality (rarity)
MEM_FIELD_INT( unInventory,	Inventory,	uint32 )	// App managed int representing inventory placement
MEM_FIELD_INT( unQuantity,	Quantity,	uint32 )	// Consumable stack count (ammo, money, etc)
MEM_FIELD_VAR_CHAR_LEN( VarCharCustomName,	Name,	MAX_ITEM_CUSTOM_NAME_DATABASE_SIZE )	// User-crafted custom name
MEM_FIELD_INT( unFlags,		Flags,		uint8 )		// Flags, such as CANNOT TRADE, CANNOT CRAFT
MEM_FIELD_INT( unOrigin,	Origin,		uint8 )		// Origin type such as PURCHASED, ACHIEVEMENT, CRAFTED, etc.
MEM_FIELD_INT( unStyle,		Style,		uint8 )		// Object customized style, selects from pre-determine appearance combinations
MEM_FIELD_VAR_CHAR_LEN( VarCharCustomDesc,	Description,	MAX_ITEM_CUSTOM_DESC_DATABASE_SIZE )	// User-crafted custom description
PRIMARY_KEY_CLUSTERED( 100, ulID )
INDEX_FIELD( UserAppLookup, unAccountID )
INDEX_FIELD( OriginalIDLookup, ulOriginalID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// ItemAttribute
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, ItemAttribute, TABLE_PROP_NORMAL )
MEM_FIELD_INT( ulItemID,	ItemID,		uint64 )	// Item ID
MEM_FIELD_INT( unAttrDefIndex,AttrDefIndex,uint16 )	// Attribute definition index
MEM_FIELD_INT( unValue,		Value,		uint32 )		// Attribute Value
PRIMARY_KEYS_CLUSTERED( 80, ulItemID, unAttrDefIndex )
FOREIGN_KEY_CONSTRAINT( FKItemID, ItemID, Item, ID, GCSDK::k_EForeignKeyActionCascade, GCSDK::k_EForeignKeyActionCascade )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// ItemAudit
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, ItemAudit, TABLE_PROP_NORMAL )
MEM_FIELD_INT( ulItemID,	ItemID,		uint64 )	// Item ID
MEM_FIELD_INT( RTime32Stamp,TimeStamp,	RTime32 )	// Time
MEM_FIELD_INT( eAction,		Action,		uint8 ) // What Happened
MEM_FIELD_INT( unOwnerID,	OwnerID,	uint32 )	// Player who owns the item
MEM_FIELD_INT( unServerIP,	ServerIP,	uint32 )	// IP of the server this happened on
MEM_FIELD_INT( usServerPort,ServerPort,	uint16 )	// Port of the server this happened on
MEM_FIELD_INT( unData,		Data,		uint32 )	// Additional data for the operation
CLUSTERED_INDEX_FIELDS( 80, AccountIDIndex, unOwnerID, eAction  )
PRIMARY_KEYS( ulItemID, RTime32Stamp, eAction )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// EconOwnershipAudit
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, EconOwnershipAudit, TABLE_PROP_NORMAL )
MEM_FIELD_INT( ulItemID,	ItemID,		uint64 )	// Item ID
MEM_FIELD_INT( rtTimeStamp,	TimeStamp,	RTime32 )	// Time
MEM_FIELD_INT( unAction,	Action,		uint8 )		// The GC's action type
MEM_FIELD_INT( unEconAction,EconAction,	uint32 )	// The econ server's action type
MEM_FIELD_INT( ulReference,	Reference,	uint64 )	// The context of that happening
MEM_FIELD_INT( ulNewItemID,	NewItemID,		uint64 )	// Item ID created by this action
PRIMARY_KEYS_CLUSTERED( 80, ulItemID, rtTimeStamp, unAction, ulReference )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE



//-----------------------------------------------------------------------------
// Recipe
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, Recipe, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountID, AccountID,	uint32 )	// Recipe Owner
MEM_FIELD_INT( unDefIndex,	DefIndex,	uint16 )	// Recipe definition index
PRIMARY_KEYS_CLUSTERED( 80, unAccountID, unDefIndex )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


 
//-----------------------------------------------------------------------------
// GameAccount
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, GameAccount, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountID, AccountID,	uint32 )		// Account ID of the user
MEM_FIELD_INT( unRewardPoints, RewardPoints, uint32 )	// number of timed reward points (coplayed minutes) for this user
MEM_FIELD_INT( unNextRewardAt, NextRewardAt, uint32 )	// number of timed reward points at which point this user will get their next drop
MEM_FIELD_INT( unNextSupplyCrateAt, NextSupplyCrateAt, uint32 )	// number of timed reward points at which point this user will get their next supply crate drop
MEM_FIELD_INT( unPointCap, PointCap, uint32 )			// Current maximum number of points
MEM_FIELD_INT( unLastCapRollover, LastCapRollover, RTime32 ) // Last time the player's cap was adjusted
MEM_FIELD_INT( rtime32FirstPlayed,FirstPlayed,	RTime32 )	// Time the account first played
MEM_FIELD_INT( unNumTimesCoaching, NumTimesCoaching, uint32 )	// Number of times the player has coached
MEM_FIELD_INT( unNumLikesAsCoach, NumLikesAsCoach, uint32 )		// Number of times students liked the coach
MEM_FIELD_INT( unAdditionalBackpackSlots, AdditionalBackpackSlots, uint32 ) // Additional backpack slots beyond the default
MEM_FIELD_INT( unFlags, Flags, uint32 )		// General bitfield of flags
MEM_FIELD_INT( rtime32StartedTraining, StartedTraining,	RTime32 )	// Time the account first started training
MEM_FIELD_INT( unNumNewUsersHelped, NumNewUsersHelped, uint32 )		// Number of new users helped
MEM_FIELD_INT( unNumDislikesAsCoach, NumDislikesAsCoach, uint32 )		// Number of times students disliked the coach
MEM_FIELD_INT( rtime32TradeBanExpiration, TradeBanExpiration,	RTime32 )	// Time when the trade ban ends
MEM_FIELD_INT( usWasFreeAccount, WasFreeAccount,	uint8 )		// was this account ever a free account?
MEM_FIELD_INT( unPreviewItemDef, PreviewItemDef, uint32 ) // Item def of the last previewed item.
MEM_FIELD_INT( rtime32PreviewTime, PreviewTime, RTime32 ) // Time the player last previewed an item.
MEM_FIELD_INT( unNumGiftsGiven, NumGiftsGiven, uint32 ) // How many gifts has this account given out over its lifetime?
PRIMARY_KEY_CLUSTERED( 80, unAccountID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// TFTransaction
// Records all transactions made in TF
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, TFTransaction, TABLE_PROP_NORMAL )
MEM_FIELD_INT( ulTxnID,			TxnID,				uint64 )		// Transaction ID
MEM_FIELD_INT( ulSteamTxnID,	SteamTxnID,			uint64 )		// Transaction ID in Steam's system, or -1 if we don't have one
MEM_FIELD_INT( unAccountID,		AccountID,			uint32 )		// Account ID for the transaction
MEM_FIELD_INT( RTime32Init,		TimeInit,			RTime32 )		// Time the transaction was started
MEM_FIELD_INT( RTime32LastMod,	TimeLastMod,		RTime32 )		// Time the transaction was last seen in a report from Steam
MEM_FIELD_INT( eCurrency,		Currency,			uint8 )			// Currency used in the transaction
MEM_FIELD_INT( eStatus,			Status,				uint8 )			// Status of transaction
MEM_FIELD_INT( ulWebReferrer,	WebReferrerID,		uint32 )		// ID in WebTxnReferrer table - 0 or NULL for client transactions; nonzero for Web transactions
PRIMARY_KEY_CLUSTERED( 100, ulTxnID )
INDEX_FIELD( ModTimeIndex, RTime32LastMod )
INDEX_FIELDS( AccountStatusIndex, unAccountID, eStatus )
INDEX_FIELD( SteamTxnIDIndex, ulSteamTxnID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
END_TABLE


//-----------------------------------------------------------------------------
// WebTxnReferrer
// Records referrer URL's for Web transactions
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, WebTxnReferrer, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unID,					ID,					uint32 )		// Unique ID
MEM_FIELD_VAR_CHAR_LEN( VarCharURL,		URL,				1024 )			// URL of referring
PRIMARY_KEY_CLUSTERED( 80, unID )	
INDEX_FIELD( ID, unID )
AUTOINCREMENT_FIELD( unID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// TxnLineItem
// Records the individual things bought transactions
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, TxnLineItem, TABLE_PROP_NORMAL )
MEM_FIELD_INT( ulTxnID,			TxnID,				uint64 )		// Transaction ID
MEM_FIELD_INT( ulSteamTxnID,	SteamTxnID,			uint64 )		// Transaction ID in Steam's system, or -1 if we don't have one
MEM_FIELD_INT( ucLine,			Line,				uint8 )			// Line number (to create a unique key)
MEM_FIELD_INT( ulItemID,		ItemID,				uint64 )		// ID of the purchased item
MEM_FIELD_INT( usDefIndex,		DefIndex,			uint16 )		// Item type purchased
MEM_FIELD_INT( unCost,			Cost,				uint32 )		// Cost of the item at the time of purchase, in cents, in the currency in the Transaction table
PRIMARY_KEYS_CLUSTERED( 95, ulTxnID, ucLine )
FOREIGN_KEY_CONSTRAINT( FKTxnID, TxnID, TFTransaction, TxnID, GCSDK::k_EForeignKeyActionCascade, GCSDK::k_EForeignKeyActionCascade )
INDEX_FIELD( ItemID, ulItemID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
END_TABLE

//-----------------------------------------------------------------------------
// PointCapAudit
// Keeps track of historical point cap values per play for debugging purposes
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, PointCapAudit, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountID,		AccountID,	uint32 )	// Owner
MEM_FIELD_INT( RTime32Stamp,	TimeStamp,	RTime32 )	// Time the cap was changed
MEM_FIELD_INT( unRewardPoints, RewardPoints, uint32 )	// number of timed reward points (coplayed minutes) for this user at the cap change
MEM_FIELD_INT( unNextRewardAt, NextRewardAt, uint32 )	// number of timed reward points at which point this user will get their next drop as of the cap change
MEM_FIELD_INT( unPointCap, PointCap, uint32 )			// the old point cap
MEM_FIELD_INT( unLastCapRollover, LastCapRollover, RTime32 ) // Last time the player's cap was adjusted
PRIMARY_KEYS_CLUSTERED( 80, unAccountID, RTime32Stamp )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// TradeAudit
// Keeps track of the trades that have occurred
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, TradeAudit, TABLE_PROP_NORMAL )
MEM_FIELD_INT( RTime32Stamp,TimeStamp,	RTime32 )	// Time
MEM_FIELD_INT( unAccountIDPartyA,	AccountIDPartyA,	uint32 )	// Player A
MEM_FIELD_INT( unAccountIDPartyB,	AccountIDPartyB,	uint32 )	// Player B
MEM_FIELD_INT( unItemCountPartyA,	ItemCountPartyA,	uint32 )	// # of items Player A traded
MEM_FIELD_INT( unItemCountPartyB,	ItemCountPartyB,	uint32 )	// # of items Player B traded
MEM_FIELD_INT( unData,		Data,		uint32 )	// Additional data for the operation
PRIMARY_KEYS_CLUSTERED( 80, unAccountIDPartyA, unAccountIDPartyB, RTime32Stamp )
INDEX_FIELD( TradeAuditPartyBIndex, unAccountIDPartyB )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// Status
// Global status for the GC
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, Status, TABLE_PROP_NORMAL )
MEM_FIELD_INT( rtime32LastSettlement,	LastSettlement,				uint32 )	// The last time we processed a settlement report
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// FlaggedTransactions
// Contains a list of transactions for support to take a look at
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, FlaggedTransactions, TABLE_PROP_NORMAL )
MEM_FIELD_INT( ulTxnID,			TxnID,				uint64 )		// Transaction ID
MEM_FIELD_INT( RTime32Stamp,	TimeStamp,			RTime32 )		// Time the txn was last flagged
MEM_FIELD_INT( eFlagStatus,		FlagStatus,			 uint8 )		// the status that this transaction wants to be
MEM_FIELD_INT( unFlagger,		Flagger,			uint32)			// the account ID of the person who flagged this transaction (or 0 for automatic)
PRIMARY_KEY_CLUSTERED( 10, ulTxnID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// Experiment
// Keeps track of experiments per user
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, Experiment, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountID, 	AccountID,		uint32 ) // Owner
MEM_FIELD_INT( unExperimentID,	ExperimentID,	uint32 ) // ID of the experiment
MEM_FIELD_INT( RTime32Stamp,	TimeStamp,		RTime32 )// Time started
MEM_FIELD_INT( unGroupNumber,	GroupNumber,	uint8 )	 // Experiment group the user is in
PRIMARY_KEYS_CLUSTERED( 80, unAccountID, unExperimentID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// ExperimentGroup
// Keeps track of number of participants in each experiment group
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, ExperimentGroup, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unExperimentID,		ExperimentID,		uint32 ) // ID of the experiment
MEM_FIELD_INT( unGroupNumber,		GroupNumber,		uint8 )	 // Experiment group number
MEM_FIELD_INT( unNumParticipants, 	NumParticipants,	uint32 ) // Number of participants
PRIMARY_KEYS_CLUSTERED( 80, unExperimentID, unGroupNumber )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// SupplyCrate
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, SupplyCrate, TABLE_PROP_NORMAL )
MEM_FIELD_INT( ulItemID,	ItemID,		uint64 )	// Item ID of Supply Crate
PRIMARY_KEY_CLUSTERED( 100, ulItemID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// Gift
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, Gift, TABLE_PROP_NORMAL )
MEM_FIELD_INT( ulItemID,	ItemID,		uint64 )	// Item ID of Gift
PRIMARY_KEY_CLUSTERED( 100, ulItemID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// PromoItems
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, PromoItems, TABLE_PROP_NORMAL )
MEM_FIELD_INT( usPromoID,	PromoID,	uint16 )	//	ID of the promo this item dropped for
MEM_FIELD_INT( ulItemID,	ItemID,		uint64 )	// Item ID of item
PRIMARY_KEYS_CLUSTERED( 50, usPromoID, ulItemID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// SpecialEventItem
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, SpecialEventItem, TABLE_PROP_NORMAL )
MEM_FIELD_INT( usEventID,	EventID,	uint16 )	// The event id
MEM_FIELD_INT( ulItemID,	ItemID,		uint64 )	// Item ID of item
MEM_FIELD_INT( unNumVerifiers,	NumVerifiers,	uint8 )
MEM_FIELD_INT( unNumReportedCheats,	NumReportedCheats,	uint8 )
MEM_FIELD_INT( unUsedServerCheats,	UsedServerCheats,	uint8 )

MEM_FIELD_INT( unServerIP, 	ServerIP,	uint32 )
MEM_FIELD_INT( unServerPort, 	ServerPort,	uint16 )
MEM_FIELD_INT( unServerAccountID, 	ServerAccountID,	uint32 )
MEM_FIELD_INT( unClaimerIP, 	ClaimerIP,	uint32 ) // IP address of the person who grabbed it
MEM_FIELD_INT( timeReserved,	TimeReserved,		RTime32 )
MEM_FIELD_INT( timeClaimed,		TimeClaimed,		RTime32 )

PRIMARY_KEYS_CLUSTERED( 50, usEventID, ulItemID )

// Some additional indices we might want to search by
INDEX_FIELDS( ServerIPPort, unServerIP, unServerPort )
INDEX_FIELD( ClaimerIP, unClaimerIP )

WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// ChristmasKey2010
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, ChristmasKey2010, TABLE_PROP_NORMAL )
MEM_FIELD_INT( ulItemID,	ItemID,		uint64 )	// Item ID of Christmas Key
PRIMARY_KEY_CLUSTERED( 100, ulItemID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// ClaimCode
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, ClaimCode, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unCodeID, CodeID, uint32 ) // autoincrement code ID
MEM_FIELD_INT( unCodeType,	CodeType,	uint32 )	// which promotion is this code associated with?
MEM_FIELD_INT( bUsed, Used,						uint8 )					// Flag if this key has been used
MEM_FIELD_VAR_CHAR_LEN( VarCharCode,	Code,	MAX_CLAIM_CODE_LENGTH )	// User-crafted custom name
PRIMARY_KEYS_CLUSTERED( 100, unCodeType, unCodeID )
INDEX_FIELDS( UsedIndex, unCodeType, bUsed )
UNIQUE_FIELDS( CodeIndex, unCodeType, VarCharCode )
AUTOINCREMENT_FIELD( unCodeID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// AssignedClaimCode
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, AssignedClaimCode, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountID, AccountID, uint32 ) // autoincrement code ID
MEM_FIELD_INT( unCodeType,	CodeType,	uint32 )	// which promotion is this code associated with?
MEM_FIELD_INT( rtime32TimeAcquired, TimeAcquired, uint32 ) // time that the user received this code
MEM_FIELD_VAR_CHAR_LEN( VarCharCode,	Code,	MAX_CLAIM_CODE_LENGTH )	// User-crafted custom name
PRIMARY_KEYS_CLUSTERED( 100, unAccountID, unCodeType, rtime32TimeAcquired )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// ForeignItem
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, ForeignItem, TABLE_PROP_NORMAL )
MEM_FIELD_INT( ulID,		ID,			uint64 )	// Item ID
MEM_FIELD_INT( ulForeignID, ForeignID, uint64 )		// Item ID of the item in its original incarnation in the other game
MEM_FIELD_INT( unAccountID, AccountID,	uint32 )	// Item Owner
MEM_FIELD_INT( unDefIndex,	DefIndex,	uint16 )	// Item definition index in this game
MEM_FIELD_INT( unForeignDefIndex,	ForeignDefIndex,	uint16 )	// Item definition index in the other game
MEM_FIELD_INT( unInventory,	Inventory,	uint32 )	// App managed int representing inventory placement
MEM_FIELD_INT( unAppID,	AppID,	uint32 )			// ID of the app this item came from
MEM_FIELD_INT( unContext,	Context,	uint64 )	// ID of the context in that app this item lives in
PRIMARY_KEY_CLUSTERED( 100, ulID  )
INDEX_FIELD( AccountIDIndex, unAccountID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE


//-----------------------------------------------------------------------------
// CDKeyGrant
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, CDKeyGrant, TABLE_PROP_NORMAL )
MEM_FIELD_INT( ulPaymentID, PaymentID,	uint64 )	// ID of the payment for these grants
MEM_FIELD_INT( ulItemID,	ItemID,		uint64 )	// ID of the created item
PRIMARY_KEYS_CLUSTERED( 90, ulPaymentID, ulItemID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// EquipInstance
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, EquipInstance, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountID, AccountID,	uint32 )	// the account ID who has this item equipped
MEM_FIELD_INT( unClassID,	ClassID,	uint16 )	// which class/character is this item equipped to?
MEM_FIELD_INT( unSlotID,	SlotID,		uint16 )	// which equipment slot (index) is this item equipped to on that character?
MEM_FIELD_INT( ulItemID,	ItemID,		uint64 )	// ID of the equipped item
PRIMARY_KEYS_CLUSTERED( 100, unAccountID, unClassID, unSlotID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// ItemPreviews
// Keeps track of item previews!
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, ItemPreviews, TABLE_PROP_NORMAL )
MEM_FIELD_INT( RTime32Stamp,			TimeStamp,			RTime32 )	// Time the preview event took place.
MEM_FIELD_INT( unAccountID,				AccountID,			uint64 )	// Player who performed the preview event.
MEM_FIELD_INT( unItemID,				ItemID,				uint64 )	// ItemID of the item in question, if a real item was involved.
MEM_FIELD_INT( unNewItemID,				NewItemID,			uint64 )	// ItemID of the new item if this is a purchase event.
MEM_FIELD_INT( unItemDefIndex,			ItemDefIndex,		uint32 )	// Def index of the previewed item.
MEM_FIELD_INT( unEventID,				EventID,			uint8 )		// Identifying event ID
PRIMARY_KEYS_CLUSTERED( 80, unAccountID, unItemID, RTime32Stamp )
INDEX_FIELD( ItemPreviewsIndex, unAccountID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// ItemPresetInstance
//
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, ItemPresetInstance, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountID, AccountID,	uint32 )	// the account ID of the user who has this item equipped
MEM_FIELD_INT( unPresetID,	PresetID,	uint8 )		// 
MEM_FIELD_INT( unClassID,	ClassID,	uint16 )	// which class/character is this item equipped to?
MEM_FIELD_INT( unSlotID,	SlotID,		uint16 )	// which equipment slot (index) is this item equipped to on that character?
MEM_FIELD_INT( ulItemID,	ItemID,		uint64 )	// ID of the equipped item
PRIMARY_KEYS_CLUSTERED( 100, unAccountID, unPresetID, unClassID, unSlotID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// SelectedItemPreset
// Keeps track of what preset is loaded for what class
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, SelectedItemPreset, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountID,			AccountID,		uint32 )	// Owner
MEM_FIELD_INT( unClassID,			ClassID,		uint16 )	// Class
MEM_FIELD_INT( unPresetID,			PresetID,		uint8 )		// Selected preset
PRIMARY_KEYS_CLUSTERED( 80, unAccountID, unClassID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// PeriodicScoreAccumulation
// Keeps track of certain events (ie., giving out a gift, winning a duel, etc.) for
// a specific time period
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, PeriodicScoreAccumulation, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unAccountID,			AccountID,		uint32 )	// Owner
MEM_FIELD_INT( unEventID,			EventID,		uint32 )	// Event index into item schema
MEM_FIELD_INT( unTimePeriod,		TimePeriod,		uint32 )	// The time period this score is relevant for (this might mean different things based on the event)
MEM_FIELD_INT( unScore,				Score,			uint32 )	// The score/count for this event
PRIMARY_KEYS_CLUSTERED( 80, unAccountID, unEventID, unTimePeriod )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// PeriodicScoreAccumulationLastHandled
// Keeps track of the last time period we handled transitioning for. If this doesn't
// match the current time period then we need to transition again.
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, PeriodicScoreAccumulationLastHandled, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unEventID,			EventID,		uint32 )	// Event index into item schema
MEM_FIELD_INT( unTimePeriod,		TimePeriod,		uint32 )	// The time period this score was last handled for
PRIMARY_KEY_CLUSTERED( 100, unEventID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

//-----------------------------------------------------------------------------
// PeriodicScoreAccumulationGrantedRewards
// Keeps track of the items we granted for the last time period. This could be
// merged into the above table and we could use "has an item been granted?" as
// the criteria for whether a time period had been handled, but there are weird
// edge cases with that (no-one wins an item) and this way we can track full
// grant history and not have to worry about the in-memory table growing unbounded
// over time.
//-----------------------------------------------------------------------------
START_TABLE( k_ESchemaCatalogMain, PeriodicScoreAccumulationGrantedReward, TABLE_PROP_NORMAL )
MEM_FIELD_INT( unEventID,			EventID,		uint32 )	// Event index into item schema
MEM_FIELD_INT( unTimePeriod,		TimePeriod,		uint32 )	// The time period this score was last handled for -- don't query for matches on this because we might skip time periods, but it should always increase
MEM_FIELD_INT( unAccountID,			AccountID,		uint32 )	// The Steam account ID of the guy that got the item granted
MEM_FIELD_INT( unItemOriginalID,	ItemOriginalID,	uint64 )	// The original ID of the item that was granted
PRIMARY_KEY_CLUSTERED( 80, unEventID )
WIPE_TABLE_BETWEEN_TESTS( k_EWipePolicyWipeForAllTests )
ALLOW_WIPE_TABLE_IN_PRODUCTION( false )
END_TABLE

// NEED A CARRIAGE RETURN HERE!
//-------------------------
