//========= Copyright 1996-2001, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================

#include <winlite.h>
#undef CreateDialog
#ifdef WIN32
#include <direct.h>
#include <io.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <time.h>

#include "vstdlib/pch_vstdlib.h"
#include "tier0/memdbgoff.h"
#include "vgui_controls/pch_vgui_controls.h"
#include "vgui_controls/frame.h"
#include "tier0/memdbgon.h"

#include "tier3/tier3.h"

// steam3 API
//#include "steam/isteammasterserverupdater.h"
//#include "steam/steam_querypackets.h"
#include "steam/steam_api.h"
#include "steam/isteamuser.h"
#include "steam/isteammatchmaking.h"
#include "steam/isteamfriends.h"

#include "serverbrowser/iserverbrowser.h"
#include "ivguimodule.h"
#include "vgui_controls/controls.h"

#include "netadr.h"
#include "filesystem.h"
#include "proto_oob.h"
#include "modlist.h"
#include "irungameengine.h"

#include "offlinemode.h"

// serverbrowser files

#include "igamelist.h"
#include "serverlistcompare.h"
#include "serverbrowser.h"
#include "vacbannedconnrefuseddialog.h"
#include "dialoggameinfo.h"
#include "servercontextmenu.h"
#include "dialogserverpassword.h"
#include "dialogaddserver.h"

// game list
#include "basegamespage.h"
#include "blacklistedservers.h"
#include "internetgames.h"
#include "favoritegames.h"
#include "spectategames.h"
#include "langames.h"
#include "friendsgames.h"
#include "historygames.h"
#include "spectategames.h"
#include "customgames.h"
#include "serverbrowserdialog.h"
#include "quicklistpanel.h"
#include "vgui_controls/panellistpanel.h"

#pragma warning( disable: 4355 )  //  warning C4355: 'this' : used in base member initializer list

#if defined( STEAM )
#define IsSteam()	true
#else
#define IsSteam()	false
#endif

using namespace vgui;
