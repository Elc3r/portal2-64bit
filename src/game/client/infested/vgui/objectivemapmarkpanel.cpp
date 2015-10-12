#include "cbase.h"

#include "ObjectiveMapMarkPanel.h"
#include "vgui_controls/AnimationController.h"
#include <vgui/ISurface.h>


// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

ObjectiveMapMarkPanel::ObjectiveMapMarkPanel(Panel *parent, const char *name) : Panel(parent, name)
{	
	m_iBracketSize = 10;
	m_bPulsing = false;
	m_bDebug = false;
}
	
ObjectiveMapMarkPanel::~ObjectiveMapMarkPanel()
{

}

void ObjectiveMapMarkPanel::SetBracketScale(float f)
{
	m_fScale = f;
}

void ObjectiveMapMarkPanel::Think()
{	
	
	
}

void ObjectiveMapMarkPanel::Paint()
{
	BaseClass::Paint();

	if (GetAlpha() <= 0)
	{
		return;
	}

	// draw brackets
	vgui::surface()->DrawSetColor(GetAlpha(),GetAlpha(),GetAlpha(),255);
	SetZPos(200);
	/*
	int x1 = 1;
	int x1b = (1 + m_iBracketSize) * m_fScale;
	int y1 = 1;
	int y1b = (1 + m_iBracketSize) * m_fScale;
	int x2 = (GetWide() - 1) * m_fScale;
	int x2b = (GetWide() - (1+m_iBracketSize)) * m_fScale;
	int y2 = (GetTall() - 1) * m_fScale;
	int y2b = (GetTall() - (1+m_iBracketSize)) * m_fScale;
	*/
	int x1 = 1;
	//int x1b = 1 + (m_iBracketSize * m_fScale);
	int y1 = 1;
	//int y1b = 1 + (m_iBracketSize * m_fScale);
	int x2 = GetWide() - 1;
	//int x2b = GetWide() - (1+(m_iBracketSize * m_fScale));
	int y2 = GetTall() - 1;
	//int y2b = GetTall() - (1+(m_iBracketSize * m_fScale));
	
	if (m_bDebug)
		Msg("Painting bracket with alpha %d x1=%d y1=%d\n", GetAlpha(), x1, y1);
	
	vgui::surface()->DrawSetColor(255,0,0,GetAlpha());

	int BracketSize = (ScreenHeight() / 768.0f) * 10.0f;
	vgui::surface()->DrawSetTexture(m_nTopLeftBracketTexture);
	vgui::surface()->DrawTexturedRect( x1, y1, x1+BracketSize, y1+BracketSize );
	vgui::surface()->DrawSetTexture(m_nTopRightBracketTexture);
	vgui::surface()->DrawTexturedRect( x2-BracketSize, y1, x2, y1+BracketSize );
	vgui::surface()->DrawSetTexture(m_nBottomLeftBracketTexture);
	vgui::surface()->DrawTexturedRect( x1, y2-BracketSize, x1+BracketSize, y2 );
	vgui::surface()->DrawSetTexture(m_nBottomRightBracketTexture);
	vgui::surface()->DrawTexturedRect( x2-BracketSize, y2-BracketSize, x2, y2 );
/*
	// top left
	vgui::surface()->DrawLine(x1,y1,x1b,y1);
	vgui::surface()->DrawLine(x1,y1,x1,y1b);
	// top right
	vgui::surface()->DrawLine(x2,y1,x2b,y1);
	vgui::surface()->DrawLine(x2,y1,x2,y1b);
	// bottom right
	vgui::surface()->DrawLine(x2,y2,x2,y2b);
	vgui::surface()->DrawLine(x2,y2,x2b,y2);
	// bottom left
	vgui::surface()->DrawLine(x1,y2,x1,y2b);
	vgui::surface()->DrawLine(x1,y2,x1b,y2);
	
*/
	// polyline
	/*
	int topleftx[3] = { x1b, x1, x1 };
	int toplefty[3] = { y1, y1, y1b };
	vgui::surface()->DrawPolyLine( topleftx, toplefty, 3 );

	int toprightx[3] = { x2b, x2, x2 };
	int toprighty[3] = { y1, y1, y1b };
	vgui::surface()->DrawPolyLine( toprightx, toprighty, 3 );

	int bottomrightx[3] = { x2b, x2, x2 };
	int bottomrighty[3] = { y2, y2, y2b };
	vgui::surface()->DrawPolyLine( bottomrightx, bottomrighty, 3 );

	int bottomleftx[3] = { x1b, x1, x1 };
	int bottomlefty[3] = { y2, y2, y2b };
	vgui::surface()->DrawPolyLine( bottomleftx, bottomlefty, 3 );
	*/
}