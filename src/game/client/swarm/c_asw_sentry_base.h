#ifndef C_ASW_SENTRY_BASE_H
#define C_ASW_SENTRY_BASE_H

#include "iasw_client_usable_entity.h"

#include <vgui/vgui.h>

class C_ASW_Sentry_Base : public C_BaseAnimating, public IASW_Client_Usable_Entity
{
public:
	DECLARE_CLASS( C_ASW_Sentry_Base, C_BaseAnimating );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

					C_ASW_Sentry_Base();
	virtual			~C_ASW_Sentry_Base();

	bool ShouldDraw();

	virtual int DrawModel( int flags, const RenderableInstance_t &instance );

	bool IsAssembled() { return m_bAssembled; }
	bool IsInUse() { return m_bIsInUse; }

	int GetSentryIconTextureID();	
	static bool s_bLoadedAssemblingIcons;
	static int s_nAssemblingIconTextureID;		

	float GetAssembleProgress() { return m_fAssembleProgress; }


	CNetworkVar(bool, m_bAssembled);
	CNetworkVar(bool, m_bIsInUse);
	CNetworkVar(float, m_fAssembleProgress);
	CNetworkVar(int, m_iAmmo);
	CNetworkVar(bool, m_bSkillMarineHelping);

	int GetAmmo() { return m_iAmmo; }

	// IASW_Client_Usable_Entity
	virtual C_BaseEntity* GetEntity() { return this; }
	virtual bool IsUsable(C_BaseEntity *pUser);
	virtual bool GetUseAction(ASWUseAction &action, C_ASW_Marine *pUser);
	virtual void CustomPaint(int ix, int iy, int alpha);
	virtual bool ShouldPaintBoxAround() { return true; }
	virtual bool NeedsLOSCheck() { return true; }

	static vgui::HFont s_hAmmoFont;
	
private:
	C_ASW_Sentry_Base( const C_ASW_Sentry_Base & ); // not defined, not accessible
};

extern CUtlVector<C_ASW_Sentry_Base*>	g_SentryGuns;

#endif /* C_ASW_SENTRY_BASE_H */