#!perl

$file = shift || die "Usage: which <fname>\n";

@extensions = ( ".bat", ".com", ".exe", ".pl", ".py", ".pyc", ".cmd" );

$path = $ENV{'PATH'};
@dirs = split(/;/, $path );

foreach $dir (@dirs)
{
	$testPath = "$dir\\$file";
	if ( -e $testPath )
	{
		print "$testPath\n";
		exit 0
	}
	
	foreach $ext (@extensions)
	{
		$testPath = "$dir\\$file$ext";
		if ( -e $testPath )
		{
			print "$testPath\n";
			exit 0
		}
	}
}

print STDERR "No $file in \%PATH\%:\n\n";
foreach $dir (@dirs)
{
	print STDERR "$dir\n";
}
