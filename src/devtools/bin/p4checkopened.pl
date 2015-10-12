#!perl

# report files opened for add which don't exist

open( P4OPENED, "p4 opened|" ) || die "can't run p4 opened";

while( <P4OPENED> )
  {
	s/[\n\r]//g;
	if ( m@^(//\S+)\#\d+\s+\-\s+add@ )
	  {
		my $p4Path = $1;
		my $localFile;
		my $line = `p4 fstat -T clientFile $p4Path`;
		$line =~ s/[\n\r]//g;
		if ( $line =~ /^\.\.\. clientFile (.*)$/ )
		  {
			$localFile = $1;
		  }
		unless( $localFile && ( -e $localFile ) )
		  {
			print STDERR "Local file $localFile does not exist for $p4Path\n";
		  }

	  }

  }
close P4OPENED;

