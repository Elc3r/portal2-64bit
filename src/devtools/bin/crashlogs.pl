#!perl
use LWP::UserAgent;
use HTML::Parser;
use Net::SMTP;

my $product = shift;
my $urltail = shift;

$urltail = "cserrs.php" unless length( $urltail );
$product = "TF" unless length( $product );

# configuration variables
my $maildest="SRCDEV";
my $steamweb="steamweb";
my $url = "http://$steamweb/$urltail";


$ua = LWP::UserAgent->new;
$ua->agent("MyApp/0.1 ");
my $res = $ua->get( $url );

# Check the outcome of the response
$cnt = 0;
if ($res->is_success)
  {
	my $p = new HTML::Parser;
    $p->handler( text=>\&handle_text,'self,text' );
    $p->handler( start=> \&handle_start,   "self, tagname, attr, text");
    $p->parse($res->content);
	foreach $dmp (@dumps)
	{
		my $extra_text_to_put_after_stack = "";
		$dmp=~/^(\d+)\s*:\s*(\d+)\s*:\s*(\d+)\s*:\s*(\d+)\s*:\s*(\S+)$/;
		my $url="http://$steamweb/$5";
		my $uniqid=$4;
		my $ncrashes= $2;
		my $total_crashes=$3;
		my $percent = sprintf( "%2.2f",(100.0*$ncrashes)/$total_crashes );
		if ($already_got_it{$uniqid})
		  {
#			print "already got $uniqid\n";
			next;
		  }

		print STDERR "download $url\n";
		$res=$ua->get($url);
		unless ( $res->is_success )
		{
			print "could't grab $url\n";
			# dump not present?
			next;
		}
		$output .= "<HR><A href=\"$url\"> $url </A><BR>";
		$output.="<b>$percent% of crashes  (total $ncrashes out of $total_crashes)</b><br>\n";
		$output.="<pre>\n";
		$already_got_it{$uniqid}=1;
		my $data=$res->content;
		open( TMPFILE,">tmpmdmp.mdmp" ) || die "can't open tmpmdmp.mdmp";
		binmode TMPFILE;
		print TMPFILE $data;
		close TMPFILE;
		$ENV{'_NT_SYMBOL_PATH'}="SRV*\\\\perforce\\symbols*http://msdl.microsoft.com/download/symbols";
		$cdb="C:\\Program Files\\Debugging Tools for Windows\\cdb.exe";
		unless( -e $cdb )
		{
			$cdb="C:\\Program Files (x86)\\Debugging Tools for Windows (x86)\\cdb.exe";
			die "can't find cdb" unless( -e $cdb );
		}

		my $cmd='"'.$cdb.'" -lines -v -z tmpmdmp.mdmp -c "!analyze -v;q"';
		$cmdout=`$cmd`;
# 		open(OO,">anl.out");
# 		print OO $cmdout;
# 		close OO;
# 		die;
		$output .= "*" x 10, $url, "*" x 10,"\n";
		foreach $_ (split(/\n/,$cmdout))
		{
			my $print_it = 0;
			$extra_text_to_put_after_stack.="$_\n" if (/^Comment:/../^\s*memory region/i);
			$print_it = 1 if (/^stack_text:/i../^$/i);
			$print_it = 1 if (/^faulting_source_code:/i../^$/i);
			$print_it = 1 if (/^faulting_ip:/i../^$/i);
			$print_it = 1 if (/^exception record:/i../^$/i);
			$print_it = 1 if (/^(eax|eip|cs)=/);
			# bold-face diagnostics with colons
			s@^([A-Za-z_]+[A-Za-z_ /]+):@<b>$1:</b>@;
			# colorize stack addresses
			s@^([0-9a-f]{8})( .*$*)@<font color=\"#800000\">$1</font>$2@;
			# colorize registers
			s@(e[abcdsd][xi]|eip|esp|ebp|iopl|[csdefg]s)=@<font color=\"#008000\">$1=</font>$2@g;
			$output .= "$_\n" if ( $print_it );
		}
		$output.=$extra_text_to_put_after_stack;
		$output.="</pre>\n";
		$cnt++;					# can use to limit # of dumps sent
		$output.="</pre>\n";
	  }
	if ( $cnt )
	{
		print "mailing\n";
		$smtp = Net::SMTP->new('exchange2.valvesoftware.com',
							   Timeout => 120,
							   #Debug   => 1,
			);
		$smtp->mail( "cgreen\@valvesoftware.com" );
		$smtp->to($maildest);
		$smtp->data();
		$smtp->datasend("To: $maildest\n");
		$smtp->datasend("Subject: Most common $product crash dumps (automated email)\n");
		$smtp->datasend("Content-Type: text/html; charset=\"us-ascii\"\n");
		$smtp->datasend($output);
		$smtp->dataend();
		$smtp->quit;
# 		open(M, ">m.html" ) || die;
# 		print M "$output\n";
# 		close M;
	}
	else
	{
		die "failed to get any crash dumps";
	}
  }
else
{
	die "can't fetch $url";
}

sub handle_text
{
    my ($self,$text)=@_;
	$text=~s@[\n\r]@@g;
	if ( $text=~/^(\d+)\s*:\s*(\d+)\s*:\s*(\d+)\s*:\s*(\d+)\s*:\s*(\S+)$/)
	  {
		push @dumps, $text;
	  }
  }

sub handle_start
{
    my ($self, $tagname, $attr, $text)=@_;
    if ($tagname eq "a" )		# <a > html tag
    {
	  my $file=$attr->{'href'};	# grab the href
	  $file="http://$steamweb/$file";
	  if ( $file=~/(\d+)\.mdmp$/ )
		{
#		  push @dumps,$file;
		}
    }
}
