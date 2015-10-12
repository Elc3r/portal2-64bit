//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: Shared object based on a CBaseRecord subclass
//
//=============================================================================

#ifndef PROTOBUFSHAREDOBJECT_H
#define PROTOBUFSHAREDOBJECT_H
#ifdef _WIN32
#pragma once
#endif

#include "google/protobuf/descriptor.h"
#include "tier1/keyvalues.h"

#if defined( GC ) && defined( DEBUG )
#include "gcbase.h"
#endif

namespace google
{
	namespace protobuf
	{
		class FieldDescriptor;
		class Message;
	}
}

namespace GCSDK
{

//----------------------------------------------------------------------------
// Purpose: Contains helper functions to deal with passed in CRecordInfo,
//			so that a CRecordInfo can be built on the fly
//----------------------------------------------------------------------------
class CProtoBufSharedObjectHelper
{
public:
	static void AddProtoBufMessageToBuffer( CUtlBuffer & bufOutput, const ::google::protobuf::Message & msg, bool sendHidden = true );

	static bool BAddCreateToMessage( CUtlBuffer & bufCreate, const ::google::protobuf::Message & msg, bool sendHidden = true );
	static bool BAddDestroyToMessage( CUtlBuffer & bufDestroy, const ::google::protobuf::Message & msg );
	static bool BAddFieldsToMessage( CUtlBuffer & bufUpdate, const ::google::protobuf::FieldDescriptor **rpFields, uint32 unFieldCount, const ::google::protobuf::Message & msg );

	static bool BParseCreateFromMessage( const CUtlBuffer & bufCreate, ::google::protobuf::Message & msg ) ;
	static bool BUpdateFromNetwork( ::google::protobuf::Message & msgLocal, const ::google::protobuf::Message & msgNetwork );
	static bool BIsKeyLess( const ::google::protobuf::Message & msgLHS, const ::google::protobuf::Message & msgRHS );

	static void RecursiveAddProtoBufToKV( KeyValues *pKVDest, const ::google::protobuf::Message & msg );
	static KeyValues *CreateKVFromProtoBuf( const ::google::protobuf::Message & msg );

	static void Dump( const ::google::protobuf::Message & msg );

	// A cached list of message types that have hidden fields
	typedef CUtlMap< const ::google::protobuf::Descriptor *, bool > HasHiddenFieldsMap_t;
	static HasHiddenFieldsMap_t s_hasHiddenFields;
};


//----------------------------------------------------------------------------
// Purpose: Base class for CProtoBufSharedObject. This is where all the actual
//			code lives.
//----------------------------------------------------------------------------
class CProtoBufSharedObjectBase : public CSharedObject
{
public:
	typedef CSharedObject BaseClass;

	virtual bool BAddCreateToMessage( CUtlBuffer & bufCreate ) const;
	virtual bool BAddFullCreateToMessage( CUtlBuffer & bufCreate ) const;
	virtual bool BAddUpdateToMessage( CUtlBuffer & bufUpdate, const CUtlVector< int > &fields ) const;
	virtual bool BAddDestroyToMessage( CUtlBuffer & bufDestroy ) const;
	virtual bool BParseCreateFromMessage( const CUtlBuffer & bufCreate );
	virtual bool BUpdateFromNetwork( const CSharedObject & objUpdate,  const CUtlBuffer & bufUpdate );
	virtual bool BIsKeyLess( const CSharedObject & soRHS ) const ;
	virtual void Copy( const CSharedObject & soRHS );
	virtual void Dump() const;

#ifdef DBGFLAG_VALIDATE
	virtual void Validate( CValidator &validator, const char *pchName );
#endif
protected:
	virtual ::google::protobuf::Message *GetPObject() = 0;
	const ::google::protobuf::Message *GetPObject() const { return const_cast<CProtoBufSharedObjectBase *>(this)->GetPObject(); }
#ifdef GC

//	virtual bool BIsFieldDatabaseDirty( int nField ) const = 0;
//	virtual bool BIsFieldNetworkDirty( int nField ) const = 0;
#endif // GC

private:
};


//----------------------------------------------------------------------------
// Purpose: Template for making a shared object that uses a specific protobuf
//			message class for its wire protocol and in-memory representation.
//----------------------------------------------------------------------------
template< typename Message_t, int nTypeID >
class CProtoBufSharedObject : public CProtoBufSharedObjectBase
{
public:
	~CProtoBufSharedObject()
	{
#if defined( GC ) && defined( DEBUG )
		// Ensure this SO is not in any cache, or we have an error.
		Assert( !GGCBase()->IsSOCached( this, nTypeID ) );
#endif
	}

	virtual int GetTypeID() const { return nTypeID; }

	Message_t & Obj() { return m_msgObject; }
	const Message_t & Obj() const { return m_msgObject; }

	typedef Message_t SchObjectType_t;
public:
	const static int k_nTypeID = nTypeID;

protected:
	::google::protobuf::Message *GetPObject() { return &m_msgObject; }

private:
	Message_t m_msgObject;
};

} // GCSDK namespace

#endif //PROTOBUFSHAREDOBJECT_H
