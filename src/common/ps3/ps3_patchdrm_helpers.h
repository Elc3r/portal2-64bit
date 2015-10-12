#ifndef _PS3_PATCHDRM_HELPERS_H_
#define _PS3_PATCHDRM_HELPERS_H_

#ifndef SN_TARGET_PS3
#error
#endif

namespace Ps3PatchDrm
{
	enum DrmAssetFlags_t
	{
		kNoRuntime,
		kDRM
	};

	struct PatchDrmAsset_t
	{
		char const *szFileName;
		unsigned int uiFlags;
	};

	PatchDrmAsset_t const * GetPatchDrmAssets( char const *szAppVer )
	{
#define DRM( szFileName, uiFlags, ... ) { #szFileName, uiFlags },
		if ( !strcmp( szAppVer, "01.01" ) )
		{
			static PatchDrmAsset_t arrDrmAssets[] =
			{
#include "ps3_portal2/upd1_patch/npdrm.lst"
				{ NULL, NULL }
			};
			return arrDrmAssets;
		}
#undef DRM
		return NULL;
	}
};

#endif // _PS3_PATCHDRM_HELPERS_H_
