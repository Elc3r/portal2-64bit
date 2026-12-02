//===== Copyright 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
//===========================================================================//

#include "vstdlib/iprocessutils.h"
#include "tier1/fmtstr.h"
#include "tier1/utllinkedlist.h"
#include "tier1/utlstring.h"
#include "tier1/utlbuffer.h"
#include "tier1/tier1.h"

#include <signal.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

class CProcess;

class CProcessPipeRead : public IPipeRead
{
    // IPipeRead overrides.
public:
	virtual int GetNumBytesAvailable();
	virtual void ReadAvailable( CUtlString &sStr, int nMaxBytes );
	virtual void ReadAvailable( CUtlBuffer *pOutBuffer, int nMaxBytes );
	virtual void Read( CUtlString &sStr, int nMaxBytes );
	virtual void ReadLine( CUtlString &sStr );
    
public:
	bool IsValid() const;
    
	// This reads in whatever data is available in the pipe and caches it.
	void CacheOutput();
    
	// Returns true when there is data in m_hRead, false otherwise.
	bool WaitForOutput();
    
	int GetActualProcessOutputSize();
	int GetProcessOutput( void *pBuf, int nBytes );
	int GetActualProcessOutput( void *pBuf, int nBufLen );
    
public:
	CProcess *m_pProcess;
    
	int m_hRead;
	
	// This is stored if they wait for the process to exit. Even though they haven't read the data yet,
	// they can still call ReadAvailable() or GetNumBytesAvailable() on stdio after the process was terminated.
	CUtlBuffer m_CachedOutput;
};


struct ProcessInfo_t
{
    pid_t m_pid;
    int m_nExitCode;
    bool m_bComplete;
    int m_pipeStdin[2];
    int m_pipeStdout[2];
    int m_pipeStderr[2];
    CUtlString m_CommandLine;
    int m_fFlags;
};

class CProcessUtils;

class CProcess : public IProcess
{
public:
	CProcess( CProcessUtils *pProcessUtils, const ProcessInfo_t &info );
    
    // IProcess overrides.
public:
	virtual void Release();
	virtual void Abort();
	virtual bool IsComplete();
	virtual int WaitUntilComplete();
    
	virtual int WriteStdin( char *pBuf, int nBufLen );
	virtual IPipeRead* GetStdout();
	virtual IPipeRead* GetStderr();
    
	virtual int GetExitCode();
    
public:
	ProcessInfo_t m_Info;
    
	CProcessPipeRead m_StdoutRead;
	CProcessPipeRead m_StderrRead;
    
	CProcessUtils *m_pProcessUtils;
	intp m_nProcessesIndex;	// Index into CProcessUtils::m_Processes.
};


//-----------------------------------------------------------------------------
// At the moment, we can only run one process at a time 
//-----------------------------------------------------------------------------
class CProcessUtils : public CTier1AppSystem< IProcessUtils >
{
	typedef CTier1AppSystem< IProcessUtils > BaseClass;
    
public:
	CProcessUtils() {}
    
	// Inherited from IAppSystem
	virtual InitReturnVal_t Init();
	virtual void Shutdown();
    
	// Inherited from IProcessUtils
	virtual IProcess* StartProcess( const char *pCommandLine, int fFlags, const char *pWorkingDir );
	virtual IProcess* StartProcess( int argc, const char **argv, int fFlags, const char *pWorkingDir );
	virtual int SimpleRunProcess( const char *pCommandLine, const char *pWorkingDir, CUtlString *pStdout );
    
public:
	void OnProcessDelete( CProcess *pProcess );
    
private:
    
	// creates the process, adds it to the list and writes the pid into info.m_pid
	CProcess* CreateProcess( int argc, const char **argv, ProcessInfo_t &info, int fFlags, const char *pWorkingDir );
    
	CUtlFixedLinkedList< CProcess* >	m_Processes;
	bool m_bInitialized;
};


//-----------------------------------------------------------------------------
// Purpose: singleton accessor
//-----------------------------------------------------------------------------
static CProcessUtils s_ProcessUtils;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CProcessUtils, IProcessUtils, PROCESS_UTILS_INTERFACE_VERSION, s_ProcessUtils );

//-----------------------------------------------------------------------------
// Returns the last error that occurred
//-----------------------------------------------------------------------------
char *GetErrorString( char *pBuf, int nBufLen )
{
    strerror_r( errno, pBuf, nBufLen );
	return pBuf;
}


// ------------------------------------------------------------------------------------- //
// CProcessPipeRead implementation.
// ------------------------------------------------------------------------------------- //

bool CProcessPipeRead::IsValid() const
{
	return m_hRead != -1;
}

int CProcessPipeRead::GetNumBytesAvailable()
{
	return GetActualProcessOutputSize() + m_CachedOutput.TellPut();
}

void CProcessPipeRead::ReadAvailable( CUtlString &sStr, int32 nMaxBytes )
{
	int nBytesAvailable = GetNumBytesAvailable();
	nBytesAvailable = MIN( nBytesAvailable, nMaxBytes );
    
	sStr.SetLength( nBytesAvailable );	// If nBytesAvailable != 0, this auto allocates an extra byte for the null terminator.
	if ( nBytesAvailable > 0 )
	{
		char *pOut = sStr.Get();
		int nBytesGotten = GetProcessOutput( pOut, nBytesAvailable );
		Assert( nBytesGotten == nBytesAvailable );
        
		// Null-terminate it.
		pOut[nBytesGotten] = 0;
	}
}

void CProcessPipeRead::ReadAvailable( CUtlBuffer *pOutBuffer, int nMaxBytes )
{
	int nBytesAvailable = GetNumBytesAvailable();
	nBytesAvailable = MIN( nBytesAvailable, nMaxBytes );
    
	if ( nBytesAvailable > 0 )
	{
		char *pOut = (char*)pOutBuffer->AccessForDirectRead(nBytesAvailable+1);
		int nBytesGotten = GetProcessOutput( pOut, nBytesAvailable );
		Assert( nBytesGotten == nBytesAvailable );
        
		// Null-terminate it.
		pOut[nBytesGotten] = 0;
	}
}



void CProcessPipeRead::Read( CUtlString &sStr, int32 nBytes )
{
	sStr.SetLength( 0 );
    
	int nBytesLeftToRead = nBytes;
	while ( nBytesLeftToRead > 0 )
	{
		int nAvail = GetNumBytesAvailable();
		if ( nAvail == 0 )
		{
			if ( m_pProcess->IsComplete() )
			{
				return;
			}
			else
			{
				WaitForOutput();
				continue;
			}
		}
        
		int nToRead = MIN( nBytesLeftToRead, nAvail );
        
		// Read as much as we need and add it to the string.
		CUtlString sTemp;
		ReadAvailable( sTemp, nToRead );
		Assert( sTemp.Length() == nToRead );
		sStr += sTemp;
        
		nBytesLeftToRead -= nToRead;
	}
}

void CProcessPipeRead::ReadLine( CUtlString &sStr )
{
	sStr.SetLength( 0 );
	while ( 1 )
	{
		// Wait for output if there's nothing left in our cached output.
		if ( m_CachedOutput.GetBytesRemaining() == 0 && !WaitForOutput() )
			return;
        
		CacheOutput();
        
		char *pStr = (char*)m_CachedOutput.PeekGet();
		int nBytes = m_CachedOutput.GetBytesRemaining();
		
		// No more stuff available and the process is dead?
		if ( nBytes == 0 && m_pProcess->IsComplete() )
			break;
        
		int i;
		for ( i=0; i < nBytes; i++ )
		{
			if ( pStr[i] == '\n' )
				break;
		}
        
		if ( i < nBytes )
		{
			// We hit a line ending.
			int nBytesToRead = i;
			if ( nBytesToRead > 0 && pStr[nBytesToRead-1] == '\r' )
				--nBytesToRead;
            
			CUtlString sTemp;
			sTemp.SetDirect( pStr, nBytesToRead );
			sStr += sTemp;
            
			m_CachedOutput.SeekGet( CUtlBuffer::SEEK_CURRENT, i+1 );	// Use i here because it'll be at the \n, not the \r\n.
			if ( m_CachedOutput.GetBytesRemaining() == 0 )
				m_CachedOutput.Purge();
            
			return;
		}
	}
}

bool CProcessPipeRead::WaitForOutput()
{
	if ( m_hRead == -1 )
	{
		Assert( false );
		return false;
	}
    
	while ( GetActualProcessOutputSize() == 0 )
	{
		if ( m_pProcess->IsComplete() )
			return false;
		else
			ThreadSleep( 1 );
	}
    
	return true;
}

void CProcessPipeRead::CacheOutput()
{
	int nBytes = GetActualProcessOutputSize();
	if ( nBytes == 0 )
		return;
    
	int nPut = m_CachedOutput.TellPut();
	m_CachedOutput.EnsureCapacity( nPut + nBytes );
	
	int nBytesRead = GetActualProcessOutput( (char*)m_CachedOutput.PeekPut(), nBytes );
	Assert( nBytesRead == nBytes );
    
	m_CachedOutput.SeekPut( CUtlBuffer::SEEK_HEAD, nPut + nBytesRead );
}

//-----------------------------------------------------------------------------
// Methods used to read	output back from a process
//-----------------------------------------------------------------------------
int CProcessPipeRead::GetActualProcessOutputSize()
{
	if ( m_hRead == -1 )
	{
		return 0;
	}
    
	int nCount = 0;
	if ( -1 == ioctl( m_hRead, FIONREAD, &nCount ) )
	{
		char buf[ 512 ];
		Warning( "Could not read from pipe associated with command %s\n"
                "error message:\n   \"%s\"\n",
                m_pProcess->m_Info.m_CommandLine.Get(), GetErrorString( buf, sizeof(buf) ) );
		return 0;
	}
    
	return (int)nCount;
}

int CProcessPipeRead::GetProcessOutput( void *pBuf, int nBytes )
{
	int nCachedBytes = MIN( nBytes, m_CachedOutput.TellPut() );
	int nPipeBytes = nBytes - nCachedBytes;
    
	// Read from the cached buffer.
	m_CachedOutput.Get( pBuf, nCachedBytes );
	if ( m_CachedOutput.GetBytesRemaining() == 0 )
	{
		m_CachedOutput.Purge();
	}
    
	// Read from the pipe.
	int nPipedBytesRead = GetActualProcessOutput( (char*)pBuf + nCachedBytes, nPipeBytes );
	return nCachedBytes + nPipedBytesRead;
}

int CProcessPipeRead::GetActualProcessOutput( void *pBuf, int nBufLen )
{
	if ( m_hRead == -1 )
	{
		Assert( false );
		return 0;
	}
    
	// ReadFile can deadlock in a blaze of awesomeness if you ask for 0 bytes.
	if ( nBufLen == 0 )
		return 0;
    
	ssize_t nBytesRead = read( m_hRead, pBuf, nBufLen );
    
	if ( nBytesRead != -1 )
	{
		// ReadFile -should- block until it gets the number of bytes requested OR until
		// the process is complete. So if it didn't return the # of bytes requested,
		// then make sure the process is complete.
		if ( (int)nBytesRead != nBufLen )
		{
			Assert( m_pProcess->IsComplete() );
		}
	}
	else
	{
		Assert( false );
	}
    
	return (int)nBytesRead;
}


// ------------------------------------------------------------------------------------- //
// CProcess implementation.
// ------------------------------------------------------------------------------------- //

CProcess::CProcess( CProcessUtils *pProcessUtils, const ProcessInfo_t &info )
{
	m_pProcessUtils = pProcessUtils;
	m_Info = info;
	
	m_StdoutRead.m_pProcess = this;
	m_StdoutRead.m_hRead = info.m_pipeStdout[0];
    
	m_StderrRead.m_pProcess = this;
	m_StderrRead.m_hRead = info.m_pipeStderr[0];
}


void CProcess::Release()
{
	if ( !( m_Info.m_fFlags & STARTPROCESS_NOAUTOKILL ) )
	{
		Abort();
	}
    
	ProcessInfo_t& info = m_Info;
	close( info.m_pipeStderr[0] );
	close( info.m_pipeStderr[1] );
	close( info.m_pipeStdin[0] );
	close( info.m_pipeStdin[1] );
	close( info.m_pipeStdout[0] );
	close( info.m_pipeStdout[1] );
    
	m_pProcessUtils->OnProcessDelete( this );
	delete this;
}

void CProcess::Abort()
{
    if ( !IsComplete() )
        kill( m_Info.m_pid, SIGKILL );
    WaitUntilComplete();
}

bool CProcess::IsComplete()
{
    if ( !m_Info.m_bComplete )
    {
        int status = 0;
        pid_t result;
        do { result = waitpid( m_Info.m_pid, &status, WNOHANG ); }
        while ( result == -1 && errno == EINTR );
        if ( result == m_Info.m_pid )
        {
            m_Info.m_nExitCode = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
            m_Info.m_bComplete = true;
        }
        else if ( result == -1 )
        {
            m_Info.m_nExitCode = -1;
            m_Info.m_bComplete = true;
        }
    }
    return m_Info.m_bComplete;
}

int CProcess::WaitUntilComplete()
{
    // Drain both pipes while waiting so a child cannot block on a full pipe.
    do
    {
        if ( m_StdoutRead.IsValid() ) m_StdoutRead.CacheOutput();
        if ( m_StderrRead.IsValid() ) m_StderrRead.CacheOutput();
        if ( IsComplete() ) break;
        ThreadSleep( 1 );
    } while ( true );
    if ( m_StdoutRead.IsValid() ) m_StdoutRead.CacheOutput();
    if ( m_StderrRead.IsValid() ) m_StderrRead.CacheOutput();
    return m_Info.m_nExitCode;
}

int CProcess::WriteStdin( char *pBuf, int nBufLen )
{
	ProcessInfo_t& info = m_Info;
	if ( info.m_pipeStdin[1] == -1 )
	{
		Assert( false );
		return 0;
	}
    
	ssize_t nBytesWritten = write( info.m_pipeStdin[1], pBuf, nBufLen );
	return (int)nBytesWritten;
}

IPipeRead* CProcess::GetStdout()
{
	return &m_StdoutRead;
}

IPipeRead* CProcess::GetStderr()
{
	return &m_StderrRead;
}

int CProcess::GetExitCode()
{
	if ( !IsComplete() )
		return -1;
	
	return m_Info.m_nExitCode;
}


//-----------------------------------------------------------------------------
// Initialize, shutdown process system
//-----------------------------------------------------------------------------
InitReturnVal_t CProcessUtils::Init()
{
	InitReturnVal_t nRetVal = BaseClass::Init();
	if ( nRetVal != INIT_OK )
		return nRetVal;
    
    // Reap only children owned by IProcess in IsComplete/WaitUntilComplete.
    // A global SIGCHLD handler would steal statuses from popen and other users.
	m_bInitialized = true;
	return INIT_OK;
}

void CProcessUtils::Shutdown()
{
	Assert( m_bInitialized );
	Assert( m_Processes.Count() == 0 );
	
	// Delete any lingering processes.
	while ( m_Processes.Count() > 0 )
	{
		m_Processes[ m_Processes.Head() ]->Release();
	}
    
	m_bInitialized = false;
	return BaseClass::Shutdown();
}


void CProcessUtils::OnProcessDelete( CProcess *pProcess )
{
	m_Processes.Remove( pProcess->m_nProcessesIndex );
}

CProcess *CProcessUtils::CreateProcess( int argc, const char **argv, ProcessInfo_t &info, int fFlags, const char *pWorkingDir )
{
    CUtlVector<const char *> terminatedArgs;
    for ( int i = 0; i < argc && argv[i]; ++i ) terminatedArgs.AddToTail( argv[i] );
    terminatedArgs.AddToTail( NULL );
    argv = terminatedArgs.Base();
    CUtlString sWorkingDir = pWorkingDir;
    V_FixSlashes( sWorkingDir.Get() );
    
#if defined(_OSX)
    const char * k_szDynamicLibPathVar = "DYLD_LIBRARY_PATH";
#else
    const char * k_szDynamicLibPathVar = "LD_LIBRARY_PATH";
#endif
    
    // put the current working directory first in the (dy)ld librarypath
    CFmtStr szDynamicLibPathVal;
    const char *pLibraryPath = getenv( k_szDynamicLibPathVar );
    szDynamicLibPathVal.sprintf( "%s:%s", sWorkingDir.Get(), pLibraryPath ? pLibraryPath : "" );

    switch ( pid_t pid = fork() ) 
    {
        case -1:			
        {
            /* badness */
            char buf[ 512 ];
            Warning( "Could not execute the command:\n   %s\n"
                    "error message:\n   \"%s\"\n",
                    info.m_CommandLine.Get(), GetErrorString( buf, sizeof(buf) ) );
            break;
        }
        case 0:
            /* child process */
            if ( fFlags & STARTPROCESS_CONNECTSTDPIPES )
            {
                if ( info.m_pipeStdin[0] != -1 )
                {
                    dup2( info.m_pipeStdin[0], STDIN_FILENO );
                    close( info.m_pipeStdin[0] ); 
                }
                if ( info.m_pipeStdout[1] != -1 )
                {
                    dup2( info.m_pipeStdout[1], STDOUT_FILENO );
                    if ( !(fFlags & STARTPROCESS_SEPARATE_STDERR ) )
                    {
                        Assert( info.m_pipeStderr[1] == -1 );
                        dup2( info.m_pipeStdout[1], STDERR_FILENO );                        
                    }
                    close( info.m_pipeStdout[1] ); 
                }
                if ( info.m_pipeStderr[1] != -1 )
                {
                    dup2( info.m_pipeStderr[1], STDERR_FILENO );
                    close( info.m_pipeStderr[1] ); 
                }
            }
            
            setenv( k_szDynamicLibPathVar, szDynamicLibPathVal, 1 );
                   
            chdir( sWorkingDir.Get() );
            execvp( argv[0], (char*const*)argv  );
            _exit(127);
        default:
        {
            /* parent */
            info.m_pid = pid;
            // Keep only the parent ends; closed descriptors must not be closed
            // again later after their numbers have been reused.
            if ( info.m_pipeStdin[0] != -1 ) close( info.m_pipeStdin[0] );
            if ( info.m_pipeStdout[1] != -1 ) close( info.m_pipeStdout[1] );
            if ( info.m_pipeStderr[1] != -1 ) close( info.m_pipeStderr[1] );
            info.m_pipeStdin[0] = info.m_pipeStdout[1] = info.m_pipeStderr[1] = -1;
            CProcess *pProcess = new CProcess( this, info );
            
            pProcess->m_nProcessesIndex = m_Processes.AddToTail( pProcess );
            return pProcess;
        }
            break;
	}
     
    return NULL;
}

IProcess* CProcessUtils::StartProcess( const char *pCommandLine, int fFlags, const char *pWorkingDir )
{
	CUtlVector<const char*> argv;
    // rip the command line apart into argc/argv
    CUtlString sCommandLine = pCommandLine;
    V_FixSlashes( sCommandLine.Get() );

    
    //#define DEBUG_ARGS
#ifdef DEBUG_ARGS
    FILE *flog = fopen( "/tmp/log.txt", "w+" );
    fprintf( flog, "Orig: **%s**\n", sCommandLine.Get() );
#endif

    char *pChar = sCommandLine.Get();
	while ( *pChar && V_isspace(*pChar) )
	{
		++pChar;
	}

    bool bInQuotes = false;
	const char *pFirstLetter = NULL;
	for ( ; *pChar; ++pChar )
	{
		if ( bInQuotes )
		{
			if ( *pChar != '\"' )
				continue;
            
            *pChar = '\0';
#ifdef DEBUG_ARGS
            fprintf( flog, "Adding: %s\n", pFirstLetter );
            fflush( flog );
#endif
            argv.AddToTail( pFirstLetter );

			pFirstLetter = NULL;
			bInQuotes = false;
			continue;
		}
        
		// Haven't started a word yet...
		if ( !pFirstLetter )
		{
			if ( *pChar == '\"' )
			{
				bInQuotes = true;
				pFirstLetter = pChar + 1;
				continue;
			}
            
			if ( V_isspace( *pChar ) )
				continue;
            
			pFirstLetter = pChar;
			continue;
		}
        
		// Here, we're in the middle of a word. Look for the end of it.
		if ( V_isspace( *pChar ) )
		{
            *pChar = '\0';
#ifdef DEBUG_ARGS
            fprintf( flog, "Adding: %s\n", pFirstLetter );
            fflush( flog );
#endif
            argv.AddToTail( pFirstLetter );
			pFirstLetter = NULL;
		}
	}
    
	if ( pFirstLetter )
	{
        *pChar = '\0';
#ifdef DEBUG_ARGS
        fprintf( flog, "Adding: %s\n", pFirstLetter );
        fflush( flog );
#endif
        argv.AddToTail( pFirstLetter );
	}
    
    argv.AddToTail( NULL ); // terminate the argv list
    
#ifdef DEBUG_ARGS
    fprintf( flog, "(%d) %s", argv.Count(), argv[0]);
    for ( int i = 1; i < argv.Count(); i++ )
        fprintf( flog, " \"%s\"", argv[i] );
    fprintf( flog, "\n" );
    fflush( flog );
    fclose(flog);
#endif

	return StartProcess( argv.Count(), argv.Base(), fFlags, pWorkingDir );

}


//-----------------------------------------------------------------------------
// Start up a process
//-----------------------------------------------------------------------------
IProcess* CProcessUtils::StartProcess( int argc, const char **argv, int fFlags, const char *pWorkingDir )
{
    Assert( m_bInitialized );

    CUtlString sWorkingDir;
    if ( !pWorkingDir )
    {
        sWorkingDir.SetLength(MAX_PATH);
        pWorkingDir = getcwd( sWorkingDir.Get(), MAX_PATH );
    }

	ProcessInfo_t info;
    info.m_fFlags = fFlags;
    info.m_nExitCode = -1;
    info.m_bComplete = false;
    
    for ( int i = 0; i < argc && argv[i]; ++i )
	{
		info.m_CommandLine += argv[i];
		if ( i != argc-1 )
		{
			info.m_CommandLine += " ";
		}
	}
    
	if ( !(fFlags & STARTPROCESS_CONNECTSTDPIPES) )
	{
		info.m_pipeStderr[0] = info.m_pipeStderr[1] = -1;
		info.m_pipeStdin[0] = info.m_pipeStdin[1] = -1;
		info.m_pipeStdout[0] = info.m_pipeStdout[1] = -1;
        
		return CreateProcess( argc, argv, info, fFlags, pWorkingDir );
	}
    
    
    // Create a pipe for the child's Stdout. 
    if ( 0 == pipe( info.m_pipeStdout ) )
	{
		if ( 0 == pipe( info.m_pipeStdin ) )
		{
			BOOL bSuccess = false;
			if ( fFlags & STARTPROCESS_SEPARATE_STDERR )
			{
				bSuccess = 0 == pipe( info.m_pipeStderr );
			}
			else
			{
				bSuccess = true;
                info.m_pipeStderr[0] = info.m_pipeStderr[1] = -1;                
			}
            
			if ( bSuccess )
			{
				IProcess *pProcess = CreateProcess( argc, argv, info, fFlags, pWorkingDir );
				if ( pProcess )
					return pProcess;
                
				close( info.m_pipeStderr[0] );
				close( info.m_pipeStderr[1] );
			}
			close( info.m_pipeStdin[0] );
			close( info.m_pipeStdin[1] );
		}
		close( info.m_pipeStdout[0] );
		close( info.m_pipeStdout[1] );
	}
	return NULL;
}


int CProcessUtils::SimpleRunProcess( const char *pCommandLine, const char *pWorkingDir=NULL, CUtlString *pStdout=NULL )
{
    CUtlString sCommandLine;
    CUtlString sWorkingDir;
    if ( !pWorkingDir )
    {
        sWorkingDir.SetLength(MAX_PATH);
        pWorkingDir = getcwd( sWorkingDir.Get(), MAX_PATH );
    }
    
    sCommandLine = CFmtStr( "cd %s;", pWorkingDir );
    V_FixSlashes( sCommandLine.Get() );
    sCommandLine.Append( pCommandLine );

    if ( pStdout )
    {
        // make Stderr mingle with Stdout
        sCommandLine.Append( " 2>&1 " );

        FILE *fOutput = popen( sCommandLine, "r" );
        
        if ( fOutput == NULL )
            return -1;
        
        char rgchBuf[1024];
        while ( fgets( rgchBuf, sizeof( rgchBuf ), fOutput ) != NULL )
        {
            pStdout->Append( rgchBuf );
        }
            
        int status = pclose( fOutput );
        return status == -1 ? -1 : ( WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status) );
    }
    else 
    {
        int status = system( sCommandLine );
        return status == -1 ? -1 : ( WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status) );
    }
}

