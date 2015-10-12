//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: Shared object based on a CBaseRecord subclass
//
//=============================================================================
#include "stdafx.h"

#include "gcsdk_gcmessages.pb.h"

#include "google/protobuf/descriptor.h"
#include "google/protobuf/reflection_ops.h"
#include "google/protobuf/descriptor.pb.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using ::google::protobuf::FieldDescriptor;
using ::google::protobuf::Descriptor;
using ::google::protobuf::Message;
using ::google::protobuf::Reflection;


namespace GCSDK
{

CProtoBufSharedObjectHelper::HasHiddenFieldsMap_t CProtoBufSharedObjectHelper::s_hasHiddenFields;

//----------------------------------------------------------------------------
// Purpose: returns true if the field has the key_field option
//----------------------------------------------------------------------------
inline bool IsKeyField( const FieldDescriptor *pFieldDescriptor )
{
	return pFieldDescriptor->options().GetExtension( key_field );
}

//----------------------------------------------------------------------------
// Purpose: returns true if the field has the key_field option
//----------------------------------------------------------------------------
inline bool IsHiddenField( const FieldDescriptor *pFieldDescriptor )
{
	return pFieldDescriptor->options().GetExtension( hidden );
}

//----------------------------------------------------------------------------
// Purpose: Serializes a protobuf message to the buffer
//----------------------------------------------------------------------------
void CProtoBufSharedObjectHelper::AddProtoBufMessageToBuffer( CUtlBuffer & bufOutput, const ::google::protobuf::Message & msg, bool sendHidden )
{
	{
		static bool s_bHasSetLessFunc = false;
		if ( !s_bHasSetLessFunc )
		{
			SetDefLessFunc( s_hasHiddenFields );
			s_bHasSetLessFunc = true;
		}
	}

	const ::google::protobuf::Descriptor *pDescriptor = msg.GetDescriptor();
	HasHiddenFieldsMap_t::IndexType_t hasHiddenIndex = s_hasHiddenFields.Find( pDescriptor );
	if ( hasHiddenIndex == s_hasHiddenFields.InvalidIndex() )
	{
		// Find out if it has hidden fields
		bool hasHiddenFields = false;

		for( int nField = 0; nField < pDescriptor->field_count(); nField++ )
		{
			const ::google::protobuf::FieldDescriptor *pFieldDescriptor = pDescriptor->field( nField );
			if ( IsHiddenField( pFieldDescriptor ) )
			{
				hasHiddenFields = true;
				break;
			}
		}

		hasHiddenIndex = s_hasHiddenFields.Insert( pDescriptor, hasHiddenFields );
	}

	// If this message has any hidden fields, clear them
	if ( !sendHidden && s_hasHiddenFields.Element( hasHiddenIndex) )
	{
		// We need to build a duplicate of the message and clear hidden fields so they don't get networked
		::google::protobuf::Message *pDup = msg.New();
		pDup->CopyFrom( msg );

		for( int nField = 0; nField < pDescriptor->field_count(); nField++ )
		{
			const ::google::protobuf::FieldDescriptor *pFieldDescriptor = pDescriptor->field( nField );
			if ( IsHiddenField( pFieldDescriptor ) )
			{
				pDup->GetReflection()->ClearField( pDup, pFieldDescriptor );
			}
		}

		// Write out the dup with cleared hidden fields
		uint32 unSize = pDup->ByteSize();
		bufOutput.EnsureCapacity( bufOutput.Size() + unSize );
		pDup->SerializeWithCachedSizesToArray( (uint8*)bufOutput.Base() + bufOutput.TellPut() );
		bufOutput.SeekPut( CUtlBuffer::SEEK_HEAD, bufOutput.TellPut() + unSize );

		delete pDup;
	}
	else
	{
		uint32 unSize = msg.ByteSize();
		bufOutput.EnsureCapacity( bufOutput.Size() + unSize );
		msg.SerializeWithCachedSizesToArray( (uint8*)bufOutput.Base() + bufOutput.TellPut() );
		bufOutput.SeekPut( CUtlBuffer::SEEK_HEAD, bufOutput.TellPut() + unSize );
	}
}

//----------------------------------------------------------------------------
// Purpose: Adds all the information required to create this object on the client
//----------------------------------------------------------------------------
bool CProtoBufSharedObjectHelper::BAddCreateToMessage( CUtlBuffer & bufCreate, const ::google::protobuf::Message & msg, bool sendHidden )
{
	AddProtoBufMessageToBuffer( bufCreate, msg, sendHidden );
	return true;
}


//----------------------------------------------------------------------------
// Purpose: Copies a field from one protobuf message to another
//----------------------------------------------------------------------------
void CopyProtoBufField( ::google::protobuf::Message & msgDest, const ::google::protobuf::Message & msgSource, const ::google::protobuf::FieldDescriptor *pFieldDest, const ::google::protobuf::FieldDescriptor *pFieldSource )
{
	Assert( pFieldDest->cpp_type() == pFieldSource->cpp_type() );
	Assert( pFieldDest->is_repeated() == pFieldSource->is_repeated() );
	if( pFieldSource->cpp_type() != pFieldDest->cpp_type() || pFieldSource->is_repeated() != pFieldDest->is_repeated() )
		return;

	if ( pFieldDest->is_repeated() )
	{
		int nFieldSize = msgSource.GetReflection()->FieldSize( msgSource, pFieldSource );
		switch( pFieldDest->cpp_type() )
		{
		case ::google::protobuf::FieldDescriptor::CPPTYPE_INT32:
			{
				for ( int i = 0; i < nFieldSize; i++ )
				{
					if ( msgDest.GetReflection()->FieldSize( msgDest, pFieldDest ) <= i )
					{
						msgDest.GetReflection()->AddInt32( &msgDest, pFieldDest, msgSource.GetReflection()->GetRepeatedInt32( msgSource, pFieldSource, i ) );
					}
					else
					{
						msgDest.GetReflection()->SetRepeatedInt32( &msgDest, pFieldDest, i, msgSource.GetReflection()->GetRepeatedInt32( msgSource, pFieldSource, i ) );
					}
				}
			}
			break;

		case ::google::protobuf::FieldDescriptor::CPPTYPE_INT64:
			{
				for ( int i = 0; i < nFieldSize; i++ )
				{
					if ( msgDest.GetReflection()->FieldSize( msgDest, pFieldDest ) <= i )
					{
						msgDest.GetReflection()->AddInt64( &msgDest, pFieldDest, msgSource.GetReflection()->GetRepeatedInt64( msgSource, pFieldSource, i ) );
					}
					else
					{
						msgDest.GetReflection()->SetRepeatedInt64( &msgDest, pFieldDest, i, msgSource.GetReflection()->GetRepeatedInt64( msgSource, pFieldSource, i ) );
					}
				}
			}
			break;

		case ::google::protobuf::FieldDescriptor::CPPTYPE_UINT32:
			{
				for ( int i = 0; i < nFieldSize; i++ )
				{
					if ( msgDest.GetReflection()->FieldSize( msgDest, pFieldDest ) <= i )
					{
						msgDest.GetReflection()->AddUInt32( &msgDest, pFieldDest, msgSource.GetReflection()->GetRepeatedUInt32( msgSource, pFieldSource, i ) );
					}
					else
					{
						msgDest.GetReflection()->SetRepeatedUInt32( &msgDest, pFieldDest, i, msgSource.GetReflection()->GetRepeatedUInt32( msgSource, pFieldSource, i ) );
					}
				}
			}
			break;

		case ::google::protobuf::FieldDescriptor::CPPTYPE_UINT64:
			{
				for ( int i = 0; i < nFieldSize; i++ )
				{
					if ( msgDest.GetReflection()->FieldSize( msgDest, pFieldDest ) <= i )
					{
						msgDest.GetReflection()->AddUInt64( &msgDest, pFieldDest, msgSource.GetReflection()->GetRepeatedUInt64( msgSource, pFieldSource, i ) );
					}
					else
					{
						msgDest.GetReflection()->SetRepeatedUInt64( &msgDest, pFieldDest, i, msgSource.GetReflection()->GetRepeatedUInt64( msgSource, pFieldSource, i ) );
					}
				}
			}
			break;

		case ::google::protobuf::FieldDescriptor::CPPTYPE_DOUBLE:
			{
				for ( int i = 0; i < nFieldSize; i++ )
				{
					if ( msgDest.GetReflection()->FieldSize( msgDest, pFieldDest ) <= i )
					{
						msgDest.GetReflection()->AddDouble( &msgDest, pFieldDest, msgSource.GetReflection()->GetRepeatedDouble( msgSource, pFieldSource, i ) );
					}
					else
					{
						msgDest.GetReflection()->SetRepeatedDouble( &msgDest, pFieldDest, i, msgSource.GetReflection()->GetRepeatedDouble( msgSource, pFieldSource, i ) );
					}
				}
			}
			break;

		case ::google::protobuf::FieldDescriptor::CPPTYPE_FLOAT:
			{
				for ( int i = 0; i < nFieldSize; i++ )
				{
					if ( msgDest.GetReflection()->FieldSize( msgDest, pFieldDest ) <= i )
					{
						msgDest.GetReflection()->AddFloat( &msgDest, pFieldDest, msgSource.GetReflection()->GetRepeatedFloat( msgSource, pFieldSource, i ) );
					}
					else
					{
						msgDest.GetReflection()->SetRepeatedFloat( &msgDest, pFieldDest, i, msgSource.GetReflection()->GetRepeatedFloat( msgSource, pFieldSource, i ) );
					}
				}
			}
			break;

		case ::google::protobuf::FieldDescriptor::CPPTYPE_BOOL:
			{
				for ( int i = 0; i < nFieldSize; i++ )
				{
					if ( msgDest.GetReflection()->FieldSize( msgDest, pFieldDest ) <= i )
					{
						msgDest.GetReflection()->AddBool( &msgDest, pFieldDest, msgSource.GetReflection()->GetRepeatedBool( msgSource, pFieldSource, i ) );
					}
					else
					{
						msgDest.GetReflection()->SetRepeatedBool( &msgDest, pFieldDest, i, msgSource.GetReflection()->GetRepeatedBool( msgSource, pFieldSource, i ) );
					}
				}
			}
			break;

		case ::google::protobuf::FieldDescriptor::CPPTYPE_ENUM:
			{
				for ( int i = 0; i < nFieldSize; i++ )
				{
					if ( msgDest.GetReflection()->FieldSize( msgDest, pFieldDest ) <= i )
					{
						msgDest.GetReflection()->AddEnum( &msgDest, pFieldDest, msgSource.GetReflection()->GetRepeatedEnum( msgSource, pFieldSource, i ) );
					}
					else
					{
						msgDest.GetReflection()->SetRepeatedEnum( &msgDest, pFieldDest, i, msgSource.GetReflection()->GetRepeatedEnum( msgSource, pFieldSource, i ) );
					}
				}
			}
			break;

		case ::google::protobuf::FieldDescriptor::CPPTYPE_STRING:
			{
				for ( int i = 0; i < nFieldSize; i++ )
				{
					if ( msgDest.GetReflection()->FieldSize( msgDest, pFieldDest ) <= i )
					{
						msgDest.GetReflection()->AddString( &msgDest, pFieldDest, msgSource.GetReflection()->GetRepeatedString( msgSource, pFieldSource, i ) );
					}
					else
					{
						msgDest.GetReflection()->SetRepeatedString( &msgDest, pFieldDest, i, msgSource.GetReflection()->GetRepeatedString( msgSource, pFieldSource, i ) );
					}
				}
			}
			break;

		case ::google::protobuf::FieldDescriptor::CPPTYPE_MESSAGE:
			{
				for ( int i = 0; i < nFieldSize; i++ )
				{
					if ( msgDest.GetReflection()->FieldSize( msgDest, pFieldDest ) <= i )
					{
						msgDest.GetReflection()->AddMessage( &msgDest, pFieldDest )->CopyFrom( msgSource.GetReflection()->GetRepeatedMessage( msgSource, pFieldSource, i ) );
					}
					else
					{
						msgDest.GetReflection()->MutableRepeatedMessage( &msgDest, pFieldDest, i )->CopyFrom( msgSource.GetReflection()->GetRepeatedMessage( msgSource, pFieldSource, i ) );
					}
				}
			}
			break;

		}
	}
	else
	{
		switch( pFieldDest->cpp_type() )
		{
			case ::google::protobuf::FieldDescriptor::CPPTYPE_INT32:
			{
				msgDest.GetReflection()->SetInt32( &msgDest, pFieldDest, msgSource.GetReflection()->GetInt32( msgSource, pFieldSource ) );
			}
			break;

			case ::google::protobuf::FieldDescriptor::CPPTYPE_INT64:
			{
				msgDest.GetReflection()->SetInt64( &msgDest, pFieldDest, msgSource.GetReflection()->GetInt64( msgSource, pFieldSource ) );
			}
			break;

			case ::google::protobuf::FieldDescriptor::CPPTYPE_UINT32:
			{
				msgDest.GetReflection()->SetUInt32( &msgDest, pFieldDest, msgSource.GetReflection()->GetUInt32( msgSource, pFieldSource ) );
			}
			break;

			case ::google::protobuf::FieldDescriptor::CPPTYPE_UINT64:
			{
				msgDest.GetReflection()->SetUInt64( &msgDest, pFieldDest, msgSource.GetReflection()->GetUInt64( msgSource, pFieldSource ) );
			}
			break;

			case ::google::protobuf::FieldDescriptor::CPPTYPE_DOUBLE:
			{
				msgDest.GetReflection()->SetDouble( &msgDest, pFieldDest, msgSource.GetReflection()->GetDouble( msgSource, pFieldSource ) );
			}
			break;

			case ::google::protobuf::FieldDescriptor::CPPTYPE_FLOAT:
			{
				msgDest.GetReflection()->SetFloat( &msgDest, pFieldDest, msgSource.GetReflection()->GetFloat( msgSource, pFieldSource ) );
			}
			break;

			case ::google::protobuf::FieldDescriptor::CPPTYPE_BOOL:
			{
				msgDest.GetReflection()->SetBool( &msgDest, pFieldDest, msgSource.GetReflection()->GetBool( msgSource, pFieldSource ) );
			}
			break;

			case ::google::protobuf::FieldDescriptor::CPPTYPE_ENUM:
			{
				msgDest.GetReflection()->SetEnum( &msgDest, pFieldDest, msgSource.GetReflection()->GetEnum( msgSource, pFieldSource ) );
			}
			break;

			case ::google::protobuf::FieldDescriptor::CPPTYPE_STRING:
			{
				msgDest.GetReflection()->SetString( &msgDest, pFieldDest, msgSource.GetReflection()->GetString( msgSource, pFieldSource ) );
			}
			break;

			case ::google::protobuf::FieldDescriptor::CPPTYPE_MESSAGE:
			{
				msgDest.GetReflection()->MutableMessage( &msgDest, pFieldDest )->CopyFrom( msgSource.GetReflection()->GetMessage( msgSource, pFieldSource ) );
			}
			break;

		}
	}
}

//----------------------------------------------------------------------------
// Purpose: compares fields in two protobuf objects
//----------------------------------------------------------------------------
bool IsProtoBufFieldLess( const ::google::protobuf::Message & msgLHS, const ::google::protobuf::Message & msgRHS, const ::google::protobuf::FieldDescriptor *pFieldLHS, const ::google::protobuf::FieldDescriptor *pFieldRHS )
{
	Assert( pFieldLHS->cpp_type() == pFieldRHS->cpp_type() );
	if( pFieldLHS->cpp_type() != pFieldRHS->cpp_type() )
		return false;

	switch( pFieldLHS->cpp_type() )
	{
		case ::google::protobuf::FieldDescriptor::CPPTYPE_INT32:
		{
			return msgLHS.GetReflection()->GetInt32( msgLHS, pFieldLHS ) < msgRHS.GetReflection()->GetInt32( msgRHS, pFieldRHS );
		}
		break;

		case ::google::protobuf::FieldDescriptor::CPPTYPE_INT64:
		{
			return msgLHS.GetReflection()->GetInt64( msgLHS, pFieldLHS ) < msgRHS.GetReflection()->GetInt64( msgRHS, pFieldRHS );
		}
		break;

		case ::google::protobuf::FieldDescriptor::CPPTYPE_UINT32:
		{
			return msgLHS.GetReflection()->GetUInt32( msgLHS, pFieldLHS ) < msgRHS.GetReflection()->GetUInt32( msgRHS, pFieldRHS );
		}
		break;

		case ::google::protobuf::FieldDescriptor::CPPTYPE_UINT64:
		{
			return msgLHS.GetReflection()->GetUInt64( msgLHS, pFieldLHS ) < msgRHS.GetReflection()->GetUInt64( msgRHS, pFieldRHS );
		}
		break;

		case ::google::protobuf::FieldDescriptor::CPPTYPE_DOUBLE:
		{
			return msgLHS.GetReflection()->GetDouble( msgLHS, pFieldLHS ) < msgRHS.GetReflection()->GetDouble( msgRHS, pFieldRHS );
		}
		break;

		case ::google::protobuf::FieldDescriptor::CPPTYPE_FLOAT:
		{
			return msgLHS.GetReflection()->GetFloat( msgLHS, pFieldLHS ) < msgRHS.GetReflection()->GetFloat( msgRHS, pFieldRHS );
		}
		break;

		case ::google::protobuf::FieldDescriptor::CPPTYPE_BOOL:
		{
			return msgLHS.GetReflection()->GetBool( msgLHS, pFieldLHS ) < msgRHS.GetReflection()->GetBool( msgRHS, pFieldRHS );
		}
		break;

		case ::google::protobuf::FieldDescriptor::CPPTYPE_ENUM:
		{
			return msgLHS.GetReflection()->GetEnum( msgLHS, pFieldLHS )->number() < msgRHS.GetReflection()->GetEnum( msgRHS, pFieldRHS )->number();
		}
		break;

		case ::google::protobuf::FieldDescriptor::CPPTYPE_STRING:
		{
			return Q_stricmp( msgLHS.GetReflection()->GetString( msgLHS, pFieldLHS ).c_str(), msgRHS.GetReflection()->GetString( msgRHS, pFieldRHS ).c_str() ) > 0;
		}
		break;

		case ::google::protobuf::FieldDescriptor::CPPTYPE_MESSAGE:
		{
			return false;
		}
		break;

	}

	// unknown field types return false
	return false;
}


//----------------------------------------------------------------------------
// Purpose: Adds all the information required to create this object on the client
//----------------------------------------------------------------------------
bool CProtoBufSharedObjectHelper::BAddDestroyToMessage( CUtlBuffer & bufDestroy, const ::google::protobuf::Message & msg )
{
	const ::google::protobuf::Descriptor *pDescriptor = msg.GetDescriptor();
	::google::protobuf::Message *pMessageToSend = msg.New();

	for( int nField = 0; nField < pDescriptor->field_count(); nField++ )
	{
		const ::google::protobuf::FieldDescriptor *pFieldDescriptor = pDescriptor->field( nField );
		if( !IsKeyField( pFieldDescriptor ) )
			continue;

		CopyProtoBufField( *pMessageToSend, msg, pFieldDescriptor, pFieldDescriptor );
	}

	AddProtoBufMessageToBuffer( bufDestroy, *pMessageToSend );
	delete pMessageToSend;
	return true;
}


//----------------------------------------------------------------------------
// Purpose: Copies a list of fields into another protobuf object of the same
//			type and then packs that object into the buffer.
//----------------------------------------------------------------------------
bool CProtoBufSharedObjectHelper::BAddFieldsToMessage( CUtlBuffer & bufUpdate, const ::google::protobuf::FieldDescriptor **rpFields, uint32 unFieldCount, const ::google::protobuf::Message & msg )
{
	::google::protobuf::Message *pMessageToSend = msg.New();

	for( uint32 nField = 0; nField < unFieldCount; nField++ )
	{
		if ( IsHiddenField( rpFields[nField] ) )
			continue;

		CopyProtoBufField( *pMessageToSend, msg, rpFields[nField], rpFields[nField] );
	}

	AddProtoBufMessageToBuffer( bufUpdate, *pMessageToSend, false );	
	delete pMessageToSend;
	return true;
}


//----------------------------------------------------------------------------
// Purpose: Parses a protobuf message from a utl buffer.
//----------------------------------------------------------------------------
bool CProtoBufSharedObjectHelper::BParseCreateFromMessage( const CUtlBuffer & bufCreate, ::google::protobuf::Message & msg ) 
{
	return msg.ParseFromArray( bufCreate.Base(), bufCreate.TellMaxPut() );
}


//----------------------------------------------------------------------------
// Purpose: Overrides all the fields in msgLocal that are present in the 
//			network message
//----------------------------------------------------------------------------
bool CProtoBufSharedObjectHelper::BUpdateFromNetwork( ::google::protobuf::Message & msgLocal, const ::google::protobuf::Message & msgNetwork )
{
	const ::google::protobuf::Descriptor *pDescriptor = msgNetwork.GetDescriptor();
	const ::google::protobuf::Reflection *pReflection = msgLocal.GetReflection();
	
	// clear all repeated fields that are being updated so the merge won't duplicate data
	// repeated fields are _always_ sent in the update message because we have no way to know if the field
	// is empty or just unchanged
	for( int nField = 0; nField < pDescriptor->field_count(); nField++ )
	{
		const ::google::protobuf::FieldDescriptor *pFieldDescriptor = pDescriptor->field( nField );
		if( pFieldDescriptor->is_repeated() )
		{
			pReflection->ClearField( &msgLocal, pFieldDescriptor );
		}

		// TODO: clear repeated fields on sub-messages :(
	}

	// merge the update onto the local message
	msgLocal.MergeFrom( msgNetwork );
	return true;
}


//----------------------------------------------------------------------------
// Purpose: Returns true if the key fields in LHS are less than the key fields
//			in RHS
//----------------------------------------------------------------------------
bool CProtoBufSharedObjectHelper::BIsKeyLess( const ::google::protobuf::Message & msgLHS, const ::google::protobuf::Message & msgRHS )
{
	const ::google::protobuf::Descriptor *pDescriptor = msgLHS.GetDescriptor();

	for( int nField = 0; nField < pDescriptor->field_count(); nField++ )
	{
		const ::google::protobuf::FieldDescriptor *pFieldDescriptor = pDescriptor->field( nField );
		if( !IsKeyField( pFieldDescriptor ) )
			continue;

		if( IsProtoBufFieldLess( msgLHS, msgRHS, pFieldDescriptor, pFieldDescriptor ) )
			return true;

		// if the fields are less when reversed it means we know the keys aren't equal and don't
		// need to keep looping
		if( IsProtoBufFieldLess( msgRHS, msgLHS, pFieldDescriptor, pFieldDescriptor ) )
			return false;
	}

	return false;
}


void CProtoBufSharedObjectHelper::RecursiveAddProtoBufToKV( KeyValues *pKVDest, const ::google::protobuf::Message & msg )
{
	using ::google::protobuf::FieldDescriptor;
	const ::google::protobuf::Descriptor *pDescriptor = msg.GetDescriptor();
	const ::google::protobuf::Reflection *pReflection = msg.GetReflection();
	
	for ( int iField = 0; iField < pDescriptor->field_count(); iField++ )
	{
		const ::google::protobuf::FieldDescriptor *pField = pDescriptor->field( iField );
		const char *pFieldName = pField->name().c_str();

		if ( pField->is_repeated() )
		{
			KeyValues *pKVContainer = pKVDest->FindKey( pFieldName, true );
			for ( int iRepeated = 0; iRepeated < pReflection->FieldSize( msg, pField ); iRepeated++ )
			{
				KeyValues *pKVNode = pKVContainer->CreateNewKey();
				switch ( pField->cpp_type() )
				{
				case FieldDescriptor::CPPTYPE_INT32:	pKVNode->SetInt(	NULL, pReflection->GetRepeatedInt32( msg, pField, iRepeated ) );			break;
				case FieldDescriptor::CPPTYPE_INT64:	pKVNode->SetUint64( NULL, (uint64)pReflection->GetRepeatedInt64( msg, pField, iRepeated ) );	break;
				case FieldDescriptor::CPPTYPE_UINT32:	pKVNode->SetInt(	NULL, (int32)pReflection->GetRepeatedUInt32( msg, pField, iRepeated ) );	break;
				case FieldDescriptor::CPPTYPE_UINT64:	pKVNode->SetUint64( NULL, pReflection->GetRepeatedUInt64( msg, pField, iRepeated ) );			break;
				case FieldDescriptor::CPPTYPE_DOUBLE:	pKVNode->SetFloat(	NULL, (float)pReflection->GetRepeatedDouble( msg, pField, iRepeated ) );	break;
				case FieldDescriptor::CPPTYPE_FLOAT:	pKVNode->SetFloat(	NULL, pReflection->GetRepeatedFloat( msg, pField, iRepeated ) );			break;
				case FieldDescriptor::CPPTYPE_BOOL:		pKVNode->SetBool(	NULL, pReflection->GetRepeatedBool( msg, pField, iRepeated ) );				break;
				case FieldDescriptor::CPPTYPE_ENUM:		pKVNode->SetInt(	NULL, pReflection->GetRepeatedEnum( msg, pField, iRepeated )->number() );	break;
				case FieldDescriptor::CPPTYPE_STRING:	pKVNode->SetString(	NULL, pReflection->GetRepeatedString( msg, pField, iRepeated ).c_str() );	break;
				case FieldDescriptor::CPPTYPE_MESSAGE:
					{
						const ::google::protobuf::Message &subMsg = pReflection->GetRepeatedMessage( msg, pField, iRepeated );
						RecursiveAddProtoBufToKV( pKVNode, subMsg );
						break;
					}
				default:
					AssertMsg1( false, "Unknown cpp_type %d", pField->cpp_type() );
					break;
				}
			}
		}
		else
		{
			switch ( pField->cpp_type() )
			{
			case FieldDescriptor::CPPTYPE_INT32:	pKVDest->SetInt(	pFieldName, pReflection->GetInt32( msg, pField ) );			break;
			case FieldDescriptor::CPPTYPE_INT64:	pKVDest->SetUint64( pFieldName, (uint64)pReflection->GetInt64( msg, pField ) );	break;
			case FieldDescriptor::CPPTYPE_UINT32:	pKVDest->SetInt(	pFieldName, (int32)pReflection->GetUInt32( msg, pField ) );	break;
			case FieldDescriptor::CPPTYPE_UINT64:	pKVDest->SetUint64( pFieldName, pReflection->GetUInt64( msg, pField ) );		break;
			case FieldDescriptor::CPPTYPE_DOUBLE:	pKVDest->SetFloat(	pFieldName, (float)pReflection->GetDouble( msg, pField ) );	break;
			case FieldDescriptor::CPPTYPE_FLOAT:	pKVDest->SetFloat(	pFieldName, pReflection->GetFloat( msg, pField ) );			break;
			case FieldDescriptor::CPPTYPE_BOOL:		pKVDest->SetBool(	pFieldName, pReflection->GetBool( msg, pField ) );			break;
			case FieldDescriptor::CPPTYPE_ENUM:		pKVDest->SetInt(	pFieldName, pReflection->GetEnum( msg, pField )->number() );break;
			case FieldDescriptor::CPPTYPE_STRING:	pKVDest->SetString(	pFieldName, pReflection->GetString( msg, pField ).c_str() );break;
			case FieldDescriptor::CPPTYPE_MESSAGE:
				{
					KeyValues *pKVSub = pKVDest->FindKey( pFieldName, true );
					const ::google::protobuf::Message &subMsg = pReflection->GetMessage( msg, pField );
					RecursiveAddProtoBufToKV( pKVSub, subMsg );
					break;
				}
			default:
				AssertMsg1( false, "Unknown cpp_type %d", pField->cpp_type() );
				break;
			}
		}
	}
}


KeyValues *CProtoBufSharedObjectHelper::CreateKVFromProtoBuf( const ::google::protobuf::Message & msg )
{
	KeyValues *pKVDest = new KeyValues( msg.GetDescriptor()->name().c_str() );
	RecursiveAddProtoBufToKV( pKVDest, msg );
	return pKVDest;
}


//----------------------------------------------------------------------------
// Purpose: Dumps a debug string for the object
//----------------------------------------------------------------------------
void CProtoBufSharedObjectHelper::Dump( const ::google::protobuf::Message & msg )
{
	// print line by line to get round our limited emitinfo buffer
	CUtlStringList lines;
	V_SplitString( msg.DebugString().c_str(), "\n", lines );
	for ( int i = 0; i < lines.Count(); i++ )
	{
		EmitInfo( SPEW_SHAREDOBJ, SPEW_ALWAYS, LOG_ALWAYS, "%s\n", lines[i] );
	}
}

//=============================================================================


//----------------------------------------------------------------------------
// Purpose: Adds the relevant message bits to create this object to the
//			message. This will be called whenever a subscriber is added.
//----------------------------------------------------------------------------
bool CProtoBufSharedObjectBase::BAddCreateToMessage( CUtlBuffer & bufCreate )  const
{
	return CProtoBufSharedObjectHelper::BAddCreateToMessage( bufCreate, *GetPObject(), false );
}


//----------------------------------------------------------------------------
// Purpose: Adds the relevant message bits to create this object to the
//			message. This will be called whenever a subscriber is added.
//----------------------------------------------------------------------------
bool CProtoBufSharedObjectBase::BAddFullCreateToMessage( CUtlBuffer & bufCreate )  const
{
	return CProtoBufSharedObjectHelper::BAddCreateToMessage( bufCreate, *GetPObject(), true );
}


//----------------------------------------------------------------------------
// Purpose: Parses the message bits for creating this object from the message.
//			This will be called on the client/gameserver when it first learns
//			about the item.
//----------------------------------------------------------------------------
bool CProtoBufSharedObjectBase::BParseCreateFromMessage( const CUtlBuffer & bufCreate ) 
{
	return CProtoBufSharedObjectHelper::BParseCreateFromMessage( bufCreate, *GetPObject() );
}


//----------------------------------------------------------------------------
// Purpose: Adds the relevant bits to update this object to the message. This
//			must include any relevant information about which fields are being
//			updated. This is called once for all subscribers.
//----------------------------------------------------------------------------
bool CProtoBufSharedObjectBase::BAddUpdateToMessage( CUtlBuffer & bufUpdate, const CUtlVector< int > &fields ) const
{
#ifdef GC
	CUtlVector<const ::google::protobuf::FieldDescriptor *> vecFields;
	vecFields.EnsureCapacity( fields.Count() );
	const Descriptor *pDescriptor = GetPObject()->GetDescriptor();

	for( int nField = 0; nField < pDescriptor->field_count(); nField++ )
	{
		const FieldDescriptor *pFieldDescriptor = pDescriptor->field( nField );
		// repeated fields are _always_ sent in the update message because we have no way to know if the field
		// is empty or just unchanged
		if( fields.Find( pFieldDescriptor->number() ) != -1 || IsKeyField( pFieldDescriptor ) || pFieldDescriptor->is_repeated() )
			vecFields.AddToTail( pDescriptor->field( nField ) );
	}

	return CProtoBufSharedObjectHelper::BAddFieldsToMessage( bufUpdate, vecFields.Base(), vecFields.Count(), *GetPObject() );
#else
	return false;
#endif
}


//----------------------------------------------------------------------------
// Purpose: Update the message from a network copy of the same object.
//----------------------------------------------------------------------------
bool CProtoBufSharedObjectBase::BUpdateFromNetwork( const CSharedObject & objUpdate,  const CUtlBuffer & bufUpdate )
{
	const CProtoBufSharedObjectBase & pbobjUpdate = (const CProtoBufSharedObjectBase &)objUpdate;
	return CProtoBufSharedObjectHelper::BUpdateFromNetwork( *GetPObject(), * pbobjUpdate.GetPObject() );
}


//----------------------------------------------------------------------------
// Purpose: Adds just the key fields to the message
//----------------------------------------------------------------------------
bool CProtoBufSharedObjectBase::BAddDestroyToMessage( CUtlBuffer & bufDestroy ) const
{
	return CProtoBufSharedObjectHelper::BAddDestroyToMessage( bufDestroy, *GetPObject() );
}


//----------------------------------------------------------------------------
// Purpose: Returns true if this is less than than the object in soRHS. This
//			comparison is deterministic, but it may not be pleasing to a user
//			since it is just going to compare raw memory. If you need a sort 
//			that is user-visible you will need to do it at a higher level that
//			actually knows what the data in these objects means.
//----------------------------------------------------------------------------
bool CProtoBufSharedObjectBase::BIsKeyLess( const CSharedObject & soRHS ) const
{
	return CProtoBufSharedObjectHelper::BIsKeyLess( *GetPObject(), *((const CProtoBufSharedObjectBase &)soRHS).GetPObject() );
}


//----------------------------------------------------------------------------
// Purpose: Copy the data from the specified schema shared object into this. 
//			Both objects must be of the same type.
//----------------------------------------------------------------------------
void CProtoBufSharedObjectBase::Copy( const CSharedObject & soRHS )
{
	Assert( GetTypeID() == soRHS.GetTypeID() );
	const CProtoBufSharedObjectBase & soRHSBase = (CProtoBufSharedObjectBase &)soRHS;
	GetPObject()->CopyFrom( *soRHSBase.GetPObject() );
}


//----------------------------------------------------------------------------
// Purpose: Dumps diagnostic information about the shared object
//----------------------------------------------------------------------------
void CProtoBufSharedObjectBase::Dump() const
{
	CProtoBufSharedObjectHelper::Dump( *GetPObject() );
}


//----------------------------------------------------------------------------
// Purpose: Claims all memory for the object.
//----------------------------------------------------------------------------
#ifdef DBGFLAG_VALIDATE
void CProtoBufSharedObjectBase::Validate( CValidator &validator, const char *pchName )
{
	CSharedObject::Validate( validator, pchName );

	// these are INSIDE the function instead of outside so the interface 
	// doesn't change
	VALIDATE_SCOPE();
}
#endif


} // namespace GCSDK


