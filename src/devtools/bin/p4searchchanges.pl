use strict;

sub Usage()
{
	die "p4searchchanges.pl username searchstring\n";
}

my $user = shift || &Usage();
my $search = shift || &Usage();

$user =~ s/\n//;
$search =~ s/\n//;

print "user: $user\n";
print "search: $search\n";

my @changes = `p4 changes -u $user`;

my $change;
foreach $change ( @changes )
{
	if ( $change =~ m/Change (\d+) / )
	{
		my $changelistnum = $1;
		#print "changelistnum: $changelistnum\n";
		my $changelistdesc = `p4 describe -s $changelistnum`;
		
		# Get rid of the list of files.
		$changelistdesc =~ s/Affected files.*//s;
		
		#print $changelistdesc;
		
		if ( $changelistdesc =~ m/$search/is )
		{
			print "\n====================================================\n";
			print $changelistdesc;
			print "\n====================================================\n";
		}
		else
		{
			print ".";
		}
	}
}
