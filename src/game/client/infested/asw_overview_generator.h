#ifndef _INCLUDED_ASW_OVERVIEW_GENERATOR_H
#define _INCLUDED_ASW_OVERVIEW_GENERATOR_H

struct LoadedTGA_t;

class CASW_Overview_Generator
{
public:
	void GenerateOverview();

private:
	LoadedTGA_t* GetTGA( const char *szTGAName );
};

#endif // _INCLUDED_ASW_OVERVIEW_GENERATOR_H