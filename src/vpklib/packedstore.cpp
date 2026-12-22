//===== Copyright © 1996-2008, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
//===========================================================================//

#include "vpklib/packedstore.h"
#include "packedstore_internal.h"
#include "tier1/utlintrusivelist.h"
#include "tier1/generichash.h"
#include "tier1/checksum_crc.h"
#include "tier1/utldict.h"
#include "tier2/fileutils.h"
#ifdef IS_WINDOWS_PC
#include <windows.h>
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


typedef uint16 PackFileIndex_t;
#define PACKFILEINDEX_END 0xffff


#pragma pack(1)
struct CFilePartDescr
{
	PackFileIndex_t m_nFileNumber;
	uint32 m_nFileDataOffset;
	uint32 m_nFileDataSize;
};


struct CFileHeaderFixedData
{
	uint32 m_nFileCRC;
	uint16 m_nMetaDataSize;
	CFilePartDescr m_PartDescriptors[1];					// variable length

	FORCEINLINE const void *MetaData( void ) const;
	
	FORCEINLINE const CFilePartDescr *FileData( int nPart = 0 ) const;

	uint32 TotalDataSize( void ) const
	{
		return m_nMetaDataSize + m_PartDescriptors[0].m_nFileDataSize;
	}

	size_t HeaderSizeIncludingMetaData( void ) const
	{
		size_t nRet = sizeof( *this ) - sizeof( m_PartDescriptors ) + m_nMetaDataSize;
		// see how many parts we have and count the size of their descriptors
		CFilePartDescr const *pPart = m_PartDescriptors;
		while( pPart->m_nFileNumber != PACKFILEINDEX_END )
		{
			nRet += sizeof( CFilePartDescr );
			pPart++;
		}
		nRet += sizeof( PackFileIndex_t );					// count terminator
		return nRet;
	}

};
#pragma pack()

#define PACKEDFILE_DIR_HASH_SIZE 43

static int s_FileHeaderSize( char const *pName, int nNumDataParts, int nNumMetaDataBytes )
{
	return 1 + strlen( pName ) + 							// name plus nul
		sizeof( uint32 ) +									// file crc
		sizeof( uint16 ) + 									// meta data size
		nNumMetaDataBytes +									// metadata
		nNumDataParts * sizeof( CFilePartDescr ) +			// part data
		sizeof( PackFileIndex_t );							// part data 0xff end marker
}

class CFileDirectoryData
{
public:
	CFileDirectoryData *m_pNext;
	char const *m_Name;

};



// hash chain for accelerating file lookups. We can find an extension by hash, and find the
// directories containing files with this extension by another hash
class CFileExtensionData
{
public:
	CFileExtensionData *m_pNext;							// next one that has the same hash
	char const *m_Name;						// points at extension string within the directory data
	// nodes for each directory containing a file of this type
	CUtlIntrusiveList<CFileDirectoryData> m_pDirectoryHashTable[PACKEDFILE_DIR_HASH_SIZE];

	~CFileExtensionData( void )
	{
		for( int i = 0; i < ARRAYSIZE( m_pDirectoryHashTable ); i++ )
		{
			m_pDirectoryHashTable[i].Purge();
		}
	}

};


static bool SafeSkipCString( char const * &pData, char const *pEnd )
{
	if ( !pData || pData >= pEnd )
		return false;
	char const *pNull = reinterpret_cast<char const *>( memchr( pData, '\0', static_cast<size_t>( pEnd - pData ) ) );
	if ( !pNull )
		return false;
	pData = pNull + 1;
	return true;
}

static bool SkipFile( char const * &pData, char const *pEnd, int &nHighestChunkIndex )	// returns highest file index
{
	nHighestChunkIndex = -1;
	if ( !SafeSkipCString( pData, pEnd ) )
		return false;
	if ( static_cast<size_t>( pEnd - pData ) < sizeof( uint32 ) + sizeof( uint16 ) )
		return false;
	pData += sizeof( uint32 );
	uint16 nMetaDataSize = *(reinterpret_cast<uint16 const *>( pData ) );
	pData += sizeof( uint16 );
	for ( ;; )
	{
		if ( static_cast<size_t>( pEnd - pData ) < sizeof( PackFileIndex_t ) )
			return false;
		if ( *( ( PackFileIndex_t const *) pData ) == PACKFILEINDEX_END )
			break;
		if ( static_cast<size_t>( pEnd - pData ) < sizeof( CFilePartDescr ) )
			return false;
		int nIdx = reinterpret_cast<CFilePartDescr const *>(pData)->m_nFileNumber;

		if ( nIdx != VPKFILENUMBER_EMBEDDED_IN_DIR_FILE )
			nHighestChunkIndex = MAX( nHighestChunkIndex, nIdx  );
		pData += sizeof( CFilePartDescr );
	}
	pData += sizeof( PackFileIndex_t );
	if ( static_cast<size_t>( pEnd - pData ) < nMetaDataSize )
		return false;
	pData += nMetaDataSize;
	return true;
}

static inline bool SkipAllFilesInDir( char const * & pData, char const *pEnd, int &nHighestChunkIndex )
{
	nHighestChunkIndex = -1;
	if ( !SafeSkipCString( pData, pEnd ) )			// skip dir name
		return false;
	// now, march through all the files
	while( pData < pEnd && *pData )					// until we're out of files to look at
	{
		int nSkipIndex = -1;
		if ( !SkipFile( pData, pEnd, nSkipIndex ) )
			return false;
		nHighestChunkIndex = MAX( nHighestChunkIndex, nSkipIndex );
	}
	if ( pData >= pEnd )
		return false;
	pData++;												// skip end marker
	return true;
}


CFileHeaderFixedData *CPackedStore::FindFileEntry( char const *pDirname, char const *pBaseName, char const *pExtension, uint8 **pExtBaseOut , uint8 **pNameBaseOut )
{
	if ( pExtBaseOut )
		*pExtBaseOut = NULL;
	if ( pNameBaseOut )
		*pNameBaseOut = NULL;

	int nExtensionHash = HashString( pExtension ) % PACKEDFILE_EXT_HASH_SIZE;
	CFileExtensionData const *pExt = m_pExtensionData[nExtensionHash].FindNamedNodeCaseSensitive( pExtension );
	if ( pExt )
	{
		int nDirHash = HashString( pDirname ) % PACKEDFILE_DIR_HASH_SIZE;
		CFileDirectoryData const *pDir = pExt->m_pDirectoryHashTable[nDirHash].FindNamedNodeCaseSensitive( pDirname );
		if ( pDir )
		{
			if ( pExtBaseOut )
				*pExtBaseOut = (uint8 *) pDir;
			// we found the right directory. now, sequential search. data is heavily packed, so
			// this is a little awkward. See fileformat.txt
			char const *pData = pDir->m_Name;
			char const *pEnd = reinterpret_cast<char const *>( DirectoryData() ) + m_DirectoryData.Count();
			if ( !SafeSkipCString( pData, pEnd ) )			// skip dir name
				return NULL;
			// now, march through all the files
			while( pData < pEnd && *pData )					// until we're out of files to look at
			{
				if ( !V_strcmp( pData, pBaseName ) )		// found it?
				{
					if ( pNameBaseOut )
						*pNameBaseOut = (uint8 *) pData;

					return ( CFileHeaderFixedData * )( pData + 1 + V_strlen( pData ) ); // return header
				}
				// this isn't it - skip over it
				int nIgnoredChunk = -1;
				if ( !SkipFile( pData, pEnd, nIgnoredChunk ) )
					break;
			}
		}
	}
	return NULL;
}


const void *CFileHeaderFixedData::MetaData( void ) const
{
	if ( ! m_nMetaDataSize )
		return NULL;
	const CFilePartDescr *ret = &( m_PartDescriptors[0] );
	while( ret->m_nFileNumber != PACKFILEINDEX_END )
		ret++;
	return reinterpret_cast<uint8 const *>( ret ) + sizeof( PackFileIndex_t );
}
	
CFilePartDescr const *CFileHeaderFixedData::FileData( int nPart ) const
{
	return m_PartDescriptors + nPart;
}

void CPackedStore::Init( void )
{
	m_nHighestChunkFileIndex = -1;
	m_ChunkWriteHandle = FILESYSTEM_INVALID_HANDLE;
	m_pszFileBaseName[0] = 0;
	m_pszFullPathName[0] = 0;
	memset( m_pExtensionData, 0, sizeof( m_pExtensionData ) );
	m_nDirectoryDataSize = 0;
	m_nWriteChunkSize = 200 * 1024 * 1024;
}
   
void CPackedStore::BuildHashTables( void )
{
	m_nHighestChunkFileIndex = -1;
	for( int i = 0; i < ARRAYSIZE( m_pExtensionData ) ; i++ )
	{
		m_pExtensionData[i].Purge();
	}
	if ( m_DirectoryData.Count() <= 0 )
	{
		m_DirectoryData.AddToTail( 0 );
		m_nDirectoryDataSize = 0;
		return;
	}
	char const *pData = reinterpret_cast< char const *>( DirectoryData() );
	char const *pEnd = pData + m_DirectoryData.Count();
	bool bValid = true;
	while( pData < pEnd && *pData )
	{
		// for each extension
		char const *pExtName = pData;
		if ( !SafeSkipCString( pData, pEnd ) )
		{
			bValid = false;
			break;
		}
		int nExtensionHash = HashString( pExtName ) % PACKEDFILE_EXT_HASH_SIZE;
		CFileExtensionData *pNewExt = new CFileExtensionData;
		pNewExt->m_Name = pExtName;
		m_pExtensionData[nExtensionHash].AddToHead( pNewExt );
		// now, iterate over all directories associated with this extension
		while( pData < pEnd && *pData )
		{
			char const *pDirName = pData;
			int nDirChunk = -1;
			if ( !SkipAllFilesInDir( pData, pEnd, nDirChunk ) )
			{
				bValid = false;
				break;
			}
			int nDirHash = HashString( pDirName ) % PACKEDFILE_DIR_HASH_SIZE;
			CFileDirectoryData *pNewDir = new CFileDirectoryData;
			pNewDir->m_Name = pDirName;
			pNewExt->m_pDirectoryHashTable[nDirHash].AddToHead( pNewDir );
			m_nHighestChunkFileIndex = MAX( m_nHighestChunkFileIndex, nDirChunk );
		}
		if ( !bValid || pData >= pEnd )
		{
			bValid = false;
			break;
		}
		// step past \0
		pData++;
	}
	if ( !bValid || pData >= pEnd )
	{
		Warning( "Corrupt or invalid VPK directory in '%s', ignoring archive.\n", m_pszFileBaseName );
		for( int i = 0; i < ARRAYSIZE( m_pExtensionData ); i++ )
		{
			m_pExtensionData[i].Purge();
		}
		m_DirectoryData.RemoveAll();
		m_DirectoryData.AddToTail( 0 );
		m_nDirectoryDataSize = 0;
		m_nHighestChunkFileIndex = -1;
	}
}


bool CPackedStore::IsEmpty( void ) const
{
	return ( m_DirectoryData.Count() <= 1 );
}

CPackedStore::CPackedStore( char const *pFileBasename, IBaseFileSystem *pFS, bool bOpenForWrite )
{
	Init();
	m_pFileSystem = pFS;
	m_DirectoryData.AddToTail( 0 );

	if ( pFileBasename )
	{
		char pszFName[MAX_PATH];
		V_strncpy( m_pszFileBaseName, pFileBasename, sizeof( m_pszFileBaseName ) );
		V_snprintf( pszFName, sizeof( pszFName ), "%s_dir.vpk", pFileBasename );
		CInputFile dirFile( pszFName );

		// Try to load the VPK as a standalone (probably an addon) even if the standard _dir name is not present
		if ( !dirFile.IsOk() )
		{
			dirFile.Open( pFileBasename );
		}

		bool bNewFileFormat = false;
		if ( dirFile.IsOk() )
		{
			int nFileSize = dirFile.Size();
			int nSize = 0;
			bool bValidHeader = true;
			// first, check if it is the new versioned variant
			VPKDirHeader_t dirHeader;
			if ( 
				( nFileSize >= static_cast<int>( sizeof( dirHeader ) ) ) &&
				( dirFile.Read( &dirHeader, sizeof( dirHeader ) ) == sizeof( dirHeader ) ) &&
				( dirHeader.m_nHeaderMarker == VPK_HEADER_MARKER ) )
			{
				if ( dirHeader.m_nVersion < 1 || dirHeader.m_nVersion > VPK_CURRENT_VERSION )
				{
					Warning( "Unsupported version %d for vpk %s, ignoring archive.\n", dirHeader.m_nVersion, pFileBasename );
					bValidHeader = false;
				}
				else if ( dirHeader.m_nDirectorySize <= 0 ||
						  dirHeader.m_nDirectorySize > nFileSize - static_cast<int>( sizeof( dirHeader ) ) )
				{
					Warning( "Invalid directory size %d (file size %d) for vpk %s, ignoring archive.\n", dirHeader.m_nDirectorySize, nFileSize, pFileBasename );
					bValidHeader = false;
				}
				else
				{
					nSize = dirHeader.m_nDirectorySize;
					m_nDirectoryDataSize = dirHeader.m_nDirectorySize;
					bNewFileFormat = true;
				}
			}
			else											// its an old file
			{
				if ( nFileSize <= 0 )
				{
					Warning( "Empty or invalid vpk %s, ignoring archive.\n", pFileBasename );
					bValidHeader = false;
				}
				else
				{
					nSize = nFileSize;
					dirFile.Seek( 0 );
					m_nDirectoryDataSize = nSize;
				}
			}

			if ( bValidHeader && nSize > 0 )
			{
				m_DirectoryData.SetCount( nSize );
				if ( dirFile.Read( DirectoryData(), nSize ) != nSize )
				{
					Warning( "Failed to read VPK directory for %s, ignoring archive.\n", pFileBasename );
					m_DirectoryData.RemoveAll();
					m_DirectoryData.AddToTail( 0 );
					m_nDirectoryDataSize = 0;
					bValidHeader = false;
				}
			}

			// now, if we are opening for write, read the entire contents of the embedded data chunk in the dir into ram
			if ( bValidHeader && bOpenForWrite && bNewFileFormat )
			{
				int nEmbeddedDataChunkSize = nFileSize - nSize - static_cast<int>( sizeof( VPKDirHeader_t ) );
				if ( nEmbeddedDataChunkSize > 0 )
				{
					CUtlVector<uint8> readBuffer;
					int nRemainingSize = nEmbeddedDataChunkSize;

					m_EmbeddedChunkData.EnsureCapacity( nEmbeddedDataChunkSize );

					// We'll allocate around half a meg of contiguous memory for the read. Any more and the SDK's VPK 
					// utility has a higher chance of choking on low-end machines.
					readBuffer.EnsureCapacity( 524288 );

					while ( nRemainingSize > 0 ) 
					{
						int nReadSize = MIN( nRemainingSize , 524288 );

						if ( dirFile.Read( readBuffer.Base(), nReadSize ) != nReadSize )
						{
							Warning( "Failed to read embedded VPK data for %s.\n", pFileBasename );
							break;
						}

						for ( int i = 0; i < nReadSize; i++ )
						{
							m_EmbeddedChunkData.AddToTail( readBuffer[i] );
						}
						nRemainingSize -= nReadSize;
					}
				}
			}
		}
		Q_MakeAbsolutePath( m_pszFullPathName, sizeof( m_pszFullPathName ), pFileBasename );
		Q_strlower( m_pszFullPathName );
		Q_FixSlashes( m_pszFullPathName );
	}
	BuildHashTables();
	m_nChunkWriteIndex = m_nHighestChunkFileIndex + 1;
	m_nWriteOffset = 0;
}


void CPackedStore::GetDataFileName( char *pszOutName, int nFileNumber )
{
	if ( nFileNumber == VPKFILENUMBER_EMBEDDED_IN_DIR_FILE )
	{
		if ( V_stristr( m_pszFileBaseName, ".vpk" ) )
		{
			sprintf( pszOutName, "%s", m_pszFileBaseName );
		}
		else
		{
			sprintf( pszOutName, "%s_dir.vpk", m_pszFileBaseName );
		}
	}
	else
	{
		sprintf( pszOutName, "%s_%03d.vpk", m_pszFileBaseName, nFileNumber );
	}

}

CPackedStore::~CPackedStore( void )
{
	CloseWriteHandle();
	for( int i = 0; i < ARRAYSIZE( m_pExtensionData ) ; i++ )
	{
		m_pExtensionData[i].Purge();
	}

	for (int i = 0; i < ARRAYSIZE( m_FileHandles ); i++ )
	{
		if ( m_FileHandles[i].m_nFileNumber != -1 )
		{
#ifdef IS_WINDOWS_PC
			CloseHandle( m_FileHandles[i].m_hFileHandle );
#else
			m_pFileSystem->Close( m_FileHandles[i].m_hFileHandle );
#endif

		}
	}

	// Free the FindFirst cache data
	m_directoryList.PurgeAndDeleteElements();

	FOR_EACH_MAP( m_dirContents, i )
	{
		m_dirContents[i]->PurgeAndDeleteElements();
		delete m_dirContents[i];
	}
}

void SplitFileComponents( char const *pFileName, char *pDirOut, char *pBaseOut, char *pExtOut )
{
	char pTmpDirOut[MAX_PATH];
	V_ExtractFilePath( pFileName, pTmpDirOut, MAX_PATH );
	// now, pTmpDirOut to pDirOut, except when we find more then one '\' in a row, only output one
	char *pOutDirPtr = pDirOut;
	for( char *pDirInPtr = pTmpDirOut; *pDirInPtr; pDirInPtr++ )
	{
		char c = *( pDirInPtr );
		*( pOutDirPtr++ ) = c;
		// if we copied a \, skip all subsequent slashes
		while( ( c == '\\'  ) && ( pDirInPtr[1] == c ) )
		{
			pDirInPtr++;
		}
	}
	*( pOutDirPtr ) = 0;									// null terminate

	if ( !pDirOut[0] )
		strcpy( pDirOut, " " );								// blank dir name
	V_strcpy( pBaseOut, V_UnqualifiedFileName( pFileName ) );
	char *pDot = strchr( pBaseOut, '.' );
	if ( pDot )
	{
		*pDot = 0;
		V_ExtractFileExtension( pFileName, pExtOut, MAX_PATH );
	}
	else
	{
		pExtOut[0]=' ';
		pExtOut[1]=0;
	}

	V_FixSlashes( pDirOut, '/' );
	V_strlower( pDirOut );

	// the game sometimes asks for paths like dir1/../dir2/ we will replace this with dir2/. This
	// one line of perl code sucks in c++.
	for(;;)
	{
		char *pDotDot = V_strstr( pDirOut + 1, "/../" );		// start at second char. we don't want a beginning /
		if (! pDotDot )
		{
			break;
		}
		// search backwards from the /.. for the previous directory part
		char *pPrevSlash = pDotDot - 1;
		while( ( pPrevSlash > pDirOut ) && ( pPrevSlash[0] != '/' ) )
		{
			pPrevSlash--;
		}
		// if our path was dir0/dir1/../dir2, we are now pointing at "/dir1".
		// is strmove in all compilers? that would be better than this loop
		char *pStrIn = pDotDot + 3;
		for(;;)
		{
			*pPrevSlash = *pStrIn;
			if ( pStrIn[0] )
			{
				++pPrevSlash;
				++pStrIn;
			}
			else
			{
				break;
			}
		}
	}

	
	char *pLastDirChar = pDirOut + strlen( pDirOut ) - 1;
	if ( ( pLastDirChar[0] == '/' ) || ( pLastDirChar[0] == '\\' ) )
		*pLastDirChar = 0;									// kill trailing slash
	V_strlower( pBaseOut );
	V_strlower( pExtOut );
}

CPackedStoreFileHandle CPackedStore::OpenFile( char const *pFileName )
{
	char dirName[MAX_PATH];
	char baseName[MAX_PATH];
	char extName[MAX_PATH];
	SplitFileComponents( pFileName, dirName, baseName, extName );

	CPackedStoreFileHandle ret;

	CFileHeaderFixedData *pHeader = FindFileEntry( dirName, baseName, extName, NULL, &( ret.m_pDirFileNamePtr ) );
	
	if ( pHeader )
	{
		if ( pHeader->m_PartDescriptors[0].m_nFileNumber == PACKFILEINDEX_END )
		{
			ret.m_nFileNumber = VPKFILENUMBER_EMBEDDED_IN_DIR_FILE;
			ret.m_nFileOffset = 0;
			ret.m_nFileSize = pHeader->m_nMetaDataSize;
		}
		else
		{
			ret.m_nFileNumber = pHeader->m_PartDescriptors[0].m_nFileNumber;
			ret.m_nFileOffset = pHeader->m_PartDescriptors[0].m_nFileDataOffset;
			ret.m_nFileSize = pHeader->m_PartDescriptors[0].m_nFileDataSize + pHeader->m_nMetaDataSize;
		}
		ret.m_nCurrentFileOffset = 0;
		ret.m_pMetaData = pHeader->MetaData();
		ret.m_nMetaDataSize = pHeader->m_nMetaDataSize;
  		ret.m_pHeaderData = pHeader;
		ret.m_pOwner = this;
	}
	else
	{
		ret.m_nFileNumber = -1;
		ret.m_pOwner = NULL;
	}
	return ret;

}

FileHandle_t CPackedStore::GetWriteHandle( int nChunkIdx )
{
	if ( ( m_ChunkWriteHandle != FILESYSTEM_INVALID_HANDLE ) && ( m_nWriteChunkFileIndex == nChunkIdx ) )
	{
		return m_ChunkWriteHandle;
	}
	else
	{
		if ( m_ChunkWriteHandle != FILESYSTEM_INVALID_HANDLE )
		{
			m_pFileSystem->Close( m_ChunkWriteHandle );
			m_ChunkWriteHandle = FILESYSTEM_INVALID_HANDLE;
		}
		char pszDataFileName[MAX_PATH];
		GetDataFileName( pszDataFileName, nChunkIdx );
		m_ChunkWriteHandle = m_pFileSystem->Open( pszDataFileName, "rb+" );
		if (! m_ChunkWriteHandle )
		{
			m_ChunkWriteHandle = m_pFileSystem->Open( pszDataFileName, "wb" );
		}
		m_nWriteChunkFileIndex = nChunkIdx;
	}
	return m_ChunkWriteHandle;

}

void CPackedStore::CloseWriteHandle( void )
{
	if ( m_ChunkWriteHandle != FILESYSTEM_INVALID_HANDLE )
	{
		m_pFileSystem->Close( m_ChunkWriteHandle );
		m_ChunkWriteHandle = FILESYSTEM_INVALID_HANDLE;
	}
}
void CPackedStore::Write( void )
{
	char pszOutFileName[MAX_PATH];

	// If the name already has ".vpk" in it then don't append the "_dir.vpk"
	if ( V_stristr( m_pszFileBaseName, ".vpk" ) )
	{
		sprintf( pszOutFileName, "%s", m_pszFileBaseName );
	}
	else
	{
		sprintf( pszOutFileName, "%s_dir.vpk", m_pszFileBaseName );
	}

	VPKDirHeader_t headerOut;
	headerOut.m_nDirectorySize = m_DirectoryData.Count();
	COutputFile dirFile( pszOutFileName );
	dirFile.Write( &headerOut, sizeof( headerOut ) );
	dirFile.Write( DirectoryData(), m_DirectoryData.Count() );
	if ( m_EmbeddedChunkData.Count() )
	{
		int nRemainingSize = m_EmbeddedChunkData.Count();
		CUtlVector<uint8> writeBuffer;
		
		writeBuffer.EnsureCapacity( 524288 );
		int nChunkOffset = 0;

		while ( nRemainingSize > 0 )
		{
			// We'll write around half a meg of contiguous memory at once. Any more and the SDK's VPK 
			// utility has a higher chance of choking on low-end machines.
			int nWriteSize = MIN( nRemainingSize, 524288 );
			
			for ( int i = 0; i < nWriteSize; i++ )
			{
				writeBuffer[i] = m_EmbeddedChunkData[nChunkOffset++];
			}

			dirFile.Write( writeBuffer.Base(), nWriteSize );
			nRemainingSize -= nWriteSize;
		}

		dirFile.Close();
	}
	CloseWriteHandle();
}



int CPackedStore::ReadData( CPackedStoreFileHandle &handle, void *pOutData, int nNumBytes )
{
	int nRet = 0;

	// clamp read size to file size
	nNumBytes = MIN( nNumBytes, handle.m_nFileSize - handle.m_nCurrentFileOffset );
	if ( nNumBytes > 0 )
	{
		// first satisfy from the metadata, if we can
		int nNumMetaDataBytes = MIN( nNumBytes, handle.m_nMetaDataSize - handle.m_nCurrentFileOffset );
		if ( nNumMetaDataBytes > 0 )
		{
			memcpy( pOutData, reinterpret_cast<uint8 const *>( handle.m_pMetaData )
					+ handle.m_nCurrentFileOffset, nNumMetaDataBytes );
			nRet += nNumMetaDataBytes;
			pOutData = reinterpret_cast<uint8 *>( pOutData ) + nNumMetaDataBytes;
			handle.m_nCurrentFileOffset += nNumMetaDataBytes;
			nNumBytes -= nNumMetaDataBytes;
		}
		// satisfy remaining bytes from file
		if ( nNumBytes > 0 )
		{
			FileHandleTracker_t &fHandle = GetFileHandle( handle.m_nFileNumber );
			int nDesiredPos = handle.m_nFileOffset + handle.m_nCurrentFileOffset - handle.m_nMetaDataSize;
			int nRead = 0;
			fHandle.m_Mutex.Lock();
			if ( handle.m_nFileNumber == VPKFILENUMBER_EMBEDDED_IN_DIR_FILE )
			{
				// for file data in the directory header, all offsets are relative to the size of the dir header.
				nDesiredPos += m_nDirectoryDataSize + sizeof( VPKDirHeader_t );
			}

#ifdef IS_WINDOWS_PC
			if ( fHandle.m_hFileHandle != INVALID_HANDLE_VALUE && nDesiredPos >= 0 )
			{
				if ( nDesiredPos != fHandle.m_nCurOfs )
					SetFilePointer ( fHandle.m_hFileHandle, nDesiredPos, NULL,  FILE_BEGIN); 
				ReadFile( fHandle.m_hFileHandle, pOutData, nNumBytes, (LPDWORD) &nRead, NULL );
			}
#else
			if ( fHandle.m_hFileHandle != FILESYSTEM_INVALID_HANDLE && nDesiredPos >= 0 )
			{
				m_pFileSystem->Seek( fHandle.m_hFileHandle, nDesiredPos, FILESYSTEM_SEEK_HEAD );
				nRead = m_pFileSystem->Read( pOutData, nNumBytes, fHandle.m_hFileHandle );
			}
#endif
			if ( nRead > 0 )
			{
				nRet += nRead;
				handle.m_nCurrentFileOffset += nRead;
				fHandle.m_nCurOfs = nRead + nDesiredPos;
			}
			fHandle.m_Mutex.Unlock();
		}
	}
	return nRet;
}


FileHandleTracker_t & CPackedStore::GetFileHandle( int nFileNumber )
{
	AUTO_LOCK( m_Mutex );
	if ( nFileNumber < 0 )
	{
		static FileHandleTracker_t invalid;
#ifdef IS_WINDOWS_PC
		invalid.m_hFileHandle = INVALID_HANDLE_VALUE;
#else
		invalid.m_hFileHandle = FILESYSTEM_INVALID_HANDLE;
#endif
		return invalid;
	}
	int nFileHandleIdx = nFileNumber % ARRAYSIZE( m_FileHandles );

	if ( m_FileHandles[nFileHandleIdx].m_nFileNumber == nFileNumber )
	{
		return m_FileHandles[nFileHandleIdx];
	}
	else if ( m_FileHandles[nFileHandleIdx].m_nFileNumber == -1 )
	{
		// no luck finding the handle - need a new one
		char pszDataFileName[MAX_PATH];
		GetDataFileName( pszDataFileName, nFileNumber );
		m_FileHandles[nFileHandleIdx].m_nCurOfs = 0;
#ifdef IS_WINDOWS_PC
		m_FileHandles[nFileHandleIdx].m_hFileHandle = 
			CreateFile( pszDataFileName,               // file to open
						GENERIC_READ,          // open for reading
						FILE_SHARE_READ,       // share for reading
						NULL,                  // default security
						OPEN_EXISTING,         // existing file only
						FILE_ATTRIBUTE_NORMAL, // normal file
						NULL);                 // no attr. template
			
		if ( m_FileHandles[nFileHandleIdx].m_hFileHandle != INVALID_HANDLE_VALUE )
		{
			m_FileHandles[nFileHandleIdx].m_nFileNumber = nFileNumber;
		}
#else
		m_FileHandles[nFileHandleIdx].m_hFileHandle = m_pFileSystem->Open( pszDataFileName, "rb" );
		if ( m_FileHandles[nFileHandleIdx].m_hFileHandle != FILESYSTEM_INVALID_HANDLE )
		{
			m_FileHandles[nFileHandleIdx].m_nFileNumber = nFileNumber;
		}
#endif
		return m_FileHandles[nFileHandleIdx];
	}
	Error( "Exceeded limit of number of vpk files supported (%d)!\n", MAX_ARCHIVE_FILES_TO_KEEP_OPEN_AT_ONCE );
	static FileHandleTracker_t invalid;
#ifdef IS_WINDOWS_PC
	invalid.m_hFileHandle = INVALID_HANDLE_VALUE;
#else
	invalid.m_hFileHandle = FILESYSTEM_INVALID_HANDLE;
#endif
	return invalid;
}

ePackedStoreAddResultCode CPackedStore::AddFile( char const *pFile, int nNumDataParts, uint16 nMetaDataSize, void *pFileData, uint32 nFileTotalSize, bool bMultiChunk, uint32 const *pCrcValue )
{
	// this method is fairly complicated because it has to do inserts into the packed directory
	// data Our strategy is to build out the whole ext _ dir _ file record. if none of this is
	// already present, we will just insert it in the head of the file. If the extension is
	// present, we'll insert the dir+file part. If the extension + dir is present, we just insert
	// the file part at the right place. If everything is present, we just need to return the
	// current record

	// check if it is here
	CPackedStoreFileHandle pData = OpenFile( pFile );
	uint32 nCRC;
	if ( pCrcValue )
	{
		nCRC = *pCrcValue;
	}
	else
	{
		nCRC = CRC32_ProcessSingleBuffer( pFileData, nFileTotalSize );
	}
	ePackedStoreAddResultCode nRslt = EPADD_NEWFILE;
	CFileHeaderFixedData *pHeader = NULL;
	if ( pData )											// already in pack
	{
		pHeader = pData.m_pHeaderData;
		if ( ( nFileTotalSize == pHeader->TotalDataSize() ) && ( pHeader->m_nFileCRC == nCRC ) && ( nMetaDataSize == pHeader->m_nMetaDataSize  ) ) // file unchanged?
		{
			return EPADD_ADDSAMEFILE;
		}
		nRslt = EPADD_UPDATEFILE;
		// delete the old header so we can insert a new one with updated contents
		int nBytesToRemove = V_strlen( ( char * ) pData.m_pDirFileNamePtr ) + 1 + pHeader->HeaderSizeIncludingMetaData();
		m_DirectoryData.RemoveMultiple( pData.m_pDirFileNamePtr - m_DirectoryData.Base(), nBytesToRemove );
	}
	// let's build out a header
	char pszExt[MAX_PATH];
	char pszBase[MAX_PATH];
	char pszDir[MAX_PATH];
	SplitFileComponents( pFile, pszDir, pszBase, pszExt );
	int nFileDataSize = s_FileHeaderSize( pszBase, nNumDataParts, nMetaDataSize );
	int nTotalHeaderSize = nFileDataSize + ( 2 + strlen( pszExt ) ) + ( 2 + strlen( pszDir ) );
	char *pBuf = ( char * ) stackalloc( nTotalHeaderSize );
	char *pOut = pBuf;
	strcpy( pOut, pszExt );
	pOut += strlen( pszExt );
	*( pOut++ ) = 0;										// null on ext name
	strcpy( pOut, pszDir );
	pOut += strlen( pszDir );
	*( pOut++ ) = 0;									// null at end of dir name
	strcpy( pOut, pszBase );
	pOut += strlen( pszBase );
	*( pOut++ ) = 0;
	memcpy( pOut, &nCRC, sizeof( int ) );
	pOut += sizeof( int );
	memcpy( pOut, &nMetaDataSize, sizeof( uint16 ) );
	pOut += sizeof( uint16 );
	// now, build file parts.
	uint8 *pDataStart = ( uint8 * )pFileData;
	pDataStart += nMetaDataSize;
	for( int i = 0; i < nNumDataParts; i++ )
	{
		CFilePartDescr newPart;
		newPart.m_nFileDataSize = nFileTotalSize - nMetaDataSize;
		if ( bMultiChunk )
		{
			newPart.m_nFileNumber = m_nChunkWriteIndex;
			m_nHighestChunkFileIndex = MAX( m_nHighestChunkFileIndex, m_nChunkWriteIndex );
			newPart.m_nFileDataOffset = m_nWriteOffset;

			// write the actual data
			char pszDataFileName[MAX_PATH];
			GetDataFileName( pszDataFileName, m_nChunkWriteIndex );
			FileHandle_t fHandle = m_pFileSystem->Open( pszDataFileName, "rb+" );
			if (! fHandle )
				fHandle = m_pFileSystem->Open( pszDataFileName, "wb" );
			if ( fHandle )
			{
				m_pFileSystem->Seek( fHandle, m_nWriteOffset, FILESYSTEM_SEEK_HEAD );
				m_pFileSystem->Write( pDataStart, newPart.m_nFileDataSize, fHandle );
				m_nWriteOffset += newPart.m_nFileDataSize;
				if ( m_nWriteOffset > m_nWriteChunkSize )
				{
					m_nWriteOffset = 0;
					m_nChunkWriteIndex++;
				}
				m_pFileSystem->Close( fHandle );
			}
		}
		else
		{
			// append to the dir data.
			newPart.m_nFileNumber = VPKFILENUMBER_EMBEDDED_IN_DIR_FILE;
			newPart.m_nFileDataOffset = m_EmbeddedChunkData.Count();
			m_EmbeddedChunkData.AddMultipleToTail( newPart.m_nFileDataSize, pDataStart );
		}

		memcpy( pOut, &newPart, sizeof( newPart ) );
		pOut += sizeof( newPart );
	}
	PackFileIndex_t endOfPartMarker = PACKFILEINDEX_END;
	memcpy( pOut, &endOfPartMarker, sizeof( endOfPartMarker ) );
	pOut += sizeof( PackFileIndex_t );
	if ( nMetaDataSize )
	{
		memcpy( pOut, pFileData, nMetaDataSize );
		pOut += nMetaDataSize;
	}
	*( pOut++ ) = 0;									// mark no more files in dir
	*( pOut++ ) = 0;									// mark no more dirs in extension
	Assert( pOut - pBuf == nTotalHeaderSize );

	// now, we need to insert our header, figuring out how many of the fields are already there
	int nExtensionHash = HashString( pszExt ) % PACKEDFILE_EXT_HASH_SIZE;
	int nInsertOffset = 0;
	CFileExtensionData const *pExt = m_pExtensionData[nExtensionHash].FindNamedNodeCaseSensitive( pszExt );
	char *pHeaderInsertPtr = pBuf;

	if ( pExt )
	{
		// this is not a new extension. we should not insert the extension record
		nTotalHeaderSize -= 2 + strlen( pszExt );		// null + end of dir list marker
		pHeaderInsertPtr += 1 + strlen( pszExt );					// don't insert the name + null
		// now, look for the directory
		int nDirHash = HashString( pszDir ) % PACKEDFILE_DIR_HASH_SIZE;
		CFileDirectoryData const *pDir = pExt->m_pDirectoryHashTable[nDirHash].FindNamedNodeCaseSensitive( pszDir );
		if ( pDir )
		{
			// dir and extension found. all we need to do is insert the file data itself
			nTotalHeaderSize -= 2 + strlen( pszDir );	// null + end of file list marker
			pHeaderInsertPtr += 1 + strlen( pszDir );
			char const *pStartOfDirFileData = pDir->m_Name + 1 + strlen( pDir->m_Name );
			nInsertOffset = pStartOfDirFileData - ( char const * ) ( m_DirectoryData.Base() );
		}
		else
		{
			char const *pStartOfExtFileData = pExt->m_Name + 1 + strlen( pExt->m_Name );
			nInsertOffset = pStartOfExtFileData - ( char const * ) ( m_DirectoryData.Base() );
		}
	}
	m_DirectoryData.InsertMultipleBefore( nInsertOffset, nTotalHeaderSize );
	memcpy( &m_DirectoryData[nInsertOffset], pHeaderInsertPtr, nTotalHeaderSize );
	BuildHashTables();
	return nRslt;
}

int CPackedStore::GetFileList( CUtlStringList &outFilenames, bool bFormattedOutput, bool bSortedOutput )
{
	return GetFileList( NULL, outFilenames, bFormattedOutput, bSortedOutput );
}

int CPackedStore::GetFileList( const char *pWildCard, CUtlStringList &outFilenames, bool bFormattedOutput, bool bSortedOutput )
{
	// Separate the wildcard base from the extension
	char szWildCardPath[MAX_PATH];
	char szWildCardBase[64];
	char szWildCardExt[20];
	bool bNoBaseWildcard = false;
	bool bNoExtWildcard = false;

	szWildCardPath[0] = szWildCardExt[0] = szWildCardBase[0] = NULL;

	// Parse the wildcard string into a base and extension used for string comparisons
	if ( pWildCard )
	{
		V_ExtractFilePath( pWildCard, szWildCardPath, sizeof( szWildCardPath ) );
		V_FixSlashes( szWildCardPath, '/' );

		V_FileBase( pWildCard, szWildCardBase, sizeof( szWildCardBase ) );
		V_ExtractFileExtension( pWildCard, szWildCardExt, sizeof( szWildCardExt ) );

		// Remove '*' from the base and extension strings so that the string comparison calls will match
		char *pcStar = strchr( szWildCardBase, '*' );
		pcStar ? *pcStar = NULL : bNoBaseWildcard = true;
		pcStar = strchr( szWildCardExt, '*' );
		pcStar ? *pcStar = NULL : bNoExtWildcard = true;
	}

	char const *pData = reinterpret_cast< char const *>( DirectoryData() );
	while( *pData )
	{
		// for each extension
		char pszCurExtension[MAX_PATH];
		if ( pData[0] != ' ' )
			sprintf( pszCurExtension, ".%s", pData );
		else
			pszCurExtension[0] = 0;
		// now, iterate over all directories associated with this extension
		pData += 1 + strlen( pData );
		while( *pData )
		{
			char pszCurDir[MAX_PATH];
			if ( pData[0] != ' ' )
				sprintf( pszCurDir, "%s/", pData );
			else
				pszCurDir[0] = 0;
			pData += 1 + strlen( pData );					// skip dir name
			// now, march through all the files
			while( *pData )									// until we're out of files to look at
			{
				char pszFNameOut[MAX_PATH*2];
				if ( bFormattedOutput )
				{
					CFileHeaderFixedData const *pHeader = reinterpret_cast< CFileHeaderFixedData const *>( pData + 1 + strlen( pData ) );
					sprintf( pszFNameOut, "%s%s%s crc=0x%x metadatasz=%d", pszCurDir, pData, pszCurExtension, pHeader->m_nFileCRC, pHeader->m_nMetaDataSize );
					CFilePartDescr const *pPart = &( pHeader->m_PartDescriptors[0] );
					while( pPart->m_nFileNumber != PACKFILEINDEX_END )
					{
						sprintf( pszFNameOut + strlen( pszFNameOut )," fnumber=%d ofs=0x%x sz=%d",
								 pPart->m_nFileNumber, pPart->m_nFileDataOffset, pPart->m_nFileDataSize );
						pPart++;
					}
				}
				else
				{
 					V_strncpy( pszFNameOut, pszCurDir, sizeof( pszFNameOut ) );
 					V_strncat( pszFNameOut, pData, sizeof( pszFNameOut ) );
 					V_strncat( pszFNameOut, pszCurExtension, sizeof( pszFNameOut ) );
				}
				int nIgnoredChunk = -1;
				if ( !SkipFile( pData, reinterpret_cast<char const *>( DirectoryData() ) + m_DirectoryData.Count(), nIgnoredChunk ) )
					break;

				bool matches = true;

				if ( pWildCard )
				{
					// See if the filename matches the wildcards
					char szFNameOutPath[MAX_PATH];
					char szFNameOutBase[64];
					char szFNameOutExt[20];

					V_ExtractFilePath( pszFNameOut, szFNameOutPath, sizeof( szFNameOutPath ) );
					V_FileBase( pszFNameOut, szFNameOutBase, sizeof( szFNameOutBase ) );
					V_ExtractFileExtension( pszFNameOut, szFNameOutExt, sizeof( szFNameOutExt ) );

					matches =  !V_strnicmp( szFNameOutPath, szWildCardPath, sizeof( szWildCardPath ) );
					matches = matches && ( !V_strlen( szWildCardExt ) || bNoExtWildcard ? 0 == V_strnicmp( szFNameOutExt, szWildCardExt, strlen( szWildCardExt ) ) : 0 != V_stristr(szFNameOutExt, szWildCardExt ) );
					matches = matches && ( !V_strlen( szWildCardBase ) || bNoBaseWildcard ? 0 == V_strnicmp( szFNameOutBase, szWildCardBase, strlen( szWildCardBase ) ) : 0 != V_stristr(szFNameOutBase, szWildCardBase ) );
				}

				// Add the file to the output list
				if ( matches )
				{
					char *pFName = new char[1 + strlen( pszFNameOut ) ];
					strcpy( pFName, pszFNameOut );
					outFilenames.AddToTail( pFName );
				}
			}
			pData++;												// skip end marker
		}
		pData++;												// skip end marker
	}

	if ( bSortedOutput )
	{
		outFilenames.Sort( &CUtlStringList::SortFunc );
	}
	
	return outFilenames.Count();
}

int CPackedStore::GetFileAndDirLists( CUtlStringList &outDirnames, CUtlStringList &outFilenames, bool bSortedOutput )
{
	return GetFileAndDirLists( NULL, outDirnames, outFilenames, bSortedOutput );
}

void CPackedStore::BuildFindFirstCache()
{
	CUtlStringList allVPKFiles;
	char szLastDirFound[MAX_PATH];

	// Init
	V_strncpy( szLastDirFound, "$$$$$$$HighlyUnlikelyPathForInitializationPurposes#######", sizeof( szLastDirFound ) );
	m_dirContents.SetLessFunc( DefLessFunc( int ) );

	// Get all files in the VPK
	GetFileList( allVPKFiles, false, true );

	// Add directories to directory list and files into map
	FOR_EACH_VEC( allVPKFiles, i )
	{
		char szFilePath[MAX_PATH];

		V_ExtractFilePath( allVPKFiles[i], szFilePath, sizeof( szFilePath ) );
		Q_StripTrailingSlash( szFilePath );
		
		// New directory
		if ( V_strnicmp( szFilePath, szLastDirFound, sizeof( szLastDirFound ) ) )
		{
			// Mark the new one as the last one encountered
			V_strncpy( szLastDirFound, szFilePath, sizeof( szFilePath ) );

			// Add it
			m_directoryList.CopyAndAddToTail( szFilePath );
			m_dirContents.Insert( m_directoryList.Count(), new CUtlStringList() ); // Freed in destructor
		}
		
		unsigned short nIndex = m_dirContents.Find( m_directoryList.Count() );
		CUtlStringList *pList = m_dirContents.Element( nIndex );

		pList->CopyAndAddToTail( V_UnqualifiedFileName( allVPKFiles[i] ) );
	}
}

int CPackedStore::GetFileAndDirLists( const char *pWildCard, CUtlStringList &outDirnames, CUtlStringList &outFilenames, bool bSortedOutput )
{
	CUtlDict<int,int> AddedDirectories;
	char szWildCardPath[MAX_PATH];
	char szWildCardBase[64];
	char szWildCardExt[20];
	bool bNoBaseWildcard = false;
	bool bNoExtWildcard = false;

	szWildCardPath[0] = szWildCardExt[0] = szWildCardBase[0] = NULL;

	//
	// Parse the wildcard string into a base and extension used for string comparisons
	//
	if ( pWildCard )
	{
		V_ExtractFilePath( pWildCard, szWildCardPath, sizeof( szWildCardPath ) );
		V_FixSlashes( szWildCardPath, '/' );

		V_FileBase( pWildCard, szWildCardBase, sizeof( szWildCardBase ) );
		V_ExtractFileExtension( pWildCard, szWildCardExt, sizeof( szWildCardExt ) );

		// Remove '*' from the base and extension strings so that the string comparison calls will match
		char *pcStar = strchr( szWildCardBase, '*' );
		pcStar ? *pcStar = NULL : bNoBaseWildcard = true;
		pcStar = strchr( szWildCardExt, '*' );
		pcStar ? *pcStar = NULL : bNoExtWildcard = true;
	}

	// If this is the first time we've called FindFirst on this CPackedStore then let's build the caches
	if ( !m_directoryList.Count() )
	{
		BuildFindFirstCache();
	}

	// Start a wildcard search, if specified
	if ( pWildCard != NULL )
	{
		//
		// Directories
		//
		int nWildCardBaseLen = V_strlen( szWildCardPath );

		FOR_EACH_VEC( m_directoryList, i )
		{
			// Does this file's path match the wildcard path?
			if ( ( nWildCardBaseLen && !V_strnicmp( m_directoryList[i], szWildCardPath, nWildCardBaseLen ) ) 
				|| ( !nWildCardBaseLen && !V_strlen( m_directoryList[i] ) ) )
			{
				// Extract the sub-directory name if there is one
				char szSubDir[64];

				// Copy everything to the right of the root directory
				V_strncpy( szSubDir, &m_directoryList[i][nWildCardBaseLen], sizeof( szSubDir ) );

				// Set the next / to NULL and we have our subdirectory
				char *pSlash = strchr( szSubDir, '/' );
				pSlash ? *pSlash = NULL : NULL;

				// Does the first part of the directory name match the wildcard base?
				if ( V_strlen( szSubDir ) && ( !V_strlen( szWildCardBase ) || !V_strnicmp( szSubDir, szWildCardBase, strlen( szWildCardBase ) ) ) )
				{
					char szFullPathToDir[MAX_PATH];
					V_strncpy( szFullPathToDir, szWildCardPath, sizeof( szFullPathToDir ) );
					V_strncat( szFullPathToDir, szSubDir, sizeof( szFullPathToDir ) );

					// Add the subdirectory to the list if it isn't already there
					if ( -1 == AddedDirectories.Find( szFullPathToDir ) )
					{
						char *pDName = new char[1 + strlen( szFullPathToDir )];
						V_strncpy( pDName, szFullPathToDir, 1 + strlen( szFullPathToDir ) );
						outDirnames.AddToTail( pDName );
						AddedDirectories.Insert( pDName, 0 );
					}
				}
			}
		}

		//
		// Files
		//
		FOR_EACH_VEC( m_directoryList, i )
		{
			// We no longer want the trailing slash
			Q_StripTrailingSlash( szWildCardPath );

			// Find the directory that matches the wildcard path
			if ( !V_strnicmp( szWildCardPath, m_directoryList[i], sizeof( szWildCardPath ) ) )
			{
				CUtlStringList &filesInDirectory = *(m_dirContents.Element( i ));

				// Use the cached list of files in this directory
				FOR_EACH_VEC( filesInDirectory, i )
				{
					bool matches = true;

					if ( pWildCard )
					{
						// See if the filename matches the wildcards
						char szFNameOutBase[64];
						char szFNameOutExt[20];

						V_FileBase( filesInDirectory[i], szFNameOutBase, sizeof( szFNameOutBase ) );
						V_ExtractFileExtension( filesInDirectory[i], szFNameOutExt, sizeof( szFNameOutExt ) );

						// Since we have a sorted list we can optimize using the return code of the compare
 						if ( V_strnicmp( szWildCardBase, szFNameOutBase, V_strlen( szWildCardBase ) ) )
 						{
 							break;
 						}

						matches = ( !V_strlen( szWildCardExt ) || bNoExtWildcard ? 0 == V_strnicmp( szFNameOutExt, szWildCardExt, strlen( szWildCardExt ) ) : V_stristr( szFNameOutExt, szWildCardExt ) != NULL );
					}

					// Add the file to the output list
					if ( matches )
					{	
						bool bFound = false;

						FOR_EACH_VEC( outFilenames, j )
						{
							if ( !V_strncmp( outFilenames[j], filesInDirectory[i], V_strlen( filesInDirectory[i] ) ) )
							{
								bFound = true;
								break;
							}
						}

						if ( !bFound )
						{
							outFilenames.CopyAndAddToTail( filesInDirectory[i] );
						}
					}
				}
			}
		}
	}
	else // Otherwise, simply return the base data
	{
		// Add all the files as well
		FOR_EACH_VEC( m_directoryList, i )
		{
			// Add all directories
			outDirnames.CopyAndAddToTail( m_directoryList[i] );

			// Now add all files
			CUtlStringList &filesInDirectory = *(m_dirContents.Element( i ));
			FOR_EACH_VEC( filesInDirectory, j )
			{
				outFilenames.CopyAndAddToTail( filesInDirectory[j] );
			}
		}
	}

	// Sort the output if requested
	if ( bSortedOutput )
	{
		outDirnames.Sort( &CUtlStringList::SortFunc );
		outFilenames.Sort( &CUtlStringList::SortFunc );
	}

	return outDirnames.Count();
}

