//================ Copyright (c) 1996-2009 Valve Corporation. All Rights Reserved. =================
//
//
//
//==================================================================================================

#include "cbase.h"


#define NUM_SPAM_VALUES	32



// ------------------------------------------------------------------------------------------------------------------------------------------------ //
// ------------------------------------------------------------------------------------------------------------------------------------------------ //
// NETSPAM EXAMPLE 1
// ------------------------------------------------------------------------------------------------------------------------------------------------ //
// ------------------------------------------------------------------------------------------------------------------------------------------------ //

class C_NetSpam : public C_BaseEntity
{
public:
	DECLARE_CLASS( C_NetSpam, C_BaseEntity );
	DECLARE_CLIENTCLASS();

public:
	int m_nValues[NUM_SPAM_VALUES];
};

IMPLEMENT_CLIENTCLASS_DT( C_NetSpam, DT_NetSpam, CNetSpam )
	RecvPropArray_AllAtOnce( m_nValues, RecvPropInt( RECVINFO( m_nValues[0] ) ) )
END_RECV_TABLE();




// ------------------------------------------------------------------------------------------------------------------------------------------------ //
// ------------------------------------------------------------------------------------------------------------------------------------------------ //
// NETSPAM EXAMPLE 2
// ------------------------------------------------------------------------------------------------------------------------------------------------ //
// ------------------------------------------------------------------------------------------------------------------------------------------------ //

class C_NetSpam2 : public C_BaseEntity
{
public:
	DECLARE_CLASS( C_NetSpam2, C_BaseEntity );
	DECLARE_CLIENTCLASS();

public:
	int m_nValues[NUM_SPAM_VALUES];
};

IMPLEMENT_CLIENTCLASS_DT( C_NetSpam2, DT_NetSpam2, CNetSpam2 )
	RecvPropArray_UniqueElements( m_nValues, RecvPropInt( RECVINFO( m_nValues[0] ) ) )
END_RECV_TABLE();




// ------------------------------------------------------------------------------------------------------------------------------------------------ //
// ------------------------------------------------------------------------------------------------------------------------------------------------ //
// NETSPAM EXAMPLE 3
// ------------------------------------------------------------------------------------------------------------------------------------------------ //
// ------------------------------------------------------------------------------------------------------------------------------------------------ //

class C_NetSpam3 : public C_BaseEntity
{
public:
	DECLARE_CLASS( C_NetSpam3, C_BaseEntity );
	DECLARE_CLIENTCLASS();

	virtual void OnDataChanged( DataUpdateType_t type );
	virtual void ClientThink();

public:
	int m_nValues[NUM_SPAM_VALUES];
};

IMPLEMENT_CLIENTCLASS_DT( C_NetSpam3, DT_NetSpam3, CNetSpam3 )
	RecvPropArray_UniqueElements( m_nValues, RecvPropInt( RECVINFO( m_nValues[0] ) ) )
END_RECV_TABLE();

void C_NetSpam3::OnDataChanged( DataUpdateType_t type )
{
	if ( type == DATA_UPDATE_CREATED )
	{
		SetNextClientThink( gpGlobals->curtime + 0.1f );
	}
}

void C_NetSpam3::ClientThink()
{
	SetNextClientThink( gpGlobals->curtime + 0.1f );

	Vector vOrigin = GetAbsOrigin();
	Vector vDirection = RandomVector( -1, 1 );
	VectorNormalize( vDirection );
	int nAmount = 200;

	CPVSFilter filter( vOrigin );
	te->BloodStream( filter, 0.0, &vOrigin, &vDirection, 247, 63, 14, 255, nAmount );
}

