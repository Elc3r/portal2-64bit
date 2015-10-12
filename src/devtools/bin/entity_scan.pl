#!perl


use File::Find;

print STDERR "Scanning src/game\n";
find(\&process_src_file,"src/game" );
print STDERR "Scanning src/game pass 2\n";
find(\&process_src_file_pass2,"src/game" );
print STDERR "Scanning maps\n";

find(\&process_vmf, "content" );


# now, produce the report
foreach $ename ( sort keys %classname )
  {
	if (length($entity_appears_in{$ename}))
	  {
		push @used, "entity $ename(class $classname{$ename}) is used in $entity_appears_in{$ename}\n";
	  }
	else
	  {
		if ($refs{$ename} > 1 )
		  {
			push @used_in_code, "entity $ename(class $classname{$ename}) is used in no maps but is referenced in code in $src_refs{$ename}\n";
		  }
		else
		  {
			print "entity $ename(class $classname{$ename}) is used in no maps\n";
		  }
	  }
  }
print "*" x 70, "\n", @used_in_code;
print "*" x 70, "\n", @used;


sub process_src_file
  {
	return unless(/\.(h|cpp)$/i);
	print STDERR "Scanning $_\n";
	my $fname = $_;
	open(SRCFILE, $fname ) || die "can't open $fname";
	while(<SRCFILE>)
	  {
		s@//.*$@@g;				# no comments
		s@^\#.*$@@g;			# no preprocessor directives
		if (/LINK_ENTITY_TO_CLASS\(\s*(\S+),\s*(\S+)\s*\)/)
		  {
			my $ename=$1;
			my $class_name=$2;
			$classname{$ename}=$class_name;
			$entity_name{$class_name}=$ename;
			$srcfile{$ename}.=" $fname";
		  }
	  }
	close SRCFILE;
  }

sub process_vmf
  {
	return unless(/\.vmf$/i);
	print STDERR "Scanning map $_\n";
	my $fname = $_;
	open(VMFFILE, $fname ) || die "can't open $fname";
	while(<VMFFILE>)
	  {
		s@//.*$@@g;				# no comments
		s@^\#.*$@@g;			# no preprocessor directives
		if (/^\s*\"*classname\"*\s+\"*([a-zA-Z_0-9]+)\"*/)
		  {
			my $ename=$1;
			$entity_appears_in{$ename}.=" $fname" unless($recorded{$ename.$fname});
			$recorded{$ename.$fname}=1;
		  }
	  }
	close VMFFILE;
  }

sub process_src_file_pass2
  {
	return unless(/\.(h|cpp)$/i);
	print STDERR "pass 2: scanning $_\n";
	my $fname = $_;
	open(SRCFILE, $fname ) || die "can't open $fname";
	while(<SRCFILE>)
	  {
		s@[\n\r]@@g;
		s@//.*$@@g;				# no comments
		s@^\#.*$@@g;			# no preprocessor directives
		next if (/LINK_ENTITY_TO_CLASS/);
		# this sucks. split line into tokens to look for class references
		s@^\s@@g;
		s@\s$@@g;
		s@\s+@ @g;
		foreach $word(split(/[^a-zA-Z0-9_]/,$_))
		  {
			$word=~s@\s+@@g;
			if (length($word) && length($entity_name{$word}))
			  {
				$refs{$entity_name{$word}}++;
				$src_refs{$entity_name{$word}}.=" $fname" unless($recorded{$word.$fname});
				$recorded{$word.$fname}=1;
			  }
		  }
	  }
	close SRCFILE;
  }
