#! perl
#---------------------------
# Helper script for triggering the schemacompiler
# until we hook it into the build process.
my $usage = <<EOS
Usage:

 buildschema.pl
     - Build all schproj2 files in the current directory. (Recursive.)

 buildschema.pl <dir>
     - Build all schproj2 files in the specified directory. (Recursive.)
EOS
;
#---------------------------

use File::Find;
use File::Basename;

my $argument = shift;

if ( length( $argument ) )
{
	# run on a specfic file
	( -d $argument ) || die "No such directory: $argument.\n$usage";
	print "Building schemas that live in '$argument'\n";
	ProcessDir( $argument );
}
else
{
	# recurse into all dirs and find files
	print "Building all schemas below current location.\n";
	ProcessDir( "."	);
}

sub ProcessDir
{
	local( $dirname ) = @_;
	my $dircmd = "dir /s /b $dirname\\*.schproj2|";
	open( DIRLIST, $dircmd ) or die "Dir doesn't work?";

	while( <DIRLIST> )
	{
		s/[\n\r]//g;
		print "Processing: $_\n";
		$dir = dirname($_);
		chdir $dir;
		print "In dir: $dir\n";
		&VisitFile;
	}

	close( DIRLIST )
}

sub VisitFile
{
	my $baseName = basename($_);
	my $cmdToExecute = "schemacompiler -allowdebug -schproj $baseName";

	print "$cmdToExecute\n";
	system($cmdToExecute);
}

