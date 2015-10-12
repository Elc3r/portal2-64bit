#include "cbase.h"
#include "dota_render_targets.h"
#include "materialsystem\imaterialsystem.h"
#include "materialsystem/ITexture.h"
#include "materialsystem/IMaterialProxy.h"
#include "materialsystem/IMaterial.h"
#include "materialsystem/IMaterialVar.h"

ITexture* CDOTARenderTargets::InitDOTAFogOfWarBuffer( IMaterialSystem* pMaterialSystem )
{
	return pMaterialSystem->CreateNamedRenderTargetTextureEx(
		"_rt_fog_of_war",
		1024, 1024, RT_SIZE_NO_CHANGE,
		IMAGE_FORMAT_I8,
//		IMAGE_FORMAT_RGBA8888,		// use this if you want to write out this texture
		MATERIAL_RT_DEPTH_NONE, 
		TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT, //  | TEXTUREFLAGS_TRILINEAR, // TEXTUREFLAGS_POINTSAMPLE,
		0 );
}

ITexture* CDOTARenderTargets::GetDOTAFogOfWarBuffer()
{
	if(!m_DOTAFogOfWarBuffer)
	{
		m_DOTAFogOfWarBuffer.InitRenderTarget(128, 128, RT_SIZE_NO_CHANGE, IMAGE_FORMAT_ARGB8888, MATERIAL_RT_DEPTH_NONE, false);
		Assert(!IsErrorTexture(m_DOTAFogOfWarBuffer));
	}

	return m_DOTAFogOfWarBuffer;
} 

//-----------------------------------------------------------------------------
// Purpose: InitClientRenderTargets, interface called by the engine at material system init in the engine
// Input  : pMaterialSystem - the interface to the material system from the engine (our singleton hasn't been set up yet)
//			pHardwareConfig - the user's hardware config, useful for conditional render targets setup
//-----------------------------------------------------------------------------
void CDOTARenderTargets::InitClientRenderTargets( IMaterialSystem* pMaterialSystem, IMaterialSystemHardwareConfig* pHardwareConfig )
{	
	m_DOTAFogOfWarBuffer.Init( InitDOTAFogOfWarBuffer( pMaterialSystem ) );
	
	// Water effects & camera from the base class (standard HL2 targets)
	BaseClass::InitClientRenderTargets( pMaterialSystem, pHardwareConfig );
}

//-----------------------------------------------------------------------------
// Purpose: Shutdown client render targets. This gets called during shutdown in the engine
// Input  :  - 
//-----------------------------------------------------------------------------
void CDOTARenderTargets::ShutdownClientRenderTargets()
{
	m_DOTAFogOfWarBuffer.Shutdown();

	// Clean up standard HL2 RTs (camera and water)
	BaseClass::ShutdownClientRenderTargets();
}


static CDOTARenderTargets g_DOTARenderTargets;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CDOTARenderTargets, IClientRenderTargets, CLIENTRENDERTARGETS_INTERFACE_VERSION, g_DOTARenderTargets );
CDOTARenderTargets* g_pDOTARenderTargets = &g_DOTARenderTargets;