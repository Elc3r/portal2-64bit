echo off
setlocal

:START
pushd.
cd %VPROJECT%\..
set XBCP="%XEDK%\bin\win32\xbcp.exe"
set XBMKDIR="%XEDK%\bin\win32\xbmkdir.exe"

REM copy dxsupport

pushd.
%XBCP% /Y /D /T bin/dxsupport.cfg xe:\valve\platform\dxsupport.cfg
%XBCP% bin/DumpShaderPDBs xe:\DumpShaderPDBs
popd.

REM
REM SOURCE2
REM
echo Building source2 files...
pushd.
cd source2
makegamedata *.* -r
%XBCP% /R /Y /D /T *.360.* *.h *.fxc *.vs_3_0 *.ps_3_0 *.obj xe:\valve\source2\
%XBCP% /Y /D gameinfo.txt xe:\valve\source2\gameinfo.xtx
%XBMKDIR% xe:\updbs
popd.

endlocal
