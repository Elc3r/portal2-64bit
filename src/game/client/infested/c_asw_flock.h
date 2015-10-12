#ifndef _INCLUDED_C_ASW_FLOCK_H
#define _INCLUDED_C_ASW_FLOCK_H

#include "c_asw_alien.h"
#include "asw_flock_shared.h"

class C_ASW_Flock : public C_ASW_Alien
{
public:
	DECLARE_CLASS( C_ASW_Flock, C_ASW_Alien );
	DECLARE_CLIENTCLASS();

					C_ASW_Flock();
	virtual			~C_ASW_Flock();

	Class_T		Classify( void ) { return (Class_T) CLASS_ASW_FLOCK; }
		
	// death;
	virtual C_ClientRagdoll* CreateClientRagdoll( bool bRestoring = false );
	virtual C_BaseAnimating* BecomeRagdollOnClient( void );
	void	SpawnClientSideEffects();
	virtual void PostDataUpdate( DataUpdateType_t update );

	const char *GetDeathParticleEffectName( void ) { return "minidrone_death"; }
	virtual CStudioHdr* OnNewModel();
	virtual int InternalDrawModel( int flags, const RenderableInstance_t &instance );

	Vector GetPosition( int iMember );

	virtual bool TestHitboxes( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	virtual void TraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr );

	void OnFlockMemberDied( int iMember );

	virtual void GetRenderBounds( Vector& theMins, Vector& theMaxs );

	int m_iOffsetX[ MAX_FLOCK_MEMBERS ];
	int m_iOffsetY[ MAX_FLOCK_MEMBERS ];
	int m_iOffsetZ[ MAX_FLOCK_MEMBERS ];
	int m_iYaw[ MAX_FLOCK_MEMBERS ];
	int m_iMemberHealth[ MAX_FLOCK_MEMBERS ];
	int m_iLastMemberHealth[ MAX_FLOCK_MEMBERS ];

	int m_iLastOffsetX[ MAX_FLOCK_MEMBERS ];
	int m_iLastOffsetY[ MAX_FLOCK_MEMBERS ];
	int m_iLastOffsetZ[ MAX_FLOCK_MEMBERS ];

	Vector m_vecVelocity[ MAX_FLOCK_MEMBERS ];

	float m_flLastUpdateTime;

	int m_iPositionParity;
	int m_iOldPositionParity;
	int m_iFlockLeaderState;
	int m_iLastFlockLeaderState;

	CInterpolatedVar< Vector > m_vecInterpolatedFlockCenter;
	Vector m_vecNetworkFlockCenter;
	Vector m_vecFlockCenter;

	CInterpolatedVar< Vector > m_vecInterpolatedPosition[ MAX_FLOCK_MEMBERS ];
	Vector m_vecPosition[ MAX_FLOCK_MEMBERS ];

	void UpdateAttackingEffect( int iMember );
	CUtlReference<CNewParticleEffect> m_pAttackingEmitter[ MAX_FLOCK_MEMBERS ];

	CNetworkVar( int, m_iOffsetParity );
	int m_iLastOffsetParity;
	//float m_flFlockSimulationTime;

// 	CInterpolatedVarArray< float, MAX_FLOCK_MEMBERS >	m_iv_flPositionX;
// 	CInterpolatedVarArray< float, MAX_FLOCK_MEMBERS >	m_iv_flPositionY;
// 	CInterpolatedVarArray< float, MAX_FLOCK_MEMBERS >	m_iv_flPositionZ;
// 	CInterpolatedVarArray< float, MAX_FLOCK_MEMBERS >	m_iv_flYaw;

	void InitFlockParams();
	CASW_Flock_Params m_FlockParams[ NUM_FLOCK_LEADER_STATES ];

private:
	C_ASW_Flock( const C_ASW_Flock & ); // not defined, not accessible
};

#endif /* _INCLUDED_C_ASW_FLOCK_H */
