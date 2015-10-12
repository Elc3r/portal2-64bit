#!perl

# do the equivalent of vpc +everything /allgames, except on multiple cores

use Cwd;
use threads;
use Thread::Queue;
use File::Temp qw/ tempfile tempdir /;

$workQueue = Thread::Queue->new();
$printQueue = Thread::Queue->new();

$srcdir = getcwd();

$tmpdir=$ENV{'TMP'};

$tmpdir = "c:" unless ( length( $tmpdir ) );

unless (
	( $srcdir =~ s@(^.*/src)/.*$@\1@i ) ||
	( $srcdir =~ s@(^.*/src)$@\1@i )
	)
{
	# try come common stuff
	my $success = 0;
	foreach $trydir ( "src", "../src" )
	{
		#print STDERR "try $srcdir/$trydir/vpc_scripts\n";
		if ( -e "$srcdir/$trydir/vpc_scripts" )
		{
			$srcdir = "$srcdir/$trydir";
			$success = 1;
			last;
		}
	}
	die "can't determine src dir from $srcdir" unless ( $success );
}

chdir $srcdir;

$extra_args = join(" ", @ARGV );

open( GROUPS, "$srcdir/vpc_scripts/groups.vgc" ) || die "can't open $srcdir/vpc_scripts/groups.vgc";

$ingroup = 0;
while(<GROUPS>)
  {
	s@//.*$@@g;					# comments
	s@[\n\r]@@g;				# line endings
	s@^\s+@@g;					# leading spaces
	s@^\s+$@@g;					# trailing spaces
	s@\"@@g;					# quotes
	$ingroup = 0 if (/}/);
	next if (/{/);
	if (/\$group everything/i)
	  {
		$ingroup = 1;
	  }
	elsif ( $ingroup && (/^(\S+)/) )
	  {
		$workQueue->enqueue( $1 );
	  }
  }
close GROUPS;

$numthreads = 16;

# make a pool of worker threads.
$threads[0] = threads->create( \&printingThread ) ;

for( $i = 1; $i < $numthreads ; $i++ )
  {
	$threads[$i] = threads->create( \&workerFunction );
  }
# wait for all threads to finish
for($i = 1; $i < $numthreads; $i++ )
  {
	$threads[$i]->join();
  }
$printQueue->enqueue( "QUIT" );
$threads[0]->join();

sub printingThread
{
	for(;;)
	{
		my $text = $printQueue->dequeue;
		last if ( $text eq "QUIT" );
		print STDERR $text;
	}
}

sub workerFunction
  {
	my $tnum = threads->self()->tid();
	while( $workQueue->pending )
	  {
		my $project = $workQueue->dequeue_nb();
		if ( length( $project ) )
		  {
			  print STDERR ".";
			  (undef, $filenametmp) = tempfile( "$tmpdir/vpcall_tempXXXXXXXX", OPEN => 0 );
			  $filenametmp =~ s@/@\\@g;
			  my $cmd = "vpc +$project /allgames $extra_args >$filenametmp";
			  #print STDERR threads->self()->tid(),":$cmd:\n";
			  my $output;
			  system($cmd);
			  # check output file
			  if ( open( VPCOUT, $filenametmp ) )
			  {
				  while(<VPCOUT>)
				  {
					  s/[\n\r]//g;
					  next if ( /Copyright/ || ( /Passes CRC/ ) || (/Valve Project Creator/ ) || (/^Source Path/ ) );
					  $output.= "$project:$_\n" if length( $_ );;
				  }
				  close VPCOUT;
			  }
			  unlink $filenametmp;
			  if ( length( $output ) )
			  {
				  $printQueue->enqueue( "\n**$project**\n$output\n" );
			  }
		  }
	  }
  }
