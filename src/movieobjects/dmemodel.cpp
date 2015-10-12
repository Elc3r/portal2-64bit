//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Dme version of a skeletal model (gets compiled into a MDL)
//
//=============================================================================
#include "movieobjects/dmemodel.h"
#include "movieobjects_interfaces.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "datacache/imdlcache.h"
#include "materialsystem/imaterialsystem.h"
#include "tier2/tier2.h"
#include "studio.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "movieobjects/dmemesh.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------
// Expose this class to the scene database 
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeModel, CDmeModel );


//-----------------------------------------------------------------------------
// Stack of DmeModels currently being rendered. Used to set up render state
//-----------------------------------------------------------------------------
CUtlStack< CDmeModel * > CDmeModel::s_ModelStack;
static CUtlVector< matrix3x4_t > s_PoseToWorld;


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CDmeModel::OnConstruction()
{
	m_JointList.Init( this, "jointList" );
	m_BaseStates.Init( this, "baseStates" );
	m_UpAxis.InitAndSet( this, "upAxis", "Y" );
}

void CDmeModel::OnDestruction()
{
}


//-----------------------------------------------------------------------------
// Add joint
//-----------------------------------------------------------------------------
int CDmeModel::AddJoint( CDmeDag *pJoint )
{
	const int nIndex = GetJointIndex( pJoint );
	if ( nIndex >= 0 )
		return nIndex;

	return m_JointList.AddToTail( pJoint );
}


//-----------------------------------------------------------------------------
// Add joint
//-----------------------------------------------------------------------------
CDmeJoint *CDmeModel::AddJoint( const char *pJointName, CDmeDag *pParent )
{
	CDmeJoint *pJoint = CreateElement< CDmeJoint >( pJointName, GetFileId() );
	CDmeTransform *pTransform = pJoint->GetTransform();
	pTransform->SetName( pJointName );

	if ( !pParent )
	{
		pParent = this;
	}
	pParent->AddChild( pJoint );
	m_JointList.AddToTail( pJoint );

	return pJoint;
}


//-----------------------------------------------------------------------------
// Returns the number of joint transforms we know about
//-----------------------------------------------------------------------------
int CDmeModel::GetJointCount() const
{
	return m_JointList.Count();
}


//-----------------------------------------------------------------------------
// Determines joint transform index	given a joint transform
//-----------------------------------------------------------------------------
int CDmeModel::GetJointIndex( CDmeDag *pJoint ) const
{
	const int nJointCount = m_JointList.Count();
	for ( int i = 0; i < nJointCount; ++i )
	{
		if ( pJoint == m_JointList[ i ] )
			return i;
	}

	return -1;
}


//-----------------------------------------------------------------------------
// Determines joint transform index	given a joint name
//-----------------------------------------------------------------------------
int CDmeModel::GetJointIndex( const char *pJointName ) const
{
	const int nJointCount = m_JointList.Count();
	for ( int i = 0; i < nJointCount; ++i )
	{
		if ( !Q_strcmp( pJointName, m_JointList[ i ]->GetName() ) )
			return i;
	}

	return -1;
}


//-----------------------------------------------------------------------------
// Returns the DmeDag for the specified joint index
//-----------------------------------------------------------------------------
CDmeDag *CDmeModel::GetJoint( int nIndex )
{
	return m_JointList[ nIndex ];
}


const CDmeDag *CDmeModel::GetJoint( int nIndex ) const
{
	return m_JointList[ nIndex ];
}


//-----------------------------------------------------------------------------
// Determines joint transform index	given a joint name
//-----------------------------------------------------------------------------
CDmeTransform *CDmeModel::GetJointTransform( int nIndex )
{
	return m_JointList[ nIndex ]->GetTransform();
}


const CDmeTransform *CDmeModel::GetJointTransform( int nIndex ) const
{
	return m_JointList[ nIndex ]->GetTransform();
}


//-----------------------------------------------------------------------------
// Finds a base state by name, returns NULL if not found
//-----------------------------------------------------------------------------
CDmeTransformList *CDmeModel::FindBaseState( const char *pBaseStateName )
{
	int nCount = m_BaseStates.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		if ( !Q_stricmp( m_BaseStates[i]->GetName(), pBaseStateName ) )
			return m_BaseStates[i];
	}
	return NULL;
}


//-----------------------------------------------------------------------------
// Captures the current joint transforms into a base state
//-----------------------------------------------------------------------------
void CDmeModel::CaptureJointsToBaseState( const char *pBaseStateName )
{
	CDmeTransformList *pTransformList = FindBaseState( pBaseStateName );
	if ( !pTransformList )
	{
		pTransformList = CreateElement<CDmeTransformList>( pBaseStateName, GetFileId() );
		m_BaseStates.AddToTail( pTransformList );
	}

	// Make the transform list have the correct number of elements
	const int nJointCount = m_JointList.Count();
	const int nCurrentCount = pTransformList->GetTransformCount();
	if ( nJointCount > nCurrentCount )
	{
		for ( int i = nCurrentCount; i < nJointCount; ++i )
		{
			CDmeTransform *pTransform = CreateElement<CDmeTransform>( m_JointList[i]->GetName(), pTransformList->GetFileId() );
			pTransformList->m_Transforms.AddToTail( pTransform );
		}
	}
	else if ( nJointCount < nCurrentCount )
	{
		pTransformList->m_Transforms.RemoveMultiple( nJointCount, nCurrentCount - nJointCount );
	}

	// Copy the state over
	for ( int i = 0; i < nJointCount; ++i )
	{
		matrix3x4_t mat;

		CDmeDag *pDmeDag = m_JointList[i];
		if ( !pDmeDag )
		{
			char szTmpBuf0[ 38 ];
			UniqueIdToString( GetId(), szTmpBuf0, ARRAYSIZE( szTmpBuf0 ) );
			Warning( "DmeModel::CaptureJointsToBaseState( %s ): DmeModel %s[%s].jointList[ %d ] is NULL\n", pBaseStateName, GetName(), szTmpBuf0, i );
			continue;
		}

		CDmeTransform *pDmeTransform = pDmeDag->GetTransform();
		if ( !pDmeTransform )
		{
			char szTmpBuf0[ 38 ];
			UniqueIdToString( GetId(), szTmpBuf0, ARRAYSIZE( szTmpBuf0 ) );
			char szTmpBuf1[ 38 ];
			UniqueIdToString( pDmeDag->GetId(), szTmpBuf1, ARRAYSIZE( szTmpBuf1 ) );
			Warning( "DmeModel::CaptureJointsToBaseState( %s ) - DmeModel %s[%s].jointList[ %d ].transform ( %s[%s].transform ) is NULL\n", pBaseStateName, GetName(), szTmpBuf0, i, pDmeDag->GetName(), szTmpBuf1 );
			continue;
		}

		pDmeTransform->GetTransform( mat );
		pTransformList->SetTransform( i, mat );
	}
}


//-----------------------------------------------------------------------------
// Loads up joint transforms for this model
//-----------------------------------------------------------------------------
void CDmeModel::LoadJointTransform( CDmeDag *pJoint, CDmeTransformList *pBindPose, const matrix3x4_t &parentToWorld, const matrix3x4_t &parentToBindPose, bool bSetHardwareState )
{
	// Determines joint transform index; no index, no traversing lower in the hierarchy
	const int nJointIndex = GetJointIndex( pJoint );
	if ( nJointIndex < 0 )
		return;

	// FIXME: Sucky search here necessary to find bone matrix index
	matrix3x4_t	jointToWorld, jointToParent;
	pJoint->GetTransform()->GetTransform( jointToParent );
	ConcatTransforms( parentToWorld, jointToParent, jointToWorld );

	matrix3x4_t bindJointToParent, bindPoseToJoint, bindPoseToWorld, jointToBindPose;
	if ( pBindPose )
	{
		if ( nJointIndex >= pBindPose->GetTransformCount() )
		{
			Warning( "Model is in an invalid state! There are different numbers of bones in the bind pose and joint transform list!\n" );
			return;
		}
		pBindPose->GetTransform( nJointIndex )->GetTransform( bindJointToParent );
	}
	else
	{
		MatrixCopy( jointToParent, bindJointToParent );
	}
	ConcatTransforms( parentToBindPose, bindJointToParent, jointToBindPose );

	MatrixInvert( jointToBindPose, bindPoseToJoint );
	ConcatTransforms( jointToWorld, bindPoseToJoint, bindPoseToWorld );

	if ( bSetHardwareState )
	{
		CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
		pRenderContext->LoadBoneMatrix( nJointIndex, bindPoseToWorld );
	}
	MatrixCopy( bindPoseToWorld, s_PoseToWorld[ nJointIndex ] );

	int nChildCount = pJoint->GetChildCount();
	for ( int i = 0; i < nChildCount; ++i )
	{
		CDmeDag *pChildJoint = pJoint->GetChild(i);
		if ( !pChildJoint )
			continue;

		LoadJointTransform( pChildJoint, pBindPose, jointToWorld, jointToBindPose, bSetHardwareState );
	}
}


//-----------------------------------------------------------------------------
// Sets up the render state for the model
//-----------------------------------------------------------------------------
CDmeModel::SetupBoneRetval_t CDmeModel::SetupBoneMatrixState( const matrix3x4_t& shapeToWorld, bool bForceSoftwareSkin )
{
	const int nJointCount = m_JointList.Count();
	if ( nJointCount <= 0 )
		return NO_SKIN_DATA;

	int nBoneBatchCount = g_pMaterialSystemHardwareConfig->MaxVertexShaderBlendMatrices();
	bool bSetHardwareState = ( nJointCount <= nBoneBatchCount ) && !bForceSoftwareSkin;

	s_PoseToWorld.EnsureCount( nJointCount );

	// Finds a base state by name, returns NULL if not found
	CDmeTransformList *pBindPose = FindBaseState( "bind" );

	matrix3x4_t parentToBindPose;
	SetIdentityMatrix( parentToBindPose );

	int nChildCount = GetChildCount();
	for ( int i = 0; i < nChildCount; ++i )
	{
		CDmeDag *pChildJoint = GetChild(i);
		if ( !pChildJoint )
			continue;


		LoadJointTransform( pChildJoint, pBindPose, shapeToWorld, parentToBindPose, bSetHardwareState );
	}

	return bSetHardwareState ? BONES_SET_UP : TOO_MANY_BONES;
}

matrix3x4_t *CDmeModel::SetupModelRenderState( const matrix3x4_t& shapeToWorld, bool bHasSkinningData, bool bForceSoftwareSkin )
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	if ( bHasSkinningData && ( s_ModelStack.Count() > 0 ) )
	{
		SetupBoneRetval_t retVal = s_ModelStack.Top()->SetupBoneMatrixState( shapeToWorld, bForceSoftwareSkin );
 		if ( retVal == TOO_MANY_BONES )
		{
			pRenderContext->MatrixMode( MATERIAL_MODEL );
			pRenderContext->LoadIdentity( );
			return s_PoseToWorld.Base();
		}
		if ( retVal != NO_SKIN_DATA )
			return NULL;
	}

	if ( bForceSoftwareSkin )
	{
		pRenderContext->MatrixMode( MATERIAL_MODEL );
		pRenderContext->LoadIdentity( );
		s_PoseToWorld.EnsureCount( 1 );
		MatrixCopy( shapeToWorld, s_PoseToWorld[0] );
		return s_PoseToWorld.Base();
	}

	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->LoadMatrix( shapeToWorld );
	return NULL;
}

void CDmeModel::CleanupModelRenderState()
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->LoadIdentity();
}


//-----------------------------------------------------------------------------
// Recursively render the Dag hierarchy
//-----------------------------------------------------------------------------
void CDmeModel::Draw( CDmeDrawSettings *pDrawSettings /* = NULL */ )
{
	s_ModelStack.Push( this );
	BaseClass::Draw( pDrawSettings );
	s_ModelStack.Pop( );
}


//-----------------------------------------------------------------------------
// Set if Z is the up axis of the model
//-----------------------------------------------------------------------------
void CDmeModel::ZUp( bool bZUp )
{
	m_UpAxis.Set( bZUp ? "Z" : "Y" );
}


//-----------------------------------------------------------------------------
// Returns true if the DmeModel is Z Up.
// NOTE: Since Y & Z are the only supported modes and Y is the default
//       because that's how DmeModel data was originally defined,
//       assume Y is up if the m_UpAxis attribute is not "Z"
//-----------------------------------------------------------------------------
bool CDmeModel::IsZUp() const
{
	return StringHasPrefix( m_UpAxis.Get(), "Z" );
}


//-----------------------------------------------------------------------------
// Returns the matrix that moves DmeModel data to engine space
//-----------------------------------------------------------------------------
void CDmeModel::GetModelToEngineMat( matrix3x4_t &modelToEngineMat )
{
	CDmeDag::DmeToEngineMatrix( modelToEngineMat, IsZUp() );
}


//-----------------------------------------------------------------------------
// Returns the matrix that moves engine data to DmeModel space
//-----------------------------------------------------------------------------
void CDmeModel::GetEngineToModelMat( matrix3x4_t &engineToModelMat )
{
	CDmeDag::EngineToDmeMatrix( engineToModelMat, IsZUp() );
}


//-----------------------------------------------------------------------------
// Replace all instances of a material with a different material
//-----------------------------------------------------------------------------
void CDmeModel::ReplaceMaterial( CDmeDag *pDag, const char *pOldMaterialName, const char *pNewMaterialName )
{
	if ( !pDag )
		return;

	CDmeMesh *pMesh = CastElement< CDmeMesh >( pDag->GetShape() );
	if ( pMesh )
	{
		pMesh->ReplaceMaterial( pOldMaterialName, pNewMaterialName );
	}

	int nCount = pDag->GetChildCount();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeDag	*pChild = pDag->GetChild( i );
		ReplaceMaterial( pChild, pOldMaterialName, pNewMaterialName );
	}
}

void CDmeModel::ReplaceMaterial( const char *pOldMaterialName, const char *pNewMaterialName )
{
	ReplaceMaterial( this, pOldMaterialName, pNewMaterialName );
}


//-----------------------------------------------------------------------------
// Gets the joint with the specified name
//-----------------------------------------------------------------------------
CDmeDag *CDmeModel::GetJoint( const char *pJointName )
{
	CDmeDag *pJoint = NULL;

	const int nJointCount = m_JointList.Count();
	for ( int i = 0; i < nJointCount; ++i )
	{
		pJoint = m_JointList[ i ];
		if ( !pJoint )
			continue;

		if ( !Q_stricmp( pJointName, pJoint->GetName() ) )
			return pJoint;
	}

	return NULL;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CDmeModel::ReskinMeshes( const int *pJointTransformIndexRemap )
{
	ReskinMeshes( this, pJointTransformIndexRemap );
}


//-----------------------------------------------------------------------------
// Reskin meshes based on bone collapse
//-----------------------------------------------------------------------------
void CDmeModel::ReskinMeshes( CDmeDag *pDag, const int *pJointTransformIndexRemap )
{
	if ( !pDag )
		return;

	CDmeMesh *pMesh = CastElement< CDmeMesh >( pDag->GetShape() );
	if ( pMesh )
	{
		pMesh->Reskin( pJointTransformIndexRemap );
	}

	int nCount = pDag->GetChildCount();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeDag	*pChild = pDag->GetChild( i );
		ReskinMeshes( pChild, pJointTransformIndexRemap );
	}
}


//-----------------------------------------------------------------------------
// Remove joints
//-----------------------------------------------------------------------------
void CDmeModel::RemoveJoints( int nNewJointCount, const int *pInvJointRemap )
{
	const int nOldJointTransformCount = m_JointList.Count();

	const int nSizeInBytes = nNewJointCount * sizeof(CDmeTransform*);
	CDmeDag **ppJoints = (CDmeDag**)stackalloc( nSizeInBytes );
	for ( int i = 0; i < nNewJointCount; ++i )
	{
		ppJoints[i] = m_JointList[ pInvJointRemap[i] ];
	}

	m_JointList.RemoveAll();
	for ( int i = 0; i < nNewJointCount; ++i )
	{
		m_JointList.AddToTail( ppJoints[i] );
	}

	CUtlVectorFixedGrowable< CDmeTransform*, 256 > transforms;

	const int nCount = m_BaseStates.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeTransformList *pList = m_BaseStates[i];
		int nTransformCount = pList->GetTransformCount();
		transforms.SetSize( nTransformCount );
		int nStateJointCount = nNewJointCount;
		for ( int j = 0; j < nNewJointCount; ++j )
		{
			transforms[j] = pList->GetTransform( pInvJointRemap[j] );
		}
		for ( int j = nOldJointTransformCount; j < nTransformCount; ++j )
		{
			transforms[ nStateJointCount++ ] = pList->GetTransform( j );
		}

		pList->m_Transforms.RemoveAll();
		for ( int i = 0; i < nStateJointCount; ++i )
		{
			pList->m_Transforms.AddToTail( transforms[i] );
		}
	}
}

//-----------------------------------------------------------------------------
// Removes all children from this joint, moving shapes to be 
//-----------------------------------------------------------------------------
void CDmeModel::RemoveAllChildren( CDmeDag *pDag, CDmeDag *pSubtreeRoot, const matrix3x4_t &jointToSubtreeRoot )
{
	if ( !pDag )
		return;

	CDmeTransform *pDagTransform = pDag->GetTransform();
	matrix3x4_t curToSubtreeRoot, dagToParent;
	pDagTransform->GetTransform( dagToParent );
	ConcatTransforms( jointToSubtreeRoot, dagToParent, curToSubtreeRoot );

	if ( !CastElement< CDmeJoint >( pDag ) )
	{
		pSubtreeRoot->AddChild( pDag );
		pDagTransform->SetTransform( curToSubtreeRoot );
	}

	int nCount = pDag->GetChildCount();
	for ( int i = 0; i < nCount; ++i )
	{
		RemoveAllChildren( pDag->GetChild(i), pSubtreeRoot, curToSubtreeRoot );
	}

	pDag->RemoveAllChildren();
}

void CDmeModel::RemoveAllChildren( CDmeDag *pSubtreeRoot )
{
	matrix3x4_t root;
	SetIdentityMatrix( root );

	int nCount = pSubtreeRoot->GetChildCount();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeDag *pChild = pSubtreeRoot->GetChild(i);
		if ( !CastElement< CDmeJoint >( pChild ) )
			continue;
		RemoveAllChildren( pChild, pSubtreeRoot, root );
	}

	// Regetting the child count, as it has changed from the RemoveAllChildren calls
	nCount = pSubtreeRoot->GetChildCount();
	for ( int i = nCount; --i >= 0; )
	{
		if ( !CastElement< CDmeJoint >( pSubtreeRoot->GetChild(i) ) )
			continue;

		pSubtreeRoot->RemoveChild( i );
	}
}


//-----------------------------------------------------------------------------
// Collapses all joints below the specified joint name, reskinning any meshes
// referring to collapsed joints to use the specified joint instead
//-----------------------------------------------------------------------------
void CDmeModel::CollapseJoints( const char *pJointName )
{
	CDmeDag *pJoint = GetJoint( pJointName );
	if ( !pJoint )
		return;

	// Determine which joints must be collapsed
	CDmeDag *pParent;
	const int nCount = m_JointList.Count();
	bool *pIsCollapsed = (bool*)stackalloc( nCount * sizeof(bool) );
	for ( int i = 0; i < nCount; ++i ) 
	{
		CDmeDag *pTestJoint = m_JointList[ i ];
		if ( !pTestJoint )
			continue;

		pIsCollapsed[i] = ( pJoint->FindChild( pParent, pTestJoint ) >= 0 ); 
	}

	// Build remap indices
	int nNewJointCount = 0;
	int nCollapseJointIndex = 0;
	int* pJointRemap = (int*)stackalloc( nCount * sizeof(int) );
	int* pInvJointRemap = (int*)stackalloc( nCount * sizeof(int) );
	for ( int i = 0; i < nCount; ++i ) 
	{
		if ( pIsCollapsed[i] )
		{
			pJointRemap[i] = -1;
			continue;
		}

		if ( pJoint == m_JointList[i] )
		{
			nCollapseJointIndex = nNewJointCount;
		}
		pInvJointRemap[nNewJointCount] = i;
		pJointRemap[i] = nNewJointCount++;
	}

	for ( int i = 0; i < nCount; ++i ) 
	{
		if ( pJointRemap[i] < 0 )
		{
			pJointRemap[i] = nCollapseJointIndex;
		}
	}

	// Reskin meshes
	ReskinMeshes( this, pJointRemap );

	// Fixup joint transform + base state lists
	RemoveJoints( nNewJointCount, pInvJointRemap );

	// Remove all children from this node
	RemoveAllChildren( pJoint );

	stackfree( pIsCollapsed );
	stackfree( pJointRemap );
	stackfree( pInvJointRemap );
}
