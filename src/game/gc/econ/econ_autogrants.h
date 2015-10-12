//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CEconUserSession object
//
// $NoKeywords: $
//=============================================================================//

#ifndef ECON_AUTOGRANTS_H
#define ECON_AUTOGRANTS_H
#ifdef _WIN32
#pragma once
#endif

//======================================================================================================================
// AUTOGRANTING
//
// This sytem is responsible for automatically granting a list of items to players.
// It's evaluated every time the player starts a new session. It won't grant any items
// that have previously been granted to the player.

// AUTOGRANT_FUNCs return NOT_ELIGIBLE if the player isn't eligible to receive this autogrant.
// Otherwise, they return the index into the autogrant list to use
typedef int (*AUTOGRANT_FUNC)( CEconUserSession *pSession );
#define AG_NOT_ELIGIBLE	-1

// AutoGrant Flags
#define AG_FLAG_NONE				0
#define AG_DISABLED					(1<<0)	// This auto grant is disabled. We can never delete autogrant entries, so set this on them instead.
#define AG_FLAG_CHECK_INVENTORY		(1<<1)	// If the item(s) you're granting are NOT-TRADEABLE, and you only want to grant once, you can set this to true. 
// Otherwise, THIS MUST BE FALSE. If TRUE, it'll enable a perf improvement to check the inventory to see if the item has been granted.

class CEconAutogrants
{
public:
	struct autogrant_entry_t
	{
		uint32			unID;
		const char		*pchName;
		AUTOGRANT_FUNC	pGrantFunc;
		uint32			unFlags;					
		CUtlVector<int>	vecDefIndices;			// Init this as NULL, it's used by the system on startup to cache off item indices.
	};

	bool BAddAutogrant( uint32 unAutograntID, const char *pchAutograntName, const char **rpchDefnNames, uint32 cDefn, AUTOGRANT_FUNC pFn, uint32 unFlags );

	void YieldingHandleAutogrants( CEconUserSession *pSession );

private:
	CUtlVector<autogrant_entry_t> m_vecGrants;
};


#endif // ECON_AUTOGRANTS_H
