#!/usr/bin/perl -w
use FindBin;
use Getopt::Long;
use Pod::Usage;
use Net::SMTP;
use POSIX qw(strftime);
use Data::Dumper;
use lib "$FindBin::Bin/../lib";
use AutoBuilder::Incremental;
use P4Run;
use strict;

my %DefaultOptions = (
	'mailfrom' => 'autobuilder@valvesoftware.com',
	'mailto' => ['milton@valvesoftware.com'],
	'noinform' => 0,
	'review' => 0,
	'log' => '',
	);

my @OptionList = (
	"list",
	"mailto:s",
	"mailfrom:s",
	"log:s",
	"noinform",
	"review", 
	"help|?");

my $template = Template->new(INCLUDE_PATH => "$FindBin::Bin/../lib/AutoBuilder/templates");
my $autobuilder = ParseOptions();
my @pending = $autobuilder->GetPendingChanges();
my @errors = unique(grep { /\S/ } $autobuilder->Build());
my %stats = $autobuilder->BuildStats();

my $vars = {
	target => $autobuilder->GetCurrentTargetName(),
	errors => \@errors, 
	stats => \%stats, 
	pending => \@pending,
	'last' => $autobuilder->GetLastChange(),
	last_ok => $autobuilder->GetLastOkChange(),
	current => $autobuilder->GetCurrentChange(),
	error_filter => sub {\&ErrorFilter},
	date_filter => sub {\&DateFilter},
	change_url_filter => sub {\&ChangeURLFilter},
	time_filter => sub {\&TimeFilter},
};

if (@errors)
{
	SendErrorReport($template, $autobuilder, $vars);
}
else
{
	$autobuilder->Submit();
	SendSuccessReport($template, $autobuilder, $vars);
}

PrintReport($template, $autobuilder, $vars);
exit(@errors > 0);

sub unique
{
	my %seen = ();

	return grep { (!exists($seen{$_}) && ($seen{$_} = 1)) } @_;
}

sub AutoBuilderFactory
{
	my $target = shift;
	my $options = shift;
	my $autobuilder;

	if ($options->{review})
	{
		$autobuilder = new AutoBuilder::Incremental($target, $options);
	}
	else
	{
		$autobuilder = new AutoBuilder($target, $options);
	}

	return $autobuilder;
}

sub SendErrorReport
{
	my $template = shift;
	my $autobuilder = shift;
	my $vars = shift;

	SendReport($template, $autobuilder, $vars, "error_report.email.tmpl", "Error report for $vars->{target}");
}

sub SendSuccessReport
{
	my $template = shift;
	my $autobuilder = shift;
	my $vars = shift;
	
	SendReport($template, $autobuilder, $vars, "success_report.email.tmpl", "Success report for $vars->{target}");
}

sub SendReport
{
	my $template = shift;
	my $autobuilder = shift;
	my $vars = shift;
	my $file = shift;
	my $subject = shift;
	my $message = "";

	$template->process($file, $vars, \$message) || die $template->error();

	my @recipients = $autobuilder->GetOption('noinform') ? () : GetPendingUsers($vars->{pending});
	my $sender = $autobuilder->GetOption('mailfrom');

	if ($autobuilder->GetOption('mailto'))
	{
		push @recipients, @{$autobuilder->GetOption('mailto')};
	}

	SendMessage($template, $autobuilder, \@recipients, $sender, $subject, $message);
}

sub SendMessage
{
	my $template = shift;
	my $autobuilder = shift;
	my $recipients = shift;
	my $sender = shift;
	my $subject = shift;
	my $message = shift;
	my @recipient_list = unique(@{$recipients});

	my $vars = 
	{
		target => $autobuilder->GetCurrentTargetName(),
		sender => $sender,
		subject => $subject,
		recipients => \@recipient_list
	};

	my $header = "";
	$template->process("header.email.tmpl", $vars, \$header) || die $template->error();

	my $smtp = Net::SMTP->new('exchange.valvesoftware.com');
	$smtp->mail($sender);
	$smtp->to(@recipient_list);
	$smtp->data();
	$smtp->datasend($header);
	$smtp->datasend($message);
	$smtp->dataend();
	$smtp->quit;
}

sub PrintReport
{
	my $template = shift;
	my $autobuilder = shift;
	my $vars = shift;

	$template->process("report.txt.tmpl", $vars) || die $template->error();
}

sub DateFilter
{
	my $time = shift;
	my $date = strftime('%Y/%m/%d', localtime($time));
	return $date;
}

sub ChangeURLFilter
{
	my $change = shift;
	return sprintf('<a href="http://p4web.valvesoftware.com/%d?ac=10">%d</a>', $change, $change);	
}

sub ErrorFilter
{
	my $text = shift;

	$text =~ s|^(.*\berror.*)$|<span class="error">$1</span>|i;
	return $text;
}

sub TimeFilter
{
	my $time = shift;

	my $hh = int($time/3600);
	my $mm = int($time/60)%60;
	my $ss = $time - ((($hh*60)+$mm)*60);

	return sprintf("%02d:%02d:%04.1f", $hh, $mm, $ss);
}

sub GetPendingUsers
{
	my $pending = shift;
	return unique grep { /\S/ } map { my ($user) = P4Run('user', '-o', $_->{user}); ($user && $user->{Email}) || ''; } @{$pending};
}

sub OpenLog
{
	my $log = shift;

	open(STDOUT, ">>", $log);
	open(STDERR, ">>", $log);
	$| = 1;
}

sub ParseOptions
{
	my %options = (%AutoBuilder::DefaultOptions, %DefaultOptions);

    # parse command line options
	GetOptions( \%options, @AutoBuilder::OptionList, @OptionList) || pod2usage(2);

	pod2usage(1) if $options{'help'};	

	if ($options{'log'})
	{
		OpenLog($options{'log'});
	}

	if ($options{'list'})
	{
		AutoBuilder::ListTargets();
		exit 0;
	}

	unless (@ARGV)
	{
		warn "ERROR: Missing target\n";
		AutoBuilder::ListTargets();
		exit 1;
	}
	
	my $target = shift @ARGV;
	my $autobuilder = AutoBuilderFactory($target, \%options);
	unless ($autobuilder)
	{
		AutoBuilder::ListTargets();
		exit 1;
	}

	P4Run::Verbose(1) if ($options{'verbose'});

	return $autobuilder;
}

#======================================================================
# Bootstrapping code
#======================================================================
BEGIN 
{
	eval "require Template";
	if ($@)
	{
		local $ENV{http_proxy}='http://squid.valvesoftware.com/';

		print "Cannot locate Template::Toolkit\n";
		print "Trying to install perl module.\n";
		if ($^O eq 'MSWin32')
		{
			print "ppm install Template::Toolkit\n";
			system('ppm', 'install', 'Template::Toolkit');
		}
		else
		{
			if (-e '/etc/redhat-release')
			{
				print "Enter your root password\n";
				print "yum install perl-Template-Toolkit\n";
				system('su', '-c', 'yum install perl-Template-Toolkit');
			}
			elsif (-e '/etc/debian_version')
			{
				print "Enter your root password\n";
				print "apt-get install libtemplate-toolkit-perl\n";
				system('su', '-c', 'apt-get install libtemplate-toolkit-perl');
			}
			else
			{
				print "Enter your password if you have sudo access\n";
				print "perl -MCPAN -e 'install Template::Toolkit'\n";
				system('sudo', 'perl -MCPAN -e "install Template"');
			}
		}
	}

	eval "require Template";
	die "Failed to install required module Template::Toolkit\n" if $@;
}



__END__

=head1 NAME

autobuilder.pl - class for managing autobuilding from perforce

=head1 SYNOPSIS

autobuilder.pl [options] <target>

  Options:
    -list                   Lists available targets
	-review                 Processes the changelists one at a time
    -mailto <email>         Send error reports to this address
    -mailfrom <email>       Set the from address of the reports
    -change <changelist>    Builds a specific change list (implies -updatestatus)
    -onlyifnew              Only build if the last changelist is newer than the last build
    -nosync                 Skips the sync to the current changelist
    -novpc                  Skips regenerating the project files
    -nobuild                Skips the build step (useful for just running unit tests)
    -norebuild              Performs incremental build rather than a rebuild
	-nosubmit               Skips submission of binaries
    -noupdatestatus         Skips updating of the last changelist built
    -noinform               Skips sending any reports
    -verbose                Enables more information
    -help                   Displays this text

=head1 DESCRIPTION

B<autobuilder.pl> builds a specific target. Targets are defined in the
B<autobuilder.cfg> that lives in the same directory as the autobuilder.pl
script. 

The autobuilder is designed to be run in many different ways. The
default behavior is to process the latest change list, combining all
the changes since the last run. With -review option, the autobuilder
will process the changelist submitted immediately after the changelist
previously autobuilt. A changelist can also be explicitly built using
the -change option.

By default the autobuilder will just do check builds. It will not
submit the compiled results into Perforce. Specifying the -submit
option will force the binaries to be submitted. 

Builds are incremental by default. Specifying -rebuild will ensure a
clean build. Exactly what gets built is controlled by the vpcoptions
and vpcgroup keywords specified in the TARGETS section below. 

The -onlyifnew option is used by the daemon wrapper script to only run
the autobuild if new changes are available.

The various -no* options are used for debugging purposes only.

=head2 TARGETS

Targets have a name, plus an optional system designation. The system
designation defines on which system the target is valid on. For Posix
based systems (Linux/OSX) the system is the username@hostname. For
Windows systems, it is just the hostname.

A target in the autobuilder.cfg can contain most of the command line
options (exclusing the hyphen prefix). If the command line option does
not take an argument, then a value of 1 should be used. 

There are additional target options, which are listed below:

    rootdir <directory>         The directory where the source and game trees are located
    gamedir <directory>         The directory containing the game files
    srcdir <directory>          The directory containing the source files
    srcperforce <directory>     The Perfoce depot path (excluding the // prefix) of the source directory
    buildmethod <type>          The build mechanism to use (available options: Visual Studio, Incredibuild, VCBuild, Posix)
    platform <name>             Specifies the target platform for the build (available options: win32, 360, linux, osx)
    cfg <config>                The configuration name to build with
    vpcgroup <group>            The VPC group to generate a project and solution files for
    vpcfilter <filter>          A VPC filter to apply, can be specified multiple times (default is allgames)
    vpcoptions <options>        VPC options not including the vpc group or project selectors
    mkslnoptions <options>      MKSLN options (forces the use of mksln.pl for solution building)
    prebuild <command>          Prebuild command, can be specified multiple times
    postbuild <command>         Postbuild command, can be specified multiple times

All options can contain special tags that will be expanded at run
time. The following tags are currently supported:

    %CHANGELIST%                The change list being built
    %TARGET%                    The name of the target
    %SOLUTION%                  The name of the solution file

Here is an example:

target main_release [srcbuilder01]
 rootdir c:/dev/main
 gamedir c:/dev/main/game
 srcdir c:/dev/main/src
 srcperforce ValveGames/main/src/...
 platform win32
 cfg Release|Win32
 buildmethod VisualStudio
 vpcgroup console
 vpcfilter allgames
 vpcoptions /p4sln %SOLUTION% %CHANGELIST%
 mailto srcdev@valvesoftware.com
 prebuild attrib -r lib\public\*.lib
 prebuild attrib -r lib\common\*.lib
 nosubmit 1

target main_360_release [srcbuilder02]
 rootdir c:/dev/main
 gamedir c:/dev/main/game
 srcdir c:/dev/main/src
 srcperforce ValveGames/main/src/...
 platform 360
 cfg Release|360
 buildmethod Incredibuild
 vpcgroup console
 vpcfilter allgames
 vpcfilter x360
 mkslnoptions -x360 %SOLUTION% 
 mailto aarons@valvesoftware.com
 postbuild echo I just build changelist %CHANGELIST%

target l4d2_release_linux [milton@l4d2-build.valvesoftware.com]
 rootdir /home/milton/dev/main
 gamedir /home/milton/dev/main/game
 srcdir /home/milton/dev/main/src
 srcperforce ValveGames/l4d/main/src/...
 platform linux
 buildmethod Posix
 mailto milton@valvesoftware.com

=cut
