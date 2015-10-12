#!perl

# search all vpcs for a regexp
use File::Find;

$expr = shift;

unless( length( $expr ) )
{
  die "VPCGREP - search all .vpc files in the current directory and all directories below it for a string.\nFormat is vpcgrep <string>.\n";
}

find( \&checkfile, "." );


sub checkfile
  {
	return unless ( /\.vpc$/i );
	open( VPCIN, $_ ) || die "can't open $_";
	my $filename=$_;
	my $firstmatch = 1;
	while( <VPCIN> )
	  {
		if ( /$expr/i )
		  {
			print "$filename:\n" if ($firstmatch );
			print $_;
			$firstmatch = 0;
		  }

	  }
	close VPCIN;
  }
