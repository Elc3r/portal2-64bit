//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#include "stdafx.h"

#include "memdbgon.h" // needs to be the last include in the file

const char *GCConVar::GetName( void ) const
{
	if ( m_strGCName.Length() == 0 )
	{
		m_pchBaseName = ConVar::GetName();
		if( GCSDK::GGCBase() )
		{
			m_strGCName.Format( "%s_%u", m_pchBaseName, GCSDK::GGCBase()->GetAppID() );
		}
		else
		{
			m_strGCName.Format( "%s_gc", m_pchBaseName );
		}
	}

	return m_strGCName.String();
}


const char *GCConCommand::GetName( void ) const
{
	if ( m_strGCName.Length() == 0 )
	{
		m_pchBaseName = ConCommand::GetName();
		if( GCSDK::GGCBase() )
		{
			m_strGCName.Format( "%s_%u", m_pchBaseName, GCSDK::GGCBase()->GetAppID() );
		}
		else
		{
			m_strGCName.Format( "%s_gc", m_pchBaseName );
		}
	}

	return m_strGCName.String();
}
