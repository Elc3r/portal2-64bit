@setlocal
@set RESULTFILE=../ps3_portal2/TROPHY
@p4 edit %RESULTFILE%.TRX %RESULTFILE%.TRP
template_process.pl -cfg cfg_create_ps3.trp -result %RESULTFILE%.TRX -format cpp -verfmt steam
C:\usr\local\cell\Tools\ps3gen\tool\ps3cmd.exe make_trp %RESULTFILE%.TRX %RESULTFILE%.TRP
