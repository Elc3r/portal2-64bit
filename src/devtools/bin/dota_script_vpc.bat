SET dotascriptfile=dota_scripts.vpc

del %dotascriptfile%

ECHO $Configuration	"Release" >> %dotascriptfile%
ECHO { >> %dotascriptfile%
ECHO  		$General >> %dotascriptfile%
ECHO		{ >> %dotascriptfile%
ECHO		} >> %dotascriptfile%
ECHO } >> %dotascriptfile%

ECHO $Project "DotA Scripts" >> %dotascriptfile%
ECHO { >> %dotascriptfile%

lfnfor on

ECHO $File \ >> %dotascriptfile%
for /R %VPROJECT%\scripts\vscripts\ %%f in (*.nut) do echo. 		"%%f" \ >> %dotascriptfile%
for /R %VPROJECT%\scripts\ %%f in (*.txt) do echo. 			"%%f" \ >> %dotascriptfile%
for /R %VPROJECT%\resource\ %%f in (*.txt) do echo. 			"%%f" \ >> %dotascriptfile%
for /R %VPROJECT%\resource\ %%f in (*.res) do echo. 			"%%f" \ >> %dotascriptfile%
ECHO "" >> %dotascriptfile%
ECHO	{ >> %dotascriptfile%
ECHO		$Configuration "Release" { $ExcludedFromBuild "Yes" } >> %dotascriptfile%
ECHO	} >> %dotascriptfile%

ECHO } >> %dotascriptfile%
vpc  %dotascriptfile%
del  %dotascriptfile%

