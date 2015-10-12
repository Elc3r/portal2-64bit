#ifndef _INLCUDE_C_ASW_Harvester_H
#define _INLCUDE_C_ASW_Harvester_H

#include "c_asw_alien.h"

class C_ASW_Harvester : public C_ASW_Alien
{
public:
	DECLARE_CLASS( C_ASW_Harvester, C_ASW_Alien );
	DECLARE_CLIENTCLASS();

					C_ASW_Harvester();
	virtual			~C_ASW_Harvester();

	virtual Class_T	Classify() { return (Class_T) CLASS_ASW_HARVESTER; }

private:
	C_ASW_Harvester( const C_ASW_Harvester & ); // not defined, not accessible
};

#endif /* _INLCUDE_C_ASW_Harvester_H */