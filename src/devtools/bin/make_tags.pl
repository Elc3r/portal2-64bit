#! perl

#make tags for linux source browsing. simple recursive directory scanner
use File::Find;

unlink "TAGS";

find( { wanted => \&VisitFile, no_chdir => 1 }, "." );


sub VisitFile
  {
	if (/\#/ )
	  {
		print "skip $_\n";
		return;
	  }

	if ( /\.(cpp|h|cxx|hxx)$/)
	  {
		print `etags --append -o TAGS $_`;
	  }
  }
