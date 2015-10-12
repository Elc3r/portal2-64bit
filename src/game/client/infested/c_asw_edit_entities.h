#ifndef _INCLUDED_C_ASW_EDIT_ENTITIES_H
#define _INCLUDED_C_ASW_EDIT_ENTITIES_H
#ifdef _WIN32
#pragma once
#endif

class C_ASW_Edit_Entities : public C_BaseEntity
{
public:
	DECLARE_CLASS( C_ASW_Edit_Entities, C_BaseEntity );
	DECLARE_CLIENTCLASS();

					C_ASW_Edit_Entities();
	virtual			~C_ASW_Edit_Entities();

	virtual void OnDataChanged( DataUpdateType_t updateType );

	C_BaseEntity* GetSelectedEntity() { return m_hSelectedEntity.Get(); }
	
	const char * GetKeyName( int iIndex, bool bHumanReadable );
	const char * GetValue( int iIndex );

	char	m_iszKeyNames[ ASW_MAX_EDIT_PROPERTIES ][ ASW_MAX_EDIT_PROPERTY_LENGTH ];
	char	m_iszHumanNames[ ASW_MAX_EDIT_PROPERTIES ][ ASW_MAX_EDIT_PROPERTY_LENGTH ];	
	char	m_iszValues[ ASW_MAX_EDIT_PROPERTIES ][ ASW_MAX_EDIT_PROPERTY_LENGTH ];
	CNetworkVar( EHANDLE, m_hSelectedEntity );

private:
	C_ASW_Edit_Entities( const C_ASW_Edit_Entities & ); // not defined, not accessible
};

C_ASW_Edit_Entities* EditEntities();

#endif // _INCLUDED_C_ASW_EDIT_ENTITIES_H
