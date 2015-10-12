#!/usr/bin/perl -w
use Fcntl qw/:seek/;
use Template;
use MIME::Parser;
use File::Basename;
use Data::Dumper;
use strict;

open STDOUT, '>>c:\temp\analyze.txt';
open STDERR, '>>c:\temp\analyze.txt';

local $ENV{PATH}='c:\progra~1\debugg~1;c:\windows;c:\windows\system32;c:\progra~1\Microsoft Xbox 360 SDK\bin\win32;c:\progra~2\perforce';

print 'START\n';
my $parser = new MIME::Parser;
$parser->output_dir('c:\temp\analyze');
print 'PARSE\n';
my ($entity, $msg, $files) = save_attachment($parser, \*STDIN);
if ($files)
{
	print 'PROCESS\n';
	for my $file (@$files)
	{
		process_item($file);
		send_report($entity, $msg, "$file.txt", $file);
		unlink("$file.txt");
	}
}
print 'END\n';

$parser->filer->purge;
exit(0);

sub save_attachment 
{
	my $parser = shift;
	my $fh = shift;
	
	my $entity = $parser->parse($fh);
	print "ENTITY: ", $entity->dump_skeleton, "\n";
	my $msg = "";
	my $temp_files = [];

	my @parts = $entity->parts ? ($entity->parts) : ($entity);
	my $i = 0;
	for my $part (@parts)
	{
		print "$i: Type: ", $part->effective_type, "\n";
		if ($part->mime_type ne 'application/octet-stream')
		{
			if ($part->mime_type eq 'multipart/alternative')
			{
				($part) = grep { $_->mime_type eq 'text/plain' } $part->parts;
				$msg = $part->bodyhandle->as_string;
				print "$i: SubType: ", $part->effective_type, "\n";
			}
			$i++;
			next;
		}

		push @{$temp_files}, $part->bodyhandle->path;
		$i++;
	}
	
	return ($entity, $msg, $temp_files);
}

sub process_item
{
	my $item = shift;
	my @cmd = ();

	if ($item =~ /\.mdmp/)
	{
		@cmd = ('c:\progra~1\debugg~1\cdb.exe');
	}
	else
	{
		@cmd = ('C:\Program Files\Microsoft Xbox 360 SDK\bin\win32\i386kd.exe'); 
	}

	push @cmd, 	'-lines', 
			'-cf', 'c:\analyze\analyze.txt', 
		        '-z', $item, 
		        '-logo', "$item.txt";
	print join(" ", @cmd), "\n";
	system(@cmd);
}

sub send_report
{
	my $email = shift;
	my $msg = shift;
	my $file = shift;
	my $dump_file = shift;

	my $head = $email->head;

	my $from = $head->get('From');
	chomp $from;

	unless ($from =~ s/^\"(.*)\".*/$1/)
	{
		unless ($from =~ s/.*\((.*)\)$/$1/)
		{
			$from =~ s/.*<(.*)>.*/$1/;
		}
	}

	my ($html_report, $bucket_id) = format_report($file, $from, $msg);

	my $reply =  MIME::Entity->build(
		Type => 'multipart/mixed',
		To => $head->get('From'),
		From => '"Minidump Analyzer" <minidumps@valvesoftware.com>',
		Sender => '"Minidump Analyzer" <minidumps@valvesoftware.com>',
		Cc => 'milton@valvesoftware.com',
		Subject => "[Dump $bucket_id]: ".$head->get('Subject'));
	$reply->attach(Data => $html_report, Type=>"text/html", Disposition=>'inline');
	$reply->attach(Path => $dump_file, Type=>"application/octet-stream", Disposition=>'attachment');

	if ($head->get('Cc'))
	{
		$reply->head->set('Cc', $reply->head->get('Cc').",".$head->get('Cc'));
	}

	$reply->smtpsend();
}

sub format_report
{
	my $file = shift;
	my $from = shift;
	my $msg = shift;

	open(my $fh, $file);
	my $header = ReadHeader($fh);
	my $report = $header->{DUMP_TYPE} eq 'WINDOWS' ? ReadReport($fh) : ReadXBoxReport($fh);
	my $modules = ReadModules($fh);
	my $full_text = ReadAllText($fh);
	FindP4Files($report, $modules);

	return (HTMLReport($header, $report, $modules, $full_text, $from, $msg), $report->{DEFAULT_BUCKET_ID});
}

sub ReadHeader
{
	my $fh = shift;
	my $header = {};

	while(my $line = <$fh>)
	{
		if ($line =~ /^Loading Dump File \[(.+)\]/)
		{
			$header->{DUMP_FILE} = $1;
			$header->{DUMP_TYPE} = 'WINDOWS' if ($header->{DUMP_FILE} =~ /\.mdmp/);
			$header->{DUMP_TYPE} = 'XBOX' if ($header->{DUMP_FILE} =~ /\.dmp/);
		}
		elsif ($line =~ /Comment: \'(.+)/)
		{
			my $comment = $1;
			if ($comment !~ /\'\s*$/)
			{
				local $/ = "'";
				$comment .= <$fh>;
			}
			$comment =~ s/\'\s*$//s;			
			$header->{COMMENT} = $comment;
		}
		elsif ($line =~ /Version \d+ \(.+?\)/)
		{
			chomp $line;
			$header->{OS} = $line;
		}
		elsif ($line =~ /Process Uptime: (.+)/)
		{
			$header->{UPTIME} = $1;
		}
		elsif ($line =~ /^\d:\d\d\d>/)
		{
			last;
		}
	}
	
	#print Dumper($header), "\n";

	return $header;
}

sub ReadReport
{
	my $fh = shift;

	while(my $line = <$fh>)
	{
		last if $line =~ /^\d:\d\d\d> !analyze/;
	}
	
	return if eof($fh);

	my $report = {};
	local $/="\r\n\r\n";
	while(my $block = <$fh>)
	{
		chomp $block;
		next unless $block =~ /^(\w+):\s+(.*)/s;
		last if ($1 eq 'Followup');
		if ($1 eq 'STACK_TEXT')
		{
			for my $line (split("\r\n", $2))
			{
				next unless $line =~ /^([\da-f]{8})\s+([\da-f]{8})(?:\s+([\da-f]{8})\s+([\da-f]{8})\s+([\da-f]{8}))?(?:\s+(\S+)(?:\s+\[(.*) \@ (\d+)\])?)?/;
				my $frame = {
					CHILD => $1,
					RETURN_ADDR => $2,
					ARGS => [$3, $4, $5],
					FUNC => $6,
					FILE => $7,
					LINE => $8
				};				
				push @{$report->{STACK_TEXT}}, $frame;
			}
		}
		else
		{
			$report->{$1} = $2;		
		}
	}

	$/ = "\r\n";
	while(my $line = <$fh>)
	{
		chomp $line;
		next unless $line =~ /^\d:\d\d\d> r$/;
		while($line = <$fh>)
		{
			chomp $line;
			last if $line =~ /^\d:\d\d\d>/;
			$report->{REGISTERS} .= "$line\n";
		}
		last;
	}
	
	#print Dumper($report), "\n";
	return $report;
}

sub ReadXBoxReport
{
	my $fh = shift;

	my $report = {};
	my $line;
	while($line = <$fh>)
	{
		next unless $line =~ /^\d:\d\d\d> r$/;
		while($line = <$fh>)
		{
			last if $line =~ /^\d:\d\d\d>/;
			$report->{REGISTERS} .= $line;
		}
		chomp $report->{REGISTERS};
		last;
	}
	
	if ($line && $line !~ /^\d:\d\d\d> kv/)
	{
		while($line = <$fh>)
		{
			last if $line =~ /\d:\d\d\d> kv/;
		}		
	}

	return $report if eof($fh);

	while(my $line = <$fh>)
	{
		chomp $line;
		last if $line =~ /\d:\d\d\d>/;
		next unless $line =~ /^([\da-f]{8}) ([\da-f]{8}) : ([\da-f]{8}) ([\da-f]{8}) ([\da-f]{8}) ([\da-f]{8}) : (\S+)(?:\s+\[(.*) \@ (\d+)\])?/;
		my $frame = {
			CHILD => $1,
			RETURN_ADDR => $2,
			ARGS => [$3, $4, $5, $6],
			FUNC => $7,
			FILE => $8,
			LINE => $9
		};
		push @{$report->{STACK_TEXT}}, $frame;
	}
	#print Dumper($report), "\n";
	return $report;
}


sub ReadModules
{
	local $/ = "\r\n";
	my $fh = shift;
	my $modules = [];
	my $line;
	while($line = <$fh>)
	{
		last if $line =~ /^\d:\d\d\d> lm lv/;
	}		
	chomp $line;
	#print "LINE0: $line\n";
	$line = <$fh>;								# Skip Header
	$line = <$fh>;								# Read first line
	chomp $line;
	while($line && $line !~ /^\d:\d\d\d>/)
	{
		my $module = {};
		last unless $line =~ /^([\da-f]{8}) ([\da-f]{8})\s+(\S+)(?:\s+\w)?\s+(\(.*\))(?:\s+(.+))?/;
		#print "LINE1: $line\n";
		@{$module}{qw/START END NAME TYPE FILE/} = ($1, $2, $3, $4, $5);
		
		while($line = <$fh>)
		{
			chomp $line;
			last unless $line =~ /^\s+([^:]+):\s+(.+)$/;
			my $key = uc $1;
			$key =~ s/[^\w\d]/_/g;			
			$module->{$key} = $2;
		}		
		#print "LINE2: $line\n";
		#print Dumper($module), "\n";
		push @{$modules}, $module;
	} 

	#print Dumper($modules), "\n";

	return $modules;
}

sub ReadAllText
{
	my $fh = shift;
	seek($fh, 0, SEEK_SET);
	local $/ =  undef;
	my $text = <$fh>;
	return $text;
}

sub HTMLReport
{
	my $header = shift;
	my $report = shift;
	my $modules = shift;
	my $full_text = shift;
	my $from = shift;
	my $msg = shift;

	if ($report->{REGISTERS})
	{
		$report->{REGISTERS_HTML} = $report->{REGISTERS};
		$report->{REGISTERS_HTML} =~ s|([\w\d]+)=([\da-f`]+)|<span class="register">$1</span>=<span class="addr">$2</span>|gs;
	}

	my $vars = {
		header => $header,
		report => $report,
		modules => $modules,
		full_text => $full_text,
		from => $from,
		msg => $msg,
		pad => sub {\&pad_filter},
		html => sub {\&html_filter},
	};

	my $html_report = "";
	my $template = Template->new({INCLUDE_PATH => '/cygdrive/c/Analyze'});
	$template->process('report.html.tmpl', $vars, \$html_report) || die $template->error();
	return $html_report;
}

sub OpenP4Revision
{
	my $dir = shift;

	$dir =~ s|^([a-z]):|/cygdrive/$1|;
	$dir =~ tr|\\|/|;
	print "OPEN $dir\n";
	if (open(my $fh, "$dir/p4revision.txt"))
	{
		#print "OPENED $dir\n";
		while(my $line = <$fh>)
		{
			#print "LINE $line";
			next unless $line =~ m!^p4 (sync|print).*(".+"|//.*)\@(\d+)!;
			my $op = $1;
			my $path = $2;
			my $change = $3;

			if ($op eq 'print')
			{
				$path =~ s|/game/.*|/src/...|;
			}
			# try to map steam path?!?!?
			$path =~ s|/client/.*|/src/...|;

			$path = dirname($path);

			#print "P4: $path: $change\n";
			return ($path, $change);
		}
	}
}

sub P4GetLines
{
	my $path = shift;
	my $line = shift;
	my $func = shift;

	my @lines = `p4 print "$path"`;
	if (@lines)
	{
		shift @lines;
		my $start = $line >= 12 ? $line - 12 : 0;
		my $stop  = $line+10 <= $#lines ? $line+10 : $#lines;

		my $min_dist = 20;
		my $min_index = -1;
		for my $index ($start..$stop)
		{
			#print "LINE: $func: $index: $lines[$index]\n";
			if ($lines[$index] =~ /$func/) 
			{
				my $dist = $line > $index ? $line-$index : $index-$line;
				#print "HIT: $func: $index: $dist <=> $min_dist: $lines[$index]\n";
				if ($dist < $min_dist)
				{
					$min_index = $index;
					$min_dist = $dist;
				}
			}
		}

		if ($min_index < 0)
		{
			$min_index = $line-1;
			#print "MISS: $func: $line: $lines[$min_index]\n";
		}

		#$start = $min_index - 4 >= $start ? $min_index - 4 : $start;
		#$stop = $min_index + 4 <= $stop ? $min_index + 4 : $stop;

		my $snippet = [ @lines[$start..$stop] ];							
		#print Dumper($snippet), "\n";
		return ($start+1, $min_index+1, $snippet);
	}
	return (-1, -1, []);
}

sub FindP4Files
{
	my $report = shift;
	my $modules = shift;
	
	my $last_change = 0;
	my $paths = {};
	my $module_map = {};

	for my $module (@{$modules})
	{
		if ($module->{FILE})
		{
			my $path = $module->{FILE};
			$path =~ tr|\\|/|;
			my ($depot_path, $change) = OpenP4Revision(dirname($path));
			if ($change)
			{
				$module_map->{$module->{NAME}} = {PATH => $depot_path, CHANGE => $change};
			}
		}
	}

	print Dumper($module_map), "\n";

	local $ENV{'P4USER'} = 'milton';
	local $ENV{'P4PORT'} = 'perforce:1666';

	my $next_func = "";
	for my $frame (@{$report->{STACK_TEXT}})
	{
		my $p4path = $frame->{FILE};
		$p4path =~ tr|\\|/|;
		my ($module, $func) = split('!', $frame->{FUNC});
		my $p4root = $module_map->{$module}{PATH};


		if ($p4root && $p4path =~ s|^.*/src/|$p4root/|)
		{
			#print "P4MAP: $module: $p4root: $frame->{FILE}: $p4path: $module_map->{$module}{CHANGE}\n";
			$p4path .= "\@$module_map->{$module}{CHANGE}";
			$frame->{P4PATH} = $p4path;
			($frame->{LINES_START}, $frame->{LINES_MARK}, $frame->{LINES}) = P4GetLines($p4path, $frame->{LINE}, $next_func);
		}

		$func =~ s/.*:://;
		$func =~ s/\+0x[0-9a-f]+$//;
		$next_func = $func;
		#print "FUNC: $frame->{FUNC} => $func\n";
	}

	#print Dumper($report->{STACK_TEXT}), "\n";
}

sub pad_filter
{
	my $text = shift;
	$text = sprintf("%05d", $text);
	return $text;
}

sub html_filter
{
	my $text = shift;
	$text =~ s/^(\t+)/"\&nbsp;"x(2*length($1))/e;
	return $text;
}
