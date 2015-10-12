#ifndef C_ASW_SENTRY_BASE_H
#define C_ASW_SENTRY_BASE_H

#include "iasw_client_usable_entity.h"

#include <vgui/vgui.h>

class C_ASW_Sentry_Base : public C_BaseCombatCharacter, public IASW_Client_Usable_Entity, public IHealthTracked
{
public:
	DECLARE_CLASS( C_ASW_Sentry_Base, C_BaseCombatCharacter );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

					C_ASW_Sentry_Base();
	virtual			~C_ASW_Sentry_Base();

	Class_T		Classify( void ) { return (Class_T) CLASS_ASW_SENTRY_GUN; }

	bool ShouldDraw();

	virtual int DrawModel( int flags, const RenderableInstance_t &instance );

	bool IsAssembled() { return m_bAssembled; }
	bool IsInUse() { return m_bIsInUse; }

	virtual void		PostDataUpdate( DataUpdateType_t updateType );
	virtual void		ClientThink( void );
	void				UpdateDamageEffects( void );

	int GetSentryIconTextureID();	
	static bool s_bLoadedAssemblingIcons;
	static int s_nAssemblingIconTextureID;		

	float GetAssembleProgress() { return m_fAssembleProgress; }


	CNetworkVar(bool, m_bAssembled);
	CNetworkVar(bool, m_bIsInUse);
	CNetworkVar(float, m_fAssembleProgress);
	CNetworkVar(int, m_iAmmo);
	CNetworkVar(int, m_iMaxAmmo);
	CNetworkVar(bool, m_bSkillMarineHelping);

	int GetAmmo() { return m_iAmmo; }
	int GetMaxAmmo() { return m_iMaxAmmo; }
	float GetAmmoFraction() { return float(GetAmmo()) / float(GetMaxAmmo()); }
	virtual int	GetHealth() const { return m_iHealth; }
	int GetMaxHealth( void ) const { return m_iMaxHealth; }
	int  m_iMaxHealth;
	float GetHealthFraction( void ) { return float(GetHealth()) / float(GetMaxHealth()); }

	// IASW_Client_Usable_Entity
	virtual C_BaseEntity* GetEntity() { return this; }
	virtual bool IsUsable(C_BaseEntity *pUser);
	virtual bool GetUseAction(ASWUseAction &action, C_ASW_Marine *pUser);
	virtual void CustomPaint(int ix, int iy, int alpha);
	virtual bool ShouldPaintBoxAround() { return true; }
	virtual bool NeedsLOSCheck() { return true; }

	// IHealthTracked
	virtual void PaintHealthBar( class CASWHud3DMarineNames *pSurface );

	static vgui::HFont s_hAmmoFont;
	
	CUtlReference<CNewParticleEffect> m_hLowHeathEffect;
	int  m_iLastHealth;

private:
	C_ASW_Sentry_Base( const C_ASW_Sentry_Base & ); // not defined, not accessible
};

extern CUtlVector<C_ASW_Sentry_Base*>	g_SentryGuns;

#endif /* C_ASW_SENTRY_BASE_H */