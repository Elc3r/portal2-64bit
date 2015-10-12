REM Install a bunch of perl modules required this stuff to work
REM Some of this stuff may already be in the default Perl install

ppm repo add http://theoryx5.uwinnipeg.ca/ppms/package.xml
ppm install Template-Toolkit MIME-tools
