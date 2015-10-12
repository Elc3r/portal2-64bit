//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "prediction.h"
#include "c_baseplayer.h"
#include "dota_gamemovement.h"
#include "c_dota_player.h"
#include "dota_in_main.h"
#include "dota_gamerules.h"
#include "dota_attack_records.h"
#include "c_dota_npc_base.h"


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CDOTA_ParticleProjectile
{
public:

	bool operator==( const CDOTA_ParticleProjectile &val ) const 
	{ 
		return val.m_iRecordIndex == m_iRecordIndex; 
	}

	CNewParticleEffect *m_pEffect;
	long m_iRecordIndex;

	EHANDLE m_hCaster;
	EHANDLE m_hVictim;
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CDOTA_ProjectileParticleManager : public CAutoGameSystemPerFrame 
{
public:

	CDOTA_ParticleProjectile *AddNewProjectile( void )
	{
		return &m_projectilelist[m_projectilelist.AddToTail()];
	}

	CDOTA_ParticleProjectile *FindProjectile( long iRecord )
	{
		for ( int i = 0; i < m_projectilelist.Count(); i++ )
		{
			CDOTA_ParticleProjectile *pRecord = &m_projectilelist[i];

			if ( pRecord && pRecord->m_iRecordIndex == iRecord )
				return pRecord;
		}

		return NULL;
	}

	virtual void LevelInitPostEntity( void )
	{
		m_projectilelist.RemoveAll();
	}

	CUtlVector< CDOTA_ParticleProjectile > m_projectilelist;
};

CDOTA_ProjectileParticleManager g_ProjectileManager;

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void MsgFunc_ProjectileCreation( bf_read &msg )
{
	bool bPosition = !!msg.ReadOneBit();
	Vector vOrigin;

	if ( bPosition == true )
	{
		msg.ReadBitVec3Coord( vOrigin );
	}

	CBaseEntity *pCaster = UTIL_EntityFromUserMessageEHandle( msg.ReadLong() );
	CBaseEntity *pTarget = UTIL_EntityFromUserMessageEHandle( msg.ReadLong() );

	if ( pCaster == NULL || pTarget == NULL )
		return;

	CDOTA_ParticleProjectile *pProjectile = g_ProjectileManager.AddNewProjectile();

	if ( pProjectile == NULL )
		return;

	C_BaseAnimating::AutoAllowBoneAccess boneaccess( true, false );

	int iParticle = msg.ReadShort(); // particle index
	int iSpeed = msg.ReadShort(); // speed
	pProjectile->m_iRecordIndex = msg.ReadLong(); // attack record index
	pProjectile->m_hCaster = pCaster;
	pProjectile->m_hVictim = pTarget;
	int iAttachment = msg.ReadShort(); // attachment

	pProjectile->m_pEffect = pCaster->ParticleProp()->CreatePrecached( iParticle, PATTACH_ABSORIGIN );

	if ( bPosition == true )
	{
		pCaster->ParticleProp()->AddControlPoint( pProjectile->m_pEffect, 0, pCaster, PATTACH_CUSTOMORIGIN, NULL, vOrigin );
	}
	else
	{
		pCaster->ParticleProp()->AddControlPoint( pProjectile->m_pEffect, 0, pCaster, PATTACH_POINT_FOLLOW, GetProjectileAttachmentName( iAttachment ), pCaster->GetAbsOrigin() );
	}
	
	pCaster->ParticleProp()->AddControlPoint( pProjectile->m_pEffect, 1, pTarget, PATTACH_POINT_FOLLOW, GetProjectileAttachmentName( DOTA_PROJECTILE_ATTACHMENT_HITLOCATION ) );
	pCaster->ParticleProp()->AddControlPoint( pProjectile->m_pEffect, 2, NULL, PATTACH_WORLDORIGIN, NULL, Vector( iSpeed, 0, 0 )  );

	Vector vEnd;
	pTarget->GetAttachment( pTarget->LookupAttachment( GetProjectileAttachmentName( DOTA_PROJECTILE_ATTACHMENT_HITLOCATION ) ), vEnd );

	pCaster->ParticleProp()->AddControlPoint( pProjectile->m_pEffect, 3, NULL, PATTACH_WORLDORIGIN, NULL, vEnd );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void MsgFunc_ProjectileDestroy( bf_read &msg )
{
	CDOTA_ParticleProjectile *pProjectile = g_ProjectileManager.FindProjectile( msg.ReadLong() );

	if ( pProjectile == NULL )
		return;

	C_DOTA_BaseNPC *pCaster = ToDOTABaseNPC( pProjectile->m_hCaster );
	C_DOTA_BaseNPC *pVictim = ToDOTABaseNPC( pProjectile->m_hVictim );

	if ( pCaster && pVictim )
	{
		CLocalPlayerFilter filter;
		pVictim->EmitSound( filter, pVictim->GetSoundSourceIndex(), VarArgs( "%s.ProjectileImpact", pCaster->GetSoundSet() ), &pVictim->GetAbsOrigin() );
	}

	if ( pProjectile->m_pEffect->IsValid() )
	{
		pProjectile->m_pEffect->StopEmission( false, false, false, true );
	}
	
	g_ProjectileManager.m_projectilelist.FindAndRemove( *pProjectile );
}