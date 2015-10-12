//===== Copyright © 1996-2007, Valve Corporation, All rights reserved. ======
//
// Purpose: main file for socketlib.lib
//
//===========================================================================

#include "tier0/platform.h"

#include "socketlib/socketlib.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"



// ----------------------------------------------------------------------------
// SwapDWordAt swiped from Source2
// ----------------------------------------------------------------------------
inline void SwapDWordAt( uint32* pData )
{
#if defined( COMPILER_MSVCX360 )

	uint8* pData8 = (uint8*) pData;
	
	uint8 B0 = pData8[0];
	uint8 B1 = pData8[1];
	uint8 B2 = pData8[2];
	uint8 B3 = pData8[3];
		
	pData8[0] = B3;
	pData8[1] = B2;
	pData8[2] = B1;
	pData8[3] = B0;
	
#elif defined( COMPILER_MSVC32 )

	__asm
	{
		mov		edx, pData
		mov		eax, dword ptr [edx]
		bswap	eax
		mov		dword ptr [edx], eax
	}

#endif
}


static bool s_SocketLibInitialized = false;

// ----------------------------------------------------------------------------
// SockeLibInit() & SocketLibShutdown() - call these functions to initialize
//  winsock and be avble to use the CCOnnection() and MessageBuilder() Classes
// ----------------------------------------------------------------------------
void SocketLibInit()
{
	AssertMsg( s_SocketLibInitialized == false, "Sockets already initialized" );

    int error;

#if defined( PLATFORM_X360 )
    XNetStartupParams xnsp;
    MemSet( &xnsp, 0, sizeof(xnsp) );
    xnsp.cfgSizeOfStruct = sizeof(xnsp);

#if UNSECURE_SOCKETS_ENABLED
    xnsp.cfgFlags = XNET_STARTUP_BYPASS_SECURITY;
#endif

    error = XNetStartup( &xnsp );
    Assert( error == 0 );

#endif // PLATFORM_X360

    WORD version = MAKEWORD(2, 2);
    WSADATA wsa_data;
    
    error = WSAStartup(version, &wsa_data);
    Assert( error == 0 );
    
    s_SocketLibInitialized = true;
}


void SocketLibShutdown()
{
	AssertMsg( s_SocketLibInitialized == true, "Sockets not initialized" );

    WSACleanup();

#if defined( PLATFORM_X360 )
    XNetCleanup();
#endif
}



// ----------------------------------------------------------------------------
// Function to return a string constant from a Winsock error code
//	errorCode = Error code from WSAGetLastError()
//	returns string constant describing error
// ----------------------------------------------------------------------------
const char* ConvertWinsockErrorToString( int errorCode )
{

#define WINSOCK_ERROR_TO_STRING( x ) case x: errorString = #x; break;

    const char *errorString = NULL;

    if ( errorCode == 0 )
    {
        errorString = "Success";
    }
    else
    {
        switch ( errorCode )
        {
            WINSOCK_ERROR_TO_STRING( WSAEINTR )
            WINSOCK_ERROR_TO_STRING( WSAEBADF )
            WINSOCK_ERROR_TO_STRING( WSAEACCES )
            WINSOCK_ERROR_TO_STRING( WSAEFAULT )
            WINSOCK_ERROR_TO_STRING( WSAEINVAL )
            WINSOCK_ERROR_TO_STRING( WSAEMFILE )

            // Windows Sockets definitions of regular Berkeley error constants
            WINSOCK_ERROR_TO_STRING( WSAEWOULDBLOCK )
            WINSOCK_ERROR_TO_STRING( WSAEINPROGRESS )
            WINSOCK_ERROR_TO_STRING( WSAEALREADY )
            WINSOCK_ERROR_TO_STRING( WSAENOTSOCK )
            WINSOCK_ERROR_TO_STRING( WSAEDESTADDRREQ )
            WINSOCK_ERROR_TO_STRING( WSAEMSGSIZE )
            WINSOCK_ERROR_TO_STRING( WSAEPROTOTYPE )
            WINSOCK_ERROR_TO_STRING( WSAENOPROTOOPT )
            WINSOCK_ERROR_TO_STRING( WSAEPROTONOSUPPORT )
            WINSOCK_ERROR_TO_STRING( WSAESOCKTNOSUPPORT )
            WINSOCK_ERROR_TO_STRING( WSAEOPNOTSUPP )
            WINSOCK_ERROR_TO_STRING( WSAEPFNOSUPPORT )
            WINSOCK_ERROR_TO_STRING( WSAEAFNOSUPPORT )
            WINSOCK_ERROR_TO_STRING( WSAEADDRINUSE )
            WINSOCK_ERROR_TO_STRING( WSAEADDRNOTAVAIL )
            WINSOCK_ERROR_TO_STRING( WSAENETDOWN )
            WINSOCK_ERROR_TO_STRING( WSAENETUNREACH )
            WINSOCK_ERROR_TO_STRING( WSAENETRESET )
            WINSOCK_ERROR_TO_STRING( WSAECONNABORTED )
            WINSOCK_ERROR_TO_STRING( WSAECONNRESET )
            WINSOCK_ERROR_TO_STRING( WSAENOBUFS )
            WINSOCK_ERROR_TO_STRING( WSAEISCONN )
            WINSOCK_ERROR_TO_STRING( WSAENOTCONN )
            WINSOCK_ERROR_TO_STRING( WSAESHUTDOWN )
            WINSOCK_ERROR_TO_STRING( WSAETOOMANYREFS )
            WINSOCK_ERROR_TO_STRING( WSAETIMEDOUT )
            WINSOCK_ERROR_TO_STRING( WSAECONNREFUSED )
            WINSOCK_ERROR_TO_STRING( WSAELOOP )
            WINSOCK_ERROR_TO_STRING( WSAENAMETOOLONG )
            WINSOCK_ERROR_TO_STRING( WSAEHOSTDOWN )
            WINSOCK_ERROR_TO_STRING( WSAEHOSTUNREACH )
            WINSOCK_ERROR_TO_STRING( WSAENOTEMPTY )
            WINSOCK_ERROR_TO_STRING( WSAEPROCLIM )
            WINSOCK_ERROR_TO_STRING( WSAEUSERS )
            WINSOCK_ERROR_TO_STRING( WSAEDQUOT )
            WINSOCK_ERROR_TO_STRING( WSAESTALE )
            WINSOCK_ERROR_TO_STRING( WSAEREMOTE )

            // Extended Windows Sockets error constant definitions
            WINSOCK_ERROR_TO_STRING( WSASYSNOTREADY )
            WINSOCK_ERROR_TO_STRING( WSAVERNOTSUPPORTED )
            WINSOCK_ERROR_TO_STRING( WSANOTINITIALISED )
            WINSOCK_ERROR_TO_STRING( WSAEDISCON )
            WINSOCK_ERROR_TO_STRING( WSAENOMORE )
            WINSOCK_ERROR_TO_STRING( WSAECANCELLED )
            WINSOCK_ERROR_TO_STRING( WSAEINVALIDPROCTABLE )
            WINSOCK_ERROR_TO_STRING( WSAEINVALIDPROVIDER )
            WINSOCK_ERROR_TO_STRING( WSAEPROVIDERFAILEDINIT )
            WINSOCK_ERROR_TO_STRING( WSASYSCALLFAILURE )
            WINSOCK_ERROR_TO_STRING( WSASERVICE_NOT_FOUND )
            WINSOCK_ERROR_TO_STRING( WSATYPE_NOT_FOUND )
            WINSOCK_ERROR_TO_STRING( WSA_E_NO_MORE )
            WINSOCK_ERROR_TO_STRING( WSA_E_CANCELLED )
            WINSOCK_ERROR_TO_STRING( WSAEREFUSED )
            
            // Error return codes from gethostbyname(  ) and gethostbyaddr(  ).
            // Authoritative Answer: Host not found
            WINSOCK_ERROR_TO_STRING( WSAHOST_NOT_FOUND )
            // Non-Authoritative: Host not found, or SERVERFAIL
            WINSOCK_ERROR_TO_STRING( WSATRY_AGAIN )
            // Non-recoverable errors, FORMERR, REFUSED, NOTIMP
            WINSOCK_ERROR_TO_STRING( WSANO_RECOVERY )
            // Valid name, no data record of requested type
            WINSOCK_ERROR_TO_STRING( WSANO_DATA )

            // QOS-related error return codes
            WINSOCK_ERROR_TO_STRING( WSA_QOS_RECEIVERS )
            WINSOCK_ERROR_TO_STRING( WSA_QOS_SENDERS )
            WINSOCK_ERROR_TO_STRING( WSA_QOS_NO_SENDERS )  
            WINSOCK_ERROR_TO_STRING( WSA_QOS_NO_RECEIVERS ) 
            WINSOCK_ERROR_TO_STRING( WSA_QOS_REQUEST_CONFIRMED )
            WINSOCK_ERROR_TO_STRING( WSA_QOS_ADMISSION_FAILURE )
            WINSOCK_ERROR_TO_STRING( WSA_QOS_POLICY_FAILURE )
            WINSOCK_ERROR_TO_STRING( WSA_QOS_BAD_STYLE )
            WINSOCK_ERROR_TO_STRING( WSA_QOS_BAD_OBJECT )
            WINSOCK_ERROR_TO_STRING( WSA_QOS_TRAFFIC_CTRL_ERROR )
            WINSOCK_ERROR_TO_STRING( WSA_QOS_GENERIC_ERROR ) 
            
            // These do not appear to be valid on all platforms.
//          WINSOCK_ERROR_TO_STRING( WSA_IO_PENDING )
//          WINSOCK_ERROR_TO_STRING( WSA_IO_INCOMPLETE )
//          WINSOCK_ERROR_TO_STRING( WSA_INVALID_HANDLE )
//          WINSOCK_ERROR_TO_STRING( WSA_INVALID_PARAMETER )
//          WINSOCK_ERROR_TO_STRING( WSA_NOT_ENOUGH_MEMORY )
//          WINSOCK_ERROR_TO_STRING( WSA_OPERATION_ABORTED )

            // Event-related error return codes.
            // These do not appear to be valid on all platforms.
//          WINSOCK_ERROR_TO_STRING( WSA_INVALID_EVENT )
//          WINSOCK_ERROR_TO_STRING( WSA_MAXIMUM_WAIT_EVENTS )
//          WINSOCK_ERROR_TO_STRING( WSA_WAIT_FAILED )
//          WINSOCK_ERROR_TO_STRING( WSA_WAIT_IO_COMPLETION )
//          WINSOCK_ERROR_TO_STRING( WSA_WAIT_TIMEOUT )

        default:
            errorString = "Unrecognized error.";
        }
    }

    return errorString;
    
#undef WINSOCK_ERROR_TO_STRING
    
}



// ----------------------------------------------------------------------------
// Function to return a string constant from a SocketErrorCode_t error code
//	returns string constant describing error
// ----------------------------------------------------------------------------
const char* ConvertSocketLibErrorToString( SocketErrorCode_t errorCode )
{

#define SOCKET_ERROR_TO_STRING( x ) case x: errorString = #x; break;

    const char *errorString = NULL;

    if ( errorCode == SOCKET_SUCCESS )
    {
        errorString = "Success";
    }
    else
    {
        switch ( errorCode )
        {
            SOCKET_ERROR_TO_STRING( SOCKET_ERR_OPERATION_NOT_SUPPORTED )
            SOCKET_ERROR_TO_STRING( SOCKET_ERR_CREATE_FAILED )
            SOCKET_ERROR_TO_STRING( SOCKET_ERR_READ_OPERATION_FAILED )
            SOCKET_ERROR_TO_STRING( SOCKET_ERR_WRITE_OPERATION_FAILED )
            
            SOCKET_ERROR_TO_STRING( SOCKET_ERR_CONNECT_FAILED )
            SOCKET_ERROR_TO_STRING( SOCKET_ERR_LISTEN_FAILED )
            SOCKET_ERROR_TO_STRING( SOCKET_ERR_ACCEPT_FAILED )
            SOCKET_ERROR_TO_STRING( SOCKET_ERR_POLLING_OPERATION_FAILED )
            SOCKET_ERROR_TO_STRING( SOCKET_ERR_BIND_OPERATION_FAILED )

            SOCKET_ERROR_TO_STRING( SOCKET_ERR_ENABLE_NON_BLOCKING_MODE_FAILED )
            SOCKET_ERROR_TO_STRING( SOCKET_ERR_HOST_NOT_FOUND )
            SOCKET_ERROR_TO_STRING( SOCKET_ERR_GENERAL_SOCKET_ERROR )
            SOCKET_ERROR_TO_STRING( SOCKET_ERR_READ_OPERATION_WOULD_BLOCK )
            SOCKET_ERROR_TO_STRING( SOCKET_ERR_WRITE_OPERATION_WOULD_BLOCK )
            
            SOCKET_ERROR_TO_STRING( SOCKET_ERR_CONNECTION_CLOSED )
            SOCKET_ERROR_TO_STRING( SOCKET_ERR_CONNECTION_RESET )
            SOCKET_ERROR_TO_STRING( SOCKET_ERR_NO_INCOMING_CONNECTIONS )
            SOCKET_ERROR_TO_STRING( SOCKET_ERR_NO_AVAILABLE_ENDPOINTS )

			SOCKET_ERROR_TO_STRING( SOCKET_ERR_BAD_USER_DATA )
			SOCKET_ERROR_TO_STRING( SOCKET_ERR_INVALID_CONNECTION )
			SOCKET_ERROR_TO_STRING( SOCKET_ERR_CANT_WRITE )
			SOCKET_ERROR_TO_STRING( SOCKET_ERR_MIXING_PACKET_SENDS )
			SOCKET_ERROR_TO_STRING( SOCKET_ERR_PARTIAL_PACKET_OVERFLOW )

        default:
            errorString = "Unrecognized error.";
        }
    }

    return errorString;
    
#undef SOCKET_ERROR_TO_STRING
    
}





// ----------------------------------------------------------------------------
// Helper functions
// ----------------------------------------------------------------------------

void ByteSwapInPlaceMessageHeader( MessageHeader_t* messageHeader )
{
	// On a PC, we swap the m_nLength to conform to network byte order (big-endian)
#if ( PLATFORM_WINDOWS_PC )
	SwapDWordAt( &messageHeader->m_nLength );
#endif
	
}


// ----------------------------------------------------------------------------
// CSocketMessageBuilder class implementation
// ----------------------------------------------------------------------------
CSocketMessageBuilder::CSocketMessageBuilder( int initialSize, int growSize ) :
    m_nHeaderBytesRead( 0 ),
    m_nMessageBytesRead( 0 ),
    m_MessageData( growSize, initialSize ),
    m_pConnection( NULL ),
    m_nConnectionEndpoint( INVALID_ENDPOINT_INDEX ),
    m_PartialMessageBytesSent( 0 ),
    m_PartialMessageBytesTotal( 0 ),
	m_bSendingPartialMessage( false )
{
    m_MessageHeader.m_nLength = 0;
    m_bSwappedHeader = false;
    
    m_nRecvBufSize = 64 * 1024;
	m_pRecvBuf = new byte[ m_nRecvBufSize ];

}

CSocketMessageBuilder::~CSocketMessageBuilder()
{
	if ( m_pRecvBuf )
	{
		delete[] m_pRecvBuf;
	}
}

// ----------------------------------------------------------------------------
// CSocketMessageBuilder::SetMaxExpectedMsgSize()
//  used to pre-allocate the message buffer to an anticipated size
// ----------------------------------------------------------------------------
void CSocketMessageBuilder::SetMaxExpectedMsgSize( int expectedSize )
{
	m_MessageData.EnsureCapacity( expectedSize + 16 );
}


// ----------------------------------------------------------------------------
// CSocketMessageBuilder::FeedData()
// data  = Data read from stream
// dataLength = Length of data read from stream
// networkMessageHandlerFunc  = Callback invoked once per full message
// userContext =  Caller-provided context passed through to callback
// ----------------------------------------------------------------------------
void CSocketMessageBuilder::FeedData(  const void* RESTRICT data, int dataLength, NetworkMessageHandler networkMessageHandlerFunc, void *userContext )
{
    int bytes_remaining = dataLength;
    const byte* current_data = (const byte*) data;

    while ( bytes_remaining > 0 )
    {
        int header_bytes_remaining = sizeof(MessageHeader_t) - m_nHeaderBytesRead;
        
        // message_bytes_remaining will only be used (and is only valid) if the header has been read.
        int message_bytes_remaining = m_MessageHeader.m_nLength - m_nMessageBytesRead;

        if ( header_bytes_remaining > 0 )
        {
            // Need to read header data.
            int bytesReadable = MIN( header_bytes_remaining, bytes_remaining );
            
            memcpy( (byte*)&m_MessageHeader + m_nHeaderBytesRead, current_data, bytesReadable );
            
            m_nHeaderBytesRead += bytesReadable;
            current_data += bytesReadable;
            bytes_remaining -= bytesReadable;

            if ( m_nHeaderBytesRead == sizeof(MessageHeader_t) )
            {
                ByteSwapInPlaceMessageHeader( &m_MessageHeader );
            }
        }
        else if ( message_bytes_remaining > 0 )
        {
            // Header data must have been read, see if there's data left to read in this message.
            int bytesReadable = MIN( message_bytes_remaining, bytes_remaining );
            // m_MessageData.AddRange(current_data, bytesReadable);
            m_MessageData.Put( current_data, bytesReadable );

            m_nMessageBytesRead += bytesReadable;
            current_data += bytesReadable;
            bytes_remaining -= bytesReadable;

            if ( m_nMessageBytesRead == m_MessageHeader.m_nLength )
            {
                networkMessageHandlerFunc( m_MessageHeader, (const byte*) m_MessageData.Base(), userContext );
                
                // Reset state of message parser.
                m_nHeaderBytesRead = 0;
                m_nMessageBytesRead = 0;
                m_MessageData.Clear();
            }
        }
        else
        {
            Error( "Not sure how we got here." );
        }
    }        
}


// ----------------------------------------------------------------------------
// CSocketMessageBuilder::FeedDataManual()
// data  = Data read from stream
// dataLength = Length of data read from stream
// ----------------------------------------------------------------------------
void CSocketMessageBuilder::FeedDataManual(  const void* RESTRICT data, int dataLength )
{
	
	if ( dataLength < 1 || data == NULL ) return;
	
	const byte* current_data = (const byte*) data;	
	m_MessageData.Put( current_data, dataLength );
	
	int curBufferSize = m_MessageData.TellPut();
	
	if ( m_bSwappedHeader == false && curBufferSize >= sizeof(MessageHeader_t) )
    {
        ByteSwapInPlaceMessageHeader( (MessageHeader_t*) m_MessageData.Base() );
        m_bSwappedHeader = true;
    }
	
}

bool CSocketMessageBuilder::HasCompleteMessageManual( )
{
	uint32 curBufferSize = m_MessageData.TellPut();
	if ( m_bSwappedHeader == false || curBufferSize < sizeof(MessageHeader_t)  )
	{
		return false;
	}

	MessageHeader_t*	theHdr = (MessageHeader_t*) m_MessageData.Base();
	uint32 msgSize = theHdr->m_nLength;
	
	return ( curBufferSize >= sizeof(MessageHeader_t) + msgSize );
}


bool CSocketMessageBuilder::GetCurrentMessageManual( void*& msgData, uint32& msgSize )
{
	if ( !HasCompleteMessageManual() ) 
	{
		return false;
	}
	
	MessageHeader_t*	theHdr = ( MessageHeader_t*)  m_MessageData.Base();
	msgSize = theHdr->m_nLength;
	msgData = (void*) &theHdr[1];

	return true;
}


bool CSocketMessageBuilder::DiscardCurrentMessageManual()
{
	if ( !HasCompleteMessageManual() ) 
	{
		return false;
	}
	
	MessageHeader_t*	theHdr = (MessageHeader_t*) m_MessageData.Base();

	uint32 msgSize = theHdr->m_nLength + sizeof(MessageHeader_t);;
	uint32 curBufferSize = m_MessageData.TellPut();
	
	if ( curBufferSize < msgSize )
	{
		return false;
	}
	
	if ( curBufferSize == msgSize )
	{
		m_bSwappedHeader = false;
		m_MessageData.Clear();
		return true;
	}
	
	uint32 overflowSize = curBufferSize - msgSize;
	byte* tempBuf = new byte[ overflowSize ];
	m_MessageData.SeekGet( CUtlBuffer::SEEK_HEAD, msgSize );
	m_MessageData.Get( tempBuf, overflowSize );
	m_MessageData.Clear();
	m_bSwappedHeader = false;
	
	FeedDataManual( tempBuf, overflowSize );
	
	delete[] tempBuf;
	
	return true;
}




void CSocketMessageBuilder::AssignConnection( CSocketConnection* pConnection, int endpoint )
{
	m_pConnection = pConnection;
	m_nConnectionEndpoint = ( pConnection != NULL ) ? endpoint : INVALID_ENDPOINT_INDEX;
}

SocketErrorCode_t CSocketMessageBuilder::SendDataPacket(  const void* RESTRICT data, int dataLength )
{
	// validate data to send, connection
	if ( data == NULL || dataLength <= 0 )
	{
		Assert( false );
		return SOCKET_ERR_BAD_USER_DATA;
	}
	
	if ( m_pConnection == NULL || m_nConnectionEndpoint == INVALID_ENDPOINT_INDEX )
	{
		Assert( false );
		return SOCKET_ERR_INVALID_CONNECTION;
	}

	// Are we in the middle of composing a multi-part packet?  make sure the data doesn't split packets then
	if ( m_bSendingPartialMessage )
	{
		if ( m_PartialMessageBytesSent + dataLength > m_PartialMessageBytesTotal )
		{
			AssertMsg( false, "composing multi-packet message data buffer overflow" );
			return SOCKET_ERR_BAD_USER_DATA;
		}
	}
	
	// setup outgoing packet
	MessageHeader_t  pHeader;
	SocketErrorCode_t status;
	int bytesWritten = 0;
	bool canWrite = false;

	// Put a message header on this if 1) it's a stand alone packet or
	// 2) it's the first part of a multi-part packet (0 bytes sent so far)
	if ( m_bSendingPartialMessage == false || m_PartialMessageBytesSent == 0 )
	{
		// Either use the supplied data size (stand alone) or expected total size (multi-part)
		pHeader.m_nLength = ( m_bSendingPartialMessage ) ? m_PartialMessageBytesTotal : dataLength;
		ByteSwapInPlaceMessageHeader( &pHeader );

		// can we write to this socket?
		status = m_pConnection->CanWriteToEndpoint( m_nConnectionEndpoint, &canWrite );
		if ( status != SOCKET_SUCCESS )
		{
			return status;
		}
		
		// Send packet header
		if ( canWrite )
		{
			status = m_pConnection->WriteToEndpoint( m_nConnectionEndpoint, (byte*) &pHeader, sizeof(pHeader), &bytesWritten );
			if ( status != SOCKET_SUCCESS )
			{
				return status;
			}
			if ( bytesWritten != sizeof(pHeader) )
			{
				Assert( false );
				return SOCKET_ERR_WRITE_OPERATION_FAILED;
			}
		}
		else
		{
			return SOCKET_ERR_CANT_WRITE;
		}
	}

	// can we write to this socket?
	status = m_pConnection->CanWriteToEndpoint( m_nConnectionEndpoint, &canWrite );
	if ( status != SOCKET_SUCCESS )
	{
		return status;
	}
	else if ( !canWrite )
	{
		return SOCKET_ERR_CANT_WRITE;
	}

	// send user packet data
	status = m_pConnection->WriteToEndpoint( m_nConnectionEndpoint, (byte*) data, dataLength, &bytesWritten );
	if ( bytesWritten != dataLength )
	{
		Assert( false );
		return SOCKET_ERR_WRITE_OPERATION_FAILED;
	}

	// are composing a message made from multiple call to this funciton?
	if ( m_bSendingPartialMessage )
	{
		m_PartialMessageBytesSent += dataLength;
		
		// did we complete the multi-part packet?
		if ( m_PartialMessageBytesSent >= m_PartialMessageBytesTotal )
		{
			m_bSendingPartialMessage = false;
			m_PartialMessageBytesSent = 0;
			m_PartialMessageBytesTotal = 0;
		}
	}

	return status;
}

SocketErrorCode_t CSocketMessageBuilder::SendDataPacket(  CSocketConnection* pConnection, int endpoint, const void* RESTRICT data, int dataLength )
{
	AssignConnection( pConnection, endpoint );
	return SendDataPacket( data, dataLength );
}



SocketErrorCode_t CSocketMessageBuilder::BeginSendPartialDataPacket(  uint32 totalSize, const void* RESTRICT data, int dataLength )
{
	// calling BeginSendPartial before finishing the previous multi-part packet?
	if ( m_bSendingPartialMessage )
	{
		AssertMsg( !m_bSendingPartialMessage, "Called BeginSendPartialDataPacket before completing previous multi-part packet" );
		return SOCKET_ERR_MIXING_PACKET_SENDS;
	}

	// Less than 2 bytes in 2+ packets?  unpossible!
	if ( totalSize < 2 )
	{
		return SOCKET_ERR_BAD_USER_DATA;
	}

	m_PartialMessageBytesSent = 0;
	m_PartialMessageBytesTotal = totalSize;
	
	m_bSendingPartialMessage = true;
	
	return SendDataPacket( data, dataLength );
}


SocketErrorCode_t CSocketMessageBuilder::BeginSendPartialDataPacket(  CSocketConnection* pConnection, int endpoint, uint32 totalSize, const void* RESTRICT data, int dataLength )
{
	AssignConnection( pConnection, endpoint );
	return BeginSendPartialDataPacket( totalSize, data, dataLength );
}




void* CSocketMessageBuilder::GetIncomingMessageData()
{
	if ( !HasCompleteMessageManual() ) 
	{
		return NULL;
	}

	MessageHeader_t*	theHdr = ( MessageHeader_t* )  m_MessageData.Base();
	return (void*) &theHdr[1];

}

uint32 CSocketMessageBuilder::GetIncomingMessageLen()
{
	if ( !HasCompleteMessageManual() ) 
	{
		return 0;
	}
	MessageHeader_t*	theHdr = ( MessageHeader_t*)  m_MessageData.Base();
	return  theHdr->m_nLength;

}


bool CSocketMessageBuilder::WaitForIncomingMessage( DWORD timeOutValue )
{

	int  nBytesReceved = 0;

	if ( m_pConnection == NULL || m_nConnectionEndpoint == INVALID_ENDPOINT_INDEX )
	{
		Assert( false );
		return SOCKET_ERR_INVALID_CONNECTION;
	}
	
	if ( m_pRecvBuf == NULL || m_nRecvBufSize < 1024 )
	{
		Assert( false );
		return SOCKET_ERR_INVALID_CONNECTION;
	}

	SocketErrorCode_t status;
	SocketState_t	  state;

	// to-do.. better accounting of this incoming data...
	m_MessageData.Clear();
	m_bSwappedHeader = false;

	bool waiting = true;

	uint32 endTime = Plat_MSTime() + timeOutValue + 1;
	
	while ( waiting && Plat_MSTime() < endTime )
	{
		state = m_pConnection->GetEndpointSocketState( m_nConnectionEndpoint );
		
		if ( state != SSTATE_CONNECTED )
		{
			// to-do - restablish conneciton
			waiting = false;
			break;
		}
		
		bool bCanRead = false;
		status = m_pConnection->CanReadFromEndpoint( m_nConnectionEndpoint, &bCanRead );
		
		if ( status != SOCKET_SUCCESS )
		{
			// SLErrorMsg( "CanReadFromEndpoint", g_IPCConnection );
		}
		
		if ( bCanRead )
		{
			// printf( "Attempting read on endpoint %d \n", nEndpointIdx );
			nBytesReceved = 0;
			status = m_pConnection->ReadFromEndpoint( m_nConnectionEndpoint, m_pRecvBuf, m_nRecvBufSize, &nBytesReceved );
		
			if ( status == SOCKET_SUCCESS )
			{
				//printf (" Success on read of %d bytes\n", nBytesReceved );
			
				if ( nBytesReceved > 0 )
				{
					// parse incoming message in RecvBuf...
					
					FeedDataManual( m_pRecvBuf, nBytesReceved );
					
					if ( HasCompleteMessageManual() )
					{
						waiting = false;
					}
				}
				else 
				{
					// Empty data?  Shouldn't happen
					// printf( "error, empty data receved\n" );
				}
			}
			else
			{
				// SLErrorMsg( "ReadFromEndpoint", g_IPCConnection );
			
			}
		}
		else
		{
			// assume nothing in the buffer...
		}
	}

	return HasCompleteMessageManual();

}








//======================================
// Static Function Prototypes
//======================================

static void CloseSocket( SocketHandle_t *socket_handle );
static SocketErrorCode_t CreateNonBlockingSocket( SocketProtocol_t socketProtocol, SocketHandle_t *new_socket_handle );
static SocketErrorCode_t CanReadFromSocket( SOCKET socket, bool *canRead );
static SocketErrorCode_t CanWriteToSocket( SOCKET socket, bool *canWrite );

//===========================================================================
// CSocketConnection
// Represents a client or server network connection.
//
// Class implementation of Public Methods.
//===========================================================================


CSocketConnection::CSocketConnection() :
        m_ListeningSocket( InvalidSocketHandle ),
        m_ListeningSocketState( SSTATE_UNINITIALIZED ),
        m_ConnectionType( CT_INDETERMINATE ),
        m_SocketProtocol( SP_INDETERMINATE ),
        m_LastError( SOCKET_SUCCESS ),
        m_LastSystemError( 0 )
{
    for ( int i = 0; i < MAX_SERVER_CONNECTIONS; ++i )
    {
        m_EndpointSockets[i] = InvalidSocketHandle;
        m_EndpointStates[i]  = SSTATE_UNINITIALIZED;
    }
}


CSocketConnection::~CSocketConnection()
{
    AssertMsg( m_ConnectionType == CT_INDETERMINATE && m_SocketProtocol == SP_INDETERMINATE, "CSocketConnection object was not properly cleaned up." );
}

    
SocketErrorCode_t CSocketConnection::Init(ConnectionType_t connectionType, SocketProtocol_t socketProtocol)
{
    AssertMsg( m_ListeningSocketState == SSTATE_UNINITIALIZED &&  m_SocketProtocol == SP_INDETERMINATE &&  m_ConnectionType == CT_INDETERMINATE, "CSocketConnection object must be cleaned up before it can be re-initialized." );

    for ( int i = 0; i < MAX_SERVER_CONNECTIONS; ++i )
    {
        AssertMsg( m_EndpointStates[i] == SSTATE_UNINITIALIZED && m_EndpointSockets[i] == InvalidSocketHandle, "CSocketConnection object must be cleaned up before it can be re-initialized." );
    }

    AssertMsg( socketProtocol == SP_TCP, "Only TCP sockets are implemented at the moment." );

    m_ConnectionType = connectionType;
    m_SocketProtocol = socketProtocol;

    m_LastError = SocketErrorCode_t( SOCKET_SUCCESS );
    m_LastSystemError = 0;
    return m_LastError;
}


void CSocketConnection::Cleanup()
{
    for ( int i = 0; i < MAX_SERVER_CONNECTIONS; ++i )
    {
        CloseSocket( &m_EndpointSockets[i] );
        m_EndpointStates[i] = SSTATE_UNINITIALIZED;
    }

    CloseSocket( &m_ListeningSocket );
    m_ListeningSocketState = SSTATE_UNINITIALIZED;

    m_ConnectionType = CT_INDETERMINATE;
    m_SocketProtocol = SP_INDETERMINATE;
    
    m_LastError = SocketErrorCode_t( SOCKET_SUCCESS );
    m_LastSystemError = 0;
}


SocketErrorCode_t CSocketConnection::Listen( uint16 localPort, int numAllowedConnections )
{
    AssertMsg( m_ListeningSocketState == SSTATE_UNINITIALIZED && m_ConnectionType == CT_SERVER, "Can only listen for connections on server in blank state." );
    AssertMsg( numAllowedConnections > 0 && numAllowedConnections < MAX_SERVER_CONNECTIONS, "Invalid number of allowed connections." );

    m_LastError = CreateNonBlockingSocket( m_SocketProtocol, &m_ListeningSocket );
    if ( m_LastError  != SOCKET_SUCCESS )
    {
        m_LastSystemError = WSAGetLastError();
        return m_LastError;
    }

    SOCKADDR_IN sa;

    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = INADDR_ANY;
    sa.sin_port = htons( localPort );

    // Bind socket to a local port.
    int bind_error = bind( GetPlatformSocket( m_ListeningSocket ), (const sockaddr*) &sa, sizeof(sa) );
    if ( bind_error != 0 )
    {
        CloseSocket( &m_ListeningSocket );
        m_LastError = SocketErrorCode_t( SOCKET_ERR_BIND_OPERATION_FAILED );
        m_LastSystemError = WSAGetLastError();
        return m_LastError;
    }

    // Listen for connections on newly created socket.
    if ( listen( GetPlatformSocket( m_ListeningSocket ), MAX_SERVER_CONNECTION_BACKLOG ) == SOCKET_ERROR )
    {
        CloseSocket( &m_ListeningSocket );
        m_LastError = SocketErrorCode_t( SOCKET_ERR_LISTEN_FAILED );
        m_LastSystemError = WSAGetLastError();
        return m_LastError;
    }

    m_ListeningSocketState = SSTATE_LISTENING;

    // Set only the requested number of sockets to the listening state.
    for ( int i = 0; i < numAllowedConnections; ++i )
    {
        m_EndpointStates[i] = SSTATE_LISTENING;
    }

    m_LastError = SocketErrorCode_t( SOCKET_SUCCESS );
    m_LastSystemError = 0;
    return m_LastError;
}



SocketErrorCode_t CSocketConnection::TryAcceptIncomingConnection( int *newEndpointIndex )
{
    AssertMsg( m_ListeningSocketState == SSTATE_LISTENING && m_ConnectionType == CT_SERVER, "Can only accept connections on server if socket is in listening state." );

    *newEndpointIndex = INVALID_ENDPOINT_INDEX;

    // Check to see if there are any endpoints that are in a listening state
    // on which we might accept incoming connections.
    int endpointIndex = GetFirstAvailableListeningEndpoint();

    if ( endpointIndex == INVALID_ENDPOINT_INDEX )
    {
        m_LastSystemError = 0;
        m_LastError = SocketErrorCode_t( SOCKET_ERR_NO_AVAILABLE_ENDPOINTS );
        return m_LastError;
    }

    SOCKET new_endpoint_socket;
    SOCKADDR_IN client_info;
    int client_info_size = sizeof(client_info);

    new_endpoint_socket = accept( GetPlatformSocket( m_ListeningSocket ), (sockaddr*) &client_info, &client_info_size );
    if ( new_endpoint_socket == INVALID_SOCKET )
    {
        m_LastSystemError = WSAGetLastError();

        switch ( m_LastSystemError )
        {
        case WSAEWOULDBLOCK:
            m_LastError = SocketErrorCode_t( SOCKET_ERR_NO_INCOMING_CONNECTIONS );
            break;

        default:
            m_LastError = SocketErrorCode_t( SOCKET_ERR_ACCEPT_FAILED );
            break;
        }

        return m_LastError;
    }

    // The documentation implies that the newly created endpoint socket has the same
    // properties (i.e. non-blocking) as the original listening socket.

    *newEndpointIndex = endpointIndex;
    m_EndpointSockets[endpointIndex] = new_endpoint_socket;
    m_EndpointStates[endpointIndex] = SSTATE_CONNECTED;

    m_LastError = SocketErrorCode_t( SOCKET_SUCCESS );
    m_LastSystemError = 0;
    return m_LastError;
}



int CSocketConnection::GetFirstAvailableListeningEndpoint()
{
    AssertMsg( m_ConnectionType == CT_SERVER, "Can only be called on server." );

    for ( int i = 0; i < MAX_SERVER_CONNECTIONS; ++i )
    {
        if ( m_EndpointStates[i] == SSTATE_LISTENING )
        {
            return i;
        }
    }
    return INVALID_ENDPOINT_INDEX;
}


SocketState_t CSocketConnection::GetListeningSocketState()
{
    AssertMsg( m_ConnectionType == CT_SERVER, "GetListeningSocketState() may only be called on server connection." );

    return m_ListeningSocketState;
}

SocketErrorCode_t CSocketConnection::ConnectToServer( const char *hostName, uint16 hostPort )
{
#if defined( PLATFORM_XBOX360 )
    Error( "Xbox360 only supports server mode." );
    return SocketErrorCode_t( SOCKET_ERR_OPERATION_NOT_SUPPORTED );
#else
    AssertMsg( m_EndpointStates[0] == SSTATE_UNINITIALIZED && m_ConnectionType == CT_CLIENT, "Can only connect to host on client while in disconnected state." );

    // Create a new client socket which will be used to connect to a remote host.
    m_LastError = CreateNonBlockingSocket( m_SocketProtocol, &m_EndpointSockets[0] );
    if ( m_LastError != SOCKET_SUCCESS )
    {
        m_LastSystemError = WSAGetLastError();
        return m_LastError;
    }

    // $BUG 78: gethostbyname() blocks and is only defined on PC.
    hostent* server_info = gethostbyname( hostName );
    if ( server_info == NULL )
    {
        m_LastError = SocketErrorCode_t( SOCKET_ERR_HOST_NOT_FOUND );
        m_LastSystemError = WSAGetLastError();
        return m_LastError;
    }

    SOCKADDR_IN sa;

    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = ( (in_addr*) server_info->h_addr )->s_addr;
    sa.sin_port = htons( hostPort );

    m_EndpointStates[0] = SSTATE_CONNECTION_IN_PROGRESS;

    // In virtually all cases, connect (asynchronous) will return WSAEWOULDBLOCK.
    // User must call PollClientConnectionState() until the connection is complete.
    if ( connect( GetPlatformSocket( m_EndpointSockets[0] ), (const sockaddr*) &sa, sizeof(sa)) == SOCKET_ERROR )
    {
        m_LastSystemError = WSAGetLastError();
        switch (m_LastSystemError)
        {
        case WSAEWOULDBLOCK:
            m_LastError = SocketErrorCode_t( SOCKET_SUCCESS );
            break;

        default:
            m_LastError = SocketErrorCode_t( SOCKET_ERR_CONNECT_FAILED );
            ResetEndpoint(0);
            break;
        }
        return m_LastError;
    }
    

    // This is not likely to occur; usually connect takes place asynchronously.
    m_EndpointStates[0] = SSTATE_CONNECTED;

    m_LastError = SocketErrorCode_t( SOCKET_SUCCESS );
    m_LastSystemError = 0;
    return m_LastError;
#endif
}


SocketErrorCode_t CSocketConnection::PollClientConnectionState( bool *isConnected )
{
    AssertMsg( m_EndpointStates[0] == SSTATE_CONNECTION_IN_PROGRESS && m_ConnectionType == CT_CLIENT, "Can only call this function on clients which are in the process of connecting to a host." );

    SocketErrorCode_t errorCode = SocketErrorCode_t( SOCKET_ERR_GENERAL_SOCKET_ERROR );

    errorCode = CanWriteToEndpoint( 0, isConnected );

    // A fatal error may occur while querying if we are connected; if so, 
    // reset and start over.
    if ( errorCode == SOCKET_ERR_GENERAL_SOCKET_ERROR )
    {
        ResetEndpoint(0);
        m_LastError = SocketErrorCode_t( SOCKET_ERR_CONNECT_FAILED );
        m_LastSystemError = WSAGetLastError();
        return m_LastError;
    }
    
    if ( *isConnected )
    {
        AssertMsg( errorCode == SOCKET_SUCCESS, "Shouldn't have gotten here if previous operations were unsuccessful." );
        m_EndpointStates[0] = SSTATE_CONNECTED;
    }        

    return errorCode;
}


SocketState_t CSocketConnection::GetEndpointSocketState( int endpointIndex )
{
    AssertMsg( endpointIndex >= 0 && endpointIndex < MAX_SERVER_CONNECTIONS, "Endpoint index out of range" );

    return m_EndpointStates[ endpointIndex ];
}



SocketErrorCode_t CSocketConnection::CanReadFromEndpoint( int endpointIndex, bool *canRead )
{
    AssertMsg( endpointIndex >= 0 && endpointIndex < MAX_SERVER_CONNECTIONS && 
               ( m_EndpointStates[endpointIndex] == SSTATE_LISTENING || m_EndpointStates[endpointIndex] == SSTATE_CONNECTED ), 
               "Can only poll write status while listening for connections (server-only) or connected." );

    m_LastError = CanReadFromSocket( GetPlatformSocket( m_EndpointSockets[endpointIndex] ), canRead );

    // A fatal error may occur while querying if we can read; if so, 
    // reset and start over.
    if (m_LastError != SOCKET_SUCCESS )
    {
        ResetEndpoint( endpointIndex );
        m_LastSystemError = WSAGetLastError();            
    }
    else
    {
        m_LastSystemError = 0;
    }
    
    return m_LastError;
}



SocketErrorCode_t CSocketConnection::CanWriteToEndpoint( int endpointIndex, bool *canWrite )
{
    AssertMsg( endpointIndex >= 0 && endpointIndex < MAX_SERVER_CONNECTIONS && 
               ( m_EndpointStates[endpointIndex] == SSTATE_CONNECTION_IN_PROGRESS || m_EndpointStates[endpointIndex] == SSTATE_CONNECTED),
			   "Can only poll write status while connecting (client-only) or connected." );
    
    m_LastError = CanWriteToSocket( GetPlatformSocket( m_EndpointSockets[endpointIndex] ), canWrite );

    // A fatal error may occur while querying if we can write; if so, 
    // reset and start over.
    if (m_LastError != SOCKET_SUCCESS )
    {
        ResetEndpoint( endpointIndex );
        m_LastSystemError = WSAGetLastError();
    }
    else
    {
        m_LastSystemError = 0;
    }

    return m_LastError;
}



SocketErrorCode_t CSocketConnection::ReadFromEndpoint( int endpointIndex, byte *destinationBuffer, int bufferSize, int *bytesRead )
{
    AssertMsg( endpointIndex >= 0 && endpointIndex < MAX_SERVER_CONNECTIONS && m_EndpointStates[endpointIndex] == SSTATE_CONNECTED, "Can only read from connected socket." );

    *bytesRead = 0;

    int recv_return_value = recv( GetPlatformSocket( m_EndpointSockets[endpointIndex] ), (char*) destinationBuffer, bufferSize, 0 );
    if ( recv_return_value == SOCKET_ERROR )
    {
        m_LastSystemError = WSAGetLastError();
        switch ( m_LastSystemError )
        {
        case WSAEWOULDBLOCK:
            m_LastError = SocketErrorCode_t( SOCKET_ERR_READ_OPERATION_WOULD_BLOCK );
            break;

        case WSAECONNRESET:
            // CSocketConnection not-so-gracefully closed
            m_LastError = SocketErrorCode_t( SOCKET_ERR_CONNECTION_RESET );
            ResetEndpoint( endpointIndex );
            break;

        default:
            m_LastError = SocketErrorCode_t( SOCKET_ERR_READ_OPERATION_FAILED );
            ResetEndpoint( endpointIndex );
            break;
        }

        return m_LastError;
    }
    else if ( recv_return_value == 0 )
    {
        // A return value of 0 bytes implies that the
        // CSocketConnection was gracefully closed.
        ResetEndpoint( endpointIndex );

        m_LastError = SocketErrorCode_t( SOCKET_ERR_CONNECTION_CLOSED );
        m_LastSystemError = 0;
        return m_LastError;
    }
    else
    {
        AssertMsg( recv_return_value > 0, "Unrecognized return value from Winsock recv." );
        *bytesRead = recv_return_value;
    }

    m_LastError = SocketErrorCode_t( SOCKET_SUCCESS );
    m_LastSystemError = 0;
    return m_LastError;
}



SocketErrorCode_t CSocketConnection::WriteToEndpoint( int endpointIndex, byte *sourceBuffer, int bufferSize, int *bytesWritten )
{
    AssertMsg( endpointIndex >= 0 && endpointIndex < MAX_SERVER_CONNECTIONS && m_EndpointStates[endpointIndex] == SSTATE_CONNECTED, "Can only read from connected socket." );

    *bytesWritten = 0;

    int send_return_value = send( GetPlatformSocket( m_EndpointSockets[endpointIndex] ), (char*) sourceBuffer, bufferSize, 0 );
    if ( send_return_value == SOCKET_ERROR )
    {
        m_LastSystemError = WSAGetLastError();
        switch (m_LastSystemError)
        {
        case WSAEWOULDBLOCK:
            m_LastError = SocketErrorCode_t( SOCKET_ERR_WRITE_OPERATION_WOULD_BLOCK );
            break;

        case WSAECONNRESET:
            // CSocketConnection not-so-gracefully closed
            m_LastError = SocketErrorCode_t( SOCKET_ERR_CONNECTION_RESET );
            ResetEndpoint( endpointIndex );
            break;

        default:
            m_LastError = SocketErrorCode_t( SOCKET_ERR_WRITE_OPERATION_FAILED );
            break;
        }

        return m_LastError;
    }
    else if ( send_return_value == 0 )
    {
        AssertMsg( bufferSize == 0, "Send can only return zero if zero bytes were given." );
    }
    else
    {
        AssertMsg( send_return_value > 0, "Unrecognized return value from Winsock send." );
        *bytesWritten = send_return_value;
    }

    m_LastError = SocketErrorCode_t( SOCKET_SUCCESS );
    m_LastSystemError = 0;
    return m_LastError;
}


const char* CSocketConnection::GetLastSystemErrorString() const
{
    return ConvertWinsockErrorToString( m_LastSystemError );
}

const char*	CSocketConnection::GetLastErrorString() const
{
    return ConvertSocketLibErrorToString( m_LastError );
}


//===========================================================================
// Class implementation of Private Methods.
//===========================================================================

//===========================================================================
// Restores the specified endpoint to an appropriate state by closing
// the underlying socket.
// 
// endpointIndex = Index to reset
//===========================================================================
void CSocketConnection::ResetEndpoint( int endpointIndex )
{
    AssertMsg( endpointIndex >= 0 && endpointIndex < MAX_SERVER_CONNECTIONS, "Endpoint index out of range." );
    AssertMsg( m_EndpointStates[endpointIndex] == SSTATE_CONNECTED || m_EndpointStates[endpointIndex] == SSTATE_CONNECTION_IN_PROGRESS, "Can only reset an endpoint that is connected or connecting." );

    switch ( m_ConnectionType )
    {
    case CT_CLIENT:
        m_EndpointStates[endpointIndex] = SSTATE_UNINITIALIZED;
        CloseSocket( &m_EndpointSockets[endpointIndex] );
        break;

    case CT_SERVER:
        m_EndpointStates[endpointIndex] = SSTATE_LISTENING;
        CloseSocket( &m_EndpointSockets[endpointIndex] );
        break;

    default:
        Error( "Invalid connection type." );
    }
}


static SocketErrorCode_t CreateNonBlockingSocket( SocketProtocol_t socketProtocol, SocketHandle_t *new_socket_handle )
{
    SOCKET new_socket = INVALID_SOCKET;

    switch ( socketProtocol )
    {
    case SP_TCP:
        new_socket = socket( AF_INET, SOCK_STREAM, IPPROTO_TCP );
        break;

    case SP_UDP:
        new_socket = socket( AF_INET, SOCK_DGRAM, IPPROTO_UDP );
        break;

    case SP_VDP:
#if VDP_SUPPORT_ENABLED
        new_socket = socket( AF_INET, SOCK_DGRAM, IPPROTO_VDP );
#else
        Error( "VDP is not supported on this platform." );
#endif
        break;
    default:
        Error( "Unknown protocol." );
    }

    if ( new_socket == INVALID_SOCKET )
    {
        *new_socket_handle = InvalidSocketHandle;
        return SocketErrorCode_t( SOCKET_ERR_CREATE_FAILED );
    }

    *new_socket_handle = GetSocketHandle( new_socket );

    u_long non_blocking_value = 1;
    if ( ioctlsocket( new_socket, FIONBIO, &non_blocking_value ) == INVALID_SOCKET )
    {
        CloseSocket( new_socket_handle );
        return SocketErrorCode_t( SOCKET_ERR_ENABLE_NON_BLOCKING_MODE_FAILED );
    }

    return SocketErrorCode_t( SOCKET_SUCCESS );
}



static void CloseSocket( SocketHandle_t* socket_handle )
{
    if ( *socket_handle != InvalidSocketHandle )
    {
        SOCKET platform_socket = GetPlatformSocket( *socket_handle );
        int error_value;

        error_value = shutdown( platform_socket, SD_BOTH );
        if ( error_value == SOCKET_ERROR )
        {
            int last_error = WSAGetLastError();
            switch ( last_error )
            {
            case WSAENOTCONN:
                // Silently ignore.
                break;
            default:
                Error( "Cannot recover from failed socket shutdown." );
                break;
            }
        }

        error_value = closesocket( GetPlatformSocket( *socket_handle ) );
        AssertMsg( error_value != SOCKET_ERROR, "Cannot recover from failure in closesocket()" );

        *socket_handle = InvalidSocketHandle;
    }
}



static SocketErrorCode_t CanReadFromSocket( SOCKET socket, bool *canRead )
{
    *canRead = false;

    timeval timeout = { 0 };
    fd_set readable_set = { 0 };
    fd_set error_set = { 0 };

    FD_SET( socket, &readable_set );
    FD_SET( socket, &error_set );

    if ( select( 0, &readable_set, NULL, &error_set, &timeout ) == SOCKET_ERROR )
    {
        return SocketErrorCode_t( SOCKET_ERR_POLLING_OPERATION_FAILED );
    }

    if ( FD_ISSET( socket, &error_set ) )
    {
        return SocketErrorCode_t( SOCKET_ERR_GENERAL_SOCKET_ERROR );
    }

    if ( FD_ISSET( socket, &readable_set ) )
    {
        *canRead = true;
    }

    return SocketErrorCode_t( SOCKET_SUCCESS );
}



static SocketErrorCode_t CanWriteToSocket( SOCKET socket, bool* canWrite )
{
    *canWrite = false;

    timeval timeout = { 0 };
    fd_set writeable_set = { 0 };
    fd_set error_set = { 0 };

    FD_SET( socket, &writeable_set );
    FD_SET( socket, &error_set );

    if ( select( 0, NULL, &writeable_set, &error_set, &timeout ) == SOCKET_ERROR )
    {
        return SocketErrorCode_t( SOCKET_ERR_POLLING_OPERATION_FAILED );
    }

    if ( FD_ISSET( socket, &error_set ) )
    {
        return SocketErrorCode_t( SOCKET_ERR_GENERAL_SOCKET_ERROR );
    }

    if ( FD_ISSET( socket, &writeable_set ) )
    {
        *canWrite = true;
    }

    return SocketErrorCode_t( SOCKET_SUCCESS );
}
