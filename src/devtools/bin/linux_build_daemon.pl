#! perl

for(;;)
{
	&get_mutex;
	open(BUILDER, "perl autobuilder.pl --mailto=srcdev --mailfrom=linux_l4d_autobuilder --ignoremutex --onlyifnew --sync --noinform l4d_release_linux|" )
	|| die "cant pipe";
	while(<BUILDER>)
	{
		print;
	}
	if ( -e "last_errors.txt" )
		{
			print STDERR "errors in last_errors.txt!";
		}
	else
		{
	# now, we have built. lets check in if no errors
			print `p4 revert -a`;
			print `p4 submit -d linux_autobuild`;
		}
		print `p4 counter l4d_src_lock_cgreen 0`;
		sleep ( 60 * 60 );		# don't try again for an hour
}

sub get_mutex
{
	my $gotit = 0;
	for(;;)
	{
		open( CTR_STATUS,"p4 counters|" ) || die "can't pipe";
		my $blocked=0;
		my $inqueue = 0;
		while(<CTR_STATUS>)
		{
			if ( /l4d_src_lock_(.*)\s+=\s+1/)
				{
					if ( $1 eq "cgreen" )
						{
							print STDERR " I got the lock!\n";
							$gotit = 1;
						}
					else
						{
							$blocked=1;
						}
				}
			if ( ( /l4d_src_wait_cgreen\s+=\s+(\d+)$/) && ( $1 > 0 ) )
			{
				$inqueue = 1;
				print STDERR " I am in the queue $1\n";
			}

		}
		close CTR_STATUS;
		if (!$blocked  && ( !$gotit ) )
			{
				print STDERR "grab lock\n";
				`p4 counter l4d_src_lock_cgreen 1`;
				my $cmd="p4 counter l4d_src_got_time_cgreen ".time;
				print STDERR "do $cmd\n";
				`$cmd`;
			}
		elsif ( ! $inqueue )
		{
			print STDERR "someone has the lock, I will queue\n";
			my $cmd="p4 counter l4d_src_wait_cgreen ".time;
			print "$cmd\n",`$cmd`;
		}
		sleep 10 unless ($gotit);
		return if ( $gotit);
	}

}
	



