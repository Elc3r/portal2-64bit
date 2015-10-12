#!perl
use Net::SMTP;
use File::Find;
use Getopt::Long;


GetOptions( "verbose" => \$verbose,
			"mailto:s" => \$mailto,
			"mailfrom:s" => \$mailfrom,
			"updatestatus" => \$updatestatus,
		  );

$target=shift;
print $target if ($verbose);
# configuration variables
$mailfrom = "cgreen" unless length($mailfrom);

mkdir "$target/processed";


find( \&OnFileFound, $target );

# send out the message
if ( length($mailto) && length($output) )
  {
	foreach $_ ( split(/\n/,$output ) )
	  {
		if (/^[a-zA-Z_0-9]+\.cpp$/i)
		  {
			$lastfile = $_;
		  }
		else
		  {
			$new_errors.="$lastfile\n$_\n";
			$lastfile=undef;
		  }
	  }
	$smtp = Net::SMTP->new('exchange2.valvesoftware.com');
	$smtp->mail( $mailfrom );
	$smtp->to( $mailto );
	$smtp->data();
	$smtp->datasend("To: $mailto\n");
	$smtp->datasend("Subject: Crash Dumps from $target (automated email)\n");
	$smtp->datasend("Content-Type: text/html; charset=\"us-ascii\"\n");
	$smtp->datasend($output);
	$smtp->dataend();
	$smtp->quit;
  }

sub OnFileFound
{
  return unless(/\.mdmp$/i);	# only interested in mdmps
  return if ( $File::Find::dir =~ /processed/i);	# not interested in processed ones
  my $oname=$_;
  $oname=~s/\.mdmp/.txt/i;
  $write_text = 0;
  unless( -e $oname )
	{
	  $write_text = 1;
	  open( TXTOUT, ">$oname" );
	}
  return unless ( $write_text || length($mailto) );
  $output.="<HR>Dump $_<BR>";
  $ENV{'_NT_SYMBOL_PATH'}="SRV*\\\\perforce\\symbols*http://msdl.microsoft.com/download/symbols";
  my $cmd="\"C:\\Program Files\\Debugging Tools for Windows\\cdb.exe\" -lines -v -z $_ -c \"!analyze -v;q\"";
  $cmdout=`$cmd`;
  $output.="<pre>\n";
  $output .= "*" x 10, $url, "*" x 10,"\n";
  foreach $_ (split(/\n/,$cmdout))
	{
	  my $print_it = 0;
	  $print_it = 1 if (/^Comment:/../^\s*memory region/i);
	  $print_it = 1 if (/^stack_text:/i../^$/i);
	  $print_it = 1 if (/^faulting_source_code:/i../^$/i);
	  $print_it = 1 if (/^faulting_ip:/i../^$/i);
	  $print_it = 1 if (/^exception record:/i../^$/i);
	  $print_it = 1 if (/^(eax|eip|cs)=/);  
	  if ( $print_it && $write_text )
		{
		  print TXTOUT "$_\n";
		}
	  
	  s@^([A-Za-z_]+[A-Za-z_ /]+):@<b>$1:</b>@;
	  # colorize stack addresses
	  s@^([0-9a-f]{8})( .*$*)@<font color=\"#800000\">$1</font>$2@;
	  # colorize registers
	  s@(e[abcdsd][xi]|eip|esp|ebp|iopl|[csdefg]s)=@<font color=\"#008000\">$1=</font>$2@g;
	  $output .= "$_\n" if ( $print_it );
	}
  if ( $write_text )
	{
	  close( TXTOUT );
	}
  $output.="</pre>\n";
  if ( $updatestatus )			# move send items to processed dir?
	{
	  rename( $_, "processed/$_" );
	}

}


