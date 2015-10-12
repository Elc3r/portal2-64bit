#
# Script to generate Steamworks Stats Raw KV section
# based on a description file of stats.
#
# To generate description file turn on debug mode in the
# game so that every GetStat() call got tracked then copy
# debug output from first run of the game and feed the
# txt file into this script.
#
# Then submit output of this script into Steamworks stats
# section of the game.
#



$idxId = 2;

sub WriteStatField()
{

chomp( $name );
$name =~ s/^\s*//;
$name =~ s/\s*$//;

local $lenValType = length( $valType );
local $namelen = length( $name );
local $txtnamelen = 4 + $namelen;
local $lenDefaultValue = length( $defaultValue );

if ( 0 ) {
print "      [$idxId]=> \n";
print "      array(5) { \n";
print "        [\"type\"]=> \n";
print "          string($lenValType) \"$valType\" \n";
print "        [\"name\"]=> \n";
print "          string($namelen) \"$name\" \n";
print "        [\"incrementonly\"]=> \n";
print "          string(1) \"$incrementonly\" \n";
print "        [\"display\"]=> \n";
print "          array(1) { \n";
print "            [\"name\"]=> \n";
print "              string($txtnamelen) \"txt.$name\" \n";
print "          } \n";
print "        [\"default\"]=> \n";
print "          string($lenDefaultValue) \"$defaultValue\" \n";
print "      } \n\n";
} else {
print "      \"$idxId\" \n";
print "      { \n";
print "        \"type\" \"$valType\" \n";
print "        \"name\" \"$name\" \n";
print "        \"incrementonly\" \"$incrementonly\" \n";
print "        \"display\" \n";
print "        { \n";
print "            \"name\" \"txt.$name\" \n";
print "        } \n";
print "        \"default\" \"$defaultValue\" \n";
print "      } \n\n";
}


++ $idxId;

}

while ( <> ) {

local $line = $_;
chomp( $line );
$line =~ s/^\s*//;
$line =~ s/\s*$//;
next if $line =~ /^$/;

$name = $line;

$valType = "INT";
$incrementonly = 0;
$defaultValue = "0";

# Assemble field information
if ( $line =~ s/^L0 // )
{
	if ( $line =~ /Total$/ )
	{ $incrementonly = 1; }
	
	if ( $line =~ /MapsLoaded$/ )
	{ $incrementonly = 1; }
	
	if ( $line =~ /Achieved$/ )
	{ $incrementonly = 1; }

	$name = $line . ".0";
	WriteStatField();
	$name = $line . ".1";
	WriteStatField();
}
elsif ( $line =~ s/^I0 // )
{
	if ( $line =~ /\.Count\./ )
	{ $incrementonly = 1; }

	$name = $line;
	WriteStatField();
}
elsif ( $line =~ s/^F0 // )
{
	$valType = "FLOAT";

	$name = $line;
	WriteStatField();
}
else
{
	next;
}

}

