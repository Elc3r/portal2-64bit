#ifndef _INCLUDED_C_ASW_WEAPON_H
#define _INCLUDED_C_ASW_WEAPON_H
#ifdef _WIN32
#pragma once
#endif

#include "asw_weapon_shared.h"
#include "iasw_client_usable_entity.h"
#include "basecombatweapon_shared.h"
#include "glow_outline_effect.h"

class C_ASW_Player;
class C_ASW_Marine;
class CASW_WeaponInfo;
class C_BreakableProp;

class C_ASW_Weapon : public C_BaseCombatWeapon, public IASW_Client_Usable_Entity
{
	DECLARE_CLASS( C_ASW_Weapon, C_BaseCombatWeapon );
public:
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

					C_ASW_Weapon();
	virtual			~C_ASW_Weapon();
	virtual void Precache();
	virtual void UpdateOnRemove();
	virtual void Spawn();
	virtual void InitWeaponData();
	virtual void ItemPostFrame( void );
	virtual void ItemBusyFrame(void);
	virtual void ClientPostFrame() { } // in singleplayer the client_dll doesn't run a standard itempostframe on the weapon, some items need this though, so use this function
	virtual void OnDataChanged( DataUpdateType_t type );
	virtual void QualityVisualization();
	virtual void AttributeVisualization();
	virtual bool ShouldPredict( void );
	virtual C_BasePlayer* GetPredictionOwner( void );
	virtual bool SupportsBayonet();
	virtual void CreateLaserSight( int iSightColor );
	virtual const char *GetSparkleEffectName( void );
	virtual const char *GetPrintName( void ) const;
	virtual void StudioFrameAdvance();
	EHANDLE m_hLaserSight;

	virtual int DrawModel( int flags, const RenderableInstance_t &instance );
	virtual IClientModelRenderable*	GetClientModelRenderable();

	void DiffPrint(  char const *fmt, ... );

	virtual bool HasAmmo();

	// effects
	virtual int		GetMuzzleAttachment( void );
	virtual void	SetMuzzleAttachment( int nNewAttachment );
	virtual float	GetMuzzleFlashScale( void );
	virtual bool	GetMuzzleFlashRed();	// returns true of the muzzle flash should be a mean red
	virtual void	ProcessMuzzleFlashEvent();
	virtual int		LookupAttachment( const char *pAttachmentName );
	virtual const char* GetUTracerType();
	virtual bool Simulate();
	virtual bool ShouldMarineFlame() { return false; } // if true, the marine emits flames from his flame emitter
	virtual bool ShouldMarineFireExtinguish() { return false; } // is true, the marine emits fire extinguisher stuff from his emitter
	virtual void OnMuzzleFlashed() { }	// called when the weapon muzzle flashes
	virtual bool HasMuzzleFlashSmoke() { return false; }	
	virtual void ASWReloadSound(int iType);	// play one of the 3 part reload sounds
	virtual const char* GetPartialReloadSound(int iPart);
	virtual bool PrefersFlatAiming() const { return false; }
	virtual void UpdateEffects() { return; }; // Give a chance for non-local weapons to update their effects on the client
	virtual void ClientThink();


	float m_fLastMuzzleFlashTime;	
	float m_fMuzzleFlashScale;

	virtual bool IsConsumable( void );	// returns if this item is consumed upon use
	virtual bool DestroyOnButtonRelease() { return false; }  // whether this item should destroy on release of the fire button or not

	virtual bool			IsCarriedByLocalPlayer( void );
	virtual bool			IsActiveByLocalPlayer( void );
	virtual ShadowType_t			ShadowCastType();

	bool ShouldDraw();

	virtual void MouseOverEntity(C_BaseEntity* pEnt, Vector vecCrosshairAimingPos);

	// shared code
	virtual void PrimaryAttack( void );
	virtual void SecondaryAttack();
	virtual bool ReloadOrSwitchWeapons( void );
	virtual const char *GetASWShootSound( int iIndex, int &iPitch );
	virtual void WeaponSound( WeaponSound_t sound_type, float soundtime = 0.0f );
	
	virtual int GetMaxClip1( void ) const;
	virtual int GetDefaultClip1( void ) const;

	virtual float GetFireRate( void );

	virtual float GetReloadTime();
	virtual float GetReloadFailTime();
	virtual bool Reload();
	virtual bool ASWReload( int iClipSize1, int iClipSize2, int iActivity );
	virtual void SendReloadEvents();
	bool IsReloading() const;
	virtual void FinishReload( void );
	bool IsFiring();// const;
	virtual void GetButtons(bool& bAttack1, bool& bOldAttack1, bool& bAttack2, bool& bOldAttack2, bool& bReload, bool& bOldReload );
	virtual bool ShouldMarineMoveSlow();
	virtual void AdjustMovementScale( float &flMovementScale );			// get overall current movement scale (incorporates slowdown from heavy weapons, reloading, firing)
	virtual float GetTurnRateModifier();
	virtual bool CanDoForcedAction( int iForcedAction ) { return true; }		// check if we're allowed to perform a forced action (certain abilities limit this)
	virtual bool IsMeleeInhibited() { return false; }
	virtual bool IsFiringInhibited() { return false; }
	C_ASW_Player* GetCommander();
	C_ASW_Marine* GetMarine();
	virtual bool IsPredicted( void ) const;
	bool Holster( CBaseCombatWeapon *pSwitchingTo );
	virtual void Equip(CBaseCombatCharacter *pOwner);
	virtual void SetWeaponVisible( bool visible );
	virtual void ApplyWeaponSwitchTime();
	virtual void SendWeaponSwitchEvents();
	virtual const float GetAutoAimAmount();
	virtual const float GetVerticalAdjustOnlyAutoAimAmount();
	virtual bool ASWCanBeSelected( void );
	virtual bool ShouldFlareAutoaim() { return false; }
	virtual int GetEquipmentListIndex() { return m_iEquipmentListIndex; }
	const CASW_WeaponInfo* GetWeaponInfo() const;
	virtual bool OffhandActivate() { return false; };
	virtual bool SendWeaponAnim( int iActivity );
	virtual int ASW_SelectWeaponActivity(int idealActivity);
	
	virtual float GetWeaponDamage( CBaseEntity *pTarget = NULL );
	virtual float GetBurnDamage( void );
	virtual float GetBurnDuration( void );
	virtual float GetWeaponRange( void ) { return 800; }

	// Crits
	CNetworkArray(int, m_iCrits, ASW_MAX_STORED_CRITS);
	float m_fLastStoredCrit;
	CUtlReference<CNewParticleEffect> m_pChargedCritEffect;
	void FireStoredCrit();
	void AddStoredCrit( int iType );
	int GetStoredCrit( int nIndex );
	void UseStoredCrit();
	bool HasStoredCrits();

	//virtual void ApplyExtraWeaponDamage( float &flDamage, CBaseEntity *pTarget = NULL );
	virtual bool AllowsAutoSwitchFrom( void ) const;
	virtual int AmmoClickPoint(); // when this many rounds or less left in the gun, it will click when firing
	virtual bool IsOffensiveWeapon() { return true; }		// is this weapon an offensive gun type weapon (as opposed to a utility item)
	virtual bool DisplayClipsDoubled() { return false; }    // dual weilded guns should show ammo doubled up to complete the illusion of holding two guns

	virtual bool WeaponShouldProvideAttributes();
	virtual void CheckProvideAttributes();		// call when weapon is equipped to provide attributes
	virtual void CheckRemoveAttributes();		// call when weapon is unequipped to stop providing

	bool ASWIsMeleeWeapon( void ) { return m_bASWIsMeleeWeapon; }

	virtual void ClearIsFiring();
	virtual void OnStoppedFiring();
	bool m_bIsFiring;
	float m_fTurnRateModifier;
	float m_fFiringTurnRateModifier;
	float m_fReloadClearFiringTime;

	// data we get from the item or weapon script file
	const char	*m_pPlayerWeaponModel;
	const char	*m_pWorldWeaponModel;
	float		m_flDamage;
	float		m_flFireRate;	
	float		m_flReloadTime;				// base time it takes to reload the weapon
	float		m_flReloadFailTime;			// time from when you fail an active reload until you can shoot again
	int			m_iNumPellets;	
	int			m_iMaxClip1;				// max number of bullets in clip1
	int			m_iBurstShotsRemaining;

	float		m_flBurnDamage;
	float		m_flBurnDuration;

	// delayed firing (flares, hand grenades, etc.)
	virtual void DelayedAttack() { }
	bool m_bShotDelayed;
	float m_flDelayedFire;
	bool m_bWasHidden;
	
	// fast reload
	float m_fReloadStart;
	float m_fReloadProgress;
	float m_fFastReloadStart;
	float m_fFastReloadEnd;
	bool m_bActiveReloadSuccess;
	bool m_bActiveReloadFailure;

	// attachments
	int m_nMuzzleAttachment;
	int m_nLastMuzzleAttachment;

	// ground shooting (aiming at the ground)
	virtual bool SupportsGroundShooting() { return false; }

	// Functions for weapons on the ground
	virtual bool AllowedToPickup(C_ASW_Marine *pMarine);
	float m_fAssignedPickupDenyTime;
	int m_iAssignedToPlayer;

	// getting model info from the item or weapon script
	virtual const char *GetViewModel( int viewmodelindex = 0 ) const;
	virtual const char *GetWorldModel( void ) const;
	virtual int GetPlayerModelSkin( void );
	virtual int GetWorldModelSkin( void );

	CUtlReference<CNewParticleEffect> m_hSparkles;

	// IASW_Client_Usable_Entity
	virtual C_BaseEntity* GetEntity() { return this; }
	virtual bool IsUsable(C_BaseEntity *pUser);
	virtual bool GetUseAction(ASWUseAction &action, C_ASW_Marine *pUser);
	virtual void CustomPaint(int ix, int iy, int alpha) { }
	virtual bool ShouldPaintBoxAround() { return true; }
	virtual bool NeedsLOSCheck() { return true; }
	virtual bool ShouldShowUseBrackets( void ) { return true; }

	virtual const char *GetEquipIconName();
	virtual int GetUseIconTextureID();
	int m_nUseIconTextureID;

	bool m_bWeaponCreated;

	// Identification
	CNetworkVar( bool, m_bIsIdentified );
	void	SetIdentified( bool bIdentified ) { m_bIsIdentified = bIdentified; }
	bool	IsIdentified( void );

	// laser pointer
	bool ShouldShowLaserPointer();
	void SimulateLaserPointer();
	void RemoveLaserPointerEffect();
	CUtlReference<CNewParticleEffect> m_pLaserPointerEffect;

private:	
	C_ASW_Weapon( const C_ASW_Weapon & ); // not defined, not accessible

protected:
	// Updates the glow/ring around the weapon when it's on the ground and usable by a given class
	void UpdateGroundHighlightEffects();

	int m_iEquipmentListIndex;
	bool m_bASWIsMeleeWeapon;

	CGlowObject m_GlowObject;
	// The time at which the glow on an object should begin.
	// Glow is a sinusoidal function of time since the start (each item has a different start
	// so that we don't have a bunch of things pulsing in unison).
	float m_flGlowPulseStartTime;
};

extern CUtlVector<IASW_Client_Usable_Entity*> g_ClientPickups;

#endif /* _INCLUDED_C_ASW_WEAPON_H */
