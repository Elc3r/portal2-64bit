#ifndef DOTA_RENDER_TARGETS_H
#define DOTA_RENDER_TARGETS_H
#ifdef _WIN32
#pragma once
#endif

#include "baseclientrendertargets.h" // Base class, with interfaces called by engine and inherited members to init common render targets


// externs
class IMaterialSystem;
class IMaterialSystemHardwareConfig;

class CDOTARenderTargets : public CBaseClientRenderTargets
{
	// no networked vars
	DECLARE_CLASS_GAMEROOT( CDOTARenderTargets, CBaseClientRenderTargets );
public:
	virtual void InitClientRenderTargets( IMaterialSystem* pMaterialSystem, IMaterialSystemHardwareConfig* pHardwareConfig );
	virtual void ShutdownClientRenderTargets();

	ITexture* InitDOTAFogOfWarBuffer( IMaterialSystem* pMaterialSystem );
	ITexture* GetDOTAFogOfWarBuffer( void );

private:
	CTextureReference m_DOTAFogOfWarBuffer;
};

extern CDOTARenderTargets* g_pDOTARenderTargets;


#endif //DOTA_RENDER_TARGETS_H