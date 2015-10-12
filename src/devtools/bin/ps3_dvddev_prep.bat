echo off
setlocal

echo Creating a junction link from game to bdvd\dvddev.
echo To safely remove the junction link later on, use "rmdir dvddev" under the BDVD directory.
echo VPROJECT=%VPROJECT%

pushd.

cd %VPROJECT%\..\..\bdvd
if exist dvddev goto exit

echo mklink /J dvddev ..\game
mklink /J dvddev ..\game

popd.

endlocal
:exit

