@setlocal
@set XLASTNAME=%VMOD%
@p4 edit %XLASTNAME%.gameconfig %XLASTNAME%.spa %XLASTNAME%.spa.h %XLASTNAME%.avatarawards

@del /f /s /q AvatarFiles
@rm -rf AvatarFiles
@del /f /s /q AvatarPackages
@rm -rf AvatarPackages
@del %XLASTNAME%.spa

template_process.pl -cfg cfg_create_xboxlive.cfg -result %XLASTNAME%.gameconfig -format UTF16 -verfmt live -locNoEmptyStrings -locerr
"C:\Program Files (x86)\Xbox LIVE Publishing Toolkit\Spac.exe" -nologo %XLASTNAME%.gameconfig
copy AvatarPackages\avatarawards .\%XLASTNAME%.avatarawards