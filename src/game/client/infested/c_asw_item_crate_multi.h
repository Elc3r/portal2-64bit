#ifndef _INCLUDED_ASW_CLIENT_ITEM_CRATE_MULTI_H
#define _INCLUDED_ASW_CLIENT_ITEM_CRATE_MULTI_H

#include "asw_shareddefs.h"
#include "iasw_client_usable_entity.h"
#include "c_asw_prop_physics.h"

class C_ASW_Item_Crate_TwoMan_Model : public C_ASW_Prop_Physics, public IASW_Client_Usable_Entity
{
	DECLARE_CLASS( C_ASW_Item_Crate_TwoMan_Model, C_ASW_Prop_Physics );
	DECLARE_CLIENTCLASS();

public:
#pragma region IASW_Client_Usable_Entity
	virtual C_BaseEntity* GetEntity() { return this ; }
	virtual bool IsUsable(C_BaseEntity *pUser);
	virtual bool GetUseAction(ASWUseAction &action, C_ASW_Marine *pUser);
	virtual void CustomPaint(int ix, int iy, int alpha) {}
	virtual bool ShouldPaintBoxAround() { return true; }
	virtual bool NeedsLOSCheck() { return false; }
#pragma endregion

	virtual void OnDataChanged( DataUpdateType_t updateType );
protected:

	CNetworkVar(bool, m_bUsable);

	// clumsy but q&d approach to tracking which spots have someone attached to them
	// an array is better but networked arrays always blow up in my face.
	CNetworkVar(EHANDLE, m_hSlot0User);
	CNetworkVar(EHANDLE, m_hSlot1User);

	// ick. there's got to be a better way.
	bool m_bShadowLightStatus[2]; // true for "on" light false for "off" light. there is always a light.

	virtual void			InitializeEffects();
	virtual void			UpdateEffects();
	virtual void			RemoveEffects();

	CUtlReference<CNewParticleEffect> m_pParticleEffects[2];
};

class C_ASW_Item_Crate_Team_Model : public C_ASW_Prop_Physics, public IASW_Client_Usable_Entity
{
	DECLARE_CLASS( C_ASW_Item_Crate_Team_Model, C_ASW_Prop_Physics );
	DECLARE_CLIENTCLASS();

public:
	enum { kNumExpectedMaxPlayers = 4 };

#pragma region IASW_Client_Usable_Entity
	virtual C_BaseEntity* GetEntity() { return this ; }
	virtual bool IsUsable(C_BaseEntity *pUser);
	virtual bool GetUseAction(ASWUseAction &action, C_ASW_Marine *pUser);
	virtual void CustomPaint(int ix, int iy, int alpha) {}
	virtual bool ShouldPaintBoxAround() { return true; }
	virtual bool NeedsLOSCheck() { return false; }
#pragma endregion

	virtual void OnDataChanged( DataUpdateType_t updateType );
protected:

	void InitializeStatics();
	virtual void			InitializeEffects();
	virtual void			UpdateEffects();
	virtual void			RemoveEffects();

	CNetworkVar(bool, m_bUsable);
	EHANDLE		m_hSlotUsers[kNumExpectedMaxPlayers];
	bool		m_bEnabledSlots[kNumExpectedMaxPlayers]; /// we only enable as many slots as players are present

	// ick. there's got to be a better way.
	bool m_bShadowLightStatus[kNumExpectedMaxPlayers]; // true for "on" light false for "off" light. there is always a light.

	CUtlReference<CNewParticleEffect> m_pParticleEffects[kNumExpectedMaxPlayers];

	static signed char s_nLightAttachmentPoints[ kNumExpectedMaxPlayers ];
};

#endif // _INCLUDED_ASW_CLIENT_ITEM_CRATE_MULTI_H