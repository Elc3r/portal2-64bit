
#include "cbase.h"
#include "c_asw_weapon.h"
#include "c_asw_ammo.h"
#include "c_asw_marine.h"
#include "c_asw_player.h"
#include "in_buttons.h"
#include "fx.h"
#include "precache_register.h"
#include "c_breakableprop.h"
#include "asw_marine_skills.h"
#include "datacache/imdlcache.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "c_asw_fx.h"
#include "prediction.h"
#include <vgui/ISurface.h>
#include <vgui_controls/Panel.h>
#include <vgui/ILocalize.h>
#include "asw_gamerules.h"
#include "asw_util_shared.h"
#include "asw_weapon_parse.h"
#include "dlight.h"
#include "r_efx.h"
#include "asw_persistent_items.h"
#include "c_playerresource.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

BEGIN_NETWORK_TABLE_NOBASE( C_ASW_Weapon, DT_ASWLocalWeaponData )
	RecvPropIntWithMinusOneFlag( RECVINFO(m_iClip1 )),
	RecvPropIntWithMinusOneFlag( RECVINFO(m_iClip2 )),
	RecvPropInt( RECVINFO(m_iPrimaryAmmoType )),
	RecvPropInt( RECVINFO(m_iSecondaryAmmoType )),

	RecvPropFloat(RECVINFO(m_fReloadStart)),
	RecvPropFloat(RECVINFO(m_fFastReloadStart)),
	RecvPropFloat(RECVINFO(m_fFastReloadEnd)),
END_NETWORK_TABLE()

BEGIN_NETWORK_TABLE_NOBASE( C_ASW_Weapon, DT_ASWActiveLocalWeaponData )
	RecvPropTime( RECVINFO( m_flNextPrimaryAttack ) ),
	RecvPropTime( RECVINFO( m_flNextSecondaryAttack ) ),
	RecvPropInt( RECVINFO( m_nNextThinkTick ) ),
	RecvPropTime( RECVINFO( m_flTimeWeaponIdle ) ),
END_NETWORK_TABLE()

IMPLEMENT_NETWORKCLASS_ALIASED( ASW_Weapon, DT_ASW_Weapon )

BEGIN_NETWORK_TABLE( CASW_Weapon, DT_ASW_Weapon )
	RecvPropBool		( RECVINFO( m_bIsFiring ) ),
	RecvPropBool		( RECVINFO( m_bInReload ) ),	
	//RecvPropFloat		( RECVINFO( m_flDamage ) ),	  //don't need to network these as they get set in shared code
	//RecvPropFloat		( RECVINFO( m_flFireRate ) ),	
	//RecvPropInt			( RECVINFO( m_iNumPellets ) ),	
	RecvPropBool		( RECVINFO( m_bIsIdentified ) ),	
	RecvPropDataTable("ASWLocalWeaponData", 0, 0, &REFERENCE_RECV_TABLE(DT_ASWLocalWeaponData)),
	RecvPropDataTable("ASWActiveLocalWeaponData", 0, 0, &REFERENCE_RECV_TABLE(DT_ASWActiveLocalWeaponData)),
	RecvPropArray3		( RECVINFO_ARRAY(m_iCrits), RecvPropInt( RECVINFO(m_iCrits[0])) ),
	RecvPropTime( RECVINFO( m_fLastStoredCrit ) ),
	RecvPropInt( RECVINFO(m_iAssignedToPlayer )),
	RecvPropFloat(RECVINFO(m_fAssignedPickupDenyTime)),
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( C_ASW_Weapon )
	DEFINE_PRED_FIELD( m_nNextThinkTick, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD_TOL( m_flNextPrimaryAttack, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),	
	DEFINE_PRED_FIELD_TOL( m_flNextSecondaryAttack, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),
	DEFINE_PRED_FIELD( m_iPrimaryAmmoType, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_iSecondaryAmmoType, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_iClip1, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),			
	DEFINE_PRED_FIELD( m_iClip2, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),			

	DEFINE_PRED_FIELD( m_bIsFiring, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_bInReload, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_iBurstShotsRemaining, FIELD_INTEGER, FTYPEDESC_NOERRORCHECK ),
	DEFINE_PRED_FIELD_TOL( m_fReloadStart, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.1f ),
	DEFINE_FIELD( m_fReloadProgress, FIELD_FLOAT ),
	DEFINE_PRED_FIELD_TOL( m_fFastReloadStart, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.1f ),
	DEFINE_PRED_FIELD_TOL( m_fFastReloadEnd, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.1f ),
	DEFINE_FIELD( m_bActiveReloadSuccess, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_bActiveReloadFailure, FIELD_BOOLEAN ),
	DEFINE_PRED_ARRAY( m_iCrits, FIELD_INTEGER,  ASW_MAX_STORED_CRITS, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD_TOL( m_fLastStoredCrit, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.1f ),
	DEFINE_PRED_FIELD( m_iAssignedToPlayer, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD_TOL( m_fAssignedPickupDenyTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),	

	DEFINE_FIELD( m_fReloadClearFiringTime, FIELD_FLOAT ),
	DEFINE_FIELD( m_flDelayedFire, FIELD_FLOAT ),
	DEFINE_FIELD( m_bShotDelayed, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_hLaserSight, FIELD_EHANDLE ),	

END_PREDICTION_DATA()
//DEFINE_PRED_FIELD_TOL( m_flNextCoolTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, TD_MSECTOLERANCE ),

ConVar asw_red_muzzle_r("asw_red_muzzle_r", "255");
ConVar asw_red_muzzle_g("asw_red_muzzle_g", "128");
ConVar asw_red_muzzle_b("asw_red_muzzle_b", "128");
extern ConVar muzzleflash_light;
ConVar asw_muzzle_light_radius_min( "asw_muzzle_light_radius_min", "50", FCVAR_CHEAT );
ConVar asw_muzzle_light_radius_max( "asw_muzzle_light_radius_max", "100", FCVAR_CHEAT );
ConVar asw_muzzle_light( "asw_muzzle_light", "255 192 64 6", FCVAR_CHEAT );
ConVar asw_laser_sight( "asw_laser_sight", "1", FCVAR_ARCHIVE );

ConVar asw_item_glow_enabled( "asw_item_glow_enabled", "1", FCVAR_CHEAT, "If set to 1, uses the glow outline shader to draw attention to usable items.  If set to 0, uses the circling polygon particle system instead." );

extern ConVar asw_use_item_identification;
extern ConVar asw_use_particle_tracers;
extern ConVar asw_assigned_item_deny_pickup;

CUtlVector<IASW_Client_Usable_Entity*>	g_ClientPickups;

C_ASW_Weapon::C_ASW_Weapon() :
m_GlowObject( this ),
m_flGlowPulseStartTime( 0.0f )
{
	SetPredictionEligible( true );
	m_iEquipmentListIndex = -1;
	m_fLastMuzzleFlashTime = 0;
	m_fMuzzleFlashScale = -1;
	m_fTurnRateModifier = 1.0f;
	m_fReloadClearFiringTime = 0;
	m_fFiringTurnRateModifier = 0.7f;
	
	m_bShotDelayed = 0;
	m_flDelayedFire = 0;
	m_bWasHidden = false;

	m_fLastStoredCrit = 0;

	m_fReloadStart = 0;
	m_fReloadProgress = 0;
	m_fFastReloadStart = 0;
	m_fFastReloadEnd = 0;
	m_bActiveReloadSuccess = false;
	m_bActiveReloadFailure = false;

	m_iAssignedToPlayer = 0;
	m_fAssignedPickupDenyTime = 0;
	m_pChargedCritEffect = NULL;

	m_nUseIconTextureID = -1;
	m_bWeaponCreated = false;

	m_flDamage		= 1;
	m_flFireRate	= 0.1;
	m_flReloadTime	= 1.0;
	m_flReloadFailTime = 1.0;
	m_iNumPellets	= 1;
	m_iMaxClip1		= 1;
	m_iBurstShotsRemaining = 0;

	m_flBurnDamage		= 0;
	m_flBurnDuration	= 0;

	m_pPlayerWeaponModel = NULL;
	m_pWorldWeaponModel = NULL;

	m_bIsIdentified = false;

	m_nMuzzleAttachment = 0;
	m_nLastMuzzleAttachment = 0;

	g_ClientPickups.AddToTail( this );
}


C_ASW_Weapon::~C_ASW_Weapon()
{
	if ( m_hLaserSight.Get() )
	{
		UTIL_Remove( m_hLaserSight );
		m_hLaserSight = NULL;
	}

	if ( m_hSparkles )
	{
		ParticleProp()->StopEmissionAndDestroyImmediately( m_hSparkles );
		m_hSparkles = NULL;
	}

	if ( m_pChargedCritEffect )
	{
		ParticleProp()->StopEmissionAndDestroyImmediately( m_pChargedCritEffect );
		m_pChargedCritEffect = NULL;
	}

	g_ClientPickups.FindAndRemove( this );
}

void C_ASW_Weapon::OnDataChanged( DataUpdateType_t type )
{	
	bool bPredict = ShouldPredict();
	if (bPredict)
	{
		SetPredictionEligible( true );
	}
	else
	{
		SetPredictionEligible( false );
	}

	BaseClass::OnDataChanged( type );

	if ( GetPredictable() && !bPredict )
		ShutdownPredictable();

	if ( type == DATA_UPDATE_CREATED )
	{
		InitWeaponData();

		m_bWeaponCreated = true;

		QualityVisualization();
		AttributeVisualization();
		CheckProvideAttributes();
	}

	if ( type == DATA_UPDATE_CREATED || IsEffectActive( EF_NODRAW ) != m_bWasHidden )
	{
		if ( m_hLaserSight.Get() )
		{
			if ( IsEffectActive( EF_NODRAW ) )
				m_hLaserSight->AddEffects( EF_NODRAW );
			else
				m_hLaserSight->RemoveEffects( EF_NODRAW );
		}
			
		if ( m_pChargedCritEffect )
		{
			ParticleProp()->StopEmissionAndDestroyImmediately( m_pChargedCritEffect );
			m_pChargedCritEffect = NULL;
		}
	}

	if ( GetOwner() && !IsEffectActive( EF_NODRAW ) )
	{
		if ( GetStoredCrit(0) > 0 )
		{
			if ( !m_pChargedCritEffect )
				m_pChargedCritEffect = ParticleProp()->Create( "muzzle_charged_crit", PATTACH_POINT_FOLLOW, GetMuzzleAttachment() );

			if ( m_pChargedCritEffect )
			{
				Color colorCrit = ASWGameRules()->GetCritIconColoring( GetStoredCrit(0) );
				int r, g, b;
				r = colorCrit.r();
				g = colorCrit.g();
				b = colorCrit.b();
				m_pChargedCritEffect->SetControlPoint( 10, Vector( r, g, b ) );
			}
		}

		if ( GetStoredCrit(0) == 0 && m_pChargedCritEffect )
		{
			ParticleProp()->StopEmissionAndDestroyImmediately( m_pChargedCritEffect );
			m_pChargedCritEffect = NULL;
		}
	}

	UpdateGroundHighlightEffects();

	// Allow other clients to update effects, etc on melee weapons -
	//  if we need to do much more than this we should probably just give the weapons a clientthink though
	C_ASW_Marine *pMarine = GetMarine();
	if ( pMarine )
	{
		UpdateEffects();
	}

	m_bWasHidden = IsEffectActive( EF_NODRAW );
}

bool C_ASW_Weapon::ShouldPredict( void )
{
	C_BasePlayer *pOwner = NULL;
	C_ASW_Marine *pMarine = NULL;

	pMarine = dynamic_cast<C_ASW_Marine*>(GetOwner());
	if (pMarine)
	{
		if (pMarine->m_Commander && pMarine->IsInhabited())
			pOwner = pMarine->GetCommander();
	}

	if (!pMarine)
		pOwner = ToBasePlayer( GetOwner() );

	if ( C_BasePlayer::IsLocalPlayer( pOwner ) )
		return true;

	return BaseClass::ShouldPredict();
}

C_BasePlayer *C_ASW_Weapon::GetPredictionOwner( void )
{
	C_ASW_Marine *pMarine = dynamic_cast<C_ASW_Marine*>(GetOwner());
	if (pMarine)
	{
		return pMarine->GetCommander();
	}
	return NULL;
}

int C_ASW_Weapon::GetMuzzleAttachment( void )
{
	if ( m_nMuzzleAttachment == 0 )
	{
		// lazy initialization
		m_nMuzzleAttachment = LookupAttachment( "muzzle" );
	}
	return m_nMuzzleAttachment;
}

void C_ASW_Weapon::SetMuzzleAttachment( int nNewAttachment )
{
	m_nMuzzleAttachment = nNewAttachment;
}

float C_ASW_Weapon::GetMuzzleFlashScale( void )
{
	// if we haven't calculated the muzzle scale based on the carrying marine's skill yet, then do so
	C_ASW_Marine *pMarine = GetMarine();
	if ( pMarine && pMarine->BuffManager()->GetActiveBuff( "Damage Amp" ) )
	{
		return 1.5f * 1.2f;
	}
	else if (m_fMuzzleFlashScale == -1)
	{
		
		//if (pMarine)
			//m_fMuzzleFlashScale = 1.5f * MarineSkills()->GetSkillBasedValueByMarine(pMarine, ASW_MARINE_SKILL_ACCURACY, ASW_MARINE_SUBSKILL_ACCURACY_MUZZLE);
		//else
			return 1.5f;
	}
	return m_fMuzzleFlashScale;
}

bool C_ASW_Weapon::GetMuzzleFlashRed()
{
	return ((GetMuzzleFlashScale() / 1.5f) >= 1.15f);	// red if our muzzle flash is the biggest size based on our skill
}

void C_ASW_Weapon::ProcessMuzzleFlashEvent()
{
	// we don't want weapons like the shotgun (which calls this for each pellet) to crates muzzles multiple times a frame
	// but we want PDWs to be able to do this.  We get around this by checking the last muzzle attachment that was used
	// in the case of the PDW, it alternates back and forth, but should still never get called twice for the same attachment in the same frame
	int iAttachment = GetMuzzleAttachment();
	if ( m_fLastMuzzleFlashTime == gpGlobals->curtime && m_nLastMuzzleAttachment == iAttachment )
		return;

	m_nLastMuzzleAttachment = iAttachment;
	m_fLastMuzzleFlashTime = gpGlobals->curtime;	// store when we last fired, used for some clientside animation stuff
	// if this weapon is a flamethrower type weapon, then tell our marine's flame emitter
	//  to work for a while instead of muzzle flashing
	if (ShouldMarineFlame())
	{
		C_ASW_Marine* pMarine = dynamic_cast<C_ASW_Marine*>(GetOwner());
		if (pMarine)
			pMarine->m_fFlameTime = gpGlobals->curtime + GetFireRate() + 0.02f;
		return;
	}

	// attach muzzle flash particle system effect
	if ( iAttachment > 0 )
	{
		if ( asw_use_particle_tracers.GetBool() )
		{
			FX_ASW_ParticleMuzzleFlashAttached( GetRefEHandle(), iAttachment, GetMuzzleFlashRed() );
		}
		else
		{
			float flScale = GetMuzzleFlashScale();		
			if (GetMuzzleFlashRed())
			{			
				FX_ASW_RedMuzzleEffectAttached( flScale, GetRefEHandle(), iAttachment, NULL, false );
			}
			else
			{
				FX_ASW_MuzzleEffectAttached( flScale, GetRefEHandle(), iAttachment, NULL, false );
			}
		}
	}

	// If we have an attachment, then stick a light on it.
	if ( muzzleflash_light.GetBool() )
	{
		Vector vAttachment;
		QAngle dummyAngles;
		if ( GetAttachment( 1, vAttachment, dummyAngles ) )
		{
			// Make an elight
			dlight_t *el = effects->CL_AllocDlight( LIGHT_INDEX_MUZZLEFLASH + index );
			el->origin = vAttachment;
			el->radius = random->RandomFloat( asw_muzzle_light_radius_min.GetFloat(), asw_muzzle_light_radius_max.GetFloat() ); 
			el->decay = el->radius / 0.05f;
			el->die = gpGlobals->curtime + 0.05f;
			Color c = asw_muzzle_light.GetColor();
			el->color.r = c.r();
			el->color.g = c.g();
			el->color.b = c.b();
			el->color.exponent = c.a(); 
		}
	}
	OnMuzzleFlashed();	
}


bool C_ASW_Weapon::Simulate()
{
	SimulateLaserPointer();

	BaseClass::Simulate();

	return asw_laser_sight.GetBool();
}

void C_ASW_Weapon::ClientThink()
{
	bool bIsUsingGlow = asw_item_glow_enabled.GetBool();
	if ( ( bIsUsingGlow && m_hSparkles ) || ( !bIsUsingGlow && m_GlowObject.IsRendering() ) )
	{
		UpdateGroundHighlightEffects();
	}
	
	if ( bIsUsingGlow && m_GlowObject.IsRendering() )
	{
		float flTime = gpGlobals->curtime - m_flGlowPulseStartTime;
		m_GlowObject.SetAlpha( cosf( flTime * 6.0f ) * 0.1f + 0.5f );
	}
}

bool C_ASW_Weapon::ShouldDraw()
{
	// If it's a player, then only show active weapons
	C_ASW_Marine* pMarine = dynamic_cast<C_ASW_Marine*>(GetOwner());
	if (pMarine)
	{
		if ( pMarine->IsEffectActive( EF_NODRAW ) )
		{
			return false;
		}

		return (pMarine->GetActiveWeapon() == this);
	}
	if (!BaseClass::ShouldDraw())
	{
		return false;
	}
	return true;
}

// check for directly targeting allies/enemies under the mouse cursor
void C_ASW_Weapon::MouseOverEntity( C_BaseEntity *pEnt, Vector vecCrosshairAimingPos )
{

}

//-----------------------------------------------------------------------------
// Purpose: Returns true if this client's carrying this weapon
//-----------------------------------------------------------------------------
bool C_ASW_Weapon::IsCarriedByLocalPlayer( void )
{
	if ( !GetOwner() )
		return false;

	C_ASW_Marine* pMarine = dynamic_cast<C_ASW_Marine*>( GetOwner() );
	if ( !pMarine || !pMarine->GetCommander() || !pMarine->IsInhabited() )
		return false;

	return ( C_BasePlayer::IsLocalPlayer( pMarine->GetCommander() ) );
}

//-----------------------------------------------------------------------------
// Purpose: Returns true if this weapon is the local client's currently wielded weapon
//-----------------------------------------------------------------------------
bool C_ASW_Weapon::IsActiveByLocalPlayer( void )
{
	if ( IsCarriedByLocalPlayer() )
	{
		return (m_iState == WEAPON_IS_ACTIVE);
	}

	return false;
}

ShadowType_t C_ASW_Weapon::ShadowCastType()
{
//#ifdef DEBUG
	//return SHADOWS_NONE;
//#endif
	return SHADOWS_RENDER_TO_TEXTURE;
}

const char* C_ASW_Weapon::GetPartialReloadSound(int iPart)
{
	switch (iPart)
	{
		case 1: return "ASW_Rifle.ReloadB"; break;
		case 2: return "ASW_Rifle.ReloadC"; break;
		default: break;
	};
	return "ASW_Rifle.ReloadA";
}

void C_ASW_Weapon::ASWReloadSound(int iType)
{
	int iPitch = 100;
	const char *shootsound = GetPartialReloadSound(iType);
	if ( !shootsound || !shootsound[0] )
		return;
	CSoundParameters params;
		
	if ( !GetParametersForSound( shootsound, params, NULL ) )
		return;

	float soundtime = 0;
	EmitSound_t playparams(params);
	if (soundtime != 0)
		playparams.m_flSoundTime = soundtime;
	playparams.m_nPitch = iPitch;

	C_ASW_Player *pPlayer = GetCommander();

	if ( params.play_to_owner_only )
	{
		// Am I only to play to my owner?
		if ( pPlayer && GetOwner() && pPlayer->GetMarine() == GetOwner() )
		{
			CSingleUserRecipientFilter filter( pPlayer );
			if ( prediction->InPrediction() && IsPredicted() )
			{
				filter.UsePredictionRules();
			}
			EmitSound(filter, GetOwner()->entindex(), playparams);
			//EmitSound( filter, GetOwner()->entindex(), shootsound, NULL, soundtime );
		}
	}
	else
	{
		// Play weapon sound from the owner
		if ( GetOwner() )
		{
			CPASAttenuationFilter filter( GetOwner(), params.soundlevel );
			if ( prediction->InPrediction() && IsPredicted() )
			{
				filter.UsePredictionRules();
			}
			EmitSound(filter, GetOwner()->entindex(), playparams);
		}
		// If no owner play from the weapon (this is used for thrown items)
		else
		{
			CPASAttenuationFilter filter( this, params.soundlevel );
			if ( prediction->InPrediction() && IsPredicted() )
			{
				filter.UsePredictionRules();
			}
			EmitSound( filter, entindex(), shootsound, NULL, soundtime ); 
		}
	}
}

// attach laser sight to all guns with that attachment
void C_ASW_Weapon::CreateLaserSight( int iSightColor )
{	
	int iAttachment = LookupAttachment( "laser" );
	if ( iAttachment <= 0 )
	{
		return;
	}

	C_BaseAnimating *pEnt = new C_BaseAnimating;
	if (!pEnt)
	{
		Msg("Error, couldn't create new C_BaseAnimating\n");
		return;
	}
	if (!pEnt->InitializeAsClientEntity( "models/swarm/shouldercone/lasersight.mdl", false ))
	{
		Msg("Error, couldn't InitializeAsClientEntity\n");
		pEnt->Release();
		return;
	}
	pEnt->SetParent( this, iAttachment );
	pEnt->SetLocalOrigin( Vector( 0, 0, 0 ) );
	pEnt->SetLocalAngles( QAngle( 0, 0, 0 ) );	
	pEnt->SetSolid( SOLID_NONE );
	pEnt->RemoveEFlags( EFL_USE_PARTITION_WHEN_NOT_SOLID );
	switch ( iSightColor )
	{
		case 0:
			pEnt->SetRenderColor( 255, 0, 0 );
			break;
		case 1:
			pEnt->SetRenderColor( 0, 255, 0 );
			break;
		case 2:
			pEnt->SetRenderColor( 0, 0, 255 );
			break;
		case 3:
			pEnt->SetRenderColor( 0, 255, 255 );
			break;
		default:
			pEnt->SetRenderColor( 255, 0, 0 );
			break;
	}

	m_hLaserSight = pEnt;
}

const char *C_ASW_Weapon::GetSparkleEffectName( void )
{
	/*
	CAttributeContainer *pAttributeContainer = GetAttributeContainer();

	if ( pAttributeContainer )
	{
		CScriptCreatedItem *pItem = pAttributeContainer->GetItem();

		if ( pItem && pItem->GetItemQuality() == AE_RARITY2 )
		{
			return "rare_item_sparkle";
		}
	}
	*/

	return "item_sparkle";
}


//-----------------------------------------------------------------------------
// Dropped weapon functions
//-----------------------------------------------------------------------------

// TODO: Build icon and 'take' text from the weapon classname instead of needing an array like this?
static char const *s_WeaponDetails[][3]={
	"asw_weapon_medkit",			"vgui/swarm/UseIcons/UseIconTakeMedkit",		 "#asw_take_medkit",
	"asw_weapon_sentry",			"vgui/swarm/UseIcons/UseIconTakeSentryCase",	 "#asw_take_sentry_case",
	"asw_weapon_ammo_bag",			"vgui/swarm/UseIcons/UseIconTakeAmmoBag",		 "#asw_take_ammo_bag",
	"asw_weapon_medical_satchel",	"vgui/swarm/UseIcons/UseIconTakeMedSatchel",	 "#asw_take_med_satchel",
	"asw_weapon_stim",				"vgui/swarm/UseIcons/UseIconTakeStimPack",		 "#asw_take_stim_pack",
	"asw_weapon_flares",			"vgui/swarm/UseIcons/UseIconTakeFlares",		 "#asw_take_flares",
	"asw_weapon_mines",				"vgui/swarm/UseIcons/UseIconTakeMines",			 "#asw_take_mines",
	"asw_weapon_hornet_barrage",	"vgui/swarm/UseIcons/UseIconTakeHornetBarrage",	 "#asw_take_hornet_barrage",
	"asw_weapon_welder",			"vgui/swarm/UseIcons/UseIconTakeWelder",		 "#asw_take_flashlight",
	"asw_weapon_rifle",				"vgui/swarm/UseIcons/UseIconTakeRifle",			 "#asw_take_welder",
	"asw_weapon_prifle",			"vgui/swarm/UseIcons/UseIconTakePRifle",		 "#asw_take_prifle",
	"asw_weapon_autogun",			"vgui/swarm/UseIcons/UseIconTakeAutogun",		 "#asw_take_autogun",
	"asw_weapon_shotgun",			"vgui/swarm/UseIcons/UseIconTakeShotgun",		 "#asw_take_shotgun",
	"asw_weapon_vindicator",		"vgui/swarm/UseIcons/UseIconTakeVindicator",	 "#asw_take_vindicator",
	"asw_weapon_flamer",			"vgui/swarm/UseIcons/UseIconTakeFlamer",		 "#asw_take_flamer",
	"asw_weapon_fire_extinguisher", "vgui/swarm/UseIcons/UseIconTakeFireExt",		 "#asw_take_fire_ext",
	"asw_weapon_flashlight",		"vgui/swarm/UseIcons/UseIconTakeFlashlight",	 "#asw_take_flashlight",
	"asw_weapon_grenades",			"vgui/swarm/UseIcons/UseIconTakeGrenades",		 "#asw_take_grenades",
	"asw_weapon_mining_laser",		"vgui/swarm/UseIcons/UseIconTakeMiningLaser",	 "#asw_take_mining_laser",
	"asw_weapon_chainsaw",			"vgui/swarm/UseIcons/UseIconTakeChainsaw",		 "#asw_take_chainsaw",
	"asw_weapon_pistol",			"vgui/swarm/UseIcons/UseIconTakePistol",		 "#asw_take_pistol",
	"asw_weapon_railgun",			"vgui/swarm/UseIcons/UseIconTakeRailgun",		 "#asw_take_railgun",
	"asw_weapon_pdw",				"vgui/swarm/UseIcons/UseIconTakePDW",			 "#asw_take_pdw",
	"asw_weapon_quest_item",		"vgui/swarm/UseIcons/UseIconTakeQuestItem",		 "#asw_take_quest_item",
};


int C_ASW_Weapon::GetUseIconTextureID()
{
	if (m_nUseIconTextureID == -1)
	{
		// load in each of the textures used by pickups
		m_nUseIconTextureID = vgui::surface()->CreateNewTextureID();
		
		int num_weapons = NELEMS(s_WeaponDetails);
		const char *szTexture = "vgui/swarm/UseIcons/UseIconTakeRifle";
		for (int i=0;i<num_weapons;i++)
		{
			if ( !Q_stricmp(s_WeaponDetails[i][0], GetClassname() ) )
			{
				szTexture = s_WeaponDetails[i][1];
				break;
			}
		}
		
		vgui::surface()->DrawSetTextureFile( m_nUseIconTextureID, szTexture, true, false);
	}

	return m_nUseIconTextureID;
}

bool C_ASW_Weapon::GetUseAction(ASWUseAction &action, C_ASW_Marine *pUser)
{
	action.iUseIconTexture = -1;//GetUseIconTextureID()
	action.UseTarget = this;
	action.fProgress = -1;
	action.iInventorySlot = -1;
	action.bShowTooltip = true;

	// find the appropriate take string
	int num_weapons = NELEMS(s_WeaponDetails);
	const char *szText = "#asw_take_rifle";

	bool bShowUseKey = true;

	CScriptCreatedItem *pItem = m_AttributeManager.GetItem();
	if ( pItem )
	{

		int nPickupDelay = (int)(m_fAssignedPickupDenyTime - gpGlobals->curtime);
		if ( !AllowedToPickup( pUser ) && nPickupDelay > 0 && m_iAssignedToPlayer > 0 )
		{
			bShowUseKey = false;
			static wchar_t wszLocalized[100] = {0};
			///////
			wchar_t playerName[ 64 ];
			g_pVGuiLocalize->ConvertANSIToUnicode( UTIL_SafeName( g_PR->GetPlayerName(m_iAssignedToPlayer) ), playerName, sizeof( playerName ) );

			char number_buffer[12];
			Q_snprintf( number_buffer, sizeof(number_buffer), "%d", nPickupDelay );
			wchar_t wnumber_buffer[24];
			g_pVGuiLocalize->ConvertANSIToUnicode( number_buffer, wnumber_buffer, sizeof( wnumber_buffer ) );

			g_pVGuiLocalize->ConstructString( wszLocalized, sizeof(wszLocalized),
				g_pVGuiLocalize->Find("#asw_item_assigned_pickup_delay"), 2, playerName, wnumber_buffer );

			_snwprintf( action.wszText, sizeof( action.wszText ), L"%s", wszLocalized );
		}
		else
		{
			const wchar_t*  RESTRICT wszPickup = g_pVGuiLocalize->FindSafe( "#asw_to_pick_up" );
			_snwprintf( action.wszText, sizeof( action.wszText ), L"%s", wszPickup );

		}
		

		/*
		//asw_unidentified
		if ( pItem->IsIdentified() )
		{
			g_pVGuiLocalize->ConstructString( wszLocalized, sizeof( wszLocalized ), L"%s1 %s2", 2, wszPickup, pItem->GetItemName() );
		}
		else
		{
			char szMakerToken[ 128 ];
			Q_snprintf( szMakerToken, sizeof( szMakerToken ), "%s_maker", pData->m_pszItemBaseName );	
			const wchar_t * RESTRICT wszMakerName = g_pVGuiLocalize->Find( szMakerToken );
			const wchar_t * RESTRICT wszName = g_pVGuiLocalize->FindSafe( pData->m_pszItemTypeName );
			g_pVGuiLocalize->ConstructString( wszLocalized, sizeof( wszLocalized ), L"%s1 %s2 %s3", 3, wszPickup, wszMakerName ? wszMakerName : L"", wszName );
		}
		*/

		
	}
	else
	{
		for (int i=0;i<num_weapons;i++)
		{
			if ( !Q_stricmp(s_WeaponDetails[i][0], GetClassname() ) )
			{
				szText = s_WeaponDetails[i][2];
				break;
			}
		}
		TryLocalize( szText, action.wszText, sizeof( action.wszText ) );
	}

	// with the item identification system, we can pick up all weapons
	if ( AllowedToPickup(pUser) || asw_use_item_identification.GetBool() )
	{
		action.UseIconRed = 255;
		action.UseIconGreen = 255;
		action.UseIconBlue = 255;
		action.bShowUseKey = bShowUseKey;	
	}
	else
	{
		action.UseIconRed = 255;
		action.UseIconGreen = 0;
		action.UseIconBlue = 0;
		action.TextRed = 164;
		action.TextGreen = 164;
		action.TextBlue = 164;
		action.bTextGlow = false;
		if (ASWGameRules())
			TryLocalize( ASWGameRules()->GetEquipDenialMessage(), action.wszText, sizeof( action.wszText ) );
		action.bShowUseKey = false;
	}

	return true;
}

int C_ASW_Weapon::DrawModel( int flags, const RenderableInstance_t &instance )
{
	// HACK - avoid the hack in C_BaseCombatWeapon that changes the model inappropriately for Infested
	return BASECOMBATWEAPON_DERIVED_FROM::DrawModel( flags, instance );
}

IClientModelRenderable*	C_ASW_Weapon::GetClientModelRenderable()
{
	// HACK - avoid the hack in C_BaseCombatWeapon that changes the model inappropriately for Infested
	return BASECOMBATWEAPON_DERIVED_FROM::GetClientModelRenderable();
}

void C_ASW_Weapon::QualityVisualization()
{
	//Color the item based on quality level 
	int m_iQuality = GetAttributeContainer()->GetItem()->GetItemQuality();
	switch ( m_iQuality )
	{
		case ( AE_NORMAL ):
			SetSkin( 0 );
			break;

		case ( AE_RARITY1 ):
			SetSkin( 1 );
			break;

		case ( AE_RARITY2 ):
			SetSkin( 2 );
			break;

		case ( AE_UNIQUE ):
			SetSkin( 3 );
			break;
	}
}

// decorate the item based on attributes
void C_ASW_Weapon::AttributeVisualization()
{
	//	get the number of attributes on the item
	int iNumAttribs = GetAttributeContainer()->GetItem()->GetNumAttributes();
	
	// if we don't have any attributes then don't modify anything
	if ( iNumAttribs == 0 )
	{
		return;
	}

	int iAttribIndex = -1;

	// set some default values
	float flFireDamage = 0.0;
	float flShockDamage = 0.0;
	float flExplosiveDamage = 0.0;
	float flFreezeDamage = 0.0;
	float flRadiationDamage = 0.0;
	float flValuePercent = 0.0;

	// loop through all the attributes
	for ( int i=0; i < iNumAttribs; i++ )
	{
		CScriptCreatedAttribute *pAttribute = GetAttributeContainer()->GetItem()->GetAttribute( i );
		iAttribIndex = pAttribute->m_iAttributeDefinitionIndex;
	   	attribute_scriptfile_data *pAttributeData = pAttribute->GetStaticData();

		// get the value of the attribute
		float fl_value = GetAttributeContainer()->GetItem()->GetAttribute( i )->GetValue();
		
		//find out what type of data it is and get our % value
		// so we can better compare multiple attributes
		int iDescriptionFormat = pAttributeData->m_iDescriptionFormat;
		
		switch ( iDescriptionFormat )
		{
		case ATTDESCFORM_VALUE_IS_PERCENTAGE:
		   flValuePercent =   ( ( fl_value*100 )- 100.0 );
		   break;
		case ATTDESCFORM_VALUE_IS_INVERTED_PERCENTAGE:
		case ATTDESCFORM_VALUE_IS_ADDITIVE:
			flValuePercent = fl_value;
		case ATTDESCFORM_VALUE_IS_ADDITIVE_PERCENTAGE:
			flValuePercent =   fl_value * 100;
			break;
		case ATTDESCFORM_VALUE_IS_OR:
		default:
			// Unknown value format. 
			Assert( 0 );
			break;
		}

		// get the group name of the attribute
		const char *nAttributeGroup =  pAttributeData->pKVAttribute->GetString( "group", NULL );
		
		// this will determine the laser sight color
		float flCritDamage = 0.0;
		float flPiercingDamage = 0.0;
		float flDoorDamage = 0.0;
		float flFlyingDamage = 0.0;

		if ( !Q_strcmp (  nAttributeGroup  ,  "attrib_critical_hit" )  )
		{
			flCritDamage = flValuePercent;
		}
		if ( !Q_strcmp (  nAttributeGroup  ,  "attrib_piercing" )  )
		{
			flPiercingDamage = flValuePercent;
		}
		if ( !Q_strcmp (  nAttributeGroup  ,  "attrib_damage_vs_flying" )  )
		{
			flFlyingDamage = flValuePercent;
		}
		if ( !Q_strcmp (  nAttributeGroup  ,  "attrib_damage_vs_doors" )  )
		{
			flDoorDamage = flValuePercent;
		}

		float flSightValues[] = {  flCritDamage, flPiercingDamage, flFlyingDamage, flDoorDamage };
		float flMax = 0;
		int iMaxPos = 0;
		for ( int i = 0; i < 5; i++ ) 
		{
			if ( flSightValues[i] > flMax )
			{
				flMax = flSightValues[i];
				iMaxPos = i;
			}
		}

		if ( flMax > 0 )
		{
			switch ( iMaxPos )
			{
			case ( 0 ):	  // critical damage
				CreateLaserSight( 0 );
				break;

			case ( 1 ):	 // piercing damage
				CreateLaserSight( 1 );
				break;

			case ( 2 ):	 // flying damage
				CreateLaserSight( 2 );
				break;

			case ( 3 ):	  // door damage
				CreateLaserSight( 3 );
				break;
			}
		}

		// get damage attribute
		/*
		CBaseAnimating *pItemAnimating = dynamic_cast<CBaseAnimating*>( pItem );
		if ( !Q_strcmp (  nAttributeGroup  ,  "attrib_damage" )  )
		{
			if ( pItemAnimating  )
			{	
				// don't let the % go over 100 for now
				if ( ( flValuePercent * 5 ) > 100 )
				{
					flValuePercent = 20.0;
				} 

				// this will be 0 if damage	pose parameter exists
				int iHasPoseParam =	  pItemAnimating->LookupPoseParameter( "damage" );
				if ( !iHasPoseParam  )
				{
					pItemAnimating->SetPoseParameter ( "damage", 100 );	
				}

			}
		}
		*/

		// this group pf attributes determine the item's render color
		
		// get fire damage
		if ( !Q_stricmp (  nAttributeGroup ,  "attrib_fire_damage" )  )
		{
			flFireDamage = flValuePercent;
		}

		// get explosive damage
		if ( !Q_stricmp (  nAttributeGroup ,  "attrib_explosive" )   )
		{
			flExplosiveDamage = flValuePercent;
		}

		// get electric damage
		if ( !Q_stricmp (  nAttributeGroup , "attrib_electric_damage" )	 )
		{
			flShockDamage = flValuePercent;
		}

		// get freeze damage
		if ( !Q_stricmp (  nAttributeGroup ,  "attrib_freeze_damage" )  )
		{
			flFreezeDamage = flValuePercent;
		}

		// get radiation damage
		if ( !Q_stricmp (  nAttributeGroup , "attrib_chem_damage" )  )
		{
			flRadiationDamage = flValuePercent;
		}	
	}

	float flValues[] = {  flFireDamage, flExplosiveDamage, flShockDamage, flFreezeDamage, flRadiationDamage };
	float flMax = 0;
	int iMaxPos = 0;
	for ( int i = 0; i < 5; i++ ) 
	{
		if ( flValues[i] > flMax )
		{
			flMax = flValues[i];
			iMaxPos = i;
		}
	}

	if ( flMax > 0 )
	{
		switch ( iMaxPos )
		{   

		case ( 0 ):	  // fire damage
			SetRenderColor( 215, 149, 46 );
			break;

		case ( 1 ):	 // explosive damage
			SetRenderColor( 215, 46, 46 );
			break;

		case ( 2 ):	 // shock damage
			SetRenderColor( 46, 201, 215  );
			break;   

		case ( 3 ):	  //freeze damage
			SetRenderColor( 46, 101, 215 );
			break;

		case ( 4 ): // radiation damage
			SetRenderColor( 77, 215, 46 );
			break;

		default:  // tint gray if there is nothing
			SetRenderColor( 128, 128, 128 );

		}
	}
}



//--------------------------------------------------------------------------------------------------------
bool C_ASW_Weapon::ShouldShowLaserPointer()
{
	if ( !asw_laser_sight.GetBool() || IsDormant() || !GetOwner() )
	{
		return false;
	}

	C_ASW_Player *pPlayer = GetCommander();
	C_ASW_Marine *pMarine = GetMarine();
	return ( pPlayer == C_ASW_Player::GetLocalASWPlayer() && pPlayer->GetMarine() == pMarine 
		&& pMarine->GetActiveWeapon() == this );
}

//--------------------------------------------------------------------------------------------------------
void C_ASW_Weapon::SimulateLaserPointer()
{
	if ( !ShouldShowLaserPointer() )
	{
		RemoveLaserPointerEffect();
		return;
	}

	C_ASW_Marine *pMarine = GetMarine();
	if ( !pMarine )
	{
		RemoveLaserPointerEffect();
		return;
	}

	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();

	Vector vecOrigin;
	QAngle angWeapon;

	int iAttachment = GetMuzzleAttachment();
	if ( iAttachment <= 0 )
	{
		RemoveLaserPointerEffect();
		return;
	}

	Vector vecShootPos	 = pMarine->Weapon_ShootPosition();
	Vector vecDirShooting = pPlayer->GetAutoaimVectorForMarine(pMarine, GetAutoAimAmount(), GetVerticalAdjustOnlyAutoAimAmount());	// 45 degrees = 0.707106781187

	GetAttachment( iAttachment, vecOrigin, angWeapon );

	float alpha = 0.65f;
	if ( IsReloading() || pMarine->GetCurrentMeleeAttack() )
		alpha = 0;
	else if ( IsFiring() )
		alpha = 0.1f;

	/*
	QAngle angMarine = pMarine->EyeAngles();

	Vector vForward;
	Vector vRight;
	Vector vUp;
	AngleVectors( angMarine, &vForward, &vRight, &vUp );
	*/

	trace_t tr;
	UTIL_TraceLine( vecOrigin, vecOrigin + (vecDirShooting * GetWeaponRange()), MASK_SHOT, this, COLLISION_GROUP_NONE, &tr );

	if ( !m_pLaserPointerEffect )
	{
		m_pLaserPointerEffect = ParticleProp()->Create( "weapon_laser_sight", PATTACH_POINT_FOLLOW, iAttachment );
		if ( m_pLaserPointerEffect )
		{
			ParticleProp()->AddControlPoint( m_pLaserPointerEffect, 1, this, PATTACH_CUSTOMORIGIN );
			ParticleProp()->AddControlPoint( m_pLaserPointerEffect, 2, this, PATTACH_CUSTOMORIGIN );
			m_pLaserPointerEffect->SetControlPoint( 1, vecOrigin );
			m_pLaserPointerEffect->SetControlPoint( 2, tr.endpos );
			m_pLaserPointerEffect->SetControlPointForwardVector ( 1, vecDirShooting );
			m_pLaserPointerEffect->SetControlPoint( 3, Vector( alpha, 0, 0 ) );
		}
	}

	if ( m_pLaserPointerEffect )
	{
		m_pLaserPointerEffect->SetControlPoint( 1, vecOrigin );
		m_pLaserPointerEffect->SetControlPoint( 2, tr.endpos );
		m_pLaserPointerEffect->SetControlPointForwardVector ( 1, vecDirShooting );
		Vector vecImpactY, vecImpactZ;
		VectorVectors( tr.plane.normal, vecImpactY, vecImpactZ ); 
		vecImpactY *= -1.0f;
		m_pLaserPointerEffect->SetControlPointOrientation( 2, vecImpactY, vecImpactZ, tr.plane.normal );
		m_pLaserPointerEffect->SetControlPoint( 3, Vector( alpha, 0, 0 ) );
	}
}

//--------------------------------------------------------------------------------------------------------
void C_ASW_Weapon::RemoveLaserPointerEffect( void )
{
	if ( m_pLaserPointerEffect )
	{
		ParticleProp()->StopEmissionAndDestroyImmediately( m_pLaserPointerEffect );
		m_pLaserPointerEffect = NULL;
	}
}

void C_ASW_Weapon::UpdateGroundHighlightEffects()
{
	if ( asw_item_glow_enabled.GetBool() )
	{
		if ( m_hSparkles )
		{
			ParticleProp()->StopEmissionAndDestroyImmediately( m_hSparkles );
			m_hSparkles = NULL;
		}
	}
	else
	{
		m_GlowObject.SetRenderFlags( false, false );
	}

	bool bIsRenderingEffect = m_hSparkles || m_GlowObject.IsRendering();
	
	bool bUsableByMarine = false;
	bool bUsableByClass = true;
	// if marine's can use this item, make the glow bigger (FOR JIM)
	C_ASW_Marine *pMarine = C_ASW_Marine::GetLocalMarine();
	CASWScriptCreatedItem *pItem = NULL;
	if ( pMarine && !GetOwner() )
	{
		// Check if the player can use this item or not
		pItem = static_cast<CASWScriptCreatedItem*>( GetAttributeContainer()->GetItem() );
		if ( asw_assigned_item_deny_pickup.GetInt() >= 1 )
		{
			CASW_Player *pPlayer = pMarine->GetCommander();
			if ( pPlayer && ( m_iAssignedToPlayer == -1 || m_iAssignedToPlayer == pPlayer->entindex() ) )
			{
				bUsableByMarine = true;
				if ( pItem && !pItem->IsUsableByMarineClass( pMarine ) )
					bUsableByClass = false;
			}
		}
		else
		{
			if ( pItem && pItem->IsUsableByMarineClass( pMarine ) )
				bUsableByMarine = true;
		}


		// If the item is ammo, check to see if the ammo is useable
		if ( pItem->IsAmmo() )
		{
			bool bUseableAmmo = false;
			C_ASW_Ammo *pClip = dynamic_cast<C_ASW_Ammo*>( this );
			for ( int i=GetStartInventoryEquipSlot() ; i <= GetEndInventoryEquipSlot(); i++ )
			{
				C_ASW_Weapon *pWeapon = pMarine->GetASWWeapon(i);
				if ( pWeapon && pClip->GetAmmoType() == pWeapon->GetPrimaryAmmoType() )
				{
					bUseableAmmo = true;
					break;
				}
			}
			// if we don't have a weapon that uses this ammo, don't show the ring under the item
			if ( bUseableAmmo == false )
			{
				bUsableByMarine = false;
			}
		}
	}

	bool bShouldRenderEffect = !GetOwner() && !IsEffectActive( EF_NODRAW ) && bUsableByMarine;
	
	if ( bIsRenderingEffect && !bShouldRenderEffect )
	{
		if ( m_hSparkles )
		{
			ParticleProp()->StopEmissionAndDestroyImmediately( m_hSparkles );
			m_hSparkles = NULL;
		}
		m_GlowObject.SetRenderFlags( false, false );
	}
	else if ( !bIsRenderingEffect && bShouldRenderEffect )
	{
		float flBaseAlpha = 1.0f;
		Vector vItemQualityColor;

		// Display the correct color based on the quality
		switch ( pItem->GetItemQuality() )
		{
		case AE_RARITY1: 
			flBaseAlpha = 0.8f;
			vItemQualityColor = Vector( 75, 145, 255 );
			break;
		case AE_RARITY2: 
			vItemQualityColor = Vector( 104, 218, 89 ); 
			break;
		case AE_UNIQUE: 
			vItemQualityColor = Vector( 229, 229, 86 ); 
			break;
		default: 
			flBaseAlpha = 0.4f;
			vItemQualityColor = Vector( 190, 200, 240 );
			break;
		}

		float flGlowAlpha = 0.4;
		if ( !bUsableByClass )
		{
			vItemQualityColor = Vector( 150, 130, 140 );
			flGlowAlpha = 0.2f;
		}


		if ( asw_item_glow_enabled.GetBool() )
		{
			m_GlowObject.SetRenderFlags( true, true );
			m_GlowObject.SetColor( vItemQualityColor / 255.0f );
			m_GlowObject.SetAlpha( flGlowAlpha );
			m_flGlowPulseStartTime = gpGlobals->curtime;
		}
		else
		{
			float flRingAlpha = 1.0f;
			int iRingType = 0;

			m_hSparkles = ParticleProp()->Create( GetSparkleEffectName(), PATTACH_ABSORIGIN_FOLLOW );
			if ( m_hSparkles )
			{
				ParticleProp()->AddControlPoint( m_hSparkles, 1, this, PATTACH_ABSORIGIN_FOLLOW );	
				m_hSparkles->SetControlPoint( 1, CollisionProp()->OBBCenter() );
				m_hSparkles->SetControlPointEntity( 1, this );

				m_hSparkles->SetControlPoint( 2, vItemQualityColor );

				Vector vecSurroundMins, vecSurroundMaxs;
				vecSurroundMins = CollisionProp()->OBBMins();
				vecSurroundMaxs = CollisionProp()->OBBMaxs();

				// this sets the maximum bounds for scaling up the particle ring under the item
				float flMaxBounds = 35.0;
				flMaxBounds = MAX( flMaxBounds, vecSurroundMaxs.x - vecSurroundMins.x );
				flMaxBounds = MAX( flMaxBounds, vecSurroundMaxs.y - vecSurroundMins.y );
				flMaxBounds = MAX( flMaxBounds, vecSurroundMaxs.z - vecSurroundMins.z );

				flMaxBounds /= 55.0;

				if ( pItem->IsAmmo() )
				{
					// if it's ammo, display ring type 2 (square)
					iRingType = 2;
				}
				else if ( !IsIdentified() )
				{	
					// if it's not identified, show the first ring type (hexagon)
					iRingType = 0;
				}
				else
				{
					// the item is identified, so show any attributes that it may have inside the ring
					iRingType = 1;

					// color the attribute dots
					int iNumAttrib = pItem->GetNumAttributes();
					int iNumActiveAttrib = 0;

					for ( int i=0; i<iNumAttrib; i++ )
					{
						CScriptCreatedAttribute *pAttribute = pItem->GetAttribute(i);

						if ( !pAttribute )
							continue;

						// Don't include hidden attributes in the description
						if ( pAttribute->GetStaticData()->m_bHidden )
							continue;

						Color attribcolor = ASWGameRules()->GetAttributeColoring( pAttribute );
						int r, g, b;
						r = attribcolor.r();
						g = attribcolor.g();
						b = attribcolor.b();

						m_hSparkles->SetControlPoint( iNumActiveAttrib+10, Vector( r, g, b ) );
						// set the aplha to full so it is visible
						m_hSparkles->SetControlPoint( iNumActiveAttrib+20, Vector( 1, 0, 0 ) );

						iNumActiveAttrib++;
					}
				}

				// first number in the vector is the alpha of the glow sprites, 2nd is the size, 3rd is the sequence to show (0=hex, 1=circle, 2=diamond) 
				m_hSparkles->SetControlPoint( 5, Vector( flBaseAlpha, flMaxBounds, iRingType ) );
				// this sets the alpha of the ring
				m_hSparkles->SetControlPoint( 3, Vector( flRingAlpha, 0, 0 ) );
			}
		}
	}
}

