#! perl
# gcc does not allow supressing specific warnings via #pragma. So we filter gcc output through this script and decide which warnings we
# care abuot.

# a gcc error constists of a series of prolog lines, telling where the error was encountered, etc,
# followed by an erorr or warning.
# additionally, a warning or ewrror my be followed by an extra wanring or error with more information about the previous one (wsuch as where a template
# was instatnitaed from. We want to suppress these extra warnings when the first one was suppressed.

use Cwd 'abs_path';

undef $last_warning_suppressed;
$last_warning_suppressed=1;
my $fatal_warning;

my $target=shift;

$interactive=(-t STDERR ) && ( $ENV{'TERM'} ne "dumb" );


while(<>)
{
	# NOTE: The L4D GCC compiler version puts the "instantiated from..." stuff AFTER the warning line
	#       whereas GCC 4.2.2 version puts it BEFORE the warning line.
	
	# There are two formats for spitting out filenames that we're handling here.
	# 1. "from gl/renderdevicegl.h:16,"
	# 2. "public/datamap.h:124:1: warning: "offsetof" redefined"
	if ( /^([^:]+):(\d+)(:|,)(.*$)/ )
	{
		# Get the 4 parts from the RE above.
		($fname, $num, $sep, $rest) = ($1, $2, $3, $4);
		
		# We're interested in the last word in the $fnaame part. Convert that to an absolute path.
		@words = split( /\s+/, $fname );
		$words[$#words] = abs_path( $words[$#words] );
		
		# Stitch it all back together.
		$_ = join( " ", @words ) . ":$num$sep$rest\n";
	}
	
	if ( /^.*:\d+: / && !(/instantiated/) )
	{
		# got a warning or error. figure out if its one of the ones we want to supress
		my $suppress = 0;
		if ( /warning:/ )
		{	
			$suppress = 1 if ( 
				(/warning: there are no arguments to .* that depend on a template parameter, so a declaration of .* must be available/) ||
				(/warning: deprecated conversion from string constant to.*char/) ||
				(/warning: invalid access to non-static data member.*of NULL object/) ||
				(/warning: redeclaration of C\+\+ built-in type.*wchar_t/) ||
				(/warning: no newline at end of file/) ||
				(/warning: inline function.+used but never defined/) ||
				(/warning:.*perhaps the .*offsetof.* macro was used incorrectly/) ||
				(/warning: function .* redeclared as inline/ ) ||
				(/warning: previous declaration of .* with attribute noinline/) ||
				(/warning: cast from \‘void\*\’ to \‘MDLHandle_t\’ loses precision/) ||
				(/warning: extra tokens at end of \#undef directive/) ||
				(/warning: \‘.*\’ is already a friend of \‘.*\’/ ) ||
				(/warning: \‘.*\’ is already a friend of class \‘.*\’/ ) ||
				(/warning: \'.*\' is already a friend of class \'.*\'/ ) ||
				(/warning: comparison between \‘enum .* and \‘enum/) ||
				(/warning: trigraph .* ignored, use -trigraphs to enable/ ) ||
				(/warning: default argument given for parameter \d+ of .*/ ) ||
				(/warning: after previous specification in.*/) ||
				(/datamap\.h.*warning: \"offsetof\" redefined/ ) ||
				(/warning: deleting \‘const void\*\’ is undefined/) ||
				(/warning: deleting \‘void\*\’ is undefined/) ||
				(/warning: .* initialized and declared \‘extern\’/) ||
				(/warning: format \‘%i\’ expects type \‘int\’, but argument \d+ has type \‘long int\’/) ||
				(/warning: format \‘%08lx\’ expects type \‘long unsigned int\’, but argument \d+ has type \‘int\’/) ||
				(/warning: multi-character character constant/)
				);
				
			if (
				(/cannot pass objects of non\-POD type.*call will abort at runtime/)
				)
			{
				$fatal_warning = 1;
				s/warning:/error:/;
			}
		}
		
		if ( ( ! $suppress ) && ( $last_warning_suppressed ) )
		{
			$suppress = (
				( /:\s+instantiated from / ) ||
				( /warning: this is the location of the previous definition/ )
				);
		}
		$last_warning_suppressed = $suppress;
		
		&Output("$builtup$_") unless ($suppress );
		$builtup="";
	  }
	  else
	  {
		  $builtup.=$_;
	  }	  
}



&Output($builtup );


if ( $fatal_warning )
{
	unlink $target;
	die "$target: A warning has occured that we treat as an error\n" if ($ fatal_warning );
}


sub Output
{
	local($_) = @_;
	if ($interactive)
	{
		s/(error|warning):/\x1b\[31m$1:\x1b\[0m/g;
	}
	print STDERR $_;



}
