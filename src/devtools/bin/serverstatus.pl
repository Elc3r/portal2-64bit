#!perl
use threads;
use Thread::Queue;
use Win32::API;
use Win32::GUI;
use Win32::Console;
use Win32::Process;
use Win32::Registry qw(HKEY_LOCAL_MACHINE);
use IO::Socket::INET;

$work_queue = new Thread::Queue;							# work for workers
$result_queue = new Thread::Queue;							# results from workers back to ui

my $nworkers = 20;

# start workers for network i/o
foreach $i (0..$nworkers )
{
	push @workers, async{ &runWorker; };
}


#&SetupMainWindow;




my $SetWindowPos = Win32::API->new("user32","SetWindowPos", "LLLLLLL", "L")
	or die "Failed to load SetWindowPos";


open( SERVERLIST, "servers.txt" ) || die "can't open servers.txt";
while(<SERVERLIST>)
{
	s/[\n\r]//g;
	($ip,$minport,$maxport,$name) = (/(\S+)\s+(\d+)\s+(\d+)\s+(.*)$/);
#	$curnode = $server_list->InsertItem( -text => "$ip" );
	for($i = $minport; $i <= $maxport; $i++ )
	{
#		my $child = $server_list->InsertItem( -text => "$i : ", -parent => $curnode );
		$work_queue->enqueue( "$ip $i" );
#		print STDERR "enqueue $ip $i\n";
#		$server_list->EnsureVisible( $child );
#		$server_list->AddString( "$ip $i : " );
 	}
}
#Win32::GUI::Dialog();
foreach $i (0..$nworkers )
{
	$work_queue->enqueue("quit");
}
foreach $_ ( @workers )
{
	$_->join();
}


sub SetupMainWindow
{
	$main_menu = new Win32::GUI::Menu(
									"&Options" => "Options",
									"   >  Always on top" => {-name => "AlwaysOnTop", -checked => $OptAlwaysOnTop }
									);

	$main_window = Win32::GUI::Window->new(-width => 500, -height => 250,
										   -name => "Main",
										   -menu => $main_menu,
										   -topmost => $OptAlwaysOnTop,
										   -text => "Dedicated Server monitor" );
	$main_window->Show();
	$refresh_timer=$main_window->AddTimer('T1', 30000);	# 30 secs is fine if we are not first
	$font = Win32::GUI::Font->new(
								  -size => 14,
								 );

	$chatinput = $main_window->AddTextfield(
											-name   => "ChatText",
											-left   => 5,
											-top    => 150,
											-width => 120,
											-height => 20,
											-onChar    => \&OnChat_char,
										   );

	$server_list=$main_window->AddTreeView(
		-name   => "QueueList",
		-lines => 1,
		-buttons => 1,
		-left   => 5,
		-top    => 35 );
	$lock_button=$main_window->AddButton( -name =>"Lock",-text=>"Lock");
	$release_button=$main_window->AddButton( -name =>"Release",-text=>"Release");
	$yield_button=$main_window->AddButton( -name =>"Yield",-text=>"Yield");
	$drop_button=$main_window->AddButton( -name =>"Leave",-text=>"Leave Queue");
	$refresh_button=$main_window->AddButton( -name =>"Refresh",-text=>"Refresh");
	$gui_setup=1;
	&Main_Resize;											# layout window

}

sub Main_Resize
  {
	  if ( $gui_setup )
	  {
		  $server_list->Width($main_window->Width()-20);
		  $server_list->Height($main_window->Height()-130);
		  $chatinput->Top( $main_window->Height() - 100 );
		  $chatinput->Width($main_window->Width()-20);
		  my $xofs=5;
		  my $yofs=$main_window->Height()-80;
		  for( \$lock_button, \$release_button, \$yield_button, \$drop_button,\$refresh_button)
		  {
			  $$_->Left($xofs);
			  $$_->Top($yofs);
			  $xofs+=$$_->Width+5;
		  }
	  }
  }


sub SaveSettings
  {
    my $key;
    $main::HKEY_LOCAL_MACHINE->Open("SOFTWARE\\servermon", $key)
    or $main::HKEY_LOCAL_MACHINE->Create("SOFTWARE\\servermon", $key);
    $key->Close() if $key;
    undef $key;
    $main::HKEY_LOCAL_MACHINE->Open("SOFTWARE\\servermon\\OPTIONS", $key)
    or $main::HKEY_LOCAL_MACHINE->Create("SOFTWARE\\servermon\\OPTIONS", $key);
    if($key) {
        $key->SetValueEx("AlwaysOnTop", 0, 1, $OptAlwaysOnTop );
        $key->Close();
    }
    return 1;
}

sub LoadSettings
  {
    my $key;
	$main::HKEY_LOCAL_MACHINE->Open("SOFTWARE\\servermon\\OPTIONS", $key);
    if($key)
	  {
		my %val;
		$key->GetValues(\%val);
#        foreach $name (keys %val) {
#		  print "\t$name = $val{$name}[2]\n";
#        }

		
		$OptAlwaysOnTop = $val{'AlwaysOnTop'}[2];
		$main_menu->{AlwaysOnTop}->Checked( $OptAlwaysOnTop ) if ($main_menu );
        $key->Close();
	  }
  }


sub runWorker
{
	$SIG{'KILL'} = sub { threads->exit(); };
	for(;;)
	{
		$_ = $work_queue->dequeue;
#		print STDERR "process $_\n";
		return if (/quit/);
		my ($ip, $port) = /(\S+) (\d+)/;
		#print STDERR "process ip $ip $port\n";
		my $sock = IO::Socket::INET->new(PeerAddr => $ip,
										 PeerPort => $port,
										 Proto    => 'tcp');
		if ($sock && ($sock->connected() ) )
		{
#			print STDERR "connect $ip $port\n";
			print $sock "xlsp_private_key; status\n";
			$ret .= "===Status for $ip $port\n";
			my $got_status_output = 0;
			while(<$sock>)
			{
				#print STDERR "got $_\n";
				s/[\n\r]//g;
				if ( length($_) )
				{
					$ret=$ret."KEY=$1\n" if (/xlsp_private_key.*=\s*\"(.*)\"/);
					my $is_status_line = 0;
					if (/^(hostname|version|udp\/ip|map|players)\s+:/)
					{
						$got_status_output = 1;
						$ret.="$_\n";
						$is_status_line = 1;
					}
					elsif (/^\#/)
					{
						$is_status_line = 1;
						$got_status_output = 1;
						$ret .= "$_\n" unless (/userid\s+name/); # skip comment line
					}
					last if ( ( ! $is_status_line ) && ( $got_status_output ) );
				}
			}
			close $sock;
			print $ret unless($ret=~/\(hibernating/);
			$result_queue->enqueue( $ret );
		}
		else
		{
			#print STDERR "no con to $ip $port\n";
		}

	}
}

