#include "cbase.h"
#include "c_asw_render_targets.h"
#include "materialsystem\imaterialsystem.h"
#include "materialsystem/ITexture.h"
#include "materialsystem/IMaterialProxy.h"
#include "materialsystem/IMaterial.h"
#include "materialsystem/IMaterialVar.h"

ITexture* CASWRenderTargets::InitASWMotionBlurTexture( IMaterialSystem* pMaterialSystem )
{
	return pMaterialSystem->CreateNamedRenderTargetTextureEx(
		"_rt_motion_blur",
		256, 256, RT_SIZE_FULL_FRAME_BUFFER,
		pMaterialSystem->GetBackBufferFormat(),
		MATERIAL_RT_DEPTH_NONE, 
		TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT,
		0 );
}

ITexture* CASWRenderTargets::GetASWMotionBlurTexture()
{
	if(!m_ASWMotionBlurTexture)
	{
		m_ASWMotionBlurTexture.InitRenderTarget(256, 256, RT_SIZE_FULL_FRAME_BUFFER, IMAGE_FORMAT_ARGB8888, MATERIAL_RT_DEPTH_NONE, false);
		Assert(!IsErrorTexture(m_ASWMotionBlurTexture));
	}
 
	return m_ASWMotionBlurTexture;
} 

ITexture* CASWRenderTargets::InitASWFogOfWarBuffer( IMaterialSystem* pMaterialSystem )
{
	return pMaterialSystem->CreateNamedRenderTargetTextureEx(
		"_rt_fog_of_war",
		1024, 1024, RT_SIZE_OFFSCREEN,
		IMAGE_FORMAT_ARGB8888,	// pMaterialSystem->GetBackBufferFormat(),
		MATERIAL_RT_DEPTH_NONE, 
		TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT,
		0 );
}

ITexture* CASWRenderTargets::GetASWFogOfWarBuffer()
{
	if(!m_ASWFogOfWarBuffer)
	{
		m_ASWFogOfWarBuffer.InitRenderTarget(1024, 1024, RT_SIZE_OFFSCREEN, IMAGE_FORMAT_ARGB8888, MATERIAL_RT_DEPTH_NONE, false);
		Assert(!IsErrorTexture(m_ASWFogOfWarBuffer));
	}

	return m_ASWFogOfWarBuffer;
} 

ITexture* CASWRenderTargets::InitASWOverviewTexture( IMaterialSystem* pMaterialSystem )
{
	return pMaterialSystem->CreateNamedRenderTargetTextureEx(
		"_rt_overview",
		1024, 1024, RT_SIZE_OFFSCREEN,
		IMAGE_FORMAT_ARGB8888,
		MATERIAL_RT_DEPTH_NONE, 
		TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT,
		0 );
}

ITexture* CASWRenderTargets::GetASWOverviewTexture()
{
	if(!m_ASWOverviewTexture)
	{
		m_ASWOverviewTexture.InitRenderTarget(1024, 1024, RT_SIZE_OFFSCREEN, IMAGE_FORMAT_ARGB8888, MATERIAL_RT_DEPTH_NONE, false);
		Assert(!IsErrorTexture(m_ASWOverviewTexture));
	}

	return m_ASWOverviewTexture;
} 

ITexture* CASWRenderTargets::InitASWFrontNDBuffer( IMaterialSystem* pMaterialSystem )
{
	return pMaterialSystem->CreateNamedRenderTargetTextureEx2(
		"_rt_IFM_Front_ND_Buffer",
		1280, 768, RT_SIZE_OFFSCREEN,
		IMAGE_FORMAT_RGBA32323232F,
		MATERIAL_RT_DEPTH_SHARED, 
		TEXTUREFLAGS_POINTSAMPLE | TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT );
}

ITexture* CASWRenderTargets::GetASWFrontNDBuffer()
{
	if ( !m_ASWFrontNDBuffer )
	{
		m_ASWFrontNDBuffer.InitRenderTarget( 1280, 768, RT_SIZE_OFFSCREEN, IMAGE_FORMAT_RGBA32323232F, MATERIAL_RT_DEPTH_SHARED, false );
		Assert( !IsErrorTexture( m_ASWFrontNDBuffer ) );
	}

	return m_ASWFrontNDBuffer;
} 

//-----------------------------------------------------------------------------
// Purpose: InitClientRenderTargets, interface called by the engine at material system init in the engine
// Input  : pMaterialSystem - the interface to the material system from the engine (our singleton hasn't been set up yet)
//			pHardwareConfig - the user's hardware config, useful for conditional render targets setup
//-----------------------------------------------------------------------------
void CASWRenderTargets::InitClientRenderTargets( IMaterialSystem* pMaterialSystem, IMaterialSystemHardwareConfig* pHardwareConfig )
{	
	m_ASWMotionBlurTexture.Init( InitASWMotionBlurTexture( pMaterialSystem ) );
	m_ASWFrontNDBuffer.Init( InitASWFrontNDBuffer( pMaterialSystem ) );
	m_ASWFogOfWarBuffer.Init( InitASWFogOfWarBuffer( pMaterialSystem ) );
	m_ASWOverviewTexture.Init( InitASWOverviewTexture( pMaterialSystem ) );

	// Water effects & camera from the base class (standard HL2 targets)
	BaseClass::InitClientRenderTargets( pMaterialSystem, pHardwareConfig );
}

//-----------------------------------------------------------------------------
// Purpose: Shutdown client render targets. This gets called during shutdown in the engine
// Input  :  - 
//-----------------------------------------------------------------------------
void CASWRenderTargets::ShutdownClientRenderTargets()
{
	m_ASWMotionBlurTexture.Shutdown();	
	m_ASWFrontNDBuffer.Shutdown();
	m_ASWFogOfWarBuffer.Shutdown();

	// Clean up standard HL2 RTs (camera and water)
	BaseClass::ShutdownClientRenderTargets();
}


static CASWRenderTargets g_ASWRenderTargets;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CASWRenderTargets, IClientRenderTargets, CLIENTRENDERTARGETS_INTERFACE_VERSION, g_ASWRenderTargets );
CASWRenderTargets* g_pASWRenderTargets = &g_ASWRenderTargets;