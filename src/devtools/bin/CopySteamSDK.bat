@echo off

::
:: Check usage
::

SET SteamDir=%1
SET DestRoot=..\..\..

if !%SteamDir%!==!! (
	echo Usage: %0 SteamDirectory
	echo.
	echo     SteamDirectory should be the local path to the official SDK distribution you want
	echo     to copy from.  It usually ends in 'sdk'.
	goto :end
)
if not exist %SteamDir%\public\steam\steam_api.h (
	echo %SteamDir% doesn't appear to be a valid SDK distribution
	goto :end
)
if not exist ..\..\tier0\tier0.vpc (
	echo This should be run from the src\devtools\bin directory.
	goto :end
)

::
:: Set source paths
::

:: Use this when copying from official distribution.
set SRCDIR_DLL=redistributable_bin
set SRCDIR_LIB_WIN32=redistributable_bin
set SRCDIR_LIB_LINUX32=redistributable_bin\linux32
set SRCDIR_LIB_OSX32=redistributable_bin\osx32

:: Use this when integrating directly from a steam branch.  But this
:: is frowned upon, and you'd better know what you are doing.
::set SRCDIR_DLL=..\client
::set SRCDIR_LIB_WIN32=lib\win32\release
::set SRCDIR_LIB_LINUX32=%SRCDIR_DLL%\linux32
::set SRCDIR_LIB_OSX32=%SRCDIR_DLL%\osx32

::
:: Copy files
::

:: Client Win32 binaries
call :CopyFileSpec %SRCDIR_DLL% tier0_s.dll game\bin
call :CopyFileSpec %SRCDIR_DLL% vstdlib_s.dll game\bin
call :CopyFileSpec %SRCDIR_DLL% steam.dll game\bin
call :CopyFileSpec %SRCDIR_DLL% steam_api.dll game\bin
call :CopyFileSpec %SRCDIR_DLL% steamclient.dll game\bin

:: Client Linux binaries
call :CopyFileSpec %SRCDIR_DLL%\linux32 libtier0_s.so game\bin
call :CopyFileSpec %SRCDIR_DLL%\linux32 libvstdlib_s.so game\bin
call :CopyFileSpec %SRCDIR_DLL%\linux32 libsteam.so game\bin
call :CopyFileSpec %SRCDIR_DLL%\linux32 libsteam_api.so game\bin
call :CopyFileSpec %SRCDIR_DLL%\linux32 steamclient.so game\bin
call :CopyFileSpec %SRCDIR_DLL%\linux32 libstdc++.so.6 game\bin

:: Client Mac binaries.  Note that there's no dedicated server on the Mac,
:: so we can ship a smaller set
::call :CopyFileSpec %SRCDIR_DLL%\osx32 libtier0_s.dylib game\bin
::call :CopyFileSpec %SRCDIR_DLL%\osx32 libvstdlib.dylib game\bin
::call :CopyFileSpec %SRCDIR_DLL%\osx32 steamclient.dylib game\bin
call :CopyFileSpec %SRCDIR_DLL%\osx32 libsteam.dylib game\bin
call :CopyFileSpec %SRCDIR_DLL%\osx32 libsteam_api.dylib game\bin

:: Libraries
call :CopyFileSpec %SRCDIR_LIB_WIN32% steam_api.lib src\lib\public
call :CopyFileSpec %SRCDIR_LIB_LINUX32% libsteam.so src\lib\linux32
call :CopyFileSpec %SRCDIR_LIB_LINUX32% libsteam_api.so src\lib\linux32
call :CopyFileSpec %SRCDIR_LIB_OSX32% libsteam.dylib src\lib\osx32
call :CopyFileSpec %SRCDIR_LIB_OSX32% libsteam_api.dylib src\lib\osx32

:: Headers
call :CopyFileSpec public\steam *.h src\public\steam

goto :end

:CopyFileSpec
	if not exist %SteamDir%\%1\%2 (
		echo ***********
		echo ***ERROR*** %SteamDir%\%1\%2 doesn't exist
		echo ***********
		echo.
		goto :end
	)
	FOR %%f IN (%SteamDir%\%1\%2) DO (
		CALL :CopyOneFile %SteamDir%\%1\%%~nxf %DestRoot%\%3\%%~nxf
	)
	goto :end

:CopyOneFile
	ECHO ---------------------------------------------
	ECHO Updating %1
	ECHO       to %2
	if not exist %1 (
		echo ***********
		echo ***ERROR*** %1 doesn't exist
		echo ***********
		echo.
		goto :end
	)
	if exist %2 (
		p4 open %2
		copy %1 %2 1> nul
		p4 revert -a %2
	) else (
		copy %1 %2 1> nul
		p4 add %2
	)
	echo.

:end
