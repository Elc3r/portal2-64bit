@echo off

rem
rem Sets up the Visual Studio environment, and then calls the command line compiler with the provided args
rem

call "%VS100COMNTOOLS%..\..\VC\vcvarsall.bat" > nul
cl %*
