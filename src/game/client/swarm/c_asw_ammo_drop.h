#ifndef C_ASW_AMMO_DROP_H
#define C_ASW_AMMO_DROP_H

#include "iasw_client_usable_entity.h"

#include <vgui/vgui.h>

class C_ASW_Marine;

class C_ASW_Ammo_Drop : public C_BaseAnimating, public IASW_Client_Usable_Entity
{
public:
	DECLARE_CLASS( C_ASW_Ammo_Drop, C_BaseAnimating );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

					C_ASW_Ammo_Drop();
	virtual			~C_ASW_Ammo_Drop();

	bool ShouldDraw();

	virtual int DrawModel( int flags, const RenderableInstance_t &instance );

	int GetAmmoDropIconTextureID();	
 	static bool s_bLoadedUseActionIcons;
 	static int s_nUseActionIconTextureID;		

	CNetworkVar(int, m_iAmmoUnitsRemaining);

	int GetAmmoUnitCost( int iAmmoType );
	int GetAmmoUnitsRemaining() { return m_iAmmoUnitsRemaining; }
	int GetAmmoUseUnits( C_ASW_Marine *pMarine );
	bool AllowedToPickup( C_ASW_Marine *pMarine );

	// IASW_Client_Usable_Entity
	virtual C_BaseEntity* GetEntity() { return this; }
	virtual bool IsUsable( C_BaseEntity *pUser );
	virtual bool GetUseAction( ASWUseAction &action, C_ASW_Marine *pUser );
	virtual void CustomPaint( int ix, int iy, int alpha );
	virtual bool ShouldPaintBoxAround() { return true; }
	virtual bool NeedsLOSCheck() { return true; }

	static vgui::HFont s_hAmmoFont;
	
private:
	C_ASW_Ammo_Drop( const C_ASW_Ammo_Drop & ); // not defined, not accessible
};

extern CUtlVector<C_ASW_Ammo_Drop*>	g_AmmoDrops;

#endif /* C_ASW_AMMO_DROP_H */