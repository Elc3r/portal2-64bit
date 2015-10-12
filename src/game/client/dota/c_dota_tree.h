//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef C_DOTA_TREE_H
#define C_DOTA_TREE_H
#ifdef _WIN32
#pragma once
#endif

#include "dota_binary_object_system.h"
#include "viewrender.h"


#define DOTA_TREE_USE_FOW	1


class C_DOTA_Tree : public C_DOTA_BinaryObject
{
public:
	DECLARE_CLASS( C_DOTA_Tree, C_DOTA_BinaryObject );

	virtual bool	KeyValue( const char *szKeyName, const char *szValue );

	virtual void	Spawn( void );

	virtual void	SetActive( bool bActive, bool bCheckDirty );

	virtual bool ShouldDraw( void )
	{
		if ( IsEffectActive(EF_NODRAW) )
			return false;

		Vector vecMin, vecMax;
		CollisionProp()->WorldSpaceAABB( &vecMin, &vecMax );
		return !engine->CullBox( vecMin, vecMax );
	}

	virtual bool Simulate() 
	{
		UpdateVisibility();
		return true; 
	}


	virtual void	GetColorModulation( float * color );

private:
#ifdef DOTA_TREE_USE_FOW
	int	m_nOccluderIndex;
#endif // #ifdef DOTA_TREE_USE_FOW
};

#endif // C_DOTA_TREE_H
