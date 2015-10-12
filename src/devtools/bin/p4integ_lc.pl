#!/usr/bin/perl -w
use FindBin;
use Getopt::Long;
use threads;
use Thread::Queue;
use Data::Dumper;
use Time::HiRes qw(gettimeofday tv_interval);
use strict;

use lib "$FindBin::Bin/../lib";
use P4Run;

# unbuffer stdout for progress output
local $| = 1;

my @exceptions = map { lc $_ } qw(
	//ValveGames/main/src/antlr
	//ValveGames/main/src/BinkSDK
	//ValveGames/main/src/cairo
	//ValveGames/main/src/common/antlr
	//ValveGames/main/src/common/bink
	//ValveGames/main/src/common/bink_x360
	//ValveGames/main/src/common/cairo
	//ValveGames/main/src/common/dx11sdk
	//ValveGames/main/src/common/maya
	//ValveGames/main/src/common/Miles
	//ValveGames/main/src/common/modo
	//ValveGames/main/src/common/opengl
	//ValveGames/main/src/common/p4api
	//ValveGames/main/src/common/python
	//ValveGames/main/src/common/xsi
	//ValveGames/main/src/devtools/bin
	//ValveGames/main/src/devtools/lib
	//ValveGames/main/src/dx10sdk
	//ValveGames/main/src/dx9sdk
	//ValveGames/main/src/ivp
	//ValveGames/main/src/lib/common/dx11sdk
	//ValveGames/main/src/lib/common/x64/dx11sdk
	//ValveGames/main/src/lib/common/win64/dx11sdk
	//ValveGames/main/src/liblbfgs
	//ValveGames/main/src/libparsifal-0.8.3
	//ValveGames/main/src/lua
	//ValveGames/main/src/maxsdk
	//ValveGames/main/src/p4api
	//ValveGames/main/src/VPhysicsNx
	//ValveGames/main/src/utils/WMPSDK
	//ValveGames/main/src/vscript/languages/squirrel
	//ValveGames/main/src/sdktools/maya
	//ValveGames/main/src/sdktools/modo/lxVsDmxIO
	//ValveGames/main/src/sdktools/python
	//ValveGames/main/src/sdktools/xsi
	//ValveGames/main/src/tier0/DESKey
	//ValveGames/main/src/vscript/languages/gm/EditorHighlighters
);

use constant THREAD_COUNT => 4;

my $start = [gettimeofday];
my %options = ();

GetOptions(\%options, "help", "branch=s", "source=s", "change=i", "Dt", "Ds", "Di", "d", "f", "h", "i", "o", "n", "r", "t", "v", "verbose|vv")
	|| PrintHelp();
PrintHelp() if $options{help};

my $verbose = $options{verbose} ? 1 : 0;
my $change = 0;
my $change_name = "";

P4Run::Verbose($verbose);

if ($options{change})
{
	$change = $options{change};
	my ($info) = P4Run("change", "-o", $change);
	$change_name = $info->{Description};
}

if ($options{branch})
{
	my $branch = $options{branch};

	unless ($change)
	{
		$change_name = "Integrate To Lower Case: $branch";
		$change = P4Run::FindChange($change_name) || P4Run::NewChange($change_name);
		$options{change} = $change;
	}
	

	P4Integrate($change, \%options);
}
elsif (@ARGV == 2)
{
	my $src = shift @ARGV;
	my $dst = shift @ARGV;

	unless ($change)
	{
		# Locate or create change list to record changes to
		$change_name = "Integrate To Lower Case: $src to $dst";
		$change = P4Run::FindChange($change_name) || P4Run::NewChange($change_name);
		$options{change} = $change;
	}
	P4Integrate($change, \%options, $src, $dst);
}
else
{
	PrintHelp();
}

# print out change list
system('p4', 'change', '-o', $change) if $verbose;
print "CL$change: $change_name\n";
my $stop = [gettimeofday];
printf("Elapsed: %.3fs\n", tv_interval($start, $stop));
exit 0;

sub PrintHelp
{
	exec("p4", "help", "integrate");
}

# Threaded Integration Implementation

sub P4Integrate
{
	my $change = shift;
	my $options = shift;
	my $src = shift;
	my $dst = shift;

	my @options = map { "-$_" } grep { $_ !~ /branch|source|change|verbose/ } keys %{$options};
	push(@options, "-b", $options->{branch}) if $options->{branch};
	push(@options, "-s", $options->{source}) if $options->{source};
	push(@options, "-c", $options->{change}) if $options->{change};
	push(@options, $src) if $src;
	push(@options, $dst) if $dst;

	my @integs = P4Run('integrate', '-n', @options);

	P4IntegrateSimple($options, @integs) if $^O eq 'MSWin32';
	P4IntegrateThreaded($options, @integs) if $^O ne 'MSWin32';
	print "!\n" unless $verbose;
}


sub P4IntegrateSimple
{
	my $options = shift;
	my @integs = @_;

	for my $integ (@integs)
	{
		next unless $integ->{fromFile};
		next unless $integ->{startFromRev};
		next unless $integ->{endFromRev};

		P4IntegrateLC($integ, $options);
	}
}

sub P4IntegrateThreaded
{
	my $options = shift;
	my @integs = @_;

	my $queue = new Thread::Queue;
	for my $integ (@integs)
	{
		next unless $integ->{fromFile};
		next unless $integ->{startFromRev};
		next unless $integ->{endFromRev};

		my $data = Data::Dumper->Dump([$integ], [qw/integ/]);
		$queue->enqueue($data);
	}

	my @threads = ();
	for (1..THREAD_COUNT)
	{
		my $thread = threads->create('P4IntegrateHandler', $queue, $options);
		push @threads, $thread;
	}

	for my $thread (@threads)
	{
		$thread->join();
	}
}

sub P4IntegrateHandler
{
	my $queue = shift;
	my $options = shift;

	while(my $data = $queue->dequeue_nb)
	{
		my $integ = {}; 
		eval $data;
		P4IntegrateLC($integ, $options);
	}
}


sub P4IntegrateLC
{
	my $integ = shift;
	my $options = shift;
	my @options = map { "-$_" } grep { $_ !~ /branch|source|change|verbose/ } keys %{$options};
	push(@options, "-c", $options->{change}) if $options->{change};

#... depotFile //ValveGames/source2/main/src/common/persistent_item_system.cpp
#.. clientFile /home/milton/main/source2/main/src/common/persistent_item_system.cpp
#.. workRev 1
#.. action integrate
#.. ... otherAction sync
#.. fromFile //ValveGames/main/src/common/persistent_item_system.cpp
#.. startFromRev 15
#.. endFromRev 16

	my $src = "$integ->{fromFile}#$integ->{startFromRev},#$integ->{endFromRev}";
	my $dst = LowerCase($integ->{depotFile});

	P4Run('integrate', @options, $src, $dst);
	print "." unless $verbose;
}

sub LowerCase
{
	my $file = shift;
	if (grep { $file =~ m|^$_/|i } @exceptions )
	{
		$file =~ s/\s/_/g;
		return $file;
	}
	
	$file =~ s/\s/_/g;
	return lc $file;
}
