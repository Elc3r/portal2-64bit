#include "cbase.h"
#include "asw_hud_3dmarinenames.h"

//#include "asw_input.h"
//#include "iinput.h"
//#include "hud.h"
#include "hud_macros.h"
#include "view.h"
#include "iclientmode.h"
#include "vguimatsurface/imatsystemsurface.h"
#include <vgui/ISurface.h>
#include <vgui/ISystem.h>
#include <vgui_controls/AnimationController.h>
#include <vgui_controls/Label.h>
#include <vgui/ILocalize.h>

//using namespace vgui;

#include "asw_hudelement.h"
#include "hud_numericdisplay.h"

#include "tier0/vprof.h"
#include "idebugoverlaypanel.h"
#include "engine/IVDebugOverlay.h"
#include "c_playerresource.h"
#include "datacache/imdlcache.h"

#include "asw_util_shared.h"
#include "asw_weapon_medical_satchel_shared.h"
#include "asw_hud_objective.h"
#include "asw_marine_profile.h"
#include "c_asw_door.h"
#include "c_asw_game_resource.h"
#include "c_asw_player.h"
//#include "c_asw_marine.h"
#include "c_asw_marine_resource.h"
#include "c_asw_computer_area.h"
#include "iasw_client_vehicle.h"
#include "c_asw_sentry_base.h"
#include "iasw_client_aim_target.h"
#include "c_asw_alien.h"
#include "voice_status.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


#define ASW_MAX_MARINE_NAMES 8
#define ASW_MIN_MARINE_ARROW_SIZE 20
#define ASW_MAX_MARINE_ARROW_SIZE 60
#define ASW_MAX_MARINE_OFFSCREEN_START_DISTANCE 600.0f
#define ASW_MAX_MARINE_OFFSCREEN_END_DISTANCE 1800.0f


extern ConVar asw_draw_hud;
extern ConVar asw_hud_alpha;
extern ConVar asw_DebugAutoAim;
extern ConVar asw_portrait_only_local;
extern ConVar asw_active_reload_enabled;
ConVar asw_class_names("asw_class_names", "0", 0, "Whether to show the marine class");
ConVar asw_class_icons("asw_class_icons", "0", 0, "Whether to draw the marine class icon under their name/next to the health bar");
ConVar asw_marine_names("asw_marine_names", "0", 0, "Whether to show the marine name");
ConVar asw_player_names("asw_player_names", "1", 0, "Whether to show player names under marines or not");
ConVar asw_marine_edge_names("asw_marine_edge_names", "1", 0, "Prevent marine names from going off the edge of the screen");
ConVar asw_marine_numbers("asw_marine_numbers", "0", 0, "If set to 1, marines show their number next to their name in the main view.");
ConVar asw_world_healthbars("asw_world_healthbars", "1", FCVAR_NONE, "Shows health bars in the game world");
ConVar asw_world_usingbars("asw_world_usingbars", "1", FCVAR_NONE, "Shows using bars in the game world");
ConVar asw_marine_labels_bsnatchtext( "asw_marine_labels_bsnatchtext", "1", FCVAR_NONE, "Whether to show the \"YOU HAVE BEEN BODYSNATCHED\" notification on screen" );
ConVar asw_target_health( "asw_target_health", "1", FCVAR_NONE, "Show health bar beneath hurt enemies" );
ConVar asw_marine_labels_cursor_maxdist( "asw_marine_labels_cursor_maxdist", "70", FCVAR_NONE, "Only marines within this distance of the cursor will get their health bar drawn" );
ConVar asw_voice_side_icon("asw_voice_side_icon", "0", FCVAR_CHEAT, "Set to 1 to use the voice indicators on the side of the screen instead of the ones next to the 3d player names");
ConVar asw_highlight_target( "asw_highlight_target", "0", FCVAR_NONE, "Draw a red crosshair over the entity you're currently aiming at" );

CASWHud3DMarineNames::CASWHud3DMarineNames( const char *pElementName ) : vgui::Panel( GetClientMode()->GetViewport(), "ASWHud3DMarineNames" ), CASW_HudElement( "ASWHud3DMarineNames" )
{
	SetHiddenBits( HIDEHUD_REMOTE_TURRET );
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);

	for( int i = 0; i < ASW_MAX_PLAYERS; i++ )
	{
		m_flLastTalkingTime[i] = 0;
	}
	m_3DSpeakingList.ClearAll();
}

CASWHud3DMarineNames::~CASWHud3DMarineNames()
{

}

DECLARE_HUDELEMENT( CASWHud3DMarineNames );

void CASWHud3DMarineNames::Init()
{
	Reset();
}

void CASWHud3DMarineNames::Reset()
{	
	SetPaintBackgroundEnabled(false);

	m_hHealthQueuedMarine = NULL;
	m_hHealthMarine = NULL;
	m_bHealthQueuedMarine = false;
	m_fHealthAlpha = 0;

	for( int i = 0; i < ASW_MAX_PLAYERS; i++ )
	{
		m_flLastTalkingTime[i] = 0;
	}
	m_3DSpeakingList.ClearAll();

	m_flLastReloadProgress = 0;
	m_flLastNextAttack = 0;
	m_flLastActiveReloadStart = 0;
	m_flLastActiveReloadEnd = 0;
}

void CASWHud3DMarineNames::VidInit()
{
	Reset();
}

void CASWHud3DMarineNames::ApplySchemeSettings(IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetBgColor(Color(0,0,0,0));
	m_hMarineNameFont = ASW_GetDefaultFont(false);
}

bool CASWHud3DMarineNames::ShouldDraw( void )
{
	// Undone! -Jeep
	//CASWHudObjective *pObjectives = GET_HUDELEMENT( CASWHudObjective );

	//if ( pObjectives && pObjectives->GetBgColor().a() != 0 )
	//{
	//	// Don't draw this stuff while we're showing objectives in the center!
	//	return false;
	//}

	return asw_draw_hud.GetBool() && CASW_HudElement::ShouldDraw();
}

void CASWHud3DMarineNames::OnThink()
{
	BaseClass::OnThink();
	UpdateHealthTooltip();
}

void CASWHud3DMarineNames::Paint()
{
	VPROF_BUDGET( "CASWHud3DMarineNames::Paint", VPROF_BUDGETGROUP_ASW_CLIENT );

	BaseClass::Paint();
	//PaintFontTest();
	MDLCACHE_CRITICAL_SECTION();
	PaintMarineNameLabels();
	PaintBoxesAroundUseEntities();
	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer)
	{
		// check for drawing autoaim crosshair
		//if (pPlayer->m_ASWLocal.m_hAutoAimTarget.Get() && pPlayer->GetMarine())
		if ( asw_highlight_target.GetBool() && ASWInput()->GetMouseOverEntity() )
		{
			C_ASW_Marine *pMarine = pPlayer->GetMarine();
			C_ASW_Marine_Resource *pMR = pMarine->GetMarineResource();
			if ( pMR ) //&& pMR->IsFiring())
			{
				C_ASW_Weapon *pWeapon = pMarine->GetActiveASWWeapon();
				if (pWeapon->IsOffensiveWeapon())
					PaintAutoaimCrosshairOn( ASWInput()->GetMouseOverEntity() );
			}			
		}
		if ( ASWInput()->GetHighlightEntity() )
		{
			PaintBoxAround( ASWInput()->GetHighlightEntity(), 6 );
		}
	}

	if ( asw_DebugAutoAim.GetBool() )
	{
		PaintAimingDebug();
	}

	PaintTrackedHealth();
	if ( asw_target_health.GetBool() )
	{
		PaintBossHealth();
	}
}

/// simple convenience for printing unformatted text with a drop shadow
void CASW_HudElement::DrawColoredTextWithDropShadow( const vgui::HFont &font, int x, int y, int r, int g, int b, int a, char *fmt )
{
	g_pMatSystemSurface->DrawColoredText( font, x+1, y+1, 0, 0, 0, a, fmt );
	g_pMatSystemSurface->DrawColoredText( font, x+0, y+0, r, g, b, a, fmt );
}

void CASWHud3DMarineNames::PaintAutoaimCrosshairOn(C_BaseEntity *pEnt)
{
	if (!pEnt)
		return;

	Vector pos = (pEnt->WorldSpaceCenter() - pEnt->GetAbsOrigin()) + pEnt->GetRenderOrigin();
	Vector screenPos;
	debugoverlay->ScreenPosition( pos, screenPos );

	surface()->DrawSetColor(Color(255,255,255,255));
	surface()->DrawSetTexture(m_nAutoaimCrosshairTexture);

	int xhair_size = 26.0f * (ScreenHeight() / 768.0f);

	Vertex_t points[4] = 
	{ 
	Vertex_t( Vector2D(screenPos.x - xhair_size, screenPos.y - xhair_size), Vector2D(0,0) ), 
	Vertex_t( Vector2D(screenPos.x + xhair_size, screenPos.y - xhair_size), Vector2D(1,0) ), 
	Vertex_t( Vector2D(screenPos.x + xhair_size, screenPos.y + xhair_size), Vector2D(1,1) ), 
	Vertex_t( Vector2D(screenPos.x - xhair_size, screenPos.y + xhair_size), Vector2D(0,1) ) 
	}; 
	surface()->DrawTexturedPolygon( 4, points );
}

void CASWHud3DMarineNames::PaintBoxAround(C_BaseEntity* pEnt, int padding)
{
	// find the volume this entity takes up
	Vector mins, maxs;
	pEnt->GetRenderBoundsWorldspace(mins,maxs);

	// pull out all 8 corners of this volume
	Vector worldPos[8];
	Vector screenPos[8];
	worldPos[0] = mins;
	worldPos[1] = mins; worldPos[1].x = maxs.x;
	worldPos[2] = mins; worldPos[2].y = maxs.y;
	worldPos[3] = mins; worldPos[3].z = maxs.z;
	worldPos[4] = mins;
	worldPos[5] = maxs; worldPos[5].x = mins.x;
	worldPos[6] = maxs; worldPos[6].y = mins.y;
	worldPos[7] = maxs; worldPos[7].z = mins.z;

	// convert them to screen space
	for (int k=0;k<8;k++)
	{
		debugoverlay->ScreenPosition( worldPos[k], screenPos[k] );
	}

	// find the rectangle bounding all screen space points
	Vector topLeft = screenPos[0];
	Vector bottomRight = screenPos[0];
	for (int k=0;k<8;k++)
	{
		topLeft.x = MIN(screenPos[k].x, topLeft.x);
		topLeft.y = MIN(screenPos[k].y, topLeft.y);
		bottomRight.x = MAX(screenPos[k].x, bottomRight.x);
		bottomRight.y = MAX(screenPos[k].y, bottomRight.y);
	}
	int BracketSize = padding;	// todo: set by screen res?

	// pad it a bit
	topLeft.x -= BracketSize * 2;
	topLeft.y -= BracketSize * 2;
	bottomRight.x += BracketSize * 2;
	bottomRight.y += BracketSize * 2;

	// draw it
	vgui::surface()->DrawSetColor(Color(255,255,255,192));

	vgui::surface()->DrawLine(topLeft.x, topLeft.y, topLeft.x + BracketSize, topLeft.y);
	vgui::surface()->DrawLine(topLeft.x, topLeft.y, topLeft.x, topLeft.y + BracketSize);
	vgui::surface()->DrawLine(topLeft.x, bottomRight.y, topLeft.x + BracketSize, bottomRight.y);
	vgui::surface()->DrawLine(topLeft.x, bottomRight.y, topLeft.x, bottomRight.y - BracketSize);
	vgui::surface()->DrawLine(bottomRight.x, topLeft.y, bottomRight.x - BracketSize, topLeft.y);
	vgui::surface()->DrawLine(bottomRight.x, topLeft.y, bottomRight.x, topLeft.y + BracketSize);
	vgui::surface()->DrawLine(bottomRight.x, bottomRight.y, bottomRight.x, bottomRight.y - BracketSize);
	vgui::surface()->DrawLine(bottomRight.x, bottomRight.y, bottomRight.x - BracketSize, bottomRight.y);
}

void CASWHud3DMarineNames::PaintBoxesAroundUseEntities()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer || !pPlayer->GetMarine() || pPlayer->GetMarine()->GetHealth() <= 0 || ASWInput()->InventoryModeActive() )
		return;

	C_BaseEntity *pEnt = NULL;

	if ( pPlayer->GetNumUseEntities() > 0 )
	{
		pEnt = pPlayer->GetUseEntity();
		if ( !pEnt )
		{
			pEnt = pPlayer->GetUseEntity( 0 );
		}

		IASW_Client_Usable_Entity* pUsable = dynamic_cast< IASW_Client_Usable_Entity* >( pEnt );
		if ( pUsable && pUsable->ShouldPaintBoxAround() )
		{
			C_ASW_Computer_Area *pComputerArea = dynamic_cast< C_ASW_Computer_Area* >( pEnt );
			if ( pComputerArea )
			{
				if ( pComputerArea->GetProp() )
				{
					pEnt = pComputerArea->GetProp();
				}
			}
		}
		else
		{
			pEnt = NULL;
		}
	}

	if ( pEnt )
	{
		if ( dynamic_cast< C_ASW_Use_Area* >( pEnt ) )
		{
			PaintBoxAround( pEnt, 6 );
		}
		else
		{
			ASWInput()->SetUseGlowEntity( pEnt );
		}
	}
	else
	{
		ASWInput()->SetUseGlowEntity( NULL );
	}
}

void CASWHud3DMarineNames::PaintMarineNameLabels()
{
	C_ASW_Player *local = C_ASW_Player::GetLocalASWPlayer();
	if (!local)
		return;

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	int count = 0;
	int my_count = 0;
	for (int i=0;i<pGameResource->GetMaxMarineResources();i++)
	{
		C_ASW_Marine_Resource *pMR = pGameResource->GetMarineResource(i);
		if (pMR && pMR->GetHealthPercent() > 0)
		{
			C_ASW_Marine *pMarine = pMR->GetMarineEntity();
			if ( pMarine && ( pMarine->ShouldDraw() || pMarine->m_bKnockedOut ) )
			{
				if (pMarine->GetCommander() == local)
				{
					PaintMarineLabel(my_count, pMarine, pMR);
					my_count++;
				}
				else
					PaintMarineLabel(-1, pMarine, pMR);
				count++;
			}
		}		
	}
}

/// function: round UP to the specified power of 2
template < unsigned int N >
int RoundUpToPowerOfTwo( int x )
{
	const int mask = ( 1 << N ) - 1; // known at compile time
	// branchless
	return ( ( x - 1 ) & ( ~mask ) ) + ( 1 << N );

	// branchy:
	/*
	return ( x & mask ) != 0    ? 
		   ( x & ~mask ) + ( 1 << N ) :
		   x;
   */
}

/// for the case where the marine's label is outside
/// the bounds of the screen, compute clipping coordinates in a way
/// that properly preserves directionality
static Vector ComputeClippedMarineLabelCoordinates( float xPos, float yPos,
				  								    int screenMinX, int screenMaxX, 
											        int screenMinY, int screenMaxY )
{
	int x_edge = 0;
	int y_edge = 0;

	int screenWidth = screenMaxX - screenMinX;
	int screenHeight = screenMaxY - screenMinY;
	int screenhalfx = ( screenWidth  / 2 );
	int screenhalfy = ( screenHeight / 2 );
	// the name is off the edge, calculate a better position to draw at than clipped (which changes direction)
	int diffx = xPos - screenhalfx;	// grab the direction of the marine
	int diffy = yPos - screenhalfy;

	// find intersection point with the right edge of the screen
	bool bFound = false;
	if (diffx != 0)
	{
		float yxratio = float(diffy) / float(diffx);
		int right_x = screenhalfx;
		int right_y = yxratio * right_x;

		if (right_y >= -screenhalfy && right_y <= screenhalfy)
		{
			// we've found a valid side edge to use
			if (diffx > 0)
			{
				xPos = screenhalfx + right_x;
				yPos = screenhalfy + right_y;
				x_edge = 1;
			}
			else
			{
				xPos = screenhalfx - right_x;
				yPos = screenhalfy - right_y;
				x_edge = 1;
			}
			bFound = true;
		}
	}

	if (!bFound)				
	{
		// find the intersection point with the top edge
		if (diffy != 0)
		{
			float xyratio = float(diffx) / float(diffy);						
			int top_y = screenhalfy;
			int top_x = xyratio * top_y;

			if (top_x >= -screenhalfx && top_x <= screenhalfx)
			{
				// we've found a valid top/bottom edge to use
				if (diffy > 0)
				{
					xPos = screenhalfx + top_x;
					yPos = screenhalfy + top_y;
					y_edge = 1;
				}
				else
				{
					xPos = screenhalfx - top_x;
					yPos = screenhalfy - top_y;
					y_edge = -1;
				}
				bFound = true;
			}
		}
	}
	return Vector( xPos, yPos, 0 );
}


void CASWHud3DMarineNames::PaintMarineLabel(int iMyMarineNum, C_ASW_Marine * RESTRICT pMarine, C_ASW_Marine_Resource * RESTRICT pMR)
{	
	VPROF( "CASWHud3DMarineNames::PaintMarineLabel" );
	
	// Verify we have input.
	Assert( ASWInput() != NULL );

	C_ASW_Player *local = C_ASW_Player::GetLocalASWPlayer();
	if (!local)
		return;	

	C_ASW_Marine * RESTRICT pLocalMarine = local->GetMarine();

	if (!pMarine)
		return;
	// get the marine name 
	char szMarineName[32];
	CASW_Marine_Profile* pProfile = pMarine->GetMarineProfile();
	if (!pProfile)
		return;

	const char *pchShortName = pProfile->GetShortName();

	if ( asw_class_names.GetBool() )
	{
		pchShortName = GetMarineClassString( pProfile->GetMarineClass() );
	}

	if (iMyMarineNum >= 0 && asw_marine_numbers.GetBool()
		&& (iMyMarineNum > 0 || (ASWGameResource() && ASWGameResource()->GetNumMarines(local, true) > 1) ) )	// makes sure we have more than one marine (no point drawing numbers if we only have 1)
		Q_snprintf( szMarineName, sizeof(szMarineName) - 1 , "%d. %s", iMyMarineNum+1, pchShortName );
	else
		Q_snprintf( szMarineName, sizeof(szMarineName) - 1, "%s", pchShortName );

	wchar_t wszMarineName[ 32 ];
	const wchar_t *pwchLocalizedMarineName = g_pVGuiLocalize->Find( szMarineName );

	if ( pwchLocalizedMarineName )
	{
		Q_wcsncpy( wszMarineName, pwchLocalizedMarineName, sizeof( wszMarineName ) );
	}
	else
	{
		g_pVGuiLocalize->ConvertANSIToUnicode( szMarineName, wszMarineName, sizeof( wszMarineName ) );
	}

	if (pMarine->entindex() == ASWInput()->ASW_GetOrderingMarine())
	{
		PaintBoxAround(pMarine, 6);
	}

	// get the name of the player using this marine, if needed	
	bool bShowPlayerName =  (gpGlobals->maxClients > 1 && asw_player_names.GetBool() && pMR->m_iCommanderIndex != -1 && g_PR->IsConnected(pMR->m_iCommanderIndex));
	char playername[32];
	if (bShowPlayerName)
	{
		Q_snprintf(playername, sizeof(playername), "%s", g_PR->GetPlayerName(pMR->m_iCommanderIndex));
	}	

	// find the color to use
	Color nMarineTextColor(255,255,255,255);
	if (local->GetMarine() == pMarine)	// yellow if currently selected marine
	{
		nMarineTextColor[2] = 0;
	}
	else if (pMR->IsInhabited())		// other player's inhabited marines go blue
	{
		nMarineTextColor.SetColor( 0, 144, 188, 255 );
	}

	// if marine is injured pulse it red	
	{
		float diffr = ( 255.0f - nMarineTextColor.r() ) * pMarine->m_fRedNamePulse;
		float diffg = (   0.0f - nMarineTextColor.g() ) * pMarine->m_fRedNamePulse;
		float diffb = (   0.0f - nMarineTextColor.b() ) * pMarine->m_fRedNamePulse;
		nMarineTextColor[0] += diffr;
		nMarineTextColor[1] += diffg;
		nMarineTextColor[2] += diffb;
	}	

	// find the position of this marine
	Vector screenPos;
	Vector MarinePos = pMarine->GetRenderOrigin();
	bool bMarineIsKnockedOut = pMarine->m_hKnockedOutRagdoll.Get() || pMarine->IsIncap() ;
	if (pMarine->IsInVehicle() && pMarine->GetASWVehicle() && pMarine->GetASWVehicle()->GetEntity())
	{
		MarinePos = pMarine->GetASWVehicle()->GetEntity()->GetAbsOrigin();
		if (gpGlobals->maxClients>1 && pMarine->GetClientsideVehicle() && pMarine->GetClientsideVehicle()->GetEntity())
			MarinePos = pMarine->GetClientsideVehicle()->GetEntity()->GetAbsOrigin();		
	}
	if ( bMarineIsKnockedOut )
	{
		CBaseEntity *pRagdoll = pMarine->m_hKnockedOutRagdoll.Get();
		MarinePos = pRagdoll ? pRagdoll->GetAbsOrigin() : pMarine->GetAbsOrigin() ;
	}

	Vector vecCameraFocus;
	QAngle ang;
	int omx, omy;
	ASWInput()->ASW_GetCameraLocation(local, vecCameraFocus, ang, omx, omy, false);

	float flMarineDistanceFromCamera = vecCameraFocus.DistTo( MarinePos );

	// if marine is behind the player, convert it to a shortened vector, so it doesn't go behind the plane of the camera
	if ( !!debugoverlay->ScreenPosition( MarinePos - Vector(0,10,0), screenPos ) )
	{
		//= local->EyePosition();
		Vector offset;
		AngleVectors(ang, &offset);
		if (::input->CAM_IsThirdPerson())
			offset *= ASWInput()->ASW_GetCameraDist();
		vecCameraFocus += offset;
		Vector dir = MarinePos - vecCameraFocus;
		VectorNormalize(dir);
		MarinePos = vecCameraFocus + dir * 500;
	}

	if ( !debugoverlay->ScreenPosition( MarinePos - Vector(0,10,0), screenPos ) )
	{
		const int nMaxX = ScreenWidth() - 150;
		const int nMaxY = ScreenHeight() - 50;
		const int nMinX = 0 + 150;
		const int nMinY = 0 + 50;
		// we're going to draw a box. The box contains some combination of these elements:
		/*
			   +-----+
			   | _   |
			   ||\   | 
			   |  \  |
			   |   \ |
			   +-----+
			+-------------+
			| MARINE NAME |
			+-------------+
			[ health bar  ]
			[ use bar     ]
			+-------------+
			| PLAYER NAME |
			+-------------+
		*/
		// the presence or absence and size of these elements depends on a variety of factors.
		// first, is the marine on screen?
		bool bMarineOnScreen = ( screenPos.x  >= 0 ) && ( screenPos.x <= nMaxX ) &&
							   ( screenPos.y  >= 0 ) && ( screenPos.y <= nMaxY ) ;

		// COPYPASTA: if the marine isn't on screen, compute an appropriate screen point to use
		// (don't just clip to screen coords, which makes direction change inappropriately)
		if ( !bMarineOnScreen )
		{
			screenPos = ComputeClippedMarineLabelCoordinates( screenPos.x, screenPos.y,
				nMinX, nMaxX, nMinY, nMaxY );
		}

		// compute the size of the arrow. it draws only if a marine is off the screen.
		// if the marine is alive, it's 2/57.6 the height of the screen. Otherwise, it is
		// 6/57.6.  It is encapsulated in a square.
		int iArrowSize = 0;

		if ( !bMarineOnScreen )
		{
			int iArrowScale = ASW_MAX_MARINE_ARROW_SIZE;

			if ( !bMarineIsKnockedOut )
			{
				float flInterpArrowScale = 0.0f;
				
				if ( flMarineDistanceFromCamera > ASW_MAX_MARINE_OFFSCREEN_END_DISTANCE )
				{
					flInterpArrowScale = 1.0f;
				}
				else if ( flMarineDistanceFromCamera > ASW_MAX_MARINE_OFFSCREEN_START_DISTANCE )
				{
					flInterpArrowScale = ( flMarineDistanceFromCamera - ASW_MAX_MARINE_OFFSCREEN_START_DISTANCE ) / ( ASW_MAX_MARINE_OFFSCREEN_END_DISTANCE - ASW_MAX_MARINE_OFFSCREEN_START_DISTANCE );
				}

				iArrowScale = ASW_MIN_MARINE_ARROW_SIZE + flInterpArrowScale * ( ASW_MAX_MARINE_ARROW_SIZE - ASW_MIN_MARINE_ARROW_SIZE );
			}

			iArrowSize = iArrowScale * nMaxY / 576;
			iArrowSize = RoundUpToPowerOfTwo<1>(iArrowSize);
		}
			
		// compute the size of the health bar.
		int nHealthBarWidth  = 0;
		int nHealthBarHeight = 0;

		if ( asw_world_healthbars.GetBool() || ( !bMarineOnScreen && asw_portrait_only_local.GetBool() ) )
		{
			// only draw health bars for marines near the cursor
			int idx = ASWGameResource()->GetMarineCrosshairCache()->FindIndexForMarine( pMarine );
			if ( local->GetMarine() == pMarine || !bMarineOnScreen ||
				ASWInput()->InventoryModeActive() ||
				 (idx >= 0 && ASWGameResource()->GetMarineCrosshairCache()->GetElement(idx).m_fDistToCursor < asw_marine_labels_cursor_maxdist.GetFloat()) )
			{
				nHealthBarWidth  = GetHealthBarMaxWidth( bMarineIsKnockedOut );
				nHealthBarHeight = MAX( GetClassIconSize( bMarineOnScreen ), GetHealthBarMaxHeight( bMarineIsKnockedOut ) );
			}
		}

		// compute the size of the using bar.
		int nUsingBarWidth  = 0;
		int nUsingBarHeight = 0;  
		if ( asw_world_usingbars.GetBool() && bMarineOnScreen && pLocalMarine != pMarine && GetUsingFraction( pMarine ) > 0 )
		{
			nUsingBarWidth  = GetUsingBarMaxWidth();
			nUsingBarHeight = GetUsingBarMaxHeight();
		}

		// compute the height and width of the marine's name.
		const vgui::HFont nMarineFont = bMarineOnScreen ? m_hMarineNameFont : m_hSmallMarineNameFont;

		int nMarineNameWidth = 0, nMarineNameHeight = 0;
		if ( asw_marine_names.GetBool() || asw_class_names.GetBool() )
		{
			g_pMatSystemSurface->GetTextSize( nMarineFont, wszMarineName, nMarineNameWidth, nMarineNameHeight );
		}

		// compute the height and width of the player's name. this draws only for 
		// onscreen marines.
		int nPlayerNameWidth = 0;
		int nPlayerNameHeight = 0;
		if ( bShowPlayerName )
		{
			nPlayerNameWidth  = g_pMatSystemSurface->DrawTextLen( m_hPlayerNameFont, playername );
			nPlayerNameHeight = vgui::surface()->GetFontTall(m_hPlayerNameFont);
		}

		// this is the vertical padding between the arrow and the marine name, or the marine name and the player name
		int nLineSpacing = nMarineNameHeight >> 3;

		// compute the total height of the label box
#define PAD(x) ((x) + isel((x), nLineSpacing, 0))
		int nTotalBoxHeight = PAD( iArrowSize ) +
							  PAD( nHealthBarHeight ) + 
							  PAD( nUsingBarHeight ) + 
							  nMarineNameHeight +
							  PAD( nPlayerNameHeight );
		int nTotalBoxWidth = MAX( MAX( nMarineNameWidth, nPlayerNameWidth ), MAX( iArrowSize, nHealthBarWidth ) );
#undef PAD

		// round the figures *UP* to the nearest multiple of 2
		nTotalBoxHeight = RoundUpToPowerOfTwo<1>(nTotalBoxHeight); // ( nTotalBoxHeight & 1 ) ? nTotalBoxHeight + 1 : nTotalBoxHeight;
		nTotalBoxWidth  = RoundUpToPowerOfTwo<1>(nTotalBoxWidth);  // ( nTotalBoxWidth  & 1 ) ? nTotalBoxWidth  + 1 : nTotalBoxWidth ;
		Assert( nTotalBoxHeight < nMaxY );
		Assert( nTotalBoxWidth < nMaxX );
		
		// now, determine where to draw the box. we would like it to be centered on the marine,
		// but if necessary we'll push it in from the sides 
		int nBoxCenterX = screenPos.x;
		int nBoxCenterY = screenPos.y + nTotalBoxHeight/2;

		// if off to the left, push to the right
		if ( nBoxCenterX - ( nTotalBoxWidth / 2 ) < nMinX )
		{
			nBoxCenterX -= nBoxCenterX - ( nTotalBoxWidth / 2 ) - nMinX;
		}
		else if ( nBoxCenterX + ( nTotalBoxWidth / 2 ) >= nMaxX )
			// if off to the right, push to the left
		{
			nBoxCenterX -= nBoxCenterX + ( nTotalBoxWidth / 2 ) - nMaxX;
		}

		// if too high, push down
		if ( nBoxCenterY - ( nTotalBoxHeight / 2 ) < nMinY )
		{
			nBoxCenterY -= nBoxCenterY - ( nTotalBoxHeight / 2 ) - nMinY;
		}
		else if ( nBoxCenterY + ( nTotalBoxHeight / 2 ) > nMaxY )
		{	// if too high, push up
			nBoxCenterY -= nBoxCenterY + ( nTotalBoxHeight / 2 ) - nMaxY;
		}

		// compute the top left, top right, bot left, and bot right coords for convenience
		// int nBoxLeftExtent  = nBoxCenterX - ( nTotalBoxWidth  / 2 );
		// int nBoxRightExtent = nBoxCenterX + ( nTotalBoxWidth  / 2 );
		int nBoxTopExtent   = nBoxCenterY - ( nTotalBoxHeight / 2 );
		// int nBoxBotExtent   = nBoxCenterY + ( nTotalBoxHeight / 2 );

			/////////////////////////////// 
			// now draw from top to bottom
			///////////////////////////////
		int nCursorY = nBoxTopExtent;
		if ( iArrowSize > 0 )
		{
			int iArrowHalfSize = iArrowSize / 2;
			// draw a red pointing, potentially blinking, arrow
			Vector vecFacing(screenPos.x - (ScreenWidth() * 0.5f), screenPos.y - (ScreenHeight() * 0.5f), 0);
			float fFacingYaw = -UTIL_VecToYaw(vecFacing);
			Vector2D vArrowCenter( nBoxCenterX , nCursorY + iArrowHalfSize );

			Vector vecCornerTL(-iArrowHalfSize, -iArrowHalfSize, 0);
			Vector vecCornerTR(iArrowHalfSize, -iArrowHalfSize, 0);
			Vector vecCornerBR(iArrowHalfSize, iArrowHalfSize, 0);
			Vector vecCornerBL(-iArrowHalfSize, iArrowHalfSize, 0);
			Vector vecCornerTL_rotated, vecCornerTR_rotated, vecCornerBL_rotated, vecCornerBR_rotated;

			// rotate it by our facing yaw
			QAngle angFacing(0, -fFacingYaw, 0);
			VectorRotate(vecCornerTL, angFacing, vecCornerTL_rotated);
			VectorRotate(vecCornerTR, angFacing, vecCornerTR_rotated);
			VectorRotate(vecCornerBR, angFacing, vecCornerBR_rotated);
			VectorRotate(vecCornerBL, angFacing, vecCornerBL_rotated);

			// if the pointee marine is KO'd, make the arrow blink.
			if ( bMarineIsKnockedOut )
			{
				surface()->DrawSetColor( fmod( gpGlobals->curtime , 0.5f ) <= 0.25f ? Color(255,0,0,255) : Color(0,0,0,0) );
			}
			else 
			{
				surface()->DrawSetColor( Color(131,151,160,255) );
			}

			surface()->DrawSetTexture(m_nMarinePointerTexture);

			Vertex_t points[4] = 
			{ 
				Vertex_t( Vector2D(vArrowCenter.x + vecCornerTL_rotated.x, vArrowCenter.y + vecCornerTL_rotated.y), 
						  Vector2D(0,0) ), 
				Vertex_t( Vector2D(vArrowCenter.x + vecCornerTR_rotated.x, vArrowCenter.y + vecCornerTR_rotated.y), 
						  Vector2D(1,0) ), 
				Vertex_t( Vector2D(vArrowCenter.x + vecCornerBR_rotated.x, vArrowCenter.y + vecCornerBR_rotated.y), 
						  Vector2D(1,1) ), 
				Vertex_t( Vector2D(vArrowCenter.x + vecCornerBL_rotated.x, vArrowCenter.y + vecCornerBL_rotated.y), 
						  Vector2D(0,1) ) 
			}; 
			surface()->DrawTexturedPolygon( 4, points );

			// if the pointee is KO'd, also composite the skull texture on top of the arrow
			if ( bMarineIsKnockedOut )
			{

				Vertex_t unrotatedpoints[4] = 
				{ 
					Vertex_t( Vector2D(vArrowCenter.x + vecCornerTL.x * 0.5f, vArrowCenter.y + vecCornerTL.y * 0.5f), 
							  Vector2D(0,0) ), 
					Vertex_t( Vector2D(vArrowCenter.x + vecCornerTR.x * 0.5f, vArrowCenter.y + vecCornerTR.y * 0.5f), 
							  Vector2D(1,0) ), 
					Vertex_t( Vector2D(vArrowCenter.x + vecCornerBR.x * 0.5f, vArrowCenter.y + vecCornerBR.y * 0.5f), 
							  Vector2D(1,1) ), 
					Vertex_t( Vector2D(vArrowCenter.x + vecCornerBL.x * 0.5f, vArrowCenter.y + vecCornerBL.y * 0.5f), 
							  Vector2D(0,1) ) 
				}; 

				surface()->DrawSetColor( Color(255,255,255,255) );
				surface()->DrawSetTexture(m_nMarinePointerSnatchedTexture);
				surface()->DrawTexturedPolygon( 4, unrotatedpoints );
			}

			nCursorY += iArrowSize + nLineSpacing;
		}

		// draw the marine name
		/* // DEPRECATED -- the real technique is the stanza below
		if ( asw_marine_names.GetBool() || asw_class_names.GetBool() )
		{
			Assert( nMarineNameWidth > 0 );
			{
				int nTextPosX = nBoxCenterX - (nMarineNameWidth/2) ;	// centre it on the x

				// drop shadow
				vgui::surface()->DrawSetTextFont( nMarineFont );
				vgui::surface()->DrawSetTextColor( 0, 0, 0, 200 );
				vgui::surface()->DrawSetTextPos( nTextPosX+1, nCursorY+1 );
				vgui::surface()->DrawPrintText( wszMarineName, Q_wcslen( wszMarineName ) );

				// actual text
				vgui::surface()->DrawSetTextColor( nMarineTextColor.r(), nMarineTextColor.g(), nMarineTextColor.b(), 200 );
				vgui::surface()->DrawSetTextPos( nTextPosX, nCursorY );
				vgui::surface()->DrawPrintText( wszMarineName, Q_wcslen( wszMarineName ) );

				// advance cursor
				nCursorY += nMarineNameHeight + nLineSpacing;
			}
		}
		*/

		// draw the marine name
		if ( nPlayerNameWidth > 0 )
		{
			int nTextPosX = nBoxCenterX - (nPlayerNameWidth/2) ;	// centre it on the x

			//drop shadow
			g_pMatSystemSurface->DrawColoredText(m_hPlayerNameFont, nTextPosX+1, nCursorY+1, 
				0, 0, 0, 200, 
				playername );
			// actual text
			g_pMatSystemSurface->DrawColoredText(m_hPlayerNameFont, nTextPosX, nCursorY, 
				nMarineTextColor.r(), nMarineTextColor.g(), nMarineTextColor.b(), 200, 
				playername );

			// advance cursor
			nCursorY += nPlayerNameHeight + MAX( nLineSpacing, YRES(2) );
		}

		// draw the talk icon to the left of the name
		if ( !asw_voice_side_icon.GetBool() )
			PaintTalkingIcon( pMarine, nBoxCenterX - (nPlayerNameWidth/2) - (GetTalkingIconSize() + YRES(1)), nCursorY - (GetTalkingIconSize()*0.75) );

		// draw the health bar
		if ( nHealthBarHeight > 0 )
		{
			PaintHealthBar( pMarine, nBoxCenterX, nCursorY, bMarineOnScreen );
			nCursorY += nHealthBarHeight + nLineSpacing;
		}

		C_ASW_Weapon *pWeapon = pMarine->GetActiveASWWeapon();
		if ( !pWeapon )
			return;

		// draw the reload bar
		if ( local->GetMarine() == pMarine && pWeapon && pWeapon->IsReloading() && asw_active_reload_enabled.GetBool() )
		{
			PaintReloadBar( pWeapon, nBoxCenterX, nCursorY );
			nCursorY += nHealthBarHeight + nLineSpacing;
		}

		// draw the using bar
		if ( nUsingBarHeight > 0 )
		{
			PaintUsingBar( pMarine, nBoxCenterX, nCursorY );
			nCursorY += nUsingBarHeight + nLineSpacing;
		}

	}
	else 
	{
		//AssertMsg1( false, "debugoverlay->ScreenPosition(MarinePos-Vec(0,10,0),screenPos) returned %d", debugoverlay->ScreenPosition( MarinePos - Vector(0,10,0), screenPos ) );
	}
}

#define PORTRAIT_SIZE (80.0f * ( ScreenHeight() / 576.0f ) * 0.6f)


float CASWHud3DMarineNames::GetHealthBarMaxWidth( bool bKnockedOut )	const
{
	if ( bKnockedOut )
	{
		return PORTRAIT_SIZE * 1.5f;
	}
	return PORTRAIT_SIZE;
}
float CASWHud3DMarineNames::GetHealthBarMaxHeight( bool bKnockedOut )	const
{
	if ( bKnockedOut )
	{
		return 12.0f * ( ScreenHeight() / 576.0f ) * 0.6f;
	}
	return 8.0f * ( ScreenHeight() / 576.0f ) * 0.6f;
}

float CASWHud3DMarineNames::GetClassIconSize( bool bOnScreen )
{
	if ( bOnScreen )
		return 0;

	return YRES( 14 );
}

float CASWHud3DMarineNames::GetTalkingIconSize()
{
	return YRES( 14 );
}

bool CASWHud3DMarineNames::PaintHealthBar( C_ASW_Marine *pMarine, float xPos, float yPos, bool bOnScreen )
{
	if ( !pMarine || !pMarine->GetMarineResource() )
		return false;

	// check if the med satchel is out and if we are highlighting another marine
	bool bIsHighlightingMarine = false;
	C_ASW_Weapon_Medical_Satchel *pMedSatchel = NULL;
	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( pPlayer && pPlayer->GetMarine() )
	{
		pMedSatchel = dynamic_cast<C_ASW_Weapon_Medical_Satchel*>(pPlayer->GetMarine()->GetActiveASWWeapon());
		if ( pMedSatchel )
		{
			C_ASW_Marine *pHighlightMarine = dynamic_cast<C_ASW_Marine*>( ASWInput()->GetHighlightEntity() );
			if ( pMarine == pHighlightMarine )
				bIsHighlightingMarine = true;
		}	
	}

	int portrait_size = GetHealthBarMaxWidth( pMarine->m_bKnockedOut );
	int class_icon_size = GetClassIconSize( bOnScreen );
	int bar_height = GetHealthBarMaxHeight( pMarine->m_bKnockedOut );

	int buffer = YRES( 2 );
	int overall_width = portrait_size + buffer + class_icon_size;
	xPos = xPos - ( ( overall_width ) * 0.5f );

	// paint class icon next to health bar	
	int nClassIcon = -1;
	switch( pMarine->GetMarineProfile()->GetMarineClass() )
	{
		case MARINE_CLASS_NCO: nClassIcon = m_nOfficerClassIcon; break;
		case MARINE_CLASS_SPECIAL_WEAPONS: nClassIcon = m_nSWClassIcon; break;
		case MARINE_CLASS_MEDIC: nClassIcon = m_nMedicClassIcon; break;
		case MARINE_CLASS_TECH: nClassIcon = m_nTechClassIcon; break;
	}
	if ( nClassIcon != -1 && !bOnScreen )
	{
		vgui::surface()->DrawSetColor( Color( 255, 255, 255, 255 ) );
		vgui::surface()->DrawSetTexture( nClassIcon );
		vgui::surface()->DrawTexturedRect( xPos, yPos, xPos + class_icon_size, yPos + class_icon_size );
	}
	else
	{
		class_icon_size = 0;
	}

	// if we have the medsatchel out, draw the healthbar bigger
	if ( pMedSatchel && class_icon_size > 0 )
		bar_height *= 2;

	xPos += class_icon_size + buffer;
	yPos += ( class_icon_size - bar_height ) * 0.5f;
	
	int portrait_x = xPos;

	// draw health bar
	int bar_y = yPos;	
	int bar_y2 = bar_y + bar_height;
	float fHealth = pMarine->GetMarineResource()->GetHealthPercent();
	if (pMarine->GetMarineResource()->m_bHealthHalved)		// if he was wounded from the last mission, halve the size of his health bar
	{
		fHealth *= 0.5f;
	}

	if ( pMarine->m_bKnockedOut || pMarine->IsInfested() )
	{
		float flDevourTotalTime = pMarine->GetDevourEndTime() - pMarine->GetDevourStartTime();
		float flDevourCurrentTime = gpGlobals->curtime - pMarine->GetDevourStartTime();
		fHealth = 1.0f - clamp( flDevourCurrentTime / flDevourTotalTime, 0.0f, 1.0f );
	}
	int health_pixels = (portrait_size * fHealth);

	if (fHealth > 0 && health_pixels <= 0)
		health_pixels = 1;
	int bar_x2 = portrait_x + health_pixels;

	// white background
	vgui::surface()->DrawSetColor( Color( 255, 255, 255, 128 ) );
	vgui::surface()->DrawFilledRect( portrait_x - 1, bar_y - 1, portrait_x + portrait_size + 1, bar_y2 + 1 );

	// if he's wounded, draw a grey part
	if ( pMarine->GetMarineResource()->m_bHealthHalved )
	{
		vgui::surface()->DrawSetTexture(m_nWhiteTexture);
		vgui::surface()->DrawSetColor(Color(128,128,128,255));
		vgui::surface()->DrawTexturedRect(portrait_x + (portrait_size * 0.5f), bar_y, portrait_x + portrait_size, bar_y2);
	}

	// colored part
	Color rgbaBarBrightColor = Color(0,150,150,255);
	Color rgbaBarDarkColor = Color(0,75,75,255);

	if ( fHealth < 0.5f )
	{
		rgbaBarBrightColor = Color(200,50,0,255);
		rgbaBarDarkColor = Color(100,25,0,255);
	}
	if ( pMarine->m_bKnockedOut || pMarine->IsInfested()  )
	{
		float flFlash = 0.75f + 0.25f * sin( gpGlobals->curtime * 4.0f );
		rgbaBarBrightColor = Color( 255 * flFlash, 0,0,255 );
		rgbaBarDarkColor = Color( 64 * flFlash, 0,0,255 );
	}

	vgui::surface()->DrawSetColor(rgbaBarBrightColor);
	vgui::surface()->DrawSetTexture(m_nHorizHealthBar);
	vgui::Vertex_t hPoints[4] = 
	{ 
		vgui::Vertex_t( Vector2D(portrait_x, bar_y),	Vector2D(0,0) ), 
		vgui::Vertex_t( Vector2D(bar_x2, bar_y),		Vector2D(fHealth,0) ), 
		vgui::Vertex_t( Vector2D(bar_x2, bar_y2),		Vector2D(fHealth,1) ), 
		vgui::Vertex_t( Vector2D(portrait_x, bar_y2),	Vector2D(0,1) )
	}; 
	vgui::surface()->DrawTexturedPolygon( 4, hPoints );

	vgui::surface()->DrawSetColor(rgbaBarDarkColor);
	vgui::surface()->DrawSetTexture(m_nHorizHealthBar);
	vgui::Vertex_t hRemainingPoints[4] = 
	{ 
		vgui::Vertex_t( Vector2D(bar_x2, bar_y),	Vector2D(fHealth,0) ), 
		vgui::Vertex_t( Vector2D(portrait_x + portrait_size, bar_y),		Vector2D(1,0) ), 
		vgui::Vertex_t( Vector2D(portrait_x + portrait_size, bar_y2),		Vector2D(1,1) ), 
		vgui::Vertex_t( Vector2D(bar_x2, bar_y2),	Vector2D(fHealth,1) )
	}; 
	vgui::surface()->DrawTexturedPolygon( 4, hRemainingPoints );

	// draw hurt over the top
	if ( m_nWhiteTexture != -1 && pMarine->GetMarineResource()->GetHurtPulse() > 0 )
	{
		rgbaBarBrightColor[3] *= pMarine->GetMarineResource()->GetHurtPulse();
		vgui::surface()->DrawSetColor( rgbaBarBrightColor );
		vgui::surface()->DrawSetTexture( m_nWhiteTexture );
		vgui::surface()->DrawTexturedPolygon( 4, hPoints );
	}

	// draw a green bit at the end of the health bar if he's infested
	if (pMarine->GetMarineResource()->IsInfested())
	{
		float fInfestPercent = pMarine->GetMarineResource()->GetInfestedPercent();
		if ( fInfestPercent > fHealth )
			fInfestPercent = fHealth;
		vgui::surface()->DrawSetTexture(m_nWhiteTexture);
		vgui::surface()->DrawSetColor(Color(0,255,0,255));
		int fOffset = (fHealth - fInfestPercent) * portrait_size;			
		vgui::surface()->DrawTexturedRect(portrait_x + fOffset, bar_y, bar_x2, bar_y2);			
		vgui::surface()->DrawSetColor(Color(255,255,255,255));
	}

	// if we have the medsatchel out, draw and show the health text
	if ( pMedSatchel && class_icon_size > 0 )
	{
		// if we're a medic and we're highlighting this guy, draw a pulsing green bar 
		// over top that shows how much we're going to heal them
		if ( bIsHighlightingMarine && !pMarine->m_bSlowHeal && pMedSatchel->HasAmmo() )
		{			
			float flAlphaPulse = sinf( gpGlobals->curtime * 7.0f ) * 32.0f;
			Color healColor = Color(0,255,10.0f + flAlphaPulse,210.0f + flAlphaPulse);
			Color healColor2 = Color(0,255,10.0f + flAlphaPulse,64.0f + flAlphaPulse);

			int nHealAmount = pMedSatchel->GetHealAmount();
			float flNewHealth = clamp( (pMarine->GetHealth()+nHealAmount) / float(pMarine->GetMaxHealth()), 0.0f, 1.0f);

			int new_health_pixels = (portrait_size * flNewHealth);
			int bar_x2_heal = portrait_x + new_health_pixels;

			vgui::surface()->DrawSetColor(healColor);
			vgui::surface()->DrawSetTexture(m_nHorizHealthBar);
			vgui::Vertex_t hHealPoints[4] = 
			{ 
				vgui::Vertex_t( Vector2D(bar_x2, bar_y),	Vector2D(0,0) ), 
				vgui::Vertex_t( Vector2D(bar_x2_heal, bar_y),		Vector2D(fHealth,0) ), 
				vgui::Vertex_t( Vector2D(bar_x2_heal, bar_y2),		Vector2D(fHealth,1) ), 
				vgui::Vertex_t( Vector2D(bar_x2, bar_y2),	Vector2D(0,1) )
			}; 
			vgui::surface()->DrawTexturedPolygon( 4, hHealPoints );				
		}

		// now show the actual health text when we have our medsatchel out
		// get the health text
		char szHealthText[32];
		Q_snprintf( szHealthText, sizeof(szHealthText) - 1, "%d / %d", pMarine->GetHealth(), pMarine->GetMaxHealth() );
		wchar_t wszHealthText[ 32 ];
		g_pVGuiLocalize->ConvertANSIToUnicode( szHealthText, wszHealthText, sizeof( wszHealthText ) );

		int yTextPos = yPos;
		// text
		vgui::surface()->DrawSetTextFont( m_hMarineHealthFont );
		vgui::surface()->DrawSetTextColor( 255, 255, 255, 200 );
		vgui::surface()->DrawSetTextPos( (xPos+2), yTextPos );
		vgui::surface()->DrawPrintText( wszHealthText, Q_wcslen( wszHealthText ) );
	}

	return true;
}

// find if our marine is using something
float CASWHud3DMarineNames::GetUsingFraction( C_ASW_Marine *pMarine )
{
	if ( !pMarine || !pMarine->GetMarineResource() )
		return 0;

	if (!pMarine->m_hUsingEntity.Get())
	{
		if (pMarine->GetMarineResource()->m_hWeldingDoor.Get())
		{
			if (pMarine->GetMarineResource()->IsFiring())
				return pMarine->GetMarineResource()->m_hWeldingDoor->GetSealAmount();
		}
		return 0;
	}

	IASW_Client_Usable_Entity* pUsable = dynamic_cast<IASW_Client_Usable_Entity*>(pMarine->m_hUsingEntity.Get());
	if (!pUsable)
		return 0;

	ASWUseAction action;
	if (!pUsable->GetUseAction(action, pMarine))
		return 0;

	return action.fProgress;
}


float CASWHud3DMarineNames::GetUsingBarMaxWidth()	const
{
	return PORTRAIT_SIZE;
}
float CASWHud3DMarineNames::GetUsingBarMaxHeight()	const
{
	return 7.0f * ( ScreenHeight() / 576.0f ) * 0.6f;
}

bool CASWHud3DMarineNames::PaintUsingBar( C_ASW_Marine *pMarine, float xPos, float yPos )
{
	if ( !pMarine || !pMarine->GetMarineResource() )
		return false;

	float fScale = ( ScreenHeight() / 576.0f ) * 0.6f;
	int portrait_size = GetUsingBarMaxWidth();
	xPos -= PORTRAIT_SIZE * 0.5f;
	int portrait_x = xPos;
	int portrait_y = yPos;

	vgui::surface()->DrawSetColor(Color(255,255,255,255));
	// draw black back
	vgui::surface()->DrawSetTexture(m_nBlackBarTexture);

	// draw health bar
	int bar_y = portrait_y + (2 * fScale);
	int bar_height = GetUsingBarMaxHeight();
	int bar_y2 = bar_y + bar_height;
	float fFraction = GetUsingFraction( pMarine );
	if ( fFraction <= 0 )
		return false;
	int using_pixels = (portrait_size * fFraction);

	if (fFraction > 0 && using_pixels <= 0)
		using_pixels = 1;
	int bar_x2 = portrait_x + using_pixels;
	int border = YRES(1);
	// black part first
	vgui::surface()->DrawTexturedRect(portrait_x - border, bar_y - border, portrait_x + portrait_size + border * 2, bar_y2 + border * 2);

	// red part
	vgui::surface()->DrawSetTexture(m_nVertAmmoBar);
	vgui::Vertex_t hpoints[4] = 
	{ 
		vgui::Vertex_t( Vector2D(portrait_x, bar_y),	Vector2D(0,0) ), 
		vgui::Vertex_t( Vector2D(bar_x2, bar_y),		Vector2D(fFraction,0) ), 
		vgui::Vertex_t( Vector2D(bar_x2, bar_y2),		Vector2D(fFraction,1) ), 
		vgui::Vertex_t( Vector2D(portrait_x, bar_y2),	Vector2D(0,1) )
	}; 
	vgui::surface()->DrawTexturedPolygon( 4, hpoints );

	return true;
}

bool CASWHud3DMarineNames::PaintReloadBar( C_ASW_Weapon *pWeapon, float xPos, float yPos )
{
	if ( !pWeapon )
		return false;

	bool bFailure = pWeapon->m_bActiveReloadFailure;
	bool bSuccess = pWeapon->m_bActiveReloadSuccess;

	float flBGAlpha = 255.0f;
	Color colorBG =		Color( 32, 32, 32, flBGAlpha );
	Color colorWindow =	Color( 170, 170, 170, 255 );
	Color colorBar =	Color( 255, 255, 255, 128 );
	float flAlphaFade = 1.0f;

	int class_icon_size = GetClassIconSize( true );
	int t = GetHealthBarMaxHeight( false );
	int w = GetHealthBarMaxWidth( false );

	int iGap = YRES( 2 );
	int overall_width = w + iGap + class_icon_size;

	xPos += class_icon_size + iGap;
	yPos += ( class_icon_size - t ) * 0.5f;

	int iYPos = yPos;
	xPos = xPos - ( ( overall_width ) * 0.5f );
	int iXPos = xPos;
	
	

	float fStart = pWeapon->m_fReloadStart;
	if ( !bFailure && !bSuccess )
	{
		m_flLastNextAttack = pWeapon->m_flNextPrimaryAttack;
	}

	float fTotalTime = m_flLastNextAttack - fStart;
	if (fTotalTime <= 0)
		fTotalTime = 0.1f;

	if ( !bFailure && !bSuccess )
	{
		m_flLastReloadProgress = pWeapon->m_fReloadProgress;
		m_flLastActiveReloadStart = ((pWeapon->m_fFastReloadStart - fStart) / fTotalTime)+0.015f;
		m_flLastActiveReloadEnd = ((pWeapon->m_fFastReloadEnd - fStart) / fTotalTime)-0.015f;
	}
	//Msg( "C: %f - %f - %f Reload Progress = %f\n", gpGlobals->curtime, fFastStart, fFastEnd, flProgress );

	if ( bFailure )
	{
		flBGAlpha = 255.0f;
		if ( pWeapon->m_fReloadProgress > 0.75f )
			flAlphaFade = (1.0f - pWeapon->m_fReloadProgress) / 0.25f;

		colorBG = Color( 128, 32, 16, flBGAlpha * flAlphaFade );
		colorWindow = Color( 200, 128, 128, 250 * flAlphaFade );
		colorBar =	Color( 255, 255, 255, 128 * flAlphaFade  );
	}
	else if ( bSuccess )
	{
		flAlphaFade = 1.0f - pWeapon->m_fReloadProgress;
		colorBG = Color( 170, 170, 170, flBGAlpha * flAlphaFade );
		colorWindow = Color( 190, 220, 190, 255 * flAlphaFade );
		colorBar =	Color( 255, 255, 255, 128 * flAlphaFade  );
	}

	// white border
	vgui::surface()->DrawSetColor( colorBar );
	vgui::surface()->DrawFilledRect( iXPos - 1, iYPos - 1, iXPos + w + 1, iYPos+t + 1 );

	// draw the BG first
	vgui::surface()->DrawSetColor(colorBG);
	vgui::surface()->DrawSetTexture(m_nActiveReloadBarBG);
	vgui::Vertex_t bgpoints[4] = 
	{ 
		vgui::Vertex_t( Vector2D(iXPos,				iYPos),				Vector2D(0, 0) ), 
		vgui::Vertex_t( Vector2D(iXPos+w,			iYPos),				Vector2D(1, 0) ),
		vgui::Vertex_t( Vector2D(iXPos+w,			iYPos+t),			Vector2D(1, 1) ), 
		vgui::Vertex_t( Vector2D(iXPos,				iYPos+t),			Vector2D(0, 1) )
	}; 
	vgui::surface()->DrawTexturedPolygon( 4, bgpoints );

	// then the charging bar
	vgui::surface()->DrawSetColor(colorWindow);
	vgui::surface()->DrawSetTexture(m_nHorizHealthBar);
	vgui::Vertex_t chargepoints[4] = 
	{ 
		vgui::Vertex_t( Vector2D(iXPos+w*m_flLastActiveReloadStart,		iYPos+1),		Vector2D(m_flLastActiveReloadStart, 0) ), 
		vgui::Vertex_t( Vector2D(iXPos+w*m_flLastActiveReloadEnd,		iYPos+1),		Vector2D(m_flLastActiveReloadEnd, 0) ), 
		vgui::Vertex_t( Vector2D(iXPos+w*m_flLastActiveReloadEnd,		iYPos+t-1),		Vector2D(m_flLastActiveReloadEnd, 1) ), 
		vgui::Vertex_t( Vector2D(iXPos+w*m_flLastActiveReloadStart,		iYPos+t-1),		Vector2D(m_flLastActiveReloadStart, 1) )
	}; 
	vgui::surface()->DrawTexturedPolygon( 4, chargepoints );

	// now the delay bar
	vgui::surface()->DrawSetColor(colorBar);
	vgui::surface()->DrawSetTexture(m_nWhiteTexture);
	vgui::Vertex_t delaypoints[4] = 
	{ 
		vgui::Vertex_t( Vector2D(iXPos+w*(MAX(m_flLastReloadProgress-0.01f,0)),		iYPos),			Vector2D( MAX(m_flLastReloadProgress-0.02f,0), 0 ) ), 
		vgui::Vertex_t( Vector2D(iXPos+w*(MAX(m_flLastReloadProgress+0.01f,0)),		iYPos),			Vector2D( m_flLastReloadProgress, 0) ), 
		vgui::Vertex_t( Vector2D(iXPos+w*(MAX(m_flLastReloadProgress+0.01f,0)),		iYPos+t),		Vector2D( m_flLastReloadProgress, 0) ), 
		vgui::Vertex_t( Vector2D(iXPos+w*(MAX(m_flLastReloadProgress-0.01f,0)),		iYPos+t),		Vector2D( MAX(m_flLastReloadProgress-0.02f,0), 0 ) )
	}; 
	vgui::surface()->DrawTexturedPolygon( 4, delaypoints );

///////////
	return true;
}

bool CASWHud3DMarineNames::PaintGenericBar( Vector vWorldPos, float flProgress, Color rgbaBarColor, float flSizeMultiplier, const Vector2D &offset )
{
	Vector screenPos;

	const int nMaxX = ScreenWidth() - 150;
	const int nMaxY = ScreenHeight() - 100;
	debugoverlay->ScreenPosition( vWorldPos - Vector(0,10,0), screenPos );
	if ( screenPos.x < 0 || screenPos.x > nMaxX || screenPos.y < 0 || screenPos.y > nMaxY )
	{
		return false;
	}

	screenPos.x += offset.x;
	screenPos.y += offset.y;

	float fScale = ( ScreenHeight() / 576.0f ) * 0.6f;
	int portrait_size = GetUsingBarMaxWidth() * flSizeMultiplier;
	screenPos.x -= PORTRAIT_SIZE * 0.5f;
	int portrait_x = screenPos.x;
	int portrait_y = screenPos.y;

	// draw health bar
	int bar_y = portrait_y + (2 * fScale);
	int bar_height = GetUsingBarMaxHeight() * flSizeMultiplier;
	int bar_y2 = bar_y + bar_height;
	if ( flProgress <= 0 )
		return false;
	int using_pixels = (portrait_size * flProgress);

	if ( flProgress > 0 && using_pixels <= 0 )
		using_pixels = 1;
	int bar_x2 = portrait_x + using_pixels;
	int border = YRES(1);

	// black part first
	vgui::surface()->DrawSetColor( Color( 255, 255, 255, rgbaBarColor.a() ) );
	vgui::surface()->DrawSetTexture( m_nBlackBarTexture );
	vgui::surface()->DrawTexturedRect( portrait_x - border, bar_y - border, portrait_x + portrait_size + border * 2, bar_y2 + border * 2 );

	// red part
	vgui::surface()->DrawSetColor( rgbaBarColor );
	vgui::surface()->DrawSetTexture( m_nVertAmmoBar );
	vgui::Vertex_t hpoints[4] = 
	{ 
		vgui::Vertex_t( Vector2D(portrait_x, bar_y),	Vector2D(0,0) ), 
		vgui::Vertex_t( Vector2D(bar_x2, bar_y),		Vector2D(flProgress,0) ), 
		vgui::Vertex_t( Vector2D(bar_x2, bar_y2),		Vector2D(flProgress,1) ), 
		vgui::Vertex_t( Vector2D(portrait_x, bar_y2),	Vector2D(0,1) )
	}; 
	vgui::surface()->DrawTexturedPolygon( 4, hpoints );

	return true;
}

bool CASWHud3DMarineNames::PaintGenericText( Vector vWorldPos, char *pText, Color vTextColor, float flSizeMultiplier, const Vector2D &offset  )
{
	Vector screenPos;

	const int nMaxX = ScreenWidth() - 150;
	const int nMaxY = ScreenHeight() - 100;
	debugoverlay->ScreenPosition( vWorldPos - Vector(0,10,0), screenPos );
	if ( screenPos.x < 0 || screenPos.x > nMaxX || screenPos.y < 0 || screenPos.y > nMaxY )
	{
		return false;
	}
	
	// work around error in design of IMatSystemSurface
	int nTextWidth = g_pMatSystemSurface->DrawTextLen( m_hPlayerNameFont, pText );
	int nTextHeight = vgui::surface()->GetFontTall(m_hPlayerNameFont);

	screenPos.x += offset.x;
	screenPos.y += offset.y * nTextHeight;

	// g_pMatSystemSurface->GetTextSize( nMarineFont, UNICODE VERSION OF pText, nMarineNameWidth, nMarineNameHeight );

	int nTextPosX = screenPos.x - (nTextWidth/2) ;	// centre it on the x,y
	int nTextPosY = screenPos.y - (nTextHeight/2);

	//drop shadow
	g_pMatSystemSurface->DrawColoredText(m_hPlayerNameFont, nTextPosX+1, nTextPosY+1, 
		0, 0, 0, 200, 
		pText );
	// actual text
	g_pMatSystemSurface->DrawColoredText(m_hPlayerNameFont, nTextPosX, nTextPosY, 
		vTextColor.r(), vTextColor.g(), vTextColor.b(), 200, 
		pText );

	return true;
}

extern void ASW_GetLineCircle(int index, float &alien_x, float &alien_y, float &alien_radius, float &marine_x, float &marine_y, Vector2D &LineDir, int &iCol);
void CASWHud3DMarineNames::PaintAimingDebug()
{
	vgui::surface()->DrawSetColor(Color(255,255,255,192));
	for ( int i = 0; i < 25; i++ )
	{
		float alien_x, alien_y, alien_radius, marine_x, marine_y;
		int col;
		Vector2D Line;
		ASW_GetLineCircle(i, alien_x, alien_y, alien_radius, marine_x, marine_y, Line, col);
		if (alien_radius != 0)
		{
			if (col == 0)
				g_pMatSystemSurface->DrawColoredCircle(alien_x, alien_y, alien_radius, 255, 0, 0, 255);
			else
				g_pMatSystemSurface->DrawColoredCircle(alien_x, alien_y, alien_radius, 255, 255, 255, 255);
			//g_pMatSystemSurface->DrawColoredCircle(marine_x, marine_y, alien_radius, 255, 0, 0, 255);
			vgui::surface()->DrawLine(marine_x, marine_y, marine_x + Line.x * 100, marine_y + Line.y * 100);
		}	
	}
}


void CASWHud3DMarineNames::UpdateHealthTooltip()
{
	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer)
	{
		if (pPlayer->GetMarine() && dynamic_cast<C_ASW_Weapon_Medical_Satchel*>(pPlayer->GetMarine()->GetActiveASWWeapon()))
		{			
			C_ASW_Marine* pHealMarine = dynamic_cast<C_ASW_Marine*>( ASWInput()->GetHighlightEntity() );
			SetHealthMarine(pHealMarine);
		}
		else
		{
			SetHealthMarine(NULL);
		}		
	}
	// fade in/out as the marine changes
	if (m_bHealthQueuedMarine)
	{
		// if we have a marine queued up, we better fade out
		m_fHealthAlpha -= gpGlobals->frametime * 5;

		if (m_fHealthAlpha <= 0)
		{
			// finished fading out, set our new marine and clear the queued
			//Msg("Put queued marine over: %d\n", m_hHealthQueuedMarine.Get() ? m_hHealthQueuedMarine.Get()->entindex() : 0);
			m_hHealthMarine = m_hHealthQueuedMarine;			
			m_hHealthQueuedMarine = NULL;
			m_bHealthQueuedMarine = false;			
			m_fHealthAlpha = 0;
		}
	}
	else if (m_hHealthMarine.Get())
	{
		// no queue and a valid current, make sure it's shown
		m_fHealthAlpha += gpGlobals->frametime * 5;
		if (m_fHealthAlpha > 1.0f)
			m_fHealthAlpha = 1.0f;
	}
	//Msg("htt: a:%f m:%d q:%d\n", m_fHealthAlpha, m_hHealthMarine.Get() ? m_hHealthMarine.Get()->entindex() : 0,
		//m_hHealthQueuedMarine.Get() ? m_hHealthQueuedMarine.Get()->entindex() : 0);
	
	// check for updating health
	C_ASW_Marine* pMarine = m_hHealthMarine.Get();
	
	// hide the panel if we have no marine to report on
	if (!pMarine && m_fHealthAlpha > 0)
	{
		if (!m_bHealthQueuedMarine)
		{
			m_hHealthQueuedMarine = NULL;
			m_bHealthQueuedMarine = true;	
		}		
	}
}

void CASWHud3DMarineNames::SetHealthMarine(C_ASW_Marine *pMarine)
{
	if (m_hHealthMarine.Get() != pMarine && !(m_bHealthQueuedMarine && pMarine == m_hHealthQueuedMarine.Get()))
	{
		m_hHealthQueuedMarine = pMarine;
		m_bHealthQueuedMarine = true;		
	}
}

static const char* s_FontTestNames[]={
	"Sansman8",
	"Sansman9",
	"Sansman10",
	"Sansman11",
	"Sansman12",
	"Sansman13",
	"Sansman14",
	"Sansman16",
	"Sansman17",
	"Sansman18",
	"Sansman19",
	"Sansman20"
};

void CASWHud3DMarineNames::PaintFontTest()
{
	vgui::IScheme *pScheme = vgui::scheme()->GetIScheme( GetScheme() );
	if (!pScheme)
		return;
	 
	int num_fonts = NELEMS(s_FontTestNames);
	int y = ScreenHeight() * 0.1f;
	int x = ScreenHeight() * 0.3f;
	for (int i=0;i<num_fonts;i++)
	{
		vgui::HFont hFont = pScheme->GetFont(s_FontTestNames[i], false);
		g_pMatSystemSurface->DrawColoredText(hFont, x, y, 255, 255, 
					255, 255, "%s Bastille", s_FontTestNames[i]);
		y += vgui::surface()->GetFontTall(hFont);
	}

	vgui::HFont hFont = pScheme->GetFont("Default");
	g_pMatSystemSurface->DrawColoredText(hFont, x, y, 255, 255, 
				255, 255, "Default Bastille");
	y += vgui::surface()->GetFontTall(hFont);
}

void CASWHud3DMarineNames::PaintTrackedHealth()
{
	for ( int i = 0; i < IHealthTracked::AutoList().Count(); i++ )
	{
		IHealthTracked *pTracked = static_cast< IHealthTracked* >( IHealthTracked::AutoList()[ i ] );
		if ( !pTracked )
			continue;

		pTracked->PaintHealthBar( this );	
	}
}


void CASWHud3DMarineNames::PaintBossHealth()
{
	// find all sentry guns on-screen
	for ( int i = 0; i < IBossAliensAutoList::AutoList().Count(); i++ )
	{
		C_ASW_Alien *pAlien = static_cast< C_ASW_Alien* >( IBossAliensAutoList::AutoList()[ i ] );
		if ( !pAlien || pAlien->IsDormant() || pAlien->GetHealth() <= 0 || !pAlien->IsAlive() || pAlien->IsEffectActive( EF_NODRAW ) )
			continue;

		float flHealth = pAlien->GetHealth() / (float) pAlien->GetMaxHealth();
		flHealth = clamp( flHealth, 0, 1.0f );
		if ( flHealth <= 0 )
			continue;

		Vector screenPos;
		Vector vecWorldPos = pAlien->GetRenderOrigin();

		const int nMaxX = ScreenWidth() - 150;
		const int nMaxY = ScreenHeight() - 100;
		debugoverlay->ScreenPosition( vecWorldPos - Vector(0,10,0), screenPos );
		if ( ( screenPos.x  >= 0 ) && ( screenPos.x <= nMaxX ) &&
			( screenPos.y  >= 0 ) && ( screenPos.y <= nMaxY ) )
		{
			PaintGenericBar( vecWorldPos, flHealth );

			wchar_t wszAlienName[ 128 ];
			g_pVGuiLocalize->ConvertANSIToUnicode( pAlien->GetAlienName(), wszAlienName, sizeof( wszAlienName ) );
			vgui::surface()->DrawSetTextFont( m_hPlayerNameFont );
			vgui::surface()->DrawSetTextColor( 255, 0, 0, 200 );
			int text_wide  = g_pMatSystemSurface->DrawTextLen( m_hPlayerNameFont, (char *) pAlien->GetAlienName() );
			int text_tall = vgui::surface()->GetFontTall( m_hPlayerNameFont );
			int text_x = screenPos.x - ( text_wide / 2 );
			int text_y = screenPos.y + GetUsingBarMaxHeight() + YRES( 3 );
			int text_border = YRES( 2 );

			vgui::surface()->DrawSetColor(Color(255,0,0,255));
			vgui::surface()->DrawSetTexture(m_nBlackBarTexture);
			vgui::surface()->DrawTexturedRect( text_x - text_border, text_y - text_border, text_x + text_wide + text_border * 2, text_y + text_tall + text_border * 2 );

			vgui::surface()->DrawSetTextPos( text_x, text_y );
			vgui::surface()->DrawPrintText( wszAlienName, Q_wcslen( wszAlienName ) );
		}	
	}
}

void CASWHud3DMarineNames::PaintTalkingIcon( C_ASW_Marine *pMarine, float xPos, float yPos )
{
	if ( !pMarine )
		return;

	C_ASW_Player* pPlayer = pMarine->GetCommander();
	if ( !pPlayer )
		return;

	C_ASW_Player *local = C_ASW_Player::GetLocalASWPlayer();
	if (!local)
		return;

	CVoiceStatus *pVoiceMgr = GetClientVoiceMgr();	
	bool bTalking = false;
	float flColorSinR = 0;
	float flColorSinG = 0;
	float flColorSinB = 0;
	float flAlpha = 255;

	int index = pPlayer->entindex();
	if ( pPlayer == local && pVoiceMgr->IsLocalPlayerSpeaking( FirstValidSplitScreenSlot() ) )
	{
		bTalking = true;	

		flColorSinR = 234+(sin( gpGlobals->curtime * 8) + 1) * 10;
		flColorSinG = flColorSinR;
		flColorSinB = 130+(sin( gpGlobals->curtime * 8) + 1) * 60;
	}
	else if ( pVoiceMgr->IsPlayerSpeaking(index) )
	{
		bTalking = true;

		flColorSinR = 170+(sin( gpGlobals->curtime * 8) + 1) * 30;
		flColorSinG = flColorSinR;
		flColorSinB = 210+(sin( gpGlobals->curtime * 8) + 1) * 20;
	}

	if ( m_3DSpeakingList.IsBitSet( index ) || bTalking )
	{
		if ( bTalking )
		{
			m_3DSpeakingList.Set( index, true );
			m_flLastTalkingTime[index-1] = gpGlobals->curtime;
		}
		else
		{
			flColorSinR = 230;
			flColorSinG = 230;
			flColorSinB = 230;
			flAlpha *= clamp( ((m_flLastTalkingTime[index-1]+2.0f) - gpGlobals->curtime)/2.0f, 0.0f, 1.0f );
		}

		if ( flAlpha <= 0 )
		{
			m_3DSpeakingList.Set( index, false );
		}

		int iSize = GetTalkingIconSize();
		vgui::surface()->DrawSetColor( flColorSinR, flColorSinG, flColorSinB, flAlpha );
		vgui::surface()->DrawSetTexture( m_nTalkingIcon );
		vgui::surface()->DrawTexturedRect( xPos, yPos, xPos + iSize, yPos + iSize );
	}
}