"""Tools to wrap the xdk minidump analyzer"""

import os, sys, subprocess, re, dateutil.parser, time
from fnmatch import fnmatch

# this will store the path to the analyzer exe
g_AnalyzerExe = None 

def GetAnalyzerExe():
    """Find the path to the minidump analyzer tool from microsoft.
     Return None if not found."""

    # use the env variable to find the kd executable
    exe = os.path.join( os.getenv("XEDK", r"C:\Program Files\Microsoft Xbox 360 SDK\bin\win32" ) , "bin", "win32", "i386kd.exe" )
    if ( os.path.exists(exe) ):
        return exe
    else:
        return None

def GetAnalyzerScript():
    txt = "360analyze.txt"
    if ( os.path.exists(txt) ):
        return txt
    else:
        return None

def ProcessDump( dumpfilenm ) :
    """ Crack a .dmp file and return the output from the analyzer tool """
    tooloutput = None
    
    args = "-lines -cf %s -z %s" %  (  g_AnalyzerTxt, dumpfilenm )
    cmdline = '"%s" %s' % (g_AnalyzerExe, args)
    print cmdline
    pipe = subprocess.Popen( cmdline,
                            shell=True,
                            bufsize=1024*1024,
                            stdout=subprocess.PIPE).stdout

    return pipe.read()

    #end fn

def MkLogFileName( dumpfilenm ):
    """For a dump file, return a corresponding logfile name
    as a tuple (directory, filename) """
    root, fl = os.path.split( os.path.abspath(dumpfilenm) )
    return (root, fl + ".txt" )

def FindDateInAnalysis( analysis ):
    """Given a crash dump output, try to find the actual timestamp
    of the crash. Return a datetime of possible, None otherwise"""
    finder = re.compile( r"Debug session time:\s+([^\r\n]*?)$", re.MULTILINE )
    result = finder.search(analysis)
    if result:
        datestring = result.group(1)
        return dateutil.parser.parse(datestring,fuzzy=True)
    else:
        return None

def ProcessAllIn( directory, reprocess = False ) :
    """Crack all the dumps in the directory and return a big
    string containing all their analyses. If reprocess is true,
    will re-crack even already cracked dumps."""
    retval = []
    for root, dirs, files in os.walk(directory) :
        # for all dmp files
        for name in [x for x in files if fnmatch(x, "*.dmp")]:
            try: 
                # full path to the dump
                dumpath =  os.path.join(root,name)
                # the name for the report
                reportname = os.path.join( *MkLogFileName(dumpath) )
                # print reportname
                # if we've already done this one, skip it
                if ( (not reprocess) and
                     os.path.exists( reportname ) ) :
                     continue
    
                sys.stderr.write("Analyzing " + dumpath + "\n")
                analysis = ProcessDump( dumpath )
                reportfile = file(reportname,"w")
                reportfile.write(analysis)
                reportfile.close()
    
                # if we can find the date when the dump was
                # made (as opposed to the timestamp of when
                # it was copied), touch the report file to
                # that date.
                analysis_date = FindDateInAnalysis(analysis)
                if analysis_date :
                    tstamp = time.mktime(analysis_date.timetuple())
                    os.utime(reportname, (tstamp, tstamp))
    
                retval.append("\n-------------\n")
                retval.append(dumpath)
                retval.append("\n-------------\n")
                retval.append(analysis)
                retval.append("\n\n")
            except Exception, e:
                sys.stderr.write("Couldn't process %s : %s\n" % (name, e) )

    return "".join(retval)
    
    
def Initialize() :
    """Setup."""
    global g_AnalyzerExe, g_AnalyzerTxt

    g_AnalyzerExe = GetAnalyzerExe()
    g_AnalyzerTxt = GetAnalyzerScript()
    if ( not g_AnalyzerExe ) :
        sys.stderr.write( "Could not find minidump analyzer at %s" % os.path.join( os.getenv("XEDK", r"C:\Program Files\Microsoft Xbox 360 SDK\bin\win32" ) , "bin", "win32", "i386kd.exe" ) )
        sys.exit(1)

    if ( not g_AnalyzerTxt ):
         sys.stderr.write( "Could not find analyze.txt" )
         sys.exit(1)

def main(argv) : 
    Initialize()
    if (len(argv) != 2):
        sys.stderr.write(  "Usage: analyze.py <dirname>" )
    else:
        sys.stdout.write( ProcessAllIn(argv[1]) )

        

if __name__ == "__main__" :
    main(sys.argv)
