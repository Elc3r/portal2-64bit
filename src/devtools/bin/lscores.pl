#!perl
# make a directory listing of all the core files on the servers

@servers=(
		  "10.24.0.101",
		  "10.24.0.102",
		  "10.24.0.103",
		  "172.16.1.50" );

foreach $_ (@servers)
  {
	print "Server $_:\n";
	open(PLINK, "plink -pw hlds hlds\@$_ \"ls -l /var/cores/|" ) || die "can't run plink";
	while(<PLINK>)
	  {
		print $_;
	  }
	close PLINK;
  }

