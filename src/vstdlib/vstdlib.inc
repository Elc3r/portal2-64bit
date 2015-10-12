//-----------------------------------------------------------------------------
//	VSTDLIB.INC
//
//	Project Script
//-----------------------------------------------------------------------------

$Project
{
	$Folder	"Source Files"
	{
		$File	"xbox\___FirstModule.cpp"	[$X360]
		$File	"concommandhash.h"
		$File	"coroutine.cpp"				[!$X360 && !$PS3]
		{
			$Configuration
			{
				$Compiler
				{
					$BasicRuntimeChecks						"Default"
				}
			}
		}
		$File	"cvar.cpp"
		$File	"jobthread.cpp"
		$File	"keyvaluessystem.cpp"
		$File	"processutils.cpp"			[$WINDOWS]
		$File	"processutils_posix.cpp"	[$POSIX]
		$File	"random.cpp"
		$File	"vcover.cpp"
		$File	"eventsystem.cpp"
		$File	"prx.cpp"					[$PS3]
		$File	"prxexport.cpp"		[$PS3]
		$File   "vstrtools.cpp"
	}

	$Folder	"Public Header Files"
	{
		$File	"$SRCDIR\public\vstdlib\cvar.h"
		$File	"$SRCDIR\public\vstdlib\coroutine.h"
		$File	"$SRCDIR\public\vstdlib\jobthread.h"
		$File	"$SRCDIR\public\vstdlib\ikeyvaluessystem.h"
		$File	"$SRCDIR\public\vstdlib\iprocessutils.h"
		$File	"$SRCDIR\public\tier1\mempool.h"
		$File	"$SRCDIR\public\vstdlib\random.h"
		$File	"$SRCDIR\public\vstdlib\vcover.h"
		$File	"$SRCDIR\public\vstdlib\vstdlib.h"
		$File	"$SRCDIR\public\vstdlib\ieventsystem.h"
		$File	"$SRCDIR\public\vstdlib\vstrtools.h"
	}
}
