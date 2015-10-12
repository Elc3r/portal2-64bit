#!/bin/perl

use File::Find;

use File::Copy;

 

finddepth(\&uglify, ".");

 

sub uglify {

      my $name  = $_;

      my $lcname = lc($name);

      ($name eq $lcname) ? print "." : move($name,$lcname) ? print "$name->$lcname\n" : print "cannot rename $name\n";

}

