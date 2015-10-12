#include "cbase.h"
#include "asw_gamerules.h"
#include "c_asw_marine_resource.h"
#include "asw_marine_profile.h"
#include "c_asw_marine.h"
#include "c_asw_player.h"
#include "c_asw_weapon.h"
#include "asw_weapon_medical_satchel_shared.h"
#include "c_asw_door.h"
#include "c_asw_game_resource.h"
//#include "asw_gamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


IMPLEMENT_NETWORKCLASS_ALIASED( ASW_Marine_Resource, DT_ASW_Marine_Resource )

BEGIN_NETWORK_TABLE( CASW_Marine_Resource, DT_ASW_Marine_Resource )
	RecvPropDataTable	( RECVINFO_DT( m_Profile ),0, &REFERENCE_RECV_TABLE( DT_ASW_Marine_Profile ) ),

	RecvPropEHandle (RECVINFO(m_MarineEntity)),
	RecvPropEHandle (RECVINFO(m_Commander)),
	RecvPropInt		(RECVINFO(m_iCommanderIndex)),
	RecvPropInt		(RECVINFO(m_iPrimary), 30 ),
	RecvPropInt		(RECVINFO(m_iSecondary), 30 ),
	RecvPropInt		(RECVINFO(m_iExtra), 30 ),	
	RecvPropBool	(RECVINFO(m_bInfested) ),
	RecvPropBool	(RECVINFO(m_bInhabited) ),
	RecvPropInt		(RECVINFO(m_iServerFiring) ),
	RecvPropInt		(RECVINFO(m_iShotsFired), 16 ),
	//RecvPropFloat		(RECVINFO(m_fDamageTaken) ),
	RecvPropInt		(RECVINFO(m_iAliensKilled), 16 ),
	RecvPropDataTable( RECVINFO_DT( m_TimelineDamageTaken ), 0, &REFERENCE_RECV_TABLE(DT_Timeline) ),
	RecvPropDataTable( RECVINFO_DT( m_TimelineFriendlyFire ), 0, &REFERENCE_RECV_TABLE(DT_Timeline) ),
	RecvPropDataTable( RECVINFO_DT( m_TimelineKills ), 0, &REFERENCE_RECV_TABLE(DT_Timeline) ),
	RecvPropDataTable( RECVINFO_DT( m_TimelineKillsTotal ), 0, &REFERENCE_RECV_TABLE(DT_Timeline) ),
	RecvPropDataTable( RECVINFO_DT( m_TimelineMoneyTotal ), 0, &REFERENCE_RECV_TABLE(DT_Timeline) ),
	RecvPropDataTable( RECVINFO_DT( m_TimelineXPTotal ), 0, &REFERENCE_RECV_TABLE(DT_Timeline) ),
	RecvPropDataTable( RECVINFO_DT( m_TimelineHealth ), 0, &REFERENCE_RECV_TABLE(DT_Timeline) ),
	RecvPropBool	(RECVINFO(m_bTakenWoundDamage) ),
	RecvPropBool	(RECVINFO(m_bActiveCombatArena) ),
	RecvPropBool	(RECVINFO(m_bHealthHalved) ),
	RecvPropArray3( RECVINFO_ARRAY(m_hScavengedLoot), RecvPropEHandle( RECVINFO( m_hScavengedLoot[0] ) ) ),
	RecvPropEHandle	(RECVINFO(m_hWeldingDoor)),
	RecvPropString	(RECVINFO(m_MedalsAwarded) ),
	RecvPropBool	(RECVINFO(m_bUsingEngineeringAura) ),
END_NETWORK_TABLE()

extern ConVar asw_leadership_radius;

C_ASW_Marine_Resource::C_ASW_Marine_Resource()
{
	m_iScannerSoundSkip = 3;
	m_fScannerTime = RandomFloat(1.0f, 2.5f);
	m_bPlayedBlipSound = false;
	m_fFiring = 0;
	m_fLastHealthPercent = 0;
	m_fHurtPulse = 0;
	m_bTakenWoundDamage = 0;
	m_fNextLeadershipTest = 0;
	m_fLeadershipResist = 0;
	m_iServerFiring = 0;
	m_fNextMedsCountTime = 0;	
	m_fCachedMedsPercent = 0;
	m_MedalsAwarded[0] = '\0';
	m_bUsingEngineeringAura = false;
	m_Commander = NULL;
	m_iCommanderIndex = -1;
}

C_ASW_Marine_Resource::~C_ASW_Marine_Resource()
{

}

CASW_Marine_Profile* C_ASW_Marine_Resource::GetProfile(void)
{
	return &m_Profile;
}

C_ASW_Marine* C_ASW_Marine_Resource::GetMarineEntity()
{
	C_BaseEntity* base = m_MarineEntity;
	C_ASW_Marine* marine = (C_ASW_Marine*) base;
	return marine;
}

C_ASW_Player* C_ASW_Marine_Resource::GetCommander()
{
	return dynamic_cast<C_ASW_Player*>(m_Commander.Get());
}

// accessors for the HUD portraits
//   NOTE: Currently we're assuming marine entities are always transmitted to clients
//         and this code relies on that.  In the future we may want to instead periodically transmit this info
//         through this entity and not rely on the marine entity itself.

float C_ASW_Marine_Resource::GetHealthPercent()
{	
	C_ASW_Marine *marine = GetMarineEntity();
	if (!marine)
		return 0;

	float max_health = marine->GetMaxHealth();
	if ( max_health <= 0 )
		return 0;

	float health = marine->GetHealth();

	return clamp(health / max_health, 0.0f, 1.0f);
}

float C_ASW_Marine_Resource::GetInfestedPercent()
{
	C_ASW_Marine *marine = GetMarineEntity();
	if (!marine || !ASWGameRules() || !IsInfested())
		return 0;

	float max_health = marine->GetMaxHealth();
	float fInfestedDamage = (ASWGameRules()->TotalInfestDamage() / 20.0f) * marine->m_fInfestedTime;

	return fInfestedDamage / max_health;
}

float C_ASW_Marine_Resource::GetAmmoPercent()
{
	C_ASW_Marine *marine = GetMarineEntity();
	if (!marine)
		return 0;

	C_ASW_Weapon *weapon = marine->GetActiveASWWeapon();
	if (!weapon)
		return 0;

	float max_ammo = weapon->GetMaxClip1();
	float ammo = weapon->Clip1();   // ammo inside the gun

	return clamp( ammo / max_ammo, 0.0f, 1.0f );
}

float C_ASW_Marine_Resource::GetClipsPercent()
{
	C_ASW_Marine *marine = GetMarineEntity();
	if (!marine)
		return 0;

	C_ASW_Weapon *weapon = marine->GetActiveASWWeapon();
	if (!weapon)
		return 0;

	float max_clips = 8;
	int clips = marine->GetAmmoCount(weapon->GetPrimaryAmmoType());   // ammo the marine is carrying outside the gun
	clips /= weapon->GetMaxClip1();		// divide it down to get the number of clips

	float fResult = clips / max_clips;
	if (fResult > 1)
		fResult = 1.0f;

	return fResult;
}

float C_ASW_Marine_Resource::GetMedsPercent()
{
	if (gpGlobals->curtime < m_fNextMedsCountTime)
	{
		return m_fCachedMedsPercent;
	}
	C_ASW_Marine *marine = GetMarineEntity();
	if (!marine)
		return 0;

	int meds = 0;
	C_ASW_Weapon_Medical_Satchel *primaryweapon = dynamic_cast<C_ASW_Weapon_Medical_Satchel*>(marine->GetASWWeapon(0));
	if (primaryweapon)
		meds+= primaryweapon->Clip1();

	C_ASW_Weapon_Medical_Satchel *secondaryweapon = dynamic_cast<C_ASW_Weapon_Medical_Satchel*>(marine->GetASWWeapon(1));
	if (secondaryweapon)
		meds+= secondaryweapon->Clip1();

	float max_meds = 9;//asw_skill_healing_charges_base.GetInt() + ( asw_skill_healing_charges_step.GetInt() * 5 );
	
	if ( max_meds != 0.0f )
	{
		m_fCachedMedsPercent = float(meds) / float(max_meds);
		if (m_fCachedMedsPercent > 1)
			m_fCachedMedsPercent = 1.0f;
	}
	else
	{
		m_fCachedMedsPercent = 0.0f;
	}

	m_fNextMedsCountTime = gpGlobals->curtime + 0.5f;

	return m_fCachedMedsPercent;
}

bool C_ASW_Marine_Resource::IsFiring()
{
	// if we can directly see the marine and his weapon, then check accurately if he's firing
	//if (GetMarineEntity() && GetMarineEntity()->GetActiveASWWeapon() && !GetMarineEntity()->GetActiveASWWeapon()->IsDormant())
	//{
		//return GetMarineEntity()->GetActiveASWWeapon()->IsFiring();
	//}
	// if not, then see what the server says
	return (m_iServerFiring > 0);
}

// countdown timer for our firing
float C_ASW_Marine_Resource::GetFiringTimer()
{
	return m_fFiring;
}

void C_ASW_Marine_Resource::OnDataChanged(DataUpdateType_t updateType)
{
	GetProfile()->OnDataChanged( updateType );
	if ( updateType == DATA_UPDATE_CREATED )
	{
		SetNextClientThink( gpGlobals->curtime );
	}
	BaseClass::OnDataChanged(updateType);
}

void C_ASW_Marine_Resource::ClientThink()
{
	if (GetHealthPercent() <= 0)
	{
		m_fFiring = 0;
	}
	else
	{
		if (m_iServerFiring == 2)	// firing a slow firing shotgun/pistol type weapon
		{
			float fFireScale = 1.0f;

			//C_ASW_Marine *pMarine = GetMarineEntity();
			//if (pMarine)
			//{
				//C_ASW_Weapon *pWeapon = pMarine->GetActiveASWWeapon();
				//if (pWeapon)
				//{
					//float fRate = pWeapon->GetFireRate();

					//// scale our rate of decay according to the firing rate of the gun
					//if (fRate > 0)
						//fFireScale = 0.8f / fRate;
				//}
			//}
			
			if (m_fFiring > 0)
			{
				m_fFiring = MAX(m_fFiring - gpGlobals->frametime * fFireScale, 0);	//0.8 seconds to fade out with firescale of 1
			}

			if (m_fFiring <= 0)
				m_fFiring += 0.8;
		}
		else
		{
			if (m_fFiring > 0)
			{
				m_fFiring = MAX(m_fFiring - gpGlobals->frametime, 0);
			}

			if (m_iServerFiring == 1)	// firing a rapid fire machine gun type weapon
			{
				m_fFiring = random->RandomFloat(0.5, 1.0f);
			}
		}		
	}
	// tick down a value used for flashing the marine red when hurt
	if (m_fHurtPulse > 0)
	{
		m_fHurtPulse -= gpGlobals->frametime * 2;
		if (m_fHurtPulse < 0)
			m_fHurtPulse = 0;
	}
	int cur_health = GetHealthPercent() * 100.0f;		// strangely have to convert all this to ints otherwise it fires off constantly, probably a rounding error?
	int last_health = m_fLastHealthPercent * 100.0f;
	if (cur_health < last_health)
	{
		m_fHurtPulse = 1.0f;
	}
	m_fLastHealthPercent = GetHealthPercent();

	if (gpGlobals->curtime > m_fNextLeadershipTest)
	{
		UpdateLeadershipBonus();
	}


	SetNextClientThink( CLIENT_THINK_ALWAYS );
}

void C_ASW_Marine_Resource::UpdateLeadershipBonus()
{
	if (GetMarineEntity() && GetHealthPercent() > 0)
	{
		//m_fLeadershipResist = MarineSkills()->GetHighestSkillValueNearby(GetMarineEntity()->GetAbsOrigin(),
			//asw_leadership_radius.GetFloat(), true, false, false, false,
				///ASW_MARINE_SKILL_LEADERSHIP, ASW_MARINE_SUBSKILL_LEADERSHIP_DAMAGE_RESIST);		
		m_fNextLeadershipTest = gpGlobals->curtime + 0.5f;
	}
	else
	{
		m_fNextLeadershipTest = gpGlobals->curtime + 2.0f;
	}
}

// note: assumes marine entity is networked to all clients...
bool C_ASW_Marine_Resource::IsReloading()
{
	if (!GetMarineEntity())
		return false;

	C_ASW_Weapon *pWeapon = GetMarineEntity()->GetActiveASWWeapon();
	if (!pWeapon)
		return false;

	return pWeapon->IsReloading();
}

#define CC_ASW_TIMELINE_DUMP_MACRO( timelineVarSuffix )	\
	void CC_ASW_TIMELINE_DUMP_##timelineVarSuffix( const CCommand &args )							\
	{																								\
		DevMsg( "\n=============\n=============\n" );												\
		C_ASW_Game_Resource *pGameResource = ASWGameResource();										\
		for ( int i = 0; i < pGameResource->GetMaxMarineResources(); i++ )							\
		{																							\
			CASW_Marine_Resource* pMR = pGameResource->GetMarineResource( i );						\
			if ( !pMR )																				\
			{																						\
				continue;																			\
			}																						\
			DevMsg( "MARINE %i\n", i );																\
			for ( int iTime = 0; iTime < pMR->m_Timeline##timelineVarSuffix.Count(); ++iTime )		\
			{																						\
				float flTime = pMR->m_Timeline##timelineVarSuffix.GetValueTime( iTime );			\
				float flValue = pMR->m_Timeline##timelineVarSuffix.GetValue( iTime );				\
				DevMsg( "%.2f %.0f\n", flTime, flValue );											\
			}																						\
		}																							\
		DevMsg( "=============\n=============\n\n" );												\
	}																								\
	static ConCommand asw_timeline_dump_##timelineVarSuffix("asw_timeline_dump_" #timelineVarSuffix, CC_ASW_TIMELINE_DUMP_##timelineVarSuffix, 0 );

CC_ASW_TIMELINE_DUMP_MACRO( DamageTaken )
CC_ASW_TIMELINE_DUMP_MACRO( Kills )
CC_ASW_TIMELINE_DUMP_MACRO( Health )
