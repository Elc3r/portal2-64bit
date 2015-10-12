#ifndef _INCLUDED_C_ASW_SENTRY_TOP_H
#define _INCLUDED_C_ASW_SENTRY_TOP_H

class C_ASW_Sentry_Base;

class C_ASW_Sentry_Top : public C_BaseAnimating
{
public:
	DECLARE_CLASS( C_ASW_Sentry_Top, C_BaseAnimating );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

					C_ASW_Sentry_Top();
	virtual			~C_ASW_Sentry_Top();
	virtual void OnDataChanged( DataUpdateType_t updateType );
	virtual void		ClientThink( void );
	virtual void ProcessMuzzleFlashEvent();
	float GetMuzzleFlashScale();
	int GetMuzzleAttachment();
	virtual void ASWSentryTracer( const Vector &vecEnd );

	int GetSentryAngle( void );
	void Scan( void );
	void CreateRadiusBeamEdges( const Vector &vecStart, const Vector &vecDir, int iControlPoint );

	C_ASW_Sentry_Base* GetSentryBase();
private:
	C_ASW_Sentry_Top( const C_ASW_Sentry_Top & ); // not defined, not accessible
	CNetworkHandle(CBaseEntity, m_hSentryBase);
	CNetworkVar(int, m_iSentryAngle);

	bool m_bSpawnedDisplayEffects;
	CUtlReference<CNewParticleEffect> m_hRadiusDisplay;
};

#endif /* _INCLUDED_C_ASW_SENTRY_TOP_H */