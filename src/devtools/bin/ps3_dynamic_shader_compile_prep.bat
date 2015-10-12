echo off
setlocal

echo Creating a junction link from src\materialsystem\stdshaders to bdvd\stdshaders.
echo To safely remove the junction link later on, use "rmdir stdshaders" under the BDVD directory.
echo VPROJECT=%VPROJECT%

pushd.

cd %VPROJECT%\..\..\bdvd
if exist stdshaders goto exit

echo mklink /J stdshaders ..\src\materialsystem\stdshaders
mklink /J stdshaders ..\src\materialsystem\stdshaders

popd.

endlocal
:exit

