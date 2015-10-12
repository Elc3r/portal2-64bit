#ifndef ASW_POLYTEST_H
#define ASW_POLYTEST_H

class C_ASW_PolyTest : public C_BaseAnimating
{
public:
	DECLARE_CLASS( C_ASW_PolyTest, C_BaseAnimating );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

					C_ASW_PolyTest();
	virtual			~C_ASW_PolyTest();

	bool ShouldDraw();

	virtual int DrawModel( int flags, const RenderableInstance_t &instance );

private:
	C_ASW_PolyTest( const C_ASW_PolyTest & ); // not defined, not accessible
};

#endif /* ASW_POLYTEST_H */