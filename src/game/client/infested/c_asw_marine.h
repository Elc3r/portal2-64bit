#ifndef _INCLUDED_C_ASW_MARINE_H
#define _INCLUDED_C_ASW_MARINE_H
#ifdef WIN_32
#pragma once
#endif

#include "asw_marine_shared.h"
#include "c_ai_basenpc.h"
#include "c_asw_vphysics_npc.h"
#include "asw_playeranimstate.h"
#include "beamdraw.h"
#include "asw_shareddefs.h"
#include "ihasattributes.h"
#include "asw_buff_manager.h"
#include "asw_vgui_marine_inforing.h"
#include "iasw_client_usable_entity.h"
#include "glow_outline_effect.h"

class C_ASW_Player;
class C_ASW_Marine_Resource;
class C_ASW_Weapon;
class CFlashlightEffect;
class C_ASW_Door_Area;
class CASW_Marine_Profile;
class CSoundPatch;
class IASW_Client_Vehicle;
class CASWGenericEmitter;
class C_ASW_Remote_Turret;
class C_PointCamera;
class C_ASW_Hack;
class C_ASW_Emitter;
class C_ASW_Order_Arrow;
class C_ASW_Pickup_Weapon;
class C_ASW_Ammo;
class CNewParticleEffect;
class CASW_Melee_Attack;
class C_ASW_Weapon_Ability;
class C_ASW_Weapon_Ability_Buff;
class C_ASW_Pet;
class CASW_Weapon_EffectVolume;
class CASW_Weapon_Ability_Hook;

#define CASW_Remote_Turret C_ASW_Remote_Turret

class C_ASW_Marine : public C_ASW_VPhysics_NPC, public IASWPlayerAnimStateHelpers, public IHasAttributes, public IBuffable, public IASW_Client_Usable_Entity
{
public:
	DECLARE_CLASS( C_ASW_Marine, C_ASW_VPhysics_NPC );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();
#include "asw_marine_shared_enums.h"

					C_ASW_Marine();
	virtual			~C_ASW_Marine();

	virtual void	ClientThink();
	void			PostThink();	// called after moving when the marine is being inhabited
	bool			Simulate();

	virtual Class_T	Classify() { return (Class_T) CLASS_ASW_MARINE; }

	// camera
	virtual const QAngle& GetRenderAngles();
	virtual int DrawModel( int flags, const RenderableInstance_t &instance );
	virtual const QAngle& ASWEyeAngles( void );	
	virtual void BuildTransformations( CStudioHdr *pHdr, Vector *pos, Quaternion q[], const matrix3x4_t& cameraTransform, int boneMask, CBoneBitList &boneComputed );	// for left hand IK	
	Vector EyePosition(void);
	// custom render loc test for elevators
	Vector m_vecCustomRenderOrigin;
	virtual const Vector& GetRenderOrigin();
	virtual void MouseOverEntity(C_BaseEntity* pEnt, Vector vecCrosshairAimingPos);
	float m_fCameraShiftFraction;	
		
	// networking
	void NotifyShouldTransmit( ShouldTransmitState_t state );	
	virtual void UpdateClientSideAnimation();
	virtual void InitPredictable( C_BasePlayer *pOwner );
	virtual void PostDataUpdate( DataUpdateType_t updateType );
	virtual bool ShouldPredict( void );
	virtual C_BasePlayer* GetPredictionOwner();
	void OnDataChanged( DataUpdateType_t updateType );
	// prediction smoothing on elevators
	void NotePredictionError( const Vector &vDelta );
	void GetPredictionErrorSmoothingVector( Vector &vOffset );
	Vector m_vecPredictionError;
	float m_flPredictionErrorTime;
	CNetworkVar(float, m_fAIPitch);
	QAngle m_AIEyeAngles;
	Vector m_vecLastRenderedPos;	// marine position stored while drawing (since actual marine position is unreliable during CreateMove)
	bool m_bUseLastRenderedEyePosition;
	bool m_bLastNoDraw;
	
	// ammo
	int GetTotalAmmoCount(int iAmmoIndex);
	int GetTotalAmmoCount(char *szName);
	int GetWeaponAmmoCount(int iAmmoIndex);
	int GetWeaponAmmoCount(char *szName);
	int GetNumberOfWeaponsUsingAmmo(int iAmmoType);
	bool CanStackAmmo( C_ASW_Ammo* pNewAmmo, C_ASW_Ammo* pOldAmmo );  // check if this is ammo, matches the same ammo type as the one we are trying to pick up and the old ammo is not at max stack size
	bool HasThisSpecialAbility( C_ASW_Weapon *pWeapon );
	bool Weapon_Switch( CBaseCombatWeapon *pWeapon, int viewmodelindex=0 );
	virtual bool Weapon_CanSwitchTo( CBaseCombatWeapon *pWeapon );

	// weapon
	virtual void FireBullets( const FireBulletsInfo_t &info );
	virtual void FireRegularBullets( const FireBulletsInfo_t &info );
	virtual void FirePenetratingBullets( const FireBulletsInfo_t &info, int iMaxPenetrate, float fPenetrateChance, int iSeedPlus, bool bAllowChange=true, Vector *pPiercingTracerEnd = NULL );
	virtual void FireBouncingBullets( const FireBulletsInfo_t &info, int iMaxBounce, int iSeedPlus=0 );
	void InitDamageAttributeEffects( C_ASW_Weapon *pWeapon, int iSeedPlus=0 );
	void DoDamageAttributeEffects( CBaseEntity *pTarget, CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr );
	int m_iDamageAttributeEffects;
	CBaseCombatWeapon* GetLastWeaponSwitchedTo();
	EHANDLE m_hLastWeaponSwitchedTo;
	virtual CBaseCombatWeapon* ASWAnim_GetActiveWeapon();
	virtual void ProcessMuzzleFlashEvent();
	C_ASW_Weapon* GetActiveASWWeapon(void) const;
	C_ASW_Weapon* GetASWWeapon(int index) const;
	C_ASW_Ammo* GetASWEquippedAmmo(int index);	
	virtual int Weapon_GetSlot( const char *pszWeapon, int iSubType = 0 ) const;  // Returns slot by actual inventory belt slot
	virtual Vector Weapon_ShootPosition();					// source point for firing weapons
	int GetWeaponPositionForPickup( const char* szWeaponClass, int iDesiredSlot = -1 );	// returns which slot in the m_hWeapons array this pickup should go in	
	int GetWeaponIndex( CBaseCombatWeapon *pWeapon ) const;		// returns weapon's position in our myweapons array
	float GetFireRateModifier(); ///< return value gets multiplied against GetFireRate() for each weapon this marine fires

	//crits
	CNetworkVar( bool, m_bFiringStoredCrit );

	bool HasSuitAbility( int nSuitAbilitySlot );
	void SelectSuitAbility( int nSuitAbilitySlot );
	void SelectNextSuitAbility( int nDelta ); // nDelta = +1 for next, -1 for prev
	void BeginCastSelectedSuitAbility();
	void EndCastSelectedSuitAbility();
	bool IsCastingSuitAbility() { return m_bCastingSuitAbility.Get(); }
	bool IsFiringInhibited();
	bool IsMeleeInhibited();
	void InhibitFiring( bool bInhibit ) { m_bInhibitFiring.Set( bInhibit ); }
	void InhibitMelee( bool bInhibit ) { m_bInhibitMelee.Set( bInhibit ); }
	C_ASW_Weapon_Ability* GetSelectedSuitAbility( void );
	C_ASW_Weapon_Ability* GetAbility( int iInventoryIndex ) const;
	CNetworkHandle( C_ASW_Weapon_Ability, m_hSelectedSuitAbility );
	CNetworkVar( bool, m_bCastingSuitAbility );
	CNetworkVar( bool, m_bInhibitFiring );
	CNetworkVar( bool, m_bInhibitMelee );
	bool m_bFiredFromGamepad;
	
	// shadow
	Vector m_ShadowDirection;
	bool GetShadowCastDirection( Vector *pDirection, ShadowType_t shadowType ) const;	
	
	// commander/inhabiting
	virtual const char *GetPlayerName() const;
	C_ASW_Marine_Resource* GetMarineResource() ;
	C_ASW_Player* GetCommander() const;
	bool IsInhabited();
	CNetworkHandle( C_ASW_Player, m_Commander );	
	CHandle<C_ASW_Marine_Resource> m_hMarineResource;
	CASW_Marine_Profile* GetMarineProfile();

	// scanner
	inline float GetBlipStrength() { return m_CurrentBlipStrength; }
	float m_CurrentBlipStrength;
	int m_CurrentBlipDirection;	// -1 or 1 for shrinking/growing
	float m_LastThinkTime;
	CNetworkHandle(CBaseEntity, m_hMarineFollowTarget);		// the marine we're currently ordered to follow, to be shown on the scanner

	// sound
	surfacedata_t* GetGroundSurface();
	void PlayStepSound( Vector &vecOrigin, surfacedata_t *psurface, float fvol, bool force );
	void MarineStepSound( surfacedata_t *psurface, const Vector &vecOrigin, const Vector &vecVelocity );
	void DoWaterRipples();

	// footprints
	const char *GetMarineFootprintParticleName( surfacedata_t *psurface );
	void	MarineFootprintFX( surfacedata_t *psurface, const Vector &vecVelocity );
	bool	m_bIsFootprintOnLeft;

	// animation
	bool IsAnimatingReload();	// are we currently playing our reload anim?
	void FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options );
	IASWPlayerAnimState *m_PlayerAnimState;
	void DoAnimationEvent( PlayerAnimEvent_t event );
	virtual bool ASWAnim_CanMove();

	// movement
	void AvoidPhysicsProps( CUserCmd *pCmd );
	void PhysicsSimulate(void);
	float GetStopTime() { return m_fStopMarineTime; }
	void SetStopTime(float fTime) { m_fStopMarineTime = fTime; }
	float m_fStopMarineTime;
	float MaxSpeed();
	virtual void					EstimateAbsVelocity( Vector& vel );	// asw made virtual
	int m_nOldButtons;
	CNetworkVar(bool, m_bPreventMovement);

	// Movement constraints

	// Attached entity - the marine can attach itself to another entity which will generate usercmds 
	//  that push the player toward the attached entity
	void			SetAttachedEntity( CBaseEntity *pAttachEnt ) { m_hAttachEntity = pAttachEnt; };
	CBaseEntity*	GetAttachedEntity() { return m_hAttachEntity; };

	EHANDLE			m_hConstraintEntity;
	Vector			m_vecConstraintCenter;
	float			m_flConstraintRadius;
	float			m_flConstraintWidth;
	float			m_flConstraintSpeedFactor;
	bool			m_bConstraintPastRadius;

	// Texture names and surface data, used by CASW_MarineGameMovement
	int				m_surfaceProps;
	surfacedata_t*	m_pSurfaceData;
	float			m_surfaceFriction;
	char			m_chTextureType;
	char			m_chPreviousTextureType;	// Separate from m_chTextureType. This is cleared if the player's not on the ground.

	// orders
	CNetworkVar(int, m_ASWOrders);
	ASW_Orders GetASWOrders() { return (ASW_Orders) m_ASWOrders.Get(); }
	CHandle<C_ASW_Order_Arrow> m_hOrderArrow;

	// flashlight	
	void UpdateFlashlight();
	bool CreateLightEffects();	
	CFlashlightEffect *m_pFlashlight;	// projector flashlight
	void ReleaseFlashlightBeam();		// release beam flashlight
	Beam_t	*m_pFlashlightBeam;
	dlight_t* m_pFlashlightDLight;

	// hacking
	bool m_bHacking;
	CNetworkHandle( C_ASW_Hack, m_hCurrentHack );
	bool IsUsingComputerOrButtonPanel();
	bool IsUsingHealthStation();

	// gun effects
	void CreateWeaponEmitters();
	void DoMuzzleFlash();
	void MakeTracer( const Vector &vecTracerSrc, const trace_t &tr, int iTracerTypebool );
	void MakeUnattachedTracer( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType );
	// flamer
	CSmartPtr<CASWGenericEmitter> m_hFlameEmitter;
	CSmartPtr<CASWGenericEmitter> m_hFlameStreamEmitter;	
	void StartFlamerLoop();
	void StopFlamerLoop();
	bool bPlayingFlamerSound;
	float m_fFlameTime;	
	CSoundPatch* m_pFlamerLoopSound;

	// health related
	//void CreateHealEmitter();
	CUtlReference<CNewParticleEffect> m_pHealEmitter;
	CNetworkVar(bool, m_bSlowHeal);
	void UpdateDamageEffects();
	CNetworkHandle( CHudInfoRing, m_hHealthPanel );

	// incapacitation
	bool IsInfested() ;
	bool IsIncap() ; 
	inline C_ASW_Marine *GetDisinfestor() { return m_hDisinfestor.Get(); } ///< return the person uninfesting me, if any exists.
	inline float GetDisinfestmentTime() { return m_flDisinfestmentTime; } ///< return the time at which I will be uninfested, if I am being cured.
	int GetHealMeIconTextureID();
private:
	CNetworkHandle( C_ASW_Marine, m_hDisinfestor );
	CNetworkVar( float, m_flDisinfestmentTime );		// if I'm being disinfested, the time at which that finishes.
public:

	float m_flNextDamageSparkTime;
	CUtlReference<CNewParticleEffect> m_hLowHeathEffect;
	CUtlReference<CNewParticleEffect> m_hCriticalHeathEffect;
	CUtlReference<CNewParticleEffect> m_hSuitHeathLEDs;
	CUtlReference<CNewParticleEffect> m_hSentryBuildDisplay;

	void CreateSentryBuildDisplay();
	void DestroySentryBuildDisplay();
	void SetSentryBuildDisplayEnabled( bool state );
	
	// health
	void UpdateHeartbeat();
	float m_fNextHeartbeat;	// time for the next heartbeat sound effect
	float m_flHeartbeatVariance; // this is randomize to prevent all the suits from syncing heartbeats
	virtual int	GetHealth() const { return m_iHealth; }
	CNetworkVar(float, m_fFFGuardTime);	// if set, marine cannot fire any weapons for a certain amount of time
	int GetMaxHealth( void ) const { return m_iMaxHealth; }
	int  m_iMaxHealth;
	int  m_iLastHealth;
	CNetworkVar(float, m_fHealthRechargeStart);
	bool m_bHealthCharged;
	float GetHealthRechargeStart( void ) { return m_fHealthRechargeStart; }
	void SetHealthRechargeStart( float flStart );
	void ASWThinkHealthCharge();
	CNetworkVar(float, m_fHealthStationUseStart);
	float GetHealthStationUseStart( void ) { return m_fHealthStationUseStart; }
	void SetHealthStationUseStart( float flStart );

	CNetworkVar(bool, m_bOnFire);
	bool m_bClientOnFire;
	CUtlReference<CNewParticleEffect> m_pBurningEffect;
	void UpdateFireEmitters();	
	virtual void UpdateOnRemove();
	virtual bool TestHitboxes( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	CNetworkVar(float, m_fInfestedTime);	// how many seconds of infestation we have left
	void TickRedName(float delta);
	float m_fRedNamePulse;	// from 0 to 1, how red the marine's name should appear on the HUD for medics
	bool m_bRedNamePulseUp;
	virtual void TraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr );
	virtual void Bleed( const CTakeDamageInfo &info, const Vector &vecPos, const Vector &vecDir, trace_t *ptr );
	C_BaseAnimating* BecomeRagdollOnClient();
	CNetworkHandle( CBaseEntity, m_hKnockedOutRagdoll );

	// suit power
	CNetworkVar(int, m_iSuitPower);
	CNetworkVar(int, m_iMaxSuitPower);
	CNetworkVar(float, m_fSuitPowerRechargeStart);
	float m_fNextSuitPowerTick;
	bool m_bSuitPowerCharging;
	int	GetSuitPower( void ) { return m_iSuitPower; }
	void SetSuitPower( int nPower ) { m_iSuitPower = nPower; }
	void RemoveSuitPower( int nPower );
	void RefundSuitPower( int nPower );
	float GetSuitPowerRechargeStart( void ) { return m_fSuitPowerRechargeStart; }
	void SetSuitPowerRechargeStart( float flStart );
	void ASWThinkSuitPowerCharge();

	// snow
	//CSmartPtr<CASWGenericEmitter> m_hSnowEmitter;

	// using entities over time
	C_BaseEntity* GetUsingEntity() { return m_hUsingEntity.Get(); }
	CNetworkHandle( C_BaseEntity, m_hUsingEntity );	// if set, marine will face this object
	const Vector& GetFacingPoint();
	void SetFacingPoint(const Vector &vec, float fDuration);
	Vector m_vecFacingPoint, m_vecFacingPointFromServer;
	float m_fStopFacingPointTime;

	// emote system
	void TickEmotes(float d);
	bool TickEmote(float d, bool bEmote, bool& bClientEmote, float& fEmoteTime);
	CNetworkVar(bool, bEmoteMedic);
	CNetworkVar(bool, bEmoteAmmo);
	CNetworkVar(bool, bEmoteSmile);
	CNetworkVar(bool, bEmoteStop);
	CNetworkVar(bool, bEmoteGo);
	CNetworkVar(bool, bEmoteExclaim);
	CNetworkVar(bool, bEmoteAnimeSmile);
	CNetworkVar(bool, bEmoteQuestion);
	bool bClientEmoteMedic, bClientEmoteAmmo, bClientEmoteSmile, bClientEmoteStop,
		bClientEmoteGo, bClientEmoteExclaim, bClientEmoteAnimeSmile, bClientEmoteQuestion;
	float fEmoteMedicTime, fEmoteAmmoTime, fEmoteSmileTime, fEmoteStopTime,
		fEmoteGoTime, fEmoteExclaimTime, fEmoteAnimeSmileTime, fEmoteQuestionTime;

	// driving
	IASW_Client_Vehicle* GetASWVehicle();
	IASW_Client_Vehicle* GetClientsideVehicle() { return m_pClientsideVehicle; }
	bool m_bHasClientsideVehicle;
	void SetClientsideVehicle(IASW_Client_Vehicle* pVehicle);
	bool IsDriving() { return m_bDriving; }
	bool IsInVehicle() { return m_bIsInVehicle; }
	CNetworkHandle( CBaseEntity, m_hASWVehicle );
	IASW_Client_Vehicle* m_pClientsideVehicle;
	bool m_bDriving;
	bool m_bIsInVehicle;

	// controlling a turret
	bool IsControllingTurret();
	C_ASW_Remote_Turret* GetRemoteTurret();
	CNetworkHandle( C_ASW_Remote_Turret, m_hRemoteTurret );

	// fear (for controlling camera distance, etc.)
	float GetFearCameraFraction();
	float m_flFear;

	// knocked out
	bool m_bKnockedOut;
	CNetworkVar( float, m_flDevourStartTime );
	CNetworkVar( float, m_flDevourEndTime );		// time at which harvester will kill the marine
	float GetDevourStartTime() { return m_flDevourStartTime.Get(); }
	float GetDevourEndTime() { return m_flDevourEndTime.Get(); }

	// poisoned
	void SetPoisoned(float f);	// makes the marine poisoned
	float m_fPoison;

	// for smooth turning of the marine
	float m_fLastTurningYaw;

	// melee
	void SetKickTime(float fTime);
	float m_fNextMeleeTime;
	CNetworkVar( int, m_iMeleeAttackID );
	CASW_Melee_Attack *GetCurrentMeleeAttack();
	Vector m_vecMeleeStartPos;
	bool m_bFaceMeleeYaw;
	float m_flMeleeStartTime, m_flMeleeLastCycle;
	float m_flMeleeYaw;
	bool m_bMeleeCollisionDamage;
	bool m_bMeleeComboKeypressAllowed;
	bool m_bMeleeComboKeyPressed;
	bool m_bMeleeComboTransitionAllowed;
	bool m_bMeleeMadeContact;
	int m_iUsableItemsOnMeleePress;
	ASW_Melee_Movement_t m_iMeleeAllowMovement;
	bool m_bMeleeKeyReleased;
	CNetworkVar( float, m_flMeleeHeavyKeyHoldStart ); 
	bool m_bMeleeHeavyKeyHeld;
	bool m_bMeleeChargeActivate;
	virtual void HandlePredictedAnimEvent( int event, const char* options );
	int m_iPredictedEvent[ASW_MAX_PREDICTED_MELEE_EVENTS];
	float m_flPredictedEventTime[ASW_MAX_PREDICTED_MELEE_EVENTS];
	const char* m_szPredictedEventOptions[ASW_MAX_PREDICTED_MELEE_EVENTS];
	int m_iNumPredictedEvents;
	int m_iOnLandMeleeAttackID;
	EHANDLE m_hMeleeLockTarget;				// for autoaiming melee attacks
	float GetBaseMeleeDamage() { return m_flBaseMeleeDamage; }
	float m_flBaseMeleeDamage;
	void DoMeleeDamageTrace( float flYawStart, float flYawEnd );
	void ApplyMeleeDamage( CBaseEntity *pHitEntity, CTakeDamageInfo &dmgInfo, Vector &vecAttackDir, trace_t *tr );
	void ApplyLifeSteal( CBaseEntity *pEntity, float flDamageDealt );
	void PlayMeleeImpactEffects( CBaseEntity *pEntity, trace_t *tr );
	CBaseEntity *MeleeTraceHullAttack( const Vector &vecStart, const Vector &vecEnd, const Vector &vecMins, const Vector &vecMaxs, bool bHitBehindMarine, float flAttackCone );

	// skill related
	bool IsReflectingProjectiles() { return m_bReflectingProjectiles; }
	CNetworkVar( bool, m_bReflectingProjectiles );

	// Keep track of recent melee hits so we can perform wide area of effect melee attacks without double-damaging entities
	CUtlVector<CBaseEntity*>	m_RecentMeleeHits;

	bool	m_bNoAirControl;

	// jump jets
	CNetworkVar( int, m_iJumpJetting );
	Vector	m_vecJumpJetStart;
	Vector	m_vecJumpJetEnd;
	float	m_flJumpJetStartTime;
	float	m_flJumpJetEndTime;
	float	m_flHoverSpeedScale;
	bool	m_bIsHovering;
	void UpdateJumpJetEffects();
	CUtlReference<CNewParticleEffect> m_pJumpJetEffect[2];
	CNetworkHandle( CASW_Weapon_EffectVolume, m_hHoverScorch );
	CHandle<CASW_Weapon_Ability_Hook> m_hRetractingHook;

	void UpdateInfestEffects();
	CUtlReference<CNewParticleEffect> m_pDisinfestEffect; // the beam from the person healing me to me
	CUtlReference<CNewParticleEffect> m_pInfestedEffect; // indicates that I am infested
	// CUtlReference<CNewParticleEffect> m_pBlinkEffect;

	// shoulder cone
	virtual void CreateShoulderCone();
	EHANDLE m_hShoulderCone;

	// stumbling
	int GetForcedActionRequest() { return m_iForcedActionRequest.Get(); }
	void ClearForcedActionRequest() { m_iForcedActionRequest = 0; }
	bool CanDoForcedAction( int iForcedAction );		// check if we're allowed to perform a forced action (certain abilities limit this)
	CNetworkVar( int, m_iForcedActionRequest );

	// Being usable
#pragma region IASW_Client_Usable_Entity
	virtual C_BaseEntity* GetEntity() { return this ; }
	virtual bool IsUsable(C_BaseEntity *pUser);
	virtual bool GetUseAction(ASWUseAction &action, C_ASW_Marine *pUser);
	virtual void CustomPaint(int ix, int iy, int alpha) {}
	virtual bool ShouldPaintBoxAround() { return false; }
	virtual bool NeedsLOSCheck() { return false; }
#pragma endregion

	bool m_bHasSaved;

	static C_ASW_Marine* GetLocalMarine();

	// buff related
	float m_flEntrenchYaw;
	CHandle<C_ASW_Weapon_Ability_Buff> m_hAbilityAwaitingAnimEvent;

	// pets
	C_ASW_Pet* GetPet() const;
	CNetworkHandle( C_ASW_Pet, m_hPet );

public:
	// IHasAttributes
	CAttributeManager		*GetAttributeManager( void ) { return &m_AttributeManager; }
	CAttributeContainer		*GetAttributeContainer( void ) { return NULL; }
	CBaseEntity				*GetAttributeOwner( void ) { return NULL; }	

	// IBuffable
	CASW_Buff_Manager		*BuffManager( void ) { return &m_AttributeManager; }
	virtual void			OnBuffAdded( CASW_Buff *pBuff ) { }
	virtual void			OnBuffRemoved( CASW_Buff *pBuff ) { }
	virtual bool			CanAddBuff( int nBuffID ) { return true; }
	virtual void			RebuildProviderList();

protected:
	CNetworkVarEmbedded(	CASW_Buff_Manager, m_AttributeManager );

	static int s_nHealMeIconID;
	static const char * const s_szHealMeIconName ;

	CGlowObject m_GlowObject;

private:
	C_ASW_Marine( const C_ASW_Marine & ); // not defined, not accessible
	float m_fLastYawHack, m_fLastPitchHack;
	bool m_bStepSideLeft;

	CUtlVector<EHANDLE>	m_TouchingDoors;

	// Attached entity - the marine can attach itself to another entity which will generate usercmds 
	//  that push the player toward the attached entity
	EHANDLE m_hAttachEntity;
};

#endif // _INCLUDED_C_ASW_MARINE_H