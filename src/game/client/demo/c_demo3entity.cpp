//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "tier2/renderutils.h"
#include "debugoverlay_shared.h"
#include "cdll_util.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
// The client side version of the demo3 entity
//-----------------------------------------------------------------------------
class C_Demo3Entity : public C_BaseEntity
{
	// DECLARE_CLASS is always on the client just as it's used on the server
	DECLARE_CLASS( C_Demo3Entity, C_BaseEntity );

	// When networking an entity to the client, you must add this
	DECLARE_CLIENTCLASS();

	// overridden methods of C_BaseEntity
public:
	// This method is called after a network update from the server.
	virtual void PostDataUpdate( DataUpdateType_t updateType );
	virtual void ClientThink( void );

protected:
	// NOTE: CNetworkVar is not strictly required on the client, but it's
	// nice to show which variables are getting networked.
	CNetworkVar( float, m_flRadius );
	CNetworkVar( int, m_nEffectIndex );
};


//-----------------------------------------------------------------------------
// Here's the client-side version of the data table. Note that you don't
// need to add the # bits, etc to the RecvPropFloat, unlike the server.
// Also note that IMPLEMENT_CLIENTCLASS_DT requires the datatable + entity
// name you used in IMPLEMENT_SERVERCLASS_ST on the server.
//-----------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT( C_Demo3Entity, DT_Demo3Entity, CDemo3Entity )
	RecvPropFloat( RECVINFO( m_flRadius ) ),
	RecvPropInt( RECVINFO( m_nEffectIndex ) ),
END_RECV_TABLE();


//-----------------------------------------------------------------------------
// Client-side precaching looks a lot different from server-side. Here, it
// looks more like a datadesc, indicating the types of resources being precached.
// The 'GLOBAL' identifier indicates the type of precache list it is. In this
// case, GLOBAL means precache this at the beginning of time and keep it 
// precached across all levels.
//
// Note that on the client, we have no means of knowing the entire list of all
// entities that might show up during a level, so there is no Precache()
// method similar to the one on the server. On the server, when the level starts,
// all entities are spawned, and Precache() is called on each of them.
// Since the client is only networked those entities in the PVS of that client,
// the client never sees the entire list of all entities.
//-----------------------------------------------------------------------------
static int s_nGrenadeExplosionIndex;
PRECACHE_REGISTER_BEGIN( GLOBAL, C_Demo3Entity )
	PRECACHE_INDEX( PARTICLE_SYSTEM, "grenade_explosion_01", s_nGrenadeExplosionIndex )
PRECACHE_REGISTER_END()


//-----------------------------------------------------------------------------
// This method is called after a network update from the server.
//-----------------------------------------------------------------------------
void C_Demo3Entity::PostDataUpdate( DataUpdateType_t updateType )
{
	// As always, chain to the base class
	BaseClass::PostDataUpdate( updateType );

	// PostDataUpdate passes in an enum indicating if this entity was created
	// in this network update, or if it's updated because a member variable
	// changed its value.
	if ( updateType == DATA_UPDATE_CREATED )
	{
		// Unfortunately, Thinks + ContextThinks do not work on the client.
		// Instead, use 'Client Thinks', which forces you to override the virtual
		// method 'ClientThink', shown below.
		SetNextClientThink( gpGlobals->curtime + 0.01f );
	}
}


//-----------------------------------------------------------------------------
// Method #2: Using client thinks
//-----------------------------------------------------------------------------
void C_Demo3Entity::ClientThink( void )
{
	BaseClass::ClientThink();

	// What is dormancy? Why is this needed?
	// An entity is dormant if it has previously been created but is now out of the PVS.
	// Turns out ClientThinks are called even on dormant entities, which seems to
	// be a bug in the underlying system. It's ok to exit out here in the case
	// of a dormant entity, because PostDataUpdate will be called with DATA_UPDATE_CREATED
	// when this entity re-enters the PVS.
	if ( IsDormant() )
		return;

	// Starts up a particle effect at this entity's origin + orientation
	DispatchParticleEffect( s_nGrenadeExplosionIndex, GetAbsOrigin(), GetAbsOrigin(), GetAbsAngles() );

	// Do the particle effect on nearby entities
	C_BaseEntity *pEntities[255];
	int nEntityCount = UTIL_EntitiesInSphere( pEntities, 255, GetAbsOrigin(), m_flRadius, 0 );
	for ( int i = 0; i < nEntityCount; i++ )
	{
		C_BaseEntity *pEntity = pEntities[i];
		if ( !pEntity->IsPlayer() && pEntity != this )
		{
			DispatchParticleEffect( m_nEffectIndex, pEntity->GetAbsOrigin(), 
				pEntity->GetAbsOrigin(), pEntity->GetAbsAngles() );
		}
	}

	// Draw a sphere using the networked radius
	NDebugOverlay::Sphere( GetAbsOrigin(), m_flRadius, 255, 0, 0, false, 3.0f );

	SetNextClientThink( gpGlobals->curtime + random->RandomFloat( 1.0f, 3.0f ) );
}