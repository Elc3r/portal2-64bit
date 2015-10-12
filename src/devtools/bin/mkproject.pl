#!perl

use IO::File;
use File::Path;
use File::Basename;
use File::Find;
use Cwd 'abs_path';
use Win32::API;
use Win32::GUI;
use Text::ParseWords;
use File::Copy;
use File::stat;
use Win32::File qw(SetAttributes);


# set up the base dir
my $basedir =  abs_path( __FILE__  );
$basedir = abs_path( "." ) unless ($basedir =~m@/@ );

#now, try to deal with junctions
if ( $basedir =~ m@c:/devbin/@i )
{
	my $resolveJunction = `junction c:\\devbin`;
	if ( $resolveJunction =~ /^\s*Substitute Name:\s+\\\?\?\\(.*)$/im )
	{
		my $target = $1;
		$basedir =~ s@^c:/devbin@$target@i;
	}
}
if ( $basedir =~ m@c:/junctions/src/@i )
{
	my $resolveJunction = `junction c:\\junctions\\src`;
	if ( $resolveJunction =~ /^\s*Substitute Name:\s+\\\?\?\\(.*)$/im )
	{
		my $target = $1;
		$basedir =~ s@^c:/junctions/src/@$target/@i;
		print STDERR "basedir=$basedir\n";
	}
}

$basedir =~ s@\\@/@g;
$basedir =~ s@/src/.*$@@i;
$value{"\@BASE"} = $basedir;




my $SetWindowPos = Win32::API->new("user32","SetWindowPos", "LLLLLLL", "L")
	or die "Failed to load SetWindowPos";


&RunGUI;
undef $main_window;

  
sub RunGUI
{
  $main_window = Win32::GUI::Window->new(-width => 800, -height => 250,
										 -name => "Main",
										 -text => "Valve project creator");
  # make a list of project types
  $type_choice = $main_window->AddCombobox( -dropdownlist=>1,
											-name   => "typechoice",
											-dialogui => 1,
											-text =>"kk",
											-dropdown=>1,
											-height=>186,
											-left   => 10,
											-top    => 3 );
  $type_choice->Top( 5);
  $type_choice->Width( 184 );
  $type_choice->Left( 80 );

  # add all template files
  find( { wanted => \&VisitTemplateFile, no_chdir => 1 }, "$basedir/src/devtools/project_templates" );

  $type_choice->Select( 0 );
  $main_window->AddLabel( -text => "Project Type", -left => 10, -top => 8 );
  $go_button = $main_window->AddButton( -name => "Go" ,-text=>"Go!");
  
  # create a log window
  $log_text = $main_window->AddListbox( -name   => "LogList",
										-addstyle => WS_VSCROLL,
										-left   => 5,
										-top    => 35 );

  &SetGUIStateForSelectedProject;
  $main_window->Show();
  Win32::GUI::Dialog();

}

sub CopyControlValuesToParameters
{
  for $i ( 0..$#controls )
  {
	my $cType =$controls[$i]->{type};
	my $gadget = $controls[$i]{gadget};
	if ( $cType eq "stringInput" )
	  {
		my $curValue = $gadget->GetLine( 0 );
		$value{$controls[$i]{pname}} = $curValue;
	  }
	elsif ( $cType eq "choice" )
	  {
		$value{$controls[$i]{pname}} = $gadget->GetString( $gadget->SelectedItem() );
	  }
	elsif ( $cType eq "checkbox" )
	  {
		$value{$controls[$i]{pname}} = $gadget->Checked();
	  }
  }
}

sub FreeControls
{
  for $i ( 0..$#controls )
	{
	  $controls[$i]{gadget}->Disable();
	  $controls[$i]{gadget}->Hide();
	}
  for $i ( 0..$#labels )
	{
	  $labels[$i]->Disable();
	  $labels[$i]->Hide();
	}
  @controls = ();
  @labels= ();
}

sub typechoice_Change
  {
	&CopyControlValuesToParameters;
	&FreeControls();
	&SetGUIStateForSelectedProject;
  }

sub Go_Click
{
  # actually do it!
  my $tmplt = $type_choice->GetString( $type_choice->SelectedItem());
  &CopyControlValuesToParameters;
  $log_text->AddString( "------- Create project --------" );
  &CreateProject( $templateNameToTemplateFilename{ $tmplt } );

}

sub SetGUIStateForSelectedProject
{
  # parse the current template. Add all the necessary controls and copy the current state into them
  my $tmplt = $type_choice->GetString( $type_choice->SelectedItem());
  &FreeControls;
  open( TFILE, $templateNameToTemplateFilename{ $tmplt } ) || die "can't open t file $tmplt";
  my $yCoord = 37;
  my $xCoord = 5;
  my @lines = <TFILE>;
  close TFILE;
  while( $_ = shift @lines )
  {
	  if ( /^\@include\s+(\S+)/ )
	  {
		  my $incFileName = &PerformSubstitutions( $1 );
		  open( INCFILE, $incFileName ) || die "can't open include $incFileName";
		  my @incLines = <INCFILE>;
		  unshift @lines, @incLines;
		  close INCFILE;
		  next;
	  }
	  if ( /^\@parameter (\@[a-zA-Z_0-9]+)\s+(.*)$/i )
		{
		  my $pname = $1;
		  my $paramValues = $2;
		  my $lblXOffset = 0;
		  # parse the list attributes for this parameter
		  # set default attrs for param
		  my $newcontrol = {};
		  $newcontrol->{label} = $pname;
		  foreach $pspec ( &parse_line( "\\s+", 0, $paramValues ) )
			{
			  if ( $pspec =~ /\s*(\S+)=(.*)$/ )
				{
				  my $attrName = $1;
				  my $attrValue = $2;
				  $attrValue=~ s@yes@1@i;
				  $attrValue=~ s@no@0@i;
				  $newcontrol->{$attrName} = $attrValue;
				}
			}
		  unless( $newcontrol->{horzgroup} )
		  {
			  if ( $xCoord > 5 )
			  {
				  $xCoord = 5;
				  $yCoord += 25;

			  }
		  }


		  $lblXOffset = 20 if ( $newcontrol->{checkbox} );

		  my $newlabel = $main_window->AddLabel( -align => "right", -text => $newcontrol->{label}, -left => $xCoord + $lblXOffset, -top => 3 + $yCoord );
		  push @labels, $newlabel;

		  my ($labelX, $labelY ) = $newlabel->GetTextExtentPoint32( $newcontrol->{label}, $newlabel->GetFont() );

		  if ( $newcontrol->{choice} )
			{
			  # make a drop-down list
			  my $choice = $main_window->AddCombobox( -dropdownlist=>1,
													  -name   => "lockchoice",
													  -text =>"kk",
													  -tabstop => 1,
													  -dropdown=>1,
													  -height=>186,
													  -left   => $xCoord + $labelX + 5,
													  -top    => $yCoord );
			  my $idx = 0;
			  my $curIdx = 0;
			  foreach $item ( split(/\|/, $newcontrol->{choice} ) )
				{
				  $choice->InsertItem( $item );
				  $curIdx = $idx if ( $item eq $value{$pname} );
				  $idx++;
				}
			  $choice->Top( $yCoord );
			  $choice->Left( $xCoord + $labelX + 5 );
			  $choice->Width( 270 );
			  $choice->Select( $curIdx );
			  $newcontrol->{gadget} = $choice;
			  $newcontrol->{type} = "choice";
			}
		  elsif ( $newcontrol->{checkbox} )
			{
			  my $checkbox = $main_window->AddCheckbox( -left => $xCoord,
														-top => $yCoord, -width => 17, -height =>20 );
			  if ( defined( $value{$pname} ) )
				{
				  $checkbox->Checked( $value{ $pname } );
				}
			  else
				{
				  $checkbox->Checked( $newcontrol->{defaultvalue} );
				}

			  $newcontrol->{gadget} = $checkbox;
			  $newcontrol->{type} = "checkbox";
			}
		  else
			{
				my $textLen = $labelX + 5;
				my $inputGadget = $main_window->AddTextfield(
					-tabstop => 1,
					-left => $xCoord + $textLen,
					-top => $yCoord, -width => 270, -height =>20 );
				if ( length( $value{$pname} ) )
				{
				  $inputGadget->Text( $value{$pname} );
				}
			  else
				{
				  $inputGadget->Text( $newcontrol->{defaultvalue} );
				}
			  $newcontrol->{type} = "stringInput";
			  $newcontrol->{gadget} = $inputGadget;
			}
		  $newcontrol->{pname} = $pname;
		  push @controls, $newcontrol;
		  if ( $newcontrol->{horzgroup} )
			{
			  $xCoord += $newcontrol->{horzgroup};
			  if ( $xCoord > $main_window->Width() + 100 )
				{
				  $xCoord = 5;
				  $yCoord += 25;
				}
			}
		  else
			{
			  $xCoord = 5;
			  $yCoord += 25;
			}
		}
	}
  $log_text->Top( $yCoord + 12 );
  $log_text->Height( 80 );
  $log_text->Width( $main_window->Width() - 20 );
  $yCoord += 90;
  $go_button->Left( 5 );
  $go_button->Top( $yCoord + 3 );
  $main_window->Height( $yCoord + 65 );
}

  
sub VisitTemplateFile
{
  return unless(/\.vtemplate$/i );
  open( TEMPLATE, $_ ) || die "can't open $_";
  local( $_ ) = <TEMPLATE>;
  close TEMPLATE;
  if ( /^\@name\s*\"(.*)\"/i )
	{
	  $type_choice->InsertItem( $1 );
	  $templateNameToTemplateFilename{ $1 } = $File::Find::name;
	}
  else
	{
	  die "file $_ does not start with \@name";
	}
}

sub PerformSubstitutions
{
  local ( $_) = @_;
  my $rlimit = 10;
  my $did_something = 1;
  while( $did_something )
	{
	  $did_something = 0;
	  my $out = "";
	  foreach $token ( split(/(\@[a-zA-Z0-9]+)/, $_ ) )
		{
			if ( $token =~ /^\@/ )
			{
			  $did_something = 1;
			  my $lookup = $value{ uc( $token ) };
			  # perform the case conversion
			  $lookup = uc( $lookup ) if ( $token =~ /^\@[A-Z0-9]+$/ );
			  $lookup = lc( $lookup ) if ( $token =~ /^\@[a-z0-9]+$/ );
			  $token = $lookup;
			}
		  $out .= $token;
		  }
	  $_ = $out;
	  die "maximum recursion limit on $out hit" if ( --$rlimit == 0 );
	}
  return $_;
}

sub AddProjectToVPCScripts
{
  local ( $projName, $projVPCFile ) = @_;
	  
  # strip everything up to and including src off the vpcname
  $projVPCFile =~ s@^.*/src/@@i;
  my $projectFilename = &PerformSubstitutions( "\@base/src/vpc_scripts/projects.vgc" );
  open( PROJECTS, "$projectFilename" ) || die "can't read $projectFilename";
  my @lines = <PROJECTS>;
  close PROJECTS;
  unless( grep( /^\$project \"*$projName\"*\n*$/i, @lines ) ) # skip if already there
	{
	  $log_text->AddString( "Add $projName to projects.vgc" );
	  &PrepareToWrite( $projectFilename );
	  # add it to the end
	  open( PROJECTS, ">$projectFilename" ) || die "can't write $projectFilename";
	  print PROJECTS @lines;
	  print PROJECTS "\n\$Project \"$projName\"\n{\n";
	  print PROJECTS "\t\"$projVPCFile\"\n\}\n\n";
	}
  close PROJECTS;
}


sub CreateProject
{
  local( $templateFile ) = @_;
  my $ret = "";
  open( TFILE, $templateFile ) || die "can't open template $templateFile";
  my @lines = <TFILE>;
  close TFILE;

  my $bSkipping = 0;
  my $bInIf = 0;
  my $fh;

  while ( $_ = shift @lines ) 
  {
	s@[\n\r]@@g;
	next if (/^\@(name|parameter)/i);

	if ( /^\@include\s+(\S+)/ )
	{
		my $incFileName = &PerformSubstitutions( $1 );
		open( INCFILE, $incFileName ) || die "can't open include $incFileName";
		my @incLines = <INCFILE>;
		close INCFILE;
		unshift @lines, @incLines;
		next;
	}
	if ( /^\@endif/i ) {
	  die "\@endif without \@if" unless( $bInIf );
	  $bInIf = 0;
	  $bSkipping = 0;
	  next;
	}
	if ( /^\@if\s+(.*)$/i ) {
	  die "nested if's not supported yet" if ( $bInIf );
	  $bInIf = 1;
	  my $condition = &PerformSubstitutions( $1 );
	  $condition =~ s@\s+@@g;
	  $bSkipping = ( $condition eq "0" );
	  next;
	}
	if ( /^\@else/i ) {
	  die 'else without if' unless( $bInIf );
	  $bSkipping = ! $bSkipping;
	}

	next if ( $bInIf && ( $bSkipping ) );

	if ( /^\@action\s+(.*)\n*$/ )
	  {
		my $cmd = &PerformSubstitutions( $1 );
		$fh->close if ( $fh );
		$fh = undef;
		$ret .= "Execute $cmd\n";
		print "$cmd:\n", `$cmd`;
		next;
	  }
	if ( /^\@file (\S+)/ ) {
	  $fh->close if ( $fh );
	  $fh = new IO::File;
	  my $outFile = &PerformSubstitutions( $1 );
	  print "file $outFile\n";
	  # create the directory if necessary
	  ($name, $path, $suffix) = fileparse( $outFile, "\..*\$" );
	  mkpath( $path );
	  &PrepareToWrite( $outFile );
	  $ret .= "Output file $outFile\n";
	  $fh->open( ">$outFile" ) || die "can't open output $outFile";
	  &AddProjectToVPCScripts( $value{"\@PROJNAME"}, $outFile ) if ( $outFile =~ /\.vpc$/i );
	  $ret .= "Add ".$value{"\@PROJNAME"}." to vpc projects\n";
	  next;
	}

	if ( /^\@(spliceintofile|addtokv|shellexecute)\s+(.*)\n*$/ )
	{
		my $functionName = $1;
		my $paramlist = $2;
		$paramlist = &PerformSubstitutions( $paramlist );
		my $params ={};
		foreach $pspec ( &parse_line( "\\s+", 0, $paramlist ) )
		{
			if ( $pspec =~ /\s*(\S+)=(.*)$/ )
			{
				$params->{$1} = $2;
				
			}
		}
		&$functionName( $params );
		next;
	}

	# if we get here, this is just a normal text line
	if ( $fh )
	{
	  $_ = &PerformSubstitutions( $_ );
	  print $fh "$_\n";
	}
	else
	{
	  next unless length( $_ );
	  die "unrecognized command outside of file :  $_";
	}
  }
  $fh->close if ( $fh );
  return $ret;
}

sub PrepareToWrite
  {
	local( $fileName ) = @_;
	if ( -e $fileName )
	  {
		if ( -w $fileName )
		  {
			# produce a backup file
			unless( $already_backedup{ $fileName } )
			{
				$already_backedup{ $fileName} = 1;
				my $bkfilename = "$fileName.backup.".time;
				$log_text->AddString( "Backup $fileName to $bkfilename" );
				copy( $fileName, $bkfilename );
				SetAttributes( $fileName, NORMAL );
			}
		  }
		else
		  {
			  $log_text->AddString( "p4 edit $fileName" );
			  print `p4 edit $fileName`;
		  }
	  }
	else
	  {
		# p4 add it
		print `p4 add $fileName`;
		$log_text->AddString( "p4 add $fileName" );
	  }
  }


sub addtokv
{
	local( $params ) = @_;
	local( $_ );
	my $destFile = $params->{destfile};
	$destFile || die "must specify destfile= to \@addkv";
	my $pattern = $params->{key};
	my $text = $params->{text};
	open( KVFILE, $destFile ) || die "can't open $destFile";
	my @lines = <KVFILE>;
	my @result;
	close KVFILE;
	# add to the array if its not already there
	my $found_it = 0;
	my $in_key = 0;
	my $did_something = 0;
	my $nesting_level = 0;
	while( $_ = shift @lines )
	{
		if ( $in_key && (/^\s*\{\s*/ ) )
		{
			$nesting_level++;
		}

		if ( $in_key && (/(^\s*)\}\s*/ ) )
		{
			my $indent = $1;
			$nesting_level--;
			if ( ( $nesting_level == 0 ) && ( ! $found_it ) )
			{
				$in_key = 0;
				$found_it = 1;
				$log_text->AddString( "Add $text to $destfile" );
				push @result, "$indent\t$text\n";
				$did_something = 1;
			}
		}
		if ( $in_key && ( /^\s*$text\s*\n*/i ) )
		{
			$found_it = 1;
		}
		if ( !$found_it && (/$pattern/) )
		{
			$in_key = 1;
		}
		push @result, $_;
	}
	if ( $did_something )
	{
		print `p4 edit $destFile` unless( -w $destFile );
		open( KVOUT, ">$destFile" ) || die "cant output to $destFile";
		print KVOUT @result;
		close KVOUT;
	}
	else
	{
		print STDERR "did nothing for $pattern\n";
	}

}

sub shellexecute
{
	local( $params ) = @_;
	my $cmd = $params->{cmd} || die "must specify cmd= to \@shellexecute";
	print "Shell execute $cmd\n", `$cmd`;
}


sub spliceintofile
{
	local( $params ) = @_;
	local ($_ );
	$params->{destfile} || die "must specify destfile= to \@spliceintofile";
	my $fname = $params->{destfile};
	#print STDERR "insafter=", $params->{insertafter}, "text=", $params->{text}, "\n";
	open( INFILE, $fname ) || die "can't read $fname";
	my @lines=<INFILE>;
	close INFILE;
	my $skipIfFound = $params->{skipiffound};
	return if ( length( $skipiffound ) && ( grep (/$skipiffound/, @lines ) ) );
	
	my $insertAfter = $params->{insertafter};
	my @result;
	my $didIt = 0;
	my $textToInsert = $params->{text};
	$textToInsert =~ s@\\n@\n@g;

	while( $_ = shift @lines )
	{
		push @result, $_;
		if ( (! $didIt ) && /$insertAfter/ )
		{
			$log_text->AddString( "Add \"$textToInsert\" to $fname" );
			push @result, $textToInsert;
			$didIt = 1;
		}
	}
	if ( $didIt )
	{
		&PrepareToWrite( $fname );
		open( OUTFILE, ">$fname" ) || die "can't write $fname";
		print OUTFILE @result;
		close OUTFILE;
	}
}

