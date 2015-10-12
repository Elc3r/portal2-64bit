@setlocal
@set RESULTFILE=D:\p4\steam\main\bin\config\apps\852_stats.vdf
@p4 edit %RESULTFILE%
template_process.pl -cfg cfg_create_steam.cfg -result %RESULTFILE% -format cpp -verfmt steam
