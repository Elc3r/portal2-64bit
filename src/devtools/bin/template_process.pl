use Cwd;
use POSIX;
use Encode;
use File::Find;


my $paramDbgEnabled = 0;
my $paramCfgFile = "";
my $resultCfgFile = "";
my $resultCfgFmt = "UTF16";
my $gameMod = $ENV{"VMOD"};
my $gameVproject = $ENV{"VPROJECT"};
my $idVersion = 0;
my $idVersionFormat = "live";
my $strLocReportErrors = 0;
my $strLocErrorEmptyString = 0;
my $strLocForceDefault = 0;
while ( 1 )
{
	my $param = shift;
	last if $param !~ m/^-/;
	$paramDbgEnabled = 1 if $param =~ m/^-dbg$/;
	$paramCfgFile = shift if $param =~ m/^-cfg$/;
	$idVersion = shift if $param =~ m/^-ver$/;
	$idVersionFormat = shift if $param =~ m/^-verfmt$/;
	$gameMod = shift if $param =~ m/^-mod$/;
	$gameVproject = shift if $param =~ m/^-vproject$/;
	$resultCfgFile = shift if $param =~ m/^-result$/;
	$resultCfgFmt = shift if $param =~ m/^-format$/;
	$strLocReportErrors = 1 if $param =~ m/^-locerr$/;
	$strLocErrorEmptyString = 1 if $param =~ m/^-locNoEmptyStrings$/;
	$strLocForceDefault = 1 if $param =~ m/^-locForceDefault$/;
}

die "-cfg file not specified!\n" if $paramCfgFile =~ /^$/;
die "-result file not specified!\n" if $resultCfgFile =~ /^$/;

	my $FH;
sub dbg { print @_ if $paramDbgEnabled; }
sub err { print @_ }
sub res { print $FH @_ }


#################################################################################################################



#
# Localization languages
#

	local @xlastlangs = (
		"de-DE",
		"en-US",
		"es-ES",
		"fr-FR",
		"it-IT",
		"ja-JP",
		"ko-KR",
		"pl-PL",
		"pt-PT",
		"ru-RU",
		"zh-CHT",
		"zh-CN"
	);
	
	local @steamlangs = (
		"en-US",
		"de-DE",
		"da-DK",
		"du-ND",
		"fi-FI",
		"fr-FR",
		"ja-JP",
		"ko-KR",
		"no-NO",
		"pl-PL",
		"pt-PT",
		"it-IT",
		"es-ES",
		"ru-RU",
		"zh-CN",
		"zh-CHT",
		"sw-SW",
		"ro-RO"
	);
	
	local %langFileNames = (
		"de-DE" => "german",
		"da-DK" => "danish",
		"du-ND" => "dutch",
		"fi-FI" => "finnish",
		"en-US" => "english",
		"es-ES" => "spanish",
		"fr-FR" => "french",
		"it-IT" => "italian",
		"ja-JP" => "japanese",
		"ko-KR" => "korean",
		"no-NO" => "norwegian",
		"pl-PL" => "polish",
		"pt-PT" => "portuguese",
		"ru-RU" => "russian",
		"zh-CHT" => "tchinese",
		"zh-CN" => "schinese",
		"sw-SW" => "swedish",
		"ro-RO" => "romanian"
	);
	
	local %langSteamKeyName = %langFileNames;
	$langSteamKeyName{"ko-KR"} = "koreana"; # Steam uses different syntax for Korean
	
	local %langPs3index = (
		"" => "",
		"default" => "",
		"ja-JP" => "_00",
		"en-US" => "_01",
		"fr-FR" => "_02",
		"es-ES" => "_03",
		"de-DE" => "_04",
		"it-IT" => "_05",
		"du-ND" => "_06",
		"pt-PT" => "_07",
		"ru-RU" => "_08",
		"ko-KR" => "_09",
		"zh-CHT" => "_10",
		"zh-CN" => "_11",
		"fi-FI" => "_12",
		"sw-SW" => "_13",
		"da-DK" => "_14",
		"no-NO" => "_15",
		"pl-PL" => "_16"
	);

	local %localizeKeys = ();
	local %locFilesLoaded = ();

	sub OpenAndSplitLocFile
	{
		local $sFileToLoad = shift;

		#read lang2 file
		dbg( "Loading tokens from ".$sFileToLoad." ... " );
		open my $FTOKENS, "<:raw:encoding(UTF16):crlf:utf8", $sFileToLoad;
		local $/;
		local $binFTOKENS;
		while ( <$FTOKENS> )
		{
			$binFTOKENS = $_;
		}
		local @terminology2 = split( /\n/, $binFTOKENS );
		close $FTOKENS;
		
		dbg( "loaded ( ".scalar( @terminology2 )." lines )\n" );

		return @terminology2;
	}
	
	sub LoadLocFiles
	{
		local $lang2 = shift;
		return if $locFilesLoaded{$lang2};
		$locFilesLoaded{$lang2} = 1;
	
		#see if we can load basemodui
		local $sFile2 = $gameVproject."/../update/resource/basemodui_tu_".$langFileNames{$lang2}.".txt";
		local @terminology2 = OpenAndSplitLocFile( $sFile2 );

		#add game mod update file
		$sFile2 = $gameVproject."/../update/resource/".$gameMod."_".$langFileNames{$lang2}.".txt";
		local @terminology_modupdate = OpenAndSplitLocFile( $sFile2 );
		push( @terminology2, @terminology_modupdate );

		#read base language file
		$sFile2 = $gameVproject."/resource/".$gameMod."_".$langFileNames{$lang2}.".txt";
		local @terminology_baselang = OpenAndSplitLocFile( $sFile2 );
		push( @terminology2, @terminology_baselang );

		$localizeKeys{$lang2} = [ @terminology2 ];
	}
	
	sub OpenOutFile
	{
		local $name = shift;
		local $mode = shift;
		local $fiolayer = ">:raw:encoding(UTF16-LE):crlf:utf8";
		$fiolayer = ">:crlf:utf8" if ( $mode =~ /^cpp$/i );
		open( $FH, $fiolayer, $name ) or die "Failed to open output file $name : $!";
		print $FH "\x{FEFF}" if ( $fiolayer =~ /UTF16/i );
	}


sub ResolveLocalizationKeyImpl
{
	local $lang = shift;
	local $keyName = shift;
	local $strDefault = shift;
	local $locParams = shift;
		my $numCharsLimit = 0;
		$numCharsLimit = $1 if ( $locParams =~ m/maxlen=(\d*)/ );
		my $bRealCRLF = 0;
		$bRealCRLF = $1 if ( $locParams =~ m/realcrlf=(\d*)/ );
	
	return "-x-" if $keyName =~ /^<empty_xlast>$/;
	return "" if $keyName =~ /^<empty>$/;
	if ( ( $numCharsLimit > 0 ) && ( length( $strDefault ) > $numCharsLimit ) ) { $strDefault = substr( $strDefault, 0, $numCharsLimit ); }
	return $strDefault if ( !( $keyName && length( $keyName ) > 1 ) );
	
	$lang = "en-US" if ( ( $lang =~ m/^$/ ) || ( $lang =~ m/default/ ) || ( $strLocForceDefault > 0 ) );
	
	LoadLocFiles( $lang );

	foreach $ln2 ( @{ $localizeKeys{ $lang } } )
	{
		if ( $ln2 =~ /\"$keyName\".*\"(.*)\"/i )
		{
			$strDefault = $1;
			$strDefault =~ s/\\n/\n/g if ( $bRealCRLF > 0 );
			if ( ( $numCharsLimit > 0 ) && ( length( $strDefault ) > $numCharsLimit ) )
			{
				err( "String too long $lang $keyName : ".length( $strDefault )." > $numCharsLimit chars limit\n" ) if ( ( $strLocReportErrors > 0 ) || ($lang =~ m/^en-US$/) );
				$strDefault = substr( $strDefault, 0, $numCharsLimit );
			}
			return $strDefault;
		}
	}

	err( "Missing string $lang $keyName\n" ) if ( ( $strLocReportErrors > 0 ) || ($lang =~ m/^en-US$/) );
	return ResolveLocalizationKeyImpl( "en-US", $keyName, $strDefault, $locParams ) if ( $lang !~ m/^en-US$/ );

	return $strDefault;
}

sub ResolveLocalizationKey
{
	my @params = @_;
	my $strResult = ResolveLocalizationKeyImpl @params;
	if ( ( $strLocErrorEmptyString > 0 ) && !( length( $strResult ) > 0 ) )
	{
		my $lang = $params[0];
		my $keyName = $params[1];
		err( "Empty string error $lang $keyName\n" );
		return "-x-";
	}
	return $strResult;
}

my $locStringBlockMultiline = 0;
sub PrepareLocalizedStringBlock
{
	my ( $locKeyName, $locPrefix, $locParams ) = @_;
		my $locStrBlockTypeFmt = "";
		$locStrBlockTypeFmt = $1 if ( $locParams =~ m/blockfmt=([0-9a-zA-Z]*)/ );

	my $resString = "";
	
	my $languages = \@xlastlangs;
	$languages = \@steamlangs if ( $locStrBlockTypeFmt =~ m/steam/ );

	foreach my $lang ( @$languages )
	{
		my $localizedHumanText = ResolveLocalizationKey( $lang, $locKeyName, "?".$locKeyName."?", $locParams );
		$resString = $resString."\n" if ( ( $locStringBlockMultiline ) || ( $resString !~ /^$/ ) );
		if ( $locStrBlockTypeFmt =~ m/steam/ )
		{
			$resString = $resString.$locPrefix."\"".$langSteamKeyName{$lang}."\" \"$localizedHumanText\"" ;
		}
		else
		{
			$resString = $resString.$locPrefix."<Translation locale=\"$lang\">$localizedHumanText</Translation>" ;
		}
	}

	return $resString;
}



#
# Script entry point
#


OpenOutFile ( $resultCfgFile, $resultCfgFmt );



#################################################################################################################




if ( $idVersion == 0 )
{
	$idVersion = POSIX::strftime("%y%m%d%H%M", localtime) + 0;
	if ( $idVersionFormat =~ m/live/ )
	{
		$idVersion -= 1000000000; # subtract year 2010
		$idVersion = "".$idVersion."";
		die "Invalid version: ".$idVersion if ( $idVersion !~ m/^(.*)(\d\d)(\d\d\d\d)$/ );
		$idVersion =~ s/^(.*)(\d\d)(\d\d\d\d)$/$1.$2.$3.0/;
	}
}

my $dirlistDir=".";
my $dirlistPattern=".*";
my $dirlistExclude="";
my $currentConfigurationScriptName = "";
my $bBlockPattern = 0;
my $nIgnoredCounter = 0;
my $nIFBlockCounter = 0;
my $varsBlockPattern = "";
my %vars = ();
ProcessConfigurationScriptFile( $paramCfgFile, "<cmdline>" );
close $FH;
print "$resultCfgFile ($resultCfgFmt) generated.\n";

sub ProcessConfigurationScriptFile
{
	my $cfgFileNameParam = shift;
	my $cfgFileParentNameParam = shift;
	dbg( "Processing configuration script file: $cfgFileNameParam (from $cfgFileParentNameParam)\n" );
	open( my $cfgFile, "<", $cfgFileNameParam ) or die "Failed to open configuration script $cfgFileNameParam (from $cfgFileParentNameParam) : $!";
	$currentConfigurationScriptName = $cfgFileNameParam;
	while( <$cfgFile> )
	{
		my $file = $_;
		ProcessConfigurationFileLine( $file );
	}
	close $cfgFile;
	$currentConfigurationScriptName = $cfgFileParentNameParam;
}

sub ProcessConfigurationFileLine
{
	my $file = shift;
	#
	# Control statements start with $
	#
	next if ( ( $nIgnoredCounter > 0 ) && ( $file !~ m/^\$\[ENDIF\]/ ) && ( $file !~ m/^\$\[IF\]/ ) ); # ignored blocks can only end with $[ENDIF], but need to parse nested $[IF]
	if ( $file =~ m/^\$/ )
	{
		if ( $file =~ m/^\$<<</ )
		{
			$varsBlockPattern = "";
			$bBlockPattern = 1;
			next;
		}
		if ( $file =~ m/^\$>>>/ )
		{
			$bBlockPattern = 0;
			next;
		}
		if ( $file =~ m/^\$\[ERROR\](.*)/)
		{
			die "ERROR INSTRUCTION IN CONFIGURATION SCRIPT FILE\nFILE: $currentConfigurationScriptName\n\$[ERROR] ".$1."\n";
		}
		if ( $file =~ m/^\$\[IF\](.*)/ )
		{
			my $condif = $1;
			$condif = applyvarstostring( \%vars, $condif );
			++ $nIFBlockCounter;
			if ( $condif > 0 )
			{
			}
			elsif ( $nIgnoredCounter <= 0 )
			{
				$nIgnoredCounter = $nIFBlockCounter;	
			}
			next;
		}
		if ( $file =~ m/^\$\[ENDIF\]/ )
		{
			-- $nIFBlockCounter;
			if ( $nIgnoredCounter > $nIFBlockCounter )
			{
				$nIgnoredCounter = 0;
			}
		}
		if ( $file =~ /^\$AUTOGENERATEDNOTE/ )
		{
			res( "//\n" );
			res( "// CONFIGURATION HAS BEEN AUTO-GENERATED\n" );
			res( "// Script:    ".__FILE__."\n" );
			res( "// Config:    ".$currentConfigurationScriptName." /".$resultCfgFmt."\n" );
			res( "// Time:      ".POSIX::strftime("%m/%d/%Y %H:%M:%S", localtime)."\n" );
			res( "// User:      ".$ENV{"USERNAME"}." / ".$ENV{"COMPUTERNAME"}."\n" );
			res( "//\n" );
			next;
		}
		if ( $file =~ /^\$AUTOGENERATEDXMLNOTE/ )
		{
			res( "<!-- -->\n" );
			res( "<!-- CONFIGURATION HAS BEEN AUTO-GENERATED -->\n" );
			res( "<!-- Script:    ".__FILE__." -->\n" );
			res( "<!-- Config:    ".$currentConfigurationScriptName." /".$resultCfgFmt." -->\n" );
			res( "<!-- Time:      ".POSIX::strftime("%m/%d/%Y %H:%M:%S", localtime)." -->\n" );
			res( "<!-- User:      ".$ENV{"USERNAME"}." / ".$ENV{"COMPUTERNAME"}." -->\n" );
			res( "<!-- -->\n" );
			next;
		}
		if ( $file =~ m/^\s*\$RUNTEMPLATE\s+([^\s]*)\s*/ )
		{
			$locStringBlockMultiline = 1;
			RunTemplateFile( $1, $currentConfigurationScriptName );
			$locStringBlockMultiline = 0;
			next;
		}
		if ( $file =~ m/^\s*\$RUNTEMPLATE1\s+(.*)/ )
		{
			$locStringBlockMultiline = 1;
			RunTemplateLine( $1 );
			$locStringBlockMultiline = 0;
			next;
		}
		if ( $file =~ m/^\s*\$RUNFILES\s+(.*)/ )
		{
			$locStringBlockMultiline = 1;
			RunTemplateDirList( $1, $currentConfigurationScriptName );
			$locStringBlockMultiline = 0;
			next;
		}
		if ( $file =~ m/^\s*\$INCLUDE\s*([^\s]*)\s*/ )
		{
			ProcessConfigurationScriptFile( $1, $currentConfigurationScriptName );
			next;
		}
		# Assign variables
		chomp( $file );
		my $varName = $file;
		$varName =~ s/^([^\s]*).*/$1/;
		my $varValue = $file;
		$varValue =~ s/^[^\s]*\s*//;
		$varValue = $vars{"\$IDBASE"} + $varValue if ( ( defined( $vars{"\$IDBASE"} ) ) && ( $varName =~ m/^\$IDNUMBER$/ ) );
		$varValue = GetValueFromFile( $1 ) if ( $varValue =~ m/\$#include\s+(.*)/ ); # special case of getting value from file
		$varValue = $ENV{$1} if ( $varValue =~ m/\$#env\s+var=\"([^\"]+)\"/ ); # special case of getting env variable
		$vars{$varName} = $varValue;
		next;
	}
	#
	# Accumulate block pattern
	#
	if ( $bBlockPattern > 0 )
	{
		$varsBlockPattern = $varsBlockPattern.$file;
		next;
	}
	#
	# Support inline variables expansion
	#
	$file = applyvarstostring( \%vars, $file );
	++ $vars{"\$IDNUMBER"} if defined( $vars{"\$IDNUMBER" } ) && $file =~ m/\$IDNUMBER/;
	res( $file );
}

sub GetValueFromFile
{
	my $params = shift;
	dbg( "Processing value file: $params\n" );
	
	my $fileName = $1 if ( $params =~ m/file=\"([^\"]*)\"/ );
	my $valPattern = $1 if ( $params =~ m/pattern=(.*)/ );
	# resolve $[formula+$IDNUMBER+smth]
	while ( $valPattern =~ m/(\$\[[^\[\]]*\])/msg )
	{
		my $formulaId = $1;
		my $expression = $formulaId;
		$expression =~ s/\$\[(.*)\]/$1/;
		$expression = eval( $expression );
		$valPattern =~ s/\Q$formulaId/$expression/msg;
	}
	open( my $fileVALUE, "<", "$fileName" ) or die "Failed to open template $fileName ($params) : $!";
	while ( <$fileVALUE> )
	{
		my $line = $_;
		chomp( $line );
		next if ( $line !~ m/$valPattern/ );
		close( $fileVALUE );
		return $1;
	}
	die "Failed to locate pattern $valPattern in template $fileName ($params)\n";
}

sub TemplateDirFind
{
	# relative name calculation
	my $foundName = $File::Find::name;
	return if ( length( $foundName ) <= length( $dirlistDir ) );
	$foundName = substr( $foundName, length( $dirlistDir ) );
	return if ( $foundName !~ m@^/@ );
	$foundName = substr( $foundName, 1 );
	
	# pattern match
	return if ( $foundName !~ m/$dirlistPattern/ );
	return if ( $dirlistExclude !~ m/^\s*$/ ) && ( $foundName =~ m/$dirlistExclude/ );
	
	# valid file cfg
	$foundName = lc( $foundName );
	$vars{"\$CFG"} = $foundName;
	my $line = applyvarstostring( \%vars, $varsBlockPattern );
	res( "$line" );
}
sub RunTemplateDirList
{
	my $dirlistparams = shift;
	my $parentFile = shift;
	chomp( $dirlistparams );
	
	dbg( "Processing dir list (from $parentFile) : $dirlistparams\n" );
	$dirlistparams = applyvarstostring( \%vars, $dirlistparams );
	
	$dirlistDir = "";
	$dirlistDir = $1 if ( $dirlistparams =~ m/dir=\"([^\"]+)\"/ );
	
	$dirlistPattern = "";
	$dirlistPattern = $1 if ( $dirlistparams =~ m/pattern=(.*?)($|\s*exclude=)/ );
	
	$dirlistExclude = "";
	$dirlistExclude = $1 if ( $dirlistparams =~ m/exclude=(.*)/ );
	
	find( { wanted => \&TemplateDirFind, no_chdir => 1 }, $dirlistDir );
}
sub RunTemplateFile
{
	my $file = shift;
	my $parentFile = shift;
	dbg( "Processing template file: $file (from $parentFile)\n" );

	open( my $fileRUNFILE, "<", "$file" ) or die "Failed to open template $file : $!";
	
	while ( <$fileRUNFILE> )
	{
		my $line = $_;
		chomp( $line );
		if ( $line =~ m/^\s*\#include\s*\"([^\s]*)\"\s*/ )
		{
			my $fileINCLUDE = $1;
			RunTemplateFile( $fileINCLUDE, $file );
			next;
		}
		RunTemplateLine( $line );
	}
	
	close( $fileRUNFILE );
}
sub RunTemplateLine
{
	my $line = shift;
	
	return if $line !~ m/^\s*CFG\(\s*(.*?)\s*\)/;
	$line =~ m/^\s*CFG\(\s*(.*?)\s*\)/;
	$line = $1;
	my @lineParams = split(/\s*,\s*/, $line);
	my $lineParam = 0;
	dbg( "Parameters count: ".scalar(@lineParams)."\n" );
	foreach my $lineParameter (@lineParams)
	{
		my $lineParamName = "\$CFG";
		$lineParamName = "\$PARAM".sprintf("%02d",$lineParam) if ( $lineParam > 0 );
		$vars{ $lineParamName } = $lineParameter;
		++ $lineParam;
		dbg( "$lineParameter\n" );
	}
	my $blockpatternloop = 1;
	$blockpatternloop = $vars{"\$LOOPEXPR"} if ( defined( $vars{"\$LOOPEXPR"} ) );
	$blockpatternloop = applyvarstostring( \%vars, $blockpatternloop );
	for ( $vars{"\$LOOPPARAM"} = 1; $vars{"\$LOOPPARAM"} <= ( $blockpatternloop + 0 ); ++ $vars{"\$LOOPPARAM"} )
	{
		my $templateCondition = 1;
		$templateCondition = $vars{"\$IFEXPR"} if ( defined( $vars{"\$IFEXPR"} ) );
		$templateCondition = applyvarstostring( \%vars, $templateCondition );
		if ( $templateCondition > 0 )
		{
			$line = applyvarstostring( \%vars, $varsBlockPattern );
			res( "$line" );
		}
		++ $vars{"\$IDNUMBER"} if defined( $vars{"\$IDNUMBER" } );
	}
}
sub applyLocalizedString
{
	my $string = shift;
	my $locPrefix = shift;
	my $locParams = shift;
	my $locStrKey = shift;
		my $locLang1 = "";
		$locLang1 = $1 if ( $locParams =~ m/lang=([a-zA-Z\-]*)/ );
		my $locStrBlockTypeFmt = "";
		$locStrBlockTypeFmt = $1 if ( $locParams =~ m/blockfmt=([0-9a-zA-Z]*)/ );
	my $locStrBlock = "";
	if ( $locLang1 =~ m/^$/ )
	{
		$locStrBlock = PrepareLocalizedStringBlock( $locStrKey, $locPrefix, $locParams );
	}
	elsif ( $locStrBlockTypeFmt =~ m/ps3idx/ )
	{
		$locStrBlock = $langPs3index{$locLang1};
	}
	else
	{
		$locStrBlock = ResolveLocalizationKey( $locLang1, $locStrKey, "?".$locStrKey."?", $locParams );
	}
	$string =~ s/\s*\$LOCALIZEDSTRING(\([^\)]*?\))?\s*\Q$locStrKey/$locStrBlock/msg;
	return $string;
}
sub applyvarstostring
{
	my $string = shift;
	my %vars = %$string;
	$string = shift;
	for my $key (keys(%vars))
	{
		dbg( "APPLYVARS: ", $key, " = ", $vars{$key}, "\n" );
		$string =~ s/\Q$key/$vars{$key}/msg;
	}
	# resolve $LOCALIZEDSTRING functions
	while ( $string =~ m/^(\s*)\$LOCALIZEDSTRING(\([^\)]*?\))?\s+([^\s]*)\s*$/msg ) #blocks
	{
		$string = applyLocalizedString( $string, $1, $2, $3 );
	}
	while ( $string =~ m/\$LOCALIZEDSTRING(\([^\)]*?\))?\s+([0-9a-zA-Z\_]*)\s*/msg ) #inplace
	{
		$string = applyLocalizedString( $string, "", $1, $2 );
	}
	# resolve $[formula+$IDNUMBER+smth]
	while ( $string =~ m/(\$\[[^\[\]]*\])/msg )
	{
		my $formulaId = $1;
		my $expression = $formulaId;
		$expression =~ s/\$\[(.*)\]/$1/;
		$expression = eval( $expression );
		$string =~ s/\Q$formulaId/$expression/msg;
	}
	# timestamps
	while ( $string =~ m/\$TIMESTAMP\(([^\)]*)\)/ )
	{
		my $timeFmt = $1;
		my $timeValue = POSIX::strftime($timeFmt, localtime);
		$string =~ s/\$TIMESTAMP\($timeFmt\)/$timeValue/msg;
	}
	#
	# Support inline version/date field
	#
	$string =~ s/\$VERSION/$idVersion/msg;
	return $string;
}
