#ifndef _INCLUDED_C_ASW_ALIEN_H
#define _INCLUDED_C_ASW_ALIEN_H

#include "asw_alien_shared.h"
#include "c_asw_baseai.h"
#include "iasw_client_aim_target.h"
#include "ihasattributes.h"
#include "asw_buff_manager.h"

class CNewParticleEffect;


DECLARE_AUTO_LIST( IBossAliensAutoList );


class C_ASW_Alien : public C_ASW_BaseAI, public IASW_Client_Aim_Target, public IHealthTracked, public IBossAliensAutoList, public IHasAttributes, public IBuffable
{
public:
	DECLARE_CLASS( C_ASW_Alien, C_ASW_BaseAI );
	DECLARE_CLIENTCLASS();
	#include "asw_alien_shared_classmembers.h"

	C_ASW_Alien();
	virtual	~C_ASW_Alien();
		
	virtual void PostDataUpdate( DataUpdateType_t updateType );
	virtual void OnDataChanged( DataUpdateType_t updateType );

	// death;
	virtual C_ClientRagdoll* CreateClientRagdoll( bool bRestoring = false );
	virtual C_BaseAnimating* BecomeRagdollOnClient( void );
	DeathStyle_t m_nDeathStyle;
	inline  bool IsHurler(); ///< is this drone set to go flinging at the camera (also checks cvar)
	virtual void TraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr );
	virtual void Bleed( const CTakeDamageInfo &info, const Vector &vecPos, const Vector &vecDir, trace_t *ptr );
	virtual void DoBloodDecal( float flDamage, const Vector &vecPos, const Vector &vecDir, trace_t *ptr, int bitsDamageType );
	const char *GetDeathParticleEffectName( void ) { return "drone_death"; }
	virtual void TakeDamage( const CTakeDamageInfo &info );		// called when entity is damaged by predicted attacks

	// footsteps
	void FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options );
	void AlienStepSound( surfacedata_t *psurface, const Vector &vecOrigin, const Vector &vecVelocity );
	surfacedata_t* GetGroundSurface();
	void PlayStepSound( Vector &vecOrigin, surfacedata_t *psurface, float fvol, bool force );
	virtual void DoAlienFootstep( Vector &vecOrigin, float fvol );	
	bool m_bStepSideLeft;

	// stun
	CNetworkVar(bool, m_bElectroStunned);
	float m_fLastElectroStunEffect;

	// electro shocked
	CNetworkVar(bool, m_bElectroShockSmall);
	CNetworkVar(bool, m_bElectroShockBig);

	// fire
	CNetworkVar(bool, m_bOnFire);
	bool m_bClientOnFire;
	CUtlReference<CNewParticleEffect> m_pBurningEffect;
	virtual void UpdateFireEmitters();
	virtual void UpdateOnRemove();

	// scream.
	CNetworkVar( bool, m_bScreaming );
	bool m_bClientScreaming;
	CUtlReference<CNewParticleEffect> m_pScreamingEffect;
	void UpdateScreamingEffect();
	virtual void StartScreamingEffect();
	virtual void StopScreamingEffect();

	CNetworkVar(bool, m_bWeakFront);
	CNetworkVar(bool, m_bWeakBehind);

	// aim target interface
	IMPLEMENT_AUTO_LIST_GET();
	
	virtual float GetRadius() { return 26; }
	virtual bool IsAimTarget() { return GetHealth() > 0; }
	virtual const Vector& GetAimTargetPos(const Vector &vecFiringSrc, bool bWeaponPrefersFlatAiming) { return m_vecLastRenderedPos; }
	virtual const Vector& GetAimTargetRadiusPos(const Vector &vecFiringSrc) { return m_vecAutoTargetRadiusPos; }
	virtual Vector GetLocalAutoTargetRadiusPos();

	// custom shadow
	virtual bool GetShadowCastDirection( Vector *pDirection, ShadowType_t shadowType ) const;
	ShadowType_t ShadowCastType();
	void GetShadowFromFlashlight(Vector &vecDir, float &fContribution) const;
	float m_fLastCustomContribution;
	Vector m_vecLastCustomDir;
	int m_iLastCustomFrame;

	int m_nLastSetModel;
	virtual void ClientThink();

	// storing our location for autoaim
	//virtual int DrawModel( int flags, const RenderableInstance_t &instance );
	Vector m_vecLastRenderedPos;
	Vector m_vecAutoTargetRadiusPos;

	// monster level
	int GetLevel() { return m_iLevel; }
	CNetworkVar( int, m_iLevel );

	// health
	virtual int	GetHealth() const { return m_iHealth; }
	int GetMaxHealth( void ) const { return m_iMaxHealth; }
	int  m_iMaxHealth;

	CNetworkVar( EHANDLE, m_hLastDamageInflictor );

	// quality
	bool IsBoss() { return m_iAlienQuality > NPC_QUALITY_NORMAL; }
	const char *GetAlienName();
	ENPCQuality_t GetAlienQuality() { return (ENPCQuality_t) m_iAlienQuality.Get(); }
	CNetworkVar( int, m_iAlienQuality );
	CNetworkVar( int, m_iAlienNameIndex );
	CUtlReference<CNewParticleEffect> m_pQualityEffect;

	// IHasAttributes
	CAttributeManager		*GetAttributeManager( void ) { return &m_AttributeManager; }
	CAttributeContainer		*GetAttributeContainer( void ) { return NULL; }
	CBaseEntity				*GetAttributeOwner( void ) { return NULL; }	


	// IBuffable
	CASW_Buff_Manager		*BuffManager( void ) { return &m_AttributeManager; }
	virtual void			OnBuffAdded( CASW_Buff *pBuff ) { }
	virtual void			OnBuffRemoved( CASW_Buff *pBuff ) { }
	virtual void			RebuildProviderList() { }
	virtual bool			CanAddBuff( int nBuffID ) { return true; }

	CASW_Buff_Manager		m_AttributeManager;

	// IHealthTracked
	virtual void PaintHealthBar( class CASWHud3DMarineNames *pSurface );

	float GetLastHurtTime() { return m_flLastHurtTime; }
	void OnHurt() { m_flLastHurtTime = gpGlobals->curtime; }

private:

	C_ASW_Alien( const C_ASW_Alien & ); // not defined, not accessible
	static float sm_flLastFootstepTime;
	float m_flHealthBarTime;
	int m_nOldHealth;

	float m_flLastHurtTime;
};


extern ConVar asw_drone_ridiculous;
inline bool C_ASW_Alien::IsHurler()
{
	return m_nDeathStyle == kDIE_HURL || asw_drone_ridiculous.GetBool();
}

#endif /* _INCLUDED_C_ASW_ALIEN_H */
