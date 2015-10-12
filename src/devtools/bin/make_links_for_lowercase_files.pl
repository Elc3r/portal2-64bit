#!/bin/perl

# in order to work around the linux case problem without using steam to populate your tree (i.e. when going through perforce), you can use this script on your game directory.
# what it does is find every filename containing and upper case filename, and create a symbolic link with the lower case name.

use File::Find;
use Cwd 'abs_path';


# handle the directories, making lower case versions
finddepth({ wanted =>\&ProcessDir, no_chdir=>1 },"." );

# first, create links for all files that have upper case in their names
find({ wanted => \&ProcessFile, no_chdir => 1 }, '.');

sub ProcessDir
{
	return unless( -d $_ );
	my $lcname = lc($_);
	return if ($_) eq $lcname;
	return if ( -e $lcname );
	print STDERR "mkdir $lcname\n";
	mkdir $lcname, 0777;
}


sub ProcessFile
  {
	return if (-d $_ );			# don't do anything for dirs
	$_ = abs_path($_);
	my $lcname = lc($_);
	return if ($_) eq $lcname;
	return if ( -e $lcname );
	my $cmd = "ln -s \"$_\" \"$lcname\"";
	print STDERR "running $cmd\ :", `$cmd`,"\n";

  }
