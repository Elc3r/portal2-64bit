my $prx = "proxy";
my $dlg = "delegate";
my $prxPrefix = "";
my $bInScript = 0;
while ( <> )
{
	my $line = $_;
	chomp($line);

	++ $bInScript if $line =~ m@\s*//NONVIRTUALSCRIPTBEGIN@;
	-- $bInScript if $line =~ m@\s*//NONVIRTUALSCRIPTEND@;
	next if ( $bInScript <= 0 );

	if ( $line =~ m@\s*//NONVIRTUALSCRIPT/PROXY/(.*)@ )
	{ $prx = $1; next; }
	if ( $line =~ m@\s*//NONVIRTUALSCRIPT/DELEGATE/(.*)@ )
	{ $dlg = $1; next; }
	if ( $line =~ m@\s*//NONVIRTUALSCRIPT/PROXYPREFIX/(.*)@ )
	{ $prxPrefix = $1; next; }

	next if ($line !~ m@;\s*$@); #skip empty lines, comments and inline implementations
	$line =~ s@;\s*$@@;
	$line =~ s@^\s*static\s*@@; #drop static qualifier
	$line =~ s@^\s*inline\s*@@; #drop inline qualifier
	$line =~ s@\s*\=(.*?)([\,\)])@$2@g; #drop default values

	#type
	$line =~ m@([^\(]*)\(@;
	my $fTypeName = $1;
	$fTypeName =~ m@([a-zA-Z0-9\_]*)$@;
	my $fMethod = $1;
	my $fType = substr( $fTypeName, 0, length( $fTypeName ) - length( $fMethod ) );
	$fType =~ s@[\s]*$@@;

	#signature
	my $fSig = substr( $line, length($fTypeName) );

	print( $prxPrefix.$fType." ".$prx."::".$fMethod.$fSig."\n{\n\t" );
		print( "return " ) unless ( $fType =~ m@^void$@i );
		print( $dlg.$fMethod."(" );
			#params
			$fSig =~ m@^[\s]*\((.*)\)[\s]*$@;
			my $fParams = $1; #only keep parameters inside (...)
			$fParams =~ s@\s*\[\s*\d*\s*\]\s*@@g; #remove array subscripts
			my @sParams = split( m@\,@, $fParams );
			my @sParamNames = map { $_ =~ m@([a-zA-Z0-9\_]*)[\s]*$@ } @sParams;
			print join( ',', @sParamNames );
		print( ");" );
	print( "\n}\n\n" );
	#print( $fType." ".$prx."::".$dlg.$line."\n" );
}
