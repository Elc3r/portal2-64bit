#ifndef _INLCUDE_C_ASW_SHIELDBUG_H
#define _INLCUDE_C_ASW_SHIELDBUG_H

//#include "c_ai_basenpc.h"
#include "c_asw_alien.h"

class C_ASW_Houndeye : public C_ASW_Alien// C_AI_BaseNPC
{
public:
	DECLARE_CLASS( C_ASW_Houndeye, C_ASW_Alien ); // C_AI_BaseNPC );
	DECLARE_CLIENTCLASS();

					C_ASW_Houndeye();
	virtual			~C_ASW_Houndeye();

	virtual float GetRadius() { return 15; }
	
private:
	C_ASW_Houndeye( const C_ASW_Houndeye & ); // not defined, not accessible	
};

#endif /* _INLCUDE_C_ASW_SHIELDBUG_H */