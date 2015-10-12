@setlocal
@p4 edit dlc.xlast
template_process.pl -cfg cfg_create_xboxlive.cfg -result dlc.xlast -format UTF16 -verfmt live
