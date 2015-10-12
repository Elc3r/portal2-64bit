//========= Copyright 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "tf_gc.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

int AutoGrant_EmployeeBadge( CEconUserSession *pSession );
int AutoGrant_TF2Birthday2011( CEconUserSession *pSession );
int AutoGrant_TF2Manniversary2011( CEconUserSession *pSession );
int AutoGrant_TF2Halloween2011( CEconUserSession *pSession );			// note: grants items *from* 2011 Halloween event, but grants them every year
int AutoGrant_TF2Christmas2011( CEconUserSession *pSession );			// note: grants items *from* 2011 Christmas event, but grants them every year
int AutoGrant_TF2SecretSaxton2011( CEconUserSession *pSession );		// note: grants items *from* 2011 Christmas event, but grants them every year

// -------------------------------------------------------------------------
// Purpose: Executes autogrant rules.
// -------------------------------------------------------------------------
bool GCTF_PerformAutogrants( void )
{
	static const char *rpchBadgeTypes [] =
	{	
		"Employee Badge A",
		"Employee Badge B",
		"Employee Badge C",
		"Employee Badge Plat"
	};

	static const char *rpchBirthdayNoisemaker [] =
	{
		"Noise Maker - TF Birthday"
	};

	static const char *rpchBirthdayHat2011 [] =
	{
		"TF Birthday Hat 2011"
	};

	static const char *rpchManniversaryPackage [] =
	{
		"Manniversary Giveaway Package"
	};

	static const char *rpchHalloweenCauldron2011 [] =
	{
		"Halloween Giveaway Package 2011 (Cauldron)"
	};

	static const char *rpchWinterNoisemaker2011 [] =
	{
		"Noise Maker - Winter 2011"
	};

	static const char *rpchWinterSecretSaxton2011 [] =
	{
		"Gift - 1 Player"
	};

	static const char *rpchWinterGiftBadge2011 [] =
	{
		"Spirit Of Giving"
	};
	
	bool bSuccess = true;
	bSuccess &= GEconManager()->GetAutogrants().BAddAutogrant( 1, "Bugged Employee Badge", NULL, 0, NULL, AG_DISABLED );
	bSuccess &= GEconManager()->GetAutogrants().BAddAutogrant( 2, "Employee Badge", rpchBadgeTypes, Q_ARRAYSIZE( rpchBadgeTypes ), AutoGrant_EmployeeBadge, AG_FLAG_CHECK_INVENTORY );
	bSuccess &= GEconManager()->GetAutogrants().BAddAutogrant( 3, "Earbuds", NULL, 0, NULL, AG_DISABLED );
	bSuccess &= GEconManager()->GetAutogrants().BAddAutogrant( 4, "Halo", NULL, 0, NULL, AG_DISABLED );
	bSuccess &= GEconManager()->GetAutogrants().BAddAutogrant( 5, "Christmas Key 2010", NULL, 0, NULL, AG_DISABLED );
	bSuccess &= GEconManager()->GetAutogrants().BAddAutogrant( 6, "Noise Maker - TF Birthday", rpchBirthdayNoisemaker, Q_ARRAYSIZE( rpchBirthdayNoisemaker ), &AutoGrant_TF2Birthday2011, AG_FLAG_CHECK_INVENTORY );
	bSuccess &= GEconManager()->GetAutogrants().BAddAutogrant( 7, "TF Birthday Hat 2011", rpchBirthdayHat2011, Q_ARRAYSIZE( rpchBirthdayHat2011 ), &AutoGrant_TF2Birthday2011, AG_FLAG_CHECK_INVENTORY );
	bSuccess &= GEconManager()->GetAutogrants().BAddAutogrant( 8, "TF Birthday Hat 2011", rpchManniversaryPackage, Q_ARRAYSIZE( rpchManniversaryPackage ), &AutoGrant_TF2Manniversary2011, AG_FLAG_CHECK_INVENTORY );
	bSuccess &= GEconManager()->GetAutogrants().BAddAutogrant( 9, "Halloween Giveaway Package 2011 (Cauldron)", rpchHalloweenCauldron2011, Q_ARRAYSIZE( rpchHalloweenCauldron2011 ), &AutoGrant_TF2Halloween2011, AG_FLAG_CHECK_INVENTORY );
	bSuccess &= GEconManager()->GetAutogrants().BAddAutogrant( 10, "Winter Noisemaker 2011", rpchWinterNoisemaker2011, Q_ARRAYSIZE( rpchWinterNoisemaker2011 ), &AutoGrant_TF2Christmas2011, AG_FLAG_CHECK_INVENTORY );
	bSuccess &= GEconManager()->GetAutogrants().BAddAutogrant( 11, "Gift - 1 Player", rpchWinterSecretSaxton2011, Q_ARRAYSIZE( rpchWinterSecretSaxton2011 ), &AutoGrant_TF2SecretSaxton2011, AG_FLAG_CHECK_INVENTORY );
	bSuccess &= GEconManager()->GetAutogrants().BAddAutogrant( 12, "Spirit Of Giving", rpchWinterGiftBadge2011, Q_ARRAYSIZE( rpchWinterGiftBadge2011 ), &AutoGrant_TF2Christmas2011, AG_FLAG_CHECK_INVENTORY );
	
	return bSuccess;
}

// -------------------------------------------------------------------------
// Purpose:
// -------------------------------------------------------------------------
int AutoGrant_TF2Birthday2011( CEconUserSession *pSession )
{
	CRTime curTime;
	curTime.SetToCurrentTime();

	CRTime cutoffTime( CRTime::RTime32FromString( "2011-08-25 16:00:00" ) );

	// Stop granting the item after the birthday event has ended.
	if ( curTime > cutoffTime )
		return AG_NOT_ELIGIBLE;

	// If we're in the event, grant the 0th item.
	return 0;
}

// -------------------------------------------------------------------------
// Purpose:
// -------------------------------------------------------------------------
int AutoGrant_TF2Manniversary2011( CEconUserSession *pSession )
{
	CRTime curTime;
	curTime.SetToCurrentTime();

	CRTime cutoffTime( CRTime::RTime32FromString( "2011-10-19 16:00:00" ) );

	// Stop granting the item after the Manniversary event has ended (about one week after the event goes live)
	if ( curTime > cutoffTime )
		return AG_NOT_ELIGIBLE;

	// If we're in the event, grant the 0th item.
	return 0;
}

// -------------------------------------------------------------------------
// Purpose:
// -------------------------------------------------------------------------
int AutoGrant_TF2Halloween2011( CEconUserSession *pSession )
{
	if ( !GGCTF()->IsHolidayActive( kHoliday_Halloween ) )
		return AG_NOT_ELIGIBLE;

	return 0;
}

// -------------------------------------------------------------------------
// Purpose:
// -------------------------------------------------------------------------
int AutoGrant_TF2Christmas2011( CEconUserSession *pSession )
{
	if ( !GGCTF()->IsHolidayActive( kHoliday_Christmas ) )
		return AG_NOT_ELIGIBLE;

	return 0;
}

// -------------------------------------------------------------------------
// Purpose:
// -------------------------------------------------------------------------
int AutoGrant_TF2SecretSaxton2011( CEconUserSession *pSession )
{
	if ( !GGCTF()->IsHolidayActive( kHoliday_Christmas ) )
		return AG_NOT_ELIGIBLE;

	if ( !pSession || !pSession->GetEconSOCache() || pSession->GetEconSOCache()->GetIsFreeAccount() )
		return AG_NOT_ELIGIBLE;

	return 0;
}

// -------------------------------------------------------------------------
// Purpose: Return the index of the employee badge to drop if the player is eligible to receive: "Employee Badge"
// -------------------------------------------------------------------------
int AutoGrant_EmployeeBadge( CEconUserSession *pSession )
{
	// Grant to players after it's been a week since they first played.
	CEconGameAccount *pGameAccount = pSession->GetEconGameAccount();
	if ( pGameAccount )
	{
		RTime32 tWeekAfterStart = CRTime::RTime32DateAdd( pGameAccount->Obj().m_rtime32FirstPlayed, 1, k_ETimeUnitWeek );
		if ( tWeekAfterStart < CRTime::RTime32TimeCur() )
		{
			// See which badge the player is eligible for.
			// parse time from string "YYYY-MM-DD hh:mm:ss" or just "YYYY-MM-DD", the ' ',':','-' are optional
			RTime32 TF2ShipTime = CRTime::RTime32FromString( "2007-10-10 00:00:00" );

			// Prior to release (beta tester): Platinum
			if ( pGameAccount->Obj().m_rtime32FirstPlayed < TF2ShipTime )
				return 3;

			// Within 3 months of release: Gold
			RTime32 tGoldBadge = CRTime::RTime32DateAdd( TF2ShipTime, 3, k_ETimeUnitMonth );
			if ( pGameAccount->Obj().m_rtime32FirstPlayed < tGoldBadge )
				return 0;

			// Within 1 year of release: Silver
			RTime32 tSilverBadge = CRTime::RTime32DateAdd( TF2ShipTime, 1, k_ETimeUnitYear );
			if ( pGameAccount->Obj().m_rtime32FirstPlayed < tSilverBadge )
				return 1;

			// Bronze badge
			return 2;
		}
	}

	return AG_NOT_ELIGIBLE;
}