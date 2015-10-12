#! perl

use Cwd 'abs_path';
use Getopt::Long;
use Net::SMTP;
use File::Find;
use Sys::Hostname;

# set default command line options
$mailfrom="AutoBuilder";

# parse command line options
GetOptions( "verbose" => \$verbose,
			"novpc" => \$novpc,
			"mailto:s" => \$mailto,
			"mailfrom:s" => \$mailfrom,
			"ignoremutex" => \$ignoremutex,
			"updatestatus" => \$updatestatus,
			"onlyifnew" => \$onlyifnew,
			"rebuild" => \$rebuild,
			"sync" => \$dosync,
			"nobuild" =>\$nobuild,
			"noinform" =>\$noinform,
			"notests" =>\$notests,
		  );

$target=shift || &showoptions;

# detect os
$windows = 1 if ( $^O =~/Win/ );
$linux = 1 if ( $^O =~/linux/ );
$osx = 1 if ( $^O =~ /darwin/ );

$posix = $linux;				# or in whatever

if ( $windows )
{
	$systemname=$ENV{'COMPUTERNAME'};
}
if ( $posix )
{
	$systemname=$ENV{'USER'}."\@".hostname;
}



my $status = &DoTarget( $target);

print "$status\n" if length($status); # if we aborted for some reason, print it out



sub showoptions
  {
	print STDERR "command format is 'autobuilder [options] target'\nOptions:\n";
	print STDERR "\t--verbose\tShow verbose output\n";
	print STDERR "\t--novpc\tBypass running vpc to generate vcprojs\n";
	print STDERR "\t--mailto=adr\tSend errors to address adr\n";
	print STDERR "\t--mailfrom=adr\tMake error messages originate from address adr\n";
	print STDERR "\t--ignoremutex\tRun even if mutex is held\n";
	print STDERR "\t--updatestatus\tUpdate control file keeping track of which changelists have been built\n";
	print STDERR "\t--onlyifnew\tOnly run if code has been chekced in since the last time\n";
	print STDERR "\t--rebuild\tMake incredibuild do a rebuild\n";
	print STDERR "\t--nobuild\tDon't build binaries - just run unit tests\n";
	print STDERR "\t--noinform\tDon't inform people that their builds were successful\n";
	exit;
}


sub DoTarget
{
  # process one target config, sending email
  local($target)=@_;
  # default options
  $option{'vpcgroup'}="everything";


  if ( $windows )
  {
	  $option{'buildmethod'} = 'vcbuild';
  }
  else
  {
	  $option{'buildmethod'} = 'linux_old';
  }

  # read the cfg file
  open( CFG, "autobuilder.cfg" ) || die "can't open cfg";
  while (<CFG>) {
	s/[\n\r]//g;
	s@//.*$@@g;					# strip comments
	s@\s*$@@g;					# strip trailing whitespace
	$curtarget="" if (/^\s*target\s+(\S+)/i); # so system-conditional target assignments work
	if (s@\[([^\]]+)\]@@)
	  {
		next unless (lc($1) eq lc($systemname));
	  }
	if (/^\s*target\s+(\S+)/i)
	  {
		$curtarget = $1;
	  }
	else
	  {
		if ( lc($target) eq lc($curtarget) ) 
		  {
			$target_found = 1;
			if (/^\s*(prebuild|postbuild)\s+(.*$)/i) # these options concatenate
			  {
				$option{lc($1)} .= ",$2"
			  }
			else
			  {
				$option{lc($1)} = $2 if (/^\s*(\S+)\s+(.*$)/i);
			  }
		  }
	  }
  }
  close CFG;

  die "Target $target not found" unless( $target_found );

  # now, we're going to mangle the PATH so that game dir, etc all point
  # at where we are building. We'll make some assumptions about dir
  # structure. We build the path up, removing anything that looks like a
  # game bin path, adding our stuff to the root
  @pathdirs=split(/;/,$ENV{'path'});
  my $gdir=abs_path($option{'gamedir'});
  my $sdir=abs_path($option{'srcdir'});
  $path = "$gdir/bin;$sdir/devtools/bin";

  # selectively add entries back to path
  foreach $_ (@pathdirs)
	{
	  s@\\@/@g;
	  next if (m@game/bin@i);
	  next if (m@devtools/bin@i);
	  s@^.*/sdktools/@$gdir/sdktools/@ig;
	  $path.=";$_";
	}
  $path=~s@/@\\@g;
  print STDERR "Changing path to $path\n\n" if ($verbose);
  $ENV{'path'}=$path;

  chdir $sdir;

  # sniff changelist status
  &read_status($target);
  return "Up-to-date" if ( $onlyifnew && ( $cur_chglist == $last_chglist ) );

  # now, don't run if mutex held
  unless( $ignoremutex )
	{
	  open(MUTEX,"p4 counters|") || die "cant' run p4";
	  while(<MUTEX>)
		{
		  if ( /^(\S+)_src_lock_(\S+)\s*=\s*1/)
			{
			  #$mutex_held =1 if (lc($1) eq lc($option{'mutex'}));
			}
		}
	  close MUTEX;
	  return "mutex held" if ( $mutex_held );
	}
  
  # now, sync to this changelist
  if ( $dosync )
	{
	  my $p4cmd="p4 sync \@$cur_chglist";
	  print STDERR "Executing $p4cmd\n";
	  print STDERR `$p4cmd`;
	}

  # turn off p4 auto checkout of binaries
  $ENV{'VALVE_NO_AUTO_P4'}=1;
  $ENV{'VALVE_NO_XBCP'}=1;

  print STDERR "Current Changelist = $cur_chglist, Last ChangeList = $last_chglist, Last Successful ChangeList = $last_successful_chglist\n";

  unless( $nobuild )
	{
		my $buildfn="build_with_".$option{'buildmethod'};
		&$buildfn;
	}
  # now, run unit tests if no build or other errors
  if (! length( $error_output ) )
	{
	  chdir "$sdir/unittests/autotestscripts";
	  &RunUnitTests if ( (!$notests) && ($windows) ); # need some way to select which unit tests run under each os
	}

  # now, if we don't have errors, and we are in update/daemon mode, lets run the postbuild step
  if ( !length($error_output) && $updatestatus )
	{
	  my $postcmd=$option{'postbuild'};
	  foreach $postcmd (split(/,/,$option{'postbuild'}))
		{
		  if ( length($postcmd) )
			{
			  $postcmd=~s@\%CHANGELIST\%@$cur_chglist@gi;
			  print STDERR "Postbuild command $postcmd:\n",`$postcmd`,"\n";
			}
		}
	}



  #do we have errors?
  if (length($error_output) )
	{
	  $mailto="cgreen" if ($error_output =~ /cannot open program database/i);
	  $mailto="cgreen" if ($error_output =~ /invalid or corrupt file/i);

	  # add p4 checkin notes if we know what to query
	  if ($option{'srcperforce'})
		{
		  $error_output.="\nUnverified Checkins\n";
		  my $p4cmd="p4 changes -m 30 -s submitted //".$option{'srcperforce'};
		  foreach $_ (split(/\n/, `$p4cmd`))
			{
			  if ( (/^Change (\d+)/) && ( $1 > $last_successful_chglist ) )
				{
				  $error_output.="$_\n";
				}
			}
		}
	  if ($mailto)
		{
		  &SendHTMLMail("\n$error_output", $mailto, "Errors building target $target" );
		}
	  else
		{
		  print STDERR "ERRORS: $error_output\n";
		}
	}
  else
	{
		&inform_people_their_changes_were_successful unless( $nobuild || $noinform );
		
		$last_successful_chglist = $cur_chglist;
	}
  $last_chglist = $cur_chglist;
  &write_status($target) if ( $updatestatus );
}

sub SendHTMLMail
  {
	local($errtxt, $mailadr, $subject)=@_;
	my $msg;
	foreach $_(split(/\n/,$errtxt ))
	  {
		# html-ize
		$_ = "<b>$_</b>" if ( / : error/ || /fatal error/ );
		$msg.="<br>$_\n";
	  }
	$smtp = Net::SMTP->new('exchange2.valvesoftware.com');
	$smtp->mail($mailfrom);
	$smtp->to($mailadr);
	$smtp->data();
	$smtp->datasend("To: $mailadr\n");
	$smtp->datasend("Subject: $subject\n");
	$smtp->datasend("Content-Type: text/html; charset=\"us-ascii\"\n");
	$smtp->datasend($msg);
	$smtp->dataend();
	$smtp->quit;
  }

sub inform_people_their_changes_were_successful
{
  # send a mail to everyone who has checked in code between now and
  # the previous last successful build that their changes were ok.
  # because a given changelist may be in more than one build target,
  # we keep the sent status in a separate file, so as to only inform
  # them once.  we also only inform each person once no matter how
  # many changelists they submit in the interval.

  # notifications are stored in
  # \\fileserver\user\autobuild\notified_changelists\######
  
  my $p4cmd="p4 changes -m 30 -s submitted //".$option{'srcperforce'};
  open(CHANGES, "$p4cmd|" ) || die "can't run $p4cmd";
  while(<CHANGES>)
	{
	  s/[\n\r]//g;
	  if (m@^Change (\d+) on \d+/\d+/\d+ by ([^\@]+)\@@)
		{
		  # found a change
		  if ( $1 <= $cur_chglist )
			{
			  my $fname = "\\\\fileserver\\user\\autobuild\\VerifiedChangeLists\\$1";
			  unless( -e $fname )
				{
					{
					  print STDERR "Tell $2 - Your changelist '$_' has successfully built against all tests.\n";
					}
				  if ($updatestatus)
				  {
					open( STATUSOUT, ">$fname" ) || die "can't open $fname"; 
					print STATUSOUT "done\n";
					close STATUSOUT;
					unless($already_notified{$2})
					  {
						$already_notified{$2}=1;
						&SendHTMLMail( "Your changelist '$_' has successfully built against all tests.\n",
									   $2, "Successful build" );
					  }
				  }
				}
			}
		}
	}
}


sub read_status
{
  # read the changelist status from our status file on fileserver and get themost recent checkin info
  $last_chglist=0;
  $last_successful_chglist=0;
  $cur_chglist=100000;
  local($target)=@_;
  $chglistfile = &chglistfilename($target);
  if (-e $chglistfile )
	{
	  open(CHG, $chglistfile) || die;
	  my $ln=<CHG>;
	  if ($ln=~/^last_chglist=(\d+) last_successful_chglist=(\d+)/)
		{
		  $last_chglist=$1;
		  $last_successful_chglist=$2;
		}
	  close CHG;
	}
  my $p4cmd="p4 changes -m 1 -s submitted //".$option{'srcperforce'};
  my $msg=`$p4cmd`;
  if ($msg =~/^Change (\d+) on/ )
	{
	  $cur_chglist = $1;
	}
  else
	{
	  die "weird response from $p4cmd : $msg"
	}
}

sub write_status
{
  # write our status back (which changelists have been built, etc)
  local($target)=@_;
  $chglistfile = &chglistfilename($target);
  
  open(CHG, ">$chglistfile") || die;
  print CHG "last_chglist=$last_chglist last_successful_chglist=$last_successful_chglist\n";
  close CHG;
}

sub chglistfilename
{
	local($target)=@_;
	if ($windows)
	{
		return "\\\\fileserver\\user\\autobuild\\$systemname"."_$target.status";
	}
	elsif ( $osx )
	{
		return "/Users/".$ENV{'USER'}."/.autobuild_$systemname"."_$target.status";
	}
	else
	{
		return "/home/".$ENV{'USER'}."/.autobuild_$systemname"."_$target.status";
	}
}

sub RunUnitTests
{
  find(\&Visitfile,".");
}

sub Visitfile
  {
	local($_)= $File::Find::name;
	return if ( /subtests\// );
	if (/\.(pl|exe|bat)$/i)
	  {
		unlink("errors.txt");
		my $extension=$1;
		$extension=~tr/A-Z/a-z/;
		my $cmd;
		$cmd="perl $_" if ( $extension eq "pl");
		$cmd="$_" if ( $extension eq "exe");
		$cmd="$_" if ( $extension eq "bat");
		$cmd=~s@^\./@@;
		print STDERR "run $cmd: ",`$cmd`,"\n";
		if (open(ERRIN,"errors.txt" ) )
		  {
			local($/);
			print STDERR "errors found!\n";
			$error_output.="<b>Failed unit test: $cmd</b>:\n";
			$error_output.="<i>To run this test, cd to src\\unittests\\autotestscripts and run $cmd</i>\n";
			$error_output.=<ERRIN>."\n";
			close ERRIN;
		  }
	  }
}

sub KillPDBFiles
  {
	local($_)= $File::Find::name;
	if (
		(/^vc.*\.pdb$/i) ||
		(/\.idb$/i) ||
		(/\.pch$/i) ||
		(/\.ib_pdb_index$/i) ||
		(/\.exp$/i) ||
		(/\.ilk$/i) ||
		(/\.xdb$/i)
	   )
	  {
		unlink $_;
	  }

  }

sub build_with_incredibuild
{
	
	# clear all incredibuld pdb files because incredibuild doesn't work
	find(\&KillPDBFiles,"."); # if ($rebuild);
	
	unless( $novpc )
	{
		$vpc_cmd = "vpc +".$option{'vpcgroup'}." ".$option{'vpcoptions'}." /allgames";
		print STDERR "***Building VCPROJ's with vpc\n";
		print "cmd=$vpc_cmd" if ($verbose);
		my $vpc_output=`$vpc_cmd`;
		print STDERR "VPC output $vpc_output\n" if ($verbose);
	}
	
	#now, build solution
	my $mkslncmd = "perl $sdir\\devtools\\bin\\mksln.pl ".$option{'mkslnoptions'}." \@".$option{'vpcgroup'};
	if ($option{'vpcsln'} )
	{
		$mkslncmd = "vpc /mksln ".$option{'vpcgroup'}." +".$option{'vpcgroup'};
	}
	print STDERR "***Running $mkslncmd\n";
	print `$mkslncmd`;
	
	# now, lets run incredibuild!
	$buildcmd="buildconsole /all ";
	$buildcmd.=" /rebuild " if ($rebuild);
	$buildcmd.=$option{'vpcgroup'}." /cfg=\"".$option{'cfg'}."\"";
	print STDERR "***Running $buildcmd\n";
	
	# now, lets parse the build text as it comes in
	open(BUILDOUTPUT,"$buildcmd|") || die "can't pipe";
	while (<BUILDOUTPUT>) {
		print STDERR "$_";
		if (/^--------/) {
			if ($had_errors) {
				$error_output.="$buildout";
			}
			$buildout=$_;
			$had_errors = 0;
		} else {
			$buildout.=$_;
		}
		$had_errors=1 if (/ - ([1-9]\d*) error\(s\),/);
		
	}
	# now, let's massage the output to omit simple file name listings of successful files
	if ( length( $error_output ) )
	{
		my $new_errors = "\n";
		my $lastfile;
		foreach $_ ( split(/\n/,$error_output ) )
		{
			if (/^[a-zA-Z_0-9]+\.cpp$/i)
			{
				$lastfile = $_;
			}
			else
			{
				$new_errors.="$lastfile\n$_\n";
				$lastfile=undef;
			}
			
		}
		$error_output = $new_errors;
	}
}

sub build_with_vcbuild
{
	
	# clear all incredibuld pdb files because incredibuild doesn't work
	find(\&KillPDBFiles,".") if ($rebuild);
	
	my $sdir=abs_path($option{'srcdir'});
	$sdir=~s@/@\\@g;

	unless( $novpc )
	{
		$vpc_cmd = "vpc +".$option{'vpcgroup'}." ".$option{'vpcoptions'}." /allgames";
		print STDERR "***Building VCPROJ's with vpc\n";
		print "cmd=$vpc_cmd" if ($verbose);
		my $vpc_output=`$vpc_cmd`;
		print STDERR "VPC output $vpc_output\n" if ($verbose);
	}
	
	$mkslncmd = "perl $sdir\\devtools\\bin\\mksln.pl -projlist ".$option{'mkslnoptions'}." \@".$option{'vpcgroup'};
	$slnfile = "$sdir\\".$option{'vpcgroup'}.".txt";
	print STDERR "***Running $mkslncmd\n";
	print `$mkslncmd`;
	
	# now, lets run vcbuild
	open( PROJLIST, $slnfile ) || die "can't open $slnfile";
	while(<PROJLIST>)
	{
		s/[\n\r]//g;
		push @projectsToBuild, $_;
	}
	if ( $rebuild )
	{
		foreach $_ ( @projectsToBuild )
		{
			my $cleancmd = "vcbuild /clean $sdir\\$_ \"".$option{'cfg'}.'"';
			print `$cleancmd`;
		}
	}

	undef $error_output;
	$any_errors = 0;
	foreach $_ ( @projectsToBuild )
	{
		$error_messages="";
		$had_errors = 0;
		$buildcmd="vcbuild ";
		$buildcmd.="$sdir\\$_ \"".$option{'cfg'}.'"';
		print STDERR "***Running $buildcmd\n";
	
		# now, lets parse the build text as it comes in
		open(BUILDOUTPUT,"$buildcmd|") || die "can't pipe";
		while (<BUILDOUTPUT>) {
			print STDERR "$_";
			s/[\n\r]//g;
			# filter boring messages
			next if (
				( /^(\d+) file\(s\) copied/i ) ||
				( /Changing file attribs only/i ) ||
				( /^Copyright/i ) ||
				( /^Generating Code/ ) ||
				( /^Microsoft/ ) ||
				( /^Build log was saved/i )
				);
			if (/ error / )
			{
				#$error_messages .= "**Error: $_\n";
				$had_errors = 1;
			}

			$error_messages.="$_\n" if length( $_ );
		}
		close BUILDOUTPUT;
		if ( $had_errors )
		{
			$any_errors = 1;
			$error_output .= $error_messages;
		}
	}
	# now, let's massage the output to omit simple file name listings of successful files
	if ( $any_errors )
	{
		my $new_errors = "\n";
		my $lastfile;
		foreach $_ ( split(/\n/,$error_output ) )
		{
			if (/^[a-zA-Z_0-9]+\.cpp$/i)
			{
				$lastfile = $_;
			}
			else
			{
				$new_errors.="$lastfile\n$_\n";
				$lastfile=undef;
			}
			
		}
			$error_output = $new_errors;
	}
	else
	{
		$error_output="";
	}
}
	

sub build_with_linux_old
{
	my $output=`perl devtools/bin/vpc2linuxmake.pl; make clean`;
	print $output if ($verbose);
	# now, do a compile
	my $builtup_input;
	my $had_error = 0;
	open( ERR, "sh linux_makeinorder.sh 2>&1 |" ) || die "can't run compile";
	while(<ERR>)
	{
		if ( (/error:/) || ( /warning has occured that we treat as an error/ ) )
		{
			$error_output .= $_;
		}
	}
	close ERR;
}

sub runcmd
{
    my $cmd = shift;
	my $builtup_input;
	my $had_error = 0;
    my $fullcmd = $cmd . " 2>&1 |";
    print "Running command: $fullcmd" . "\n";

	open( ERR, $fullcmd ) || die "can't run compile";
	while(<ERR>)
	{
		if ( /error:/i )
		{
			$error_output .= $_;
		}
	}
	close ERR;
	
	if ( length($error_output) == 0 )
	{
	    if ( $? != 0 )
	    {
			$error_output = "Error returned by " . $cmd;
			return 1;
	    }
	}
	else
	{
		return 1;
	}
}

sub build_with_macpro_src_main
{
    my $sdir=abs_path($option{'srcdir'});

    chdir "$sdir/utils/vpc";
    return unless &runcmd( "make clean" ) == 0;
    return unless &runcmd( "make -j8" ) == 0;

    chdir "$sdir";
    return unless &runcmd( "devtools/bin/vpc_osx +everything +server /tf /mksln osx" ) == 0;
    return unless &runcmd( "make -f osx.mak CFG=release clean" ) == 0;
    return unless &runcmd( "make -f osx.mak CFG=release" ) == 0;
}

