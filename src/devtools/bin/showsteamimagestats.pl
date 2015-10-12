#!perl
use File::Find;
use Cwd;

my $mod = shift;
$mod = "portal2" unless ( length( $mod ) );


my $curDir = getcwd;

# guess where steam_images is

while( $curDir =~ m@/@ )
{
  last if (-e "$curDir/steam_images/$mod" ); # found a dir that has a steam_images in it
  $curDir =~ s@/[^/]+$@@;			   # kill one dir component
}

my $modDir = "$curDir/steam_images/$mod";

die "can't find steam_images/$mod above the current dir" unless( -e $modDir );

print "Found steam image at $modDir\n";

find( { wanted => \&VisitFile }, $modDir );

# print results

foreach $ext ( sort keys( %totalSizeByExtension ) )
  {
	  $numMegs = int ( $totalSizeByExtension{$ext} / ( 1024 * 1024 ) );
	  if ( $numMegs > 0 )
	  {
		  push @output, sprintf( "%08d Mbytes : %s", $numMegs, $ext );
	  }
  }

foreach $line ( sort @output )
{
	$line =~ s@^0*@@;
	print "$line\n";
}




sub VisitFile
  {
	my $fullpath = lc( $File::Find::name ); 
	( $ext ) = m@\.([^\.]+)$@;
	if ( $ext eq "vpk" )
	  {
		return unless( $fullpath =~ /_dir\.vpk$/i );
		{
			open( VPKCMD, "vpk L $fullpath|" ) || die "can't run vpk on $fullpath";
			while(<VPKCMD> )
			{
				s@[\n\r]@@;
				if (/^(\S+).*metadatasz=(\d+)\s+.*\s+sz=(\d+)$/)
				{
					$fileInVPK = $1;
					$fileSize = int( $2 + $3 );
					#print "v=$fileInVPK,ext = $ext s=$fileSize\n";
					if ( $fileInVPK =~ /\.([^\.]+)$/ )
					{
						my $ext = $1;
						$totalSizeByExtension{$ext} = $totalSizeByExtension{$ext} + $fileSize;
					}
				}
				else
				{
					print "unrec line $_\n";
				}
				
			}
			close VPKCMD;
		}
	  }
	else
	  {
		# just a bare file
		  $totalSizeByExtension{$ext} = $totalSizeByExtension{$ext} + ( -s $fullpath );
	  }
  }
