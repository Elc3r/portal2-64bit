use strict;

my @p4opened = `p4 opened`;

my @openedfilelist;

my $line;
foreach $line (@p4opened)
{	
	if ( $line =~ m/^(.*)#/ )
	{
		push @openedfilelist, $1;
	}
}

open FP, ">$ENV{vgame}/ps3_exclude_paths.txt" || die;

my $file;
foreach $file (@openedfilelist)
{
	$file =~ s,/,\\,g; # forward slash to backslash
	next if ( $file =~ m,\\src\\,i );
	if ( $file =~ s,.*\\game\\(.*)$,$1, )
	{
		if ( !( $file =~ m/^bin\\/ ) )
		{
			print FP "\"$file\"\n";
			print "\"$file\"\n";
		}
	}
}

close FP;