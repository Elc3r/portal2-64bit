#ifndef _INLCUDE_C_ASW_HYDRA_H
#define _INLCUDE_C_ASW_HYDRA_H

#include "c_asw_alien.h"

class C_ASW_Hydra : public C_ASW_Alien
{
public:
	DECLARE_CLASS( C_ASW_Hydra, C_ASW_Alien );
	DECLARE_CLIENTCLASS();
	DECLARE_INTERPOLATION();

	C_ASW_Hydra();
	virtual			~C_ASW_Hydra();

	// model specific
	virtual	void	OnLatchInterpolatedVariables( int flags );
	virtual bool	SetupBones( matrix3x4a_t *pBoneToWorldOut, int nMaxBones, int boneMask, float currentTime );
	virtual	void	StandardBlendingRules( CStudioHdr *hdr, Vector pos[], QuaternionAligned q[], float currentTime, int boneMask );

	void			CalcBoneChain( Vector pos[], const Vector chain[] );
	void			CalcBoneAngles( const Vector pos[], Quaternion q[] );

	virtual bool	GetSoundSpatialization( SpatializationInfo_t& info );

	virtual void	ResetLatched();

	virtual Class_T	Classify() { return (Class_T) CLASS_ASW_HYDRA; }

#define	CHAIN_LINKS 32

	bool			m_bNewChain;
	int				m_fLatchFlags;
	Vector			m_vecChain[CHAIN_LINKS];
	unsigned char	m_nChainParity;
	unsigned char	m_nOldChainParity;

	Vector			m_vecHeadDir;
	CInterpolatedVar< Vector > m_iv_vecHeadDir;

	//Vector			m_vecInterpHeadDir;

	float			m_flRelaxedLength;

	Vector			*m_vecPos;	// current animation
	CInterpolatedVar< Vector >	*m_iv_vecPos;

	int				m_numHydraBones;
	float			*m_boneLength;

	float			m_maxPossibleLength;

private:
	C_ASW_Hydra( const C_ASW_Hydra & ); // not defined, not accessible
};

#endif /* _INLCUDE_C_ASW_HYDRA_H */