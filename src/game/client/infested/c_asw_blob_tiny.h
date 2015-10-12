//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
//===========================================================================//

#ifndef C_ASW_BLOB_TINY
#define C_ASW_BLOB_TINY

#ifdef _WIN32
#pragma once
#endif

#include "c_asw_alien.h"

class C_ASW_BlobTiny : public C_ASW_Alien
{
public:
	DECLARE_CLASS( C_ASW_BlobTiny, C_ASW_Alien );
	DECLARE_CLIENTCLASS();

	C_ASW_BlobTiny();
	virtual			~C_ASW_BlobTiny();

	virtual Class_T	Classify() { return (Class_T) CLASS_ASW_BLOB; }

	virtual IClientModelRenderable*	GetClientModelRenderable() { return NULL; }
	virtual void OnDataChanged( DataUpdateType_t type );
	virtual void ClientThink( void );
	virtual int DrawModel( int flags, const RenderableInstance_t &instance );
	virtual RenderableTranslucencyType_t ComputeTranslucencyType() { return RENDERABLE_IS_OPAQUE; }
	virtual ShadowType_t ShadowCastType() { return SHADOWS_RENDER_TO_TEXTURE_DYNAMIC_CUSTOM; }
	virtual CStudioHdr* OnNewModel();
	virtual void GetRenderBounds( Vector& theMins, Vector& theMaxs );

	RenderGroup_t GetRenderGroup( void ) 
	{	
		return RENDER_GROUP_OPAQUE;
	}

	virtual float GetRadius() { return 12; }

private:
	C_ASW_BlobTiny( const C_ASW_BlobTiny & ) {}

	float ComputeSquashStretch() const;
	void ComputeOriginAndRadii( float flSquashStretch, Vector *pOrigin, float *pMainRadius, float *pCrossRadius ) const;
	void RenderBlob( int nFlags );

	mutable float	m_flLastSquashStretch;
	mutable float	m_flLastSquashStretchTime;
	Vector	m_vecLastNonZeroBlobVelocity;
	float	m_flRadius;
	bool	m_bInFlight;
	bool	m_bHeld;
	bool	m_bIsSplitter;
	bool	m_bIsFastBlob;
	mutable bool	m_bReachedTargetVelocity;
	Vector	m_vecBlobVelocity;
};


#endif // C_ASW_BLOB_TINY