#! perl

$srcdir = shift ||  die "format is mergehelper.pl <srctree> [recent] [baseless]\n\tExample spec for srctree: public/tier0/...)\n";
$arg1 = shift;
$arg2 = shift;
$skipOlder = ( $arg1 =~ /recent/i ) || ( $arg2 =~ /recent/i );
$baseless = ( $arg1 =~ /baseless/i ) || ( $arg2 =~ /baseless/i );

$integOpt = "";
if ( $baseless == 1 )
{
	$integOpt = "-i -Dt";
}

$ignore_chglist{"298605"} = 1;
$ignore_chglist{"298613"} = 1;
$ignore_chglist{"298631"} = 1;
$ignore_chglist{"298607"} = 1;
$ignore_chglist{"298654"} = 1;
$ignore_chglist{"298672"} = 1;
$ignore_chglist{"298673"} = 1;
$ignore_chglist{"298674"} = 1;
$ignore_chglist{"298679"} = 1;
$ignore_chglist{"568791"} = 1;

$cmd = "p4 changes -L -s submitted -t //vsouth/Terror/dev/src/$srcdir#1,\@568791";
print STDERR "execute $cmd\n";
open( CLIST, "$cmd|" ) || die "can't exec $cmd";

while( <CLIST> )
  {
	s/[\n\r]//;
	#print "$_\n";
	if (/^Change (\d+) on \S+ \S+ by (\S+)$/)
	  {
		&process_cur;
		$curchg = $1;
		$submitter = $2;
#		print "chglist $curchg from $submitter\n";
		undef $merge_from_main;
	  }
	elsif (/merge.*main/i)
	  {
		if ( $submitter =~/mattc/i )
		  {
			$merge_from_main = 1;
#			print "skip $curchg\n"; 
		  }
			  
	  }
	elsif (/merge.*staging/i)
	  {
		if ( $submitter =~/mattc/i )
		  {
			$merge_from_main = 1;
#			print "skip $curchg\n"; 
		  }			  
	  }
  }
close CLIST;
&process_cur;

$processed = 0;

# now, actually integrate
if ( $skipOlder == 0 )
{
	foreach $chglist( sort( @CHGLISTS ) )
	{
		next if ( $ignore_chglist{$chglist} );
		$icmd = "p4 2>\&1 integ -1 $integOpt -o -b main_to_l4d -s //...\@$chglist,\@$chglist //ValveGames/main/src/$srcdir";
		$output=`$icmd`;
		$mcmd = "p4 resolve -am //ValveGames/main/src/$srcdir";
		unless ( $output =~ /all revision.*already integrated/ )
		{		
			$desc = `p4 changes -L -s submitted -t //vsouth/Terror/dev/src/$srcdir\@$chglist,\@$chglist`;
			print "\n";
			print $desc;
			
			$processed = 1;
			print "$icmd:\n\n$output\n";
			print `$mcmd`;

	  		print "\n***\n";
    		print "*** integrate $chglist\n";
	  		print "***\n";

			last;					# stop integrating when we first have something
		}
	}
}

if ( $processed == 0 )
{
	$icmd = "p4 2>\&1 integ -1 -o -b main_to_l4d -s //...\@568791,\#head //ValveGames/main/src/$srcdir";
	$output=`$icmd`;
	$mcmd = "p4 resolve -am //ValveGames/main/src/$srcdir";
	if ( $output =~ /all revision.*already integrated/ )
	{
	  	print "***\n";
		print "*** All revisions integrated ***\n";
		print "***\n";
	}
	else
	{
		print "$icmd:\n$output\n";
		print `$mcmd`;

	  	print "***\n";
	    print "*** integrated 568791->current\n";
	  	print "***\n";
	}
}
  
sub process_cur
  {
	if ( length( $curchg ) )
	  {
		push @CHGLISTS, $curchg unless( $merge_from_main );
		undef $merge_from_main;
		undef $curchg;
	  }
  }
