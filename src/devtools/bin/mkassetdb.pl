#!perl

# create tables describing all assets in a tree

# query examples
#
# find big uncompressed textures:
# select path, imageformat from textures where imageformat not like  '%DXT%' and ( width >1024 or height > 1024 );
#
# find every vmt using a basetexture with the word rocket in it:
# select path from materials where id in (select id from material_attributes where attrkey = '$basetexture' and attrvalue like '%rocket%' );
#
# how many bump map textures do we have?
# select count(*) from textures where TEXTUREFLAGS_NORMAL = 1;
#
# how many compressed ssbump textures do we have?
# select count(*) from textures where imageformat like '%DXT%' and TEXTUREFLAGS_SSBUMP = 1;
#


use DBI;
use File::Find;
use Convert::Binary::C;
use Data::Dumper;

# parse the vtf header struct
$vtfh = &GetHeadersToParseIntoString;

# parse the c code to produce a list of structures and enums and other data
my $cvt = new Convert::Binary::C ByteOrder => 'LittleEndian';
$cvt->EnumType('String');
$cvt->parse( $vtfh );


# database connection info. default to mysql running on the local computer, database 'assets'
$db="assets";
$host="localhost";
$userid="";
$passwd="";
$connectionInfo="dbi:mysql:$db;$host";

# make connection to database
$dbh = DBI->connect($connectionInfo,$userid,$passwd, {AutoCommit => 1});

# create the asset tables, deleting old tables
&CreateTables;

$curid=1;													# everything will be assigned a unique incrementing id


# scan files, adding understood ones to the database
find( { wanted => \&VisitFile, no_chdir => 1 }, "." );

# disconnect from database
$dbh->disconnect;

# we're done

sub HandleVTF
{
	local( $_ ) =@_;
	# process a vtf file. first, read it in binary
	binmode VTFFILE;
	open( VTFFILE, $_ ) || die ">can't open $_";
	binmode VTFFILE;
	local( $/ );
	$vtf_contents = <VTFFILE>;
	close VTFFILE;

	# check for odd messed up files
	if ( length( $vtf_contents ) < $cvt->sizeof('VTFFileHeaderV7_3_t' ) )
	{
		print STDERR  "file $_ too short\n";
		return;
	}
	my $vtfHeader = $cvt->unpack( 'VTFFileHeaderV7_3_t', $vtf_contents );
	# do the right thing for 3 versions
	if ( $vtfHeader->{version}[1] != 3 )
	{
		# do versioning, defaulting fields
		if ( $vtfHeader->{version}[1] == 1 )
		{
			$vtfHeader = $cvt->unpack( 'VTFFileHeaderV7_1_t', $vtf_contents );
			$vtfHeader->{depth} = 1;
		}
		if ( $vtfHeader->{version}[1] == 2 )
		{
			$vtfHeader = $cvt->unpack( 'VTFFileHeaderV7_2_t', $vtf_contents );
		}

		$vtfHeader->{numResources} = 0;
	}

	# generate a long sql insert to set all the fields.
	my $cmd = "replace into textures ( id, path, ";

	# add all the flags to the fields block
	foreach $fl ( keys( %$tflags ) )
	{
		$cmd .= "$fl,";										# TEXTUREFLAGS_xxx
	}
	
	$cmd .= " filesize, width,".
		"startFrame, numFrames, lowResImageFormat, bumpscale, imageFormat,".
		"numMipLevels, depth, height, lowResImageWidth, numResources ) values (".
		"$curid, '$_', ";

	# check the texture flag bits
	foreach $fl ( keys( %$tflags ) )
	{
		if ( $vtfHeader->{flags} & $tflags->{$fl} )
		{
			$cmd .= "1,";
		}
		else
		{
			$cmd .= "0,";
		}
	}

	# now, add all the values of the flags
	
	$cmd.= length( $vtf_contents ).", $vtfHeader->{width},".
		"$vtfHeader->{startFrame}, $vtfHeader->{numFrames},".
		"'$vtfHeader->{lowResImageFormat}', $vtfHeader->{bumpScale},".
		"'$vtfHeader->{imageFormat}', $vtfHeader->{numMipLevels},".
		"$vtfHeader->{depth}, $vtfHeader->{height},".
		"$vtfHeader->{lowResImageWidth}, $vtfHeader->{numResources} )";


	print "do $_\n";
	$dbh->do( $cmd );										# insert the record
	$curid++;
}

sub CreateTables
{
	# drop tables. temporarily turn off automatic error checking in case they aren't there.
	$dbh->{PrintError} = 0;
	$dbh->{RaiseError} = 0;
	$dbh->do( "drop table textures" );
	$dbh->do( "drop table materials" );
	$dbh->do( "drop table material_attributes" );
	$dbh->{PrintError} = 1;
	$dbh->{RaiseError} = 1;

	# create the textures table. We use the actual enum flags definition, so just adding new flags enums will cause the
	# right columns to be added
	$db_createcmd = "create table textures ( id int, path varchar(1024),
filesize int, width int, height int, depth int, numMipLevels int, numResources int, imageFormat varchar(256), startFrame int, numFrames int,
lowResImageFormat varchar(256), bumpScale float, lowResImageHeight int, 
lowResImageWidth int";

	# now, add all flags in the enum CompileVTFFlags as integer fields
	$tflags = $cvt->enum( "CompiledVtfFlags" )->{enumerators};
	foreach $fl ( keys( %$tflags ) )
	{
		$db_createcmd .= ", $fl int ";
	}
	$db_createcmd .= ")";
	$dbh->do( $db_createcmd );

	# now, create materials and material_attributes tables
	$dbh->do( "create table materials ( id int, path varchar(1024) ) " );
	$dbh->do( "create table material_attributes ( id int, attrkey varchar(256), attrvalue varchar( 2048 ) )" );

	# create some indices
	foreach $tbl ( 'material_attributes', 'materials', 'textures' )
	{
		$dbh->do( "alter table $tbl add primary key ( id )" );
	}
	$dbh->do( "create index atype_index on material_attributes ( attrvalue )" );
	$dbh->do( "create index akey_index on material_attributes ( attrkey )" );
	foreach $tbl ( 'materials', 'textures' )
	{
		$dbh->do( "create index $tbl"."_pathindex on $tbl ( path )" );
	}

	# create indices on texture flags
	foreach $fl ( keys( %$tflags ) )
	{
		$dbh->do( "create index idx_$fl on textures ( $fl )" );
	}

	# and create some indices on texture fields
	foreach $fld ( 'width', 'height', 'imageFormat' )
	{
		$dbh->do( "create index idx_texture_$fld on textures ( $fld )" );
	}

}

sub HandleVMT
{
	local( $fname ) = @_;
	my $cmd = "replace into materials ( id, path ) values( $curid, '$fname' )";
	$dbh->do( $cmd );
	# now, parse the texture attributes from the key values. This parser isn't super smart
	open( VMTFILE, $fname );
	while(<VMTFILE>)
	{
		s@[\r\n]@@g;					# kill end of line markers
		s@//@@g;						# kill comments
		s@\"(\$\S+)\"@$1@g;				# kill un-needed quotes
		s@\s+@ @g;						# multiple spaces -> one space
		s@^\s+@@g;						# leading spaces
		s@\s+$@@g;						# trailing spaces
		if ( 
			( /(\$\S+) (\S+)$/) ||					  # 'key value'?
			( /(\$\S+) \"([^\"]+)\"$/ )				  # 'key "value"'?
			)
		{
			my $cmd = "replace into material_attributes( id, attrkey, attrvalue ) values ( $curid, '$1', '$2' )";
			$dbh->do( $cmd );
		}
	}
	close VMTFILE;
	$curid++;
}

sub VisitFile
  {
	# massage filename
	$_ = lc( $_ );
	s@\\@/@g;
	s@^\./@@;
	HandleVTF( $_ ) if ( /\.vtf$/i );
	HandleVMT( $_ ) if ( /\.vmt$/i );
  }


sub GetHeadersToParseIntoString
{
	# note - the string below is a modified copy of vtf.h - the parse module being used only knows C, not c++,
	# so, we must manually make some changes. It should actually be possible to read the .h file directly with a lot of
	# fancy string manipulation, but maybe more trouble than it's worth.
	return <<END

typedef unsigned long long uint64;
typedef unsigned long uint32;
typedef unsigned char uint8; 
enum CompiledVtfFlags
{
	// Flags from the *.txt config file
	TEXTUREFLAGS_POINTSAMPLE	               = 0x00000001,
	TEXTUREFLAGS_TRILINEAR		               = 0x00000002,
	TEXTUREFLAGS_CLAMPS			               = 0x00000004,
	TEXTUREFLAGS_CLAMPT			               = 0x00000008,
	TEXTUREFLAGS_ANISOTROPIC	               = 0x00000010,
	TEXTUREFLAGS_HINT_DXT5		               = 0x00000020,
	TEXTUREFLAGS_PWL_CORRECTED				   = 0x00000040,
	TEXTUREFLAGS_NORMAL			               = 0x00000080,
	TEXTUREFLAGS_NOMIP			               = 0x00000100,
	TEXTUREFLAGS_NOLOD			               = 0x00000200,
	TEXTUREFLAGS_ALL_MIPS			           = 0x00000400,
	TEXTUREFLAGS_PROCEDURAL		               = 0x00000800,

	// These are automatically generated by vtex from the texture data.
	TEXTUREFLAGS_ONEBITALPHA	               = 0x00001000,
	TEXTUREFLAGS_EIGHTBITALPHA	               = 0x00002000,

	// Newer flags from the *.txt config file
	TEXTUREFLAGS_ENVMAP			               = 0x00004000,
	TEXTUREFLAGS_RENDERTARGET	               = 0x00008000,
	TEXTUREFLAGS_DEPTHRENDERTARGET	           = 0x00010000,
	TEXTUREFLAGS_NODEBUGOVERRIDE               = 0x00020000,
	TEXTUREFLAGS_SINGLECOPY		               = 0x00040000,
	
	TEXTUREFLAGS_PRE_SRGB					   = 0x00080000, //SRGB correction has already been applied to this texture.

		TEXTUREFLAGS_UNUSED_00100000		   = 0x00100000,
		TEXTUREFLAGS_UNUSED_00200000           = 0x00200000,
		TEXTUREFLAGS_UNUSED_00400000           = 0x00400000,

	TEXTUREFLAGS_NODEPTHBUFFER                 = 0x00800000,

		TEXTUREFLAGS_UNUSED_01000000           = 0x01000000,

	TEXTUREFLAGS_CLAMPU                        = 0x02000000,
	TEXTUREFLAGS_VERTEXTEXTURE                 = 0x04000000,	// Usable as a vertex texture
	TEXTUREFLAGS_SSBUMP                        = 0x08000000,			

		TEXTUREFLAGS_UNUSED_10000000           = 0x10000000,

	TEXTUREFLAGS_BORDER						   = 0x20000000,	// Clamp to border color on all texture coordinates

		TEXTUREFLAGS_UNUSED_40000000		   = 0x40000000,
		TEXTUREFLAGS_UNUSED_80000000		   = 0x80000000,
};

enum VersionedVtfFlags
{
	VERSIONED_VTF_FLAGS_MASK_7_3			=	~0xD1780400,	// For a ver 7.3 or earlier only these flags are valid
};


	//
	// Flags0
	//
	enum Flags0
	{
		// Have a channel decaying to a given decay goal for the given last number of mips
		OPT_DECAY_R				= 0x00000001,	// Red decays
		OPT_DECAY_G				= 0x00000002,	// Green decays
		OPT_DECAY_B				= 0x00000004,	// Blue decays
		OPT_DECAY_A				= 0x00000008,	// Alpha decays
		
		OPT_DECAY_EXP_R			= 0x00000010,	// Channel R decays exponentially (otherwise linearly)
		OPT_DECAY_EXP_G			= 0x00000020,	// Channel G decays exponentially (otherwise linearly)
		OPT_DECAY_EXP_B			= 0x00000040,	// Channel B decays exponentially (otherwise linearly)
		OPT_DECAY_EXP_A			= 0x00000080,	// Channel A decays exponentially (otherwise linearly)

		OPT_NOCOMPRESS			= 0x00000100,	// Use uncompressed image format
		OPT_NORMAL_DUDV			= 0x00000200,	// dU dV normal map
		OPT_FILTER_NICE			= 0x00000400,	// Use nice filtering
		OPT_SRGB_PC_TO_360		= 0x00000800,	// Perform srgb correction for colormaps

		OPT_SET_ALPHA_ONEOVERMIP		= 0x00001000,	// Alpha  = 1/miplevel
		OPT_PREMULT_COLOR_ONEOVERMIP	= 0x00002000,	// Color *= 1/miplevel
		OPT_MIP_ALPHATEST		= 0x00004000,			// Alpha-tested mip generation
		OPT_NORMAL_GA			= 0x00008000,			// Use Green-Alpha normal compression
	};

struct VtfProcessingOptions
{
	uint32 cbSize;					// Set to sizeof( VtfProcessingOptions )

	uint32 flags0;					// A combination of "Flags0"

	//
	// Decay settings
	//
	uint8 clrDecayGoal[4];			// Goal colors for R G B A
	uint8 numNotDecayMips[4];		// Number of first mips unaffected by decay (0 means all below mip0)
	float fDecayExponentBase[4];	// For exponential decay the base number (e.g. 0.75)
};


//-----------------------------------------------------------------------------
// Cubemap face indices
//-----------------------------------------------------------------------------
enum CubeMapFaceIndex_t
{
	CUBEMAP_FACE_RIGHT = 0,
	CUBEMAP_FACE_LEFT,
	CUBEMAP_FACE_BACK,	// NOTE: This face is in the +y direction?!?!?
	CUBEMAP_FACE_FRONT,	// NOTE: This face is in the -y direction!?!?
	CUBEMAP_FACE_UP,
	CUBEMAP_FACE_DOWN,

	// This is the fallback for low-end
	CUBEMAP_FACE_SPHEREMAP,

	// NOTE: Cubemaps have *7* faces; the 7th is the fallback spheremap
	CUBEMAP_FACE_COUNT
};


//-----------------------------------------------------------------------------
// Enumeration used for spheremap generation
//-----------------------------------------------------------------------------
enum LookDir_t
{
	LOOK_DOWN_X = 0,
	LOOK_DOWN_NEGX,
	LOOK_DOWN_Y,
	LOOK_DOWN_NEGY,
	LOOK_DOWN_Z,
	LOOK_DOWN_NEGZ,
};

typedef enum ImageFormat 
{
	IMAGE_FORMAT_UNKNOWN  = -1,
	IMAGE_FORMAT_RGBA8888 = 0, 
	IMAGE_FORMAT_ABGR8888, 
	IMAGE_FORMAT_RGB888, 
	IMAGE_FORMAT_BGR888,
	IMAGE_FORMAT_RGB565, 
	IMAGE_FORMAT_I8,
	IMAGE_FORMAT_IA88,
	IMAGE_FORMAT_P8,
	IMAGE_FORMAT_A8,
	IMAGE_FORMAT_RGB888_BLUESCREEN,
	IMAGE_FORMAT_BGR888_BLUESCREEN,
	IMAGE_FORMAT_ARGB8888,
	IMAGE_FORMAT_BGRA8888,
	IMAGE_FORMAT_DXT1,
	IMAGE_FORMAT_DXT3,
	IMAGE_FORMAT_DXT5,
	IMAGE_FORMAT_BGRX8888,
	IMAGE_FORMAT_BGR565,
	IMAGE_FORMAT_BGRX5551,
	IMAGE_FORMAT_BGRA4444,
	IMAGE_FORMAT_DXT1_ONEBITALPHA,
	IMAGE_FORMAT_BGRA5551,
	IMAGE_FORMAT_UV88,
	IMAGE_FORMAT_UVWQ8888,
	IMAGE_FORMAT_RGBA16161616F,
	IMAGE_FORMAT_RGBA16161616,
	IMAGE_FORMAT_UVLX8888,
	IMAGE_FORMAT_R32F,			// Single-channel 32-bit floating point
	IMAGE_FORMAT_RGB323232F,
	IMAGE_FORMAT_RGBA32323232F,

	// Depth-stencil texture formats for shadow depth mapping
	IMAGE_FORMAT_NV_DST16,		// 
	IMAGE_FORMAT_NV_DST24,		//
	IMAGE_FORMAT_NV_INTZ,		// Vendor-specific depth-stencil texture
	IMAGE_FORMAT_NV_RAWZ,		// formats for shadow depth mapping 
	IMAGE_FORMAT_ATI_DST16,		// 
	IMAGE_FORMAT_ATI_DST24,		//
	IMAGE_FORMAT_NV_NULL,		// Dummy format which takes no video memory

	// Compressed normal map formats
	IMAGE_FORMAT_ATI2N,			// One-surface ATI2N / DXN format
	IMAGE_FORMAT_ATI1N,			// Two-surface ATI1N format

#if defined( _X360 )
	// Depth-stencil texture formats
	IMAGE_FORMAT_X360_DST16,
	IMAGE_FORMAT_X360_DST24,
	IMAGE_FORMAT_X360_DST24F,
	// supporting these specific formats as non-tiled for procedural cpu access
	IMAGE_FORMAT_LINEAR_BGRX8888,
	IMAGE_FORMAT_LINEAR_RGBA8888,
	IMAGE_FORMAT_LINEAR_ABGR8888,
	IMAGE_FORMAT_LINEAR_ARGB8888,
	IMAGE_FORMAT_LINEAR_BGRA8888,
	IMAGE_FORMAT_LINEAR_RGB888,
	IMAGE_FORMAT_LINEAR_BGR888,
	IMAGE_FORMAT_LINEAR_BGRX5551,
	IMAGE_FORMAT_LINEAR_I8,
	IMAGE_FORMAT_LINEAR_RGBA16161616,

	IMAGE_FORMAT_LE_BGRX8888,
	IMAGE_FORMAT_LE_BGRA8888,
#endif

	NUM_IMAGE_FORMATS
};

//-----------------------------------------------------------------------------
// Use this image format if you want to perform tool operations on the texture
//-----------------------------------------------------------------------------
#define IMAGE_FORMAT_DEFAULT	((ImageFormat)-2)
#pragma pack(1)

// version number for the disk texture cache
#define VTF_MAJOR_VERSION 7
#define VTF_MINOR_VERSION 4

//-----------------------------------------------------------------------------
// !!!!CRITICAL!!!! BEFORE YOU CHANGE THE FORMAT
//
// The structure sizes ARE NOT what they appear, regardless of Pack(1).
// The "VectorAligned" causes invisible padding in the FINAL derived structure.
// 
// Each VTF format has been silently plagued by this.
//
// LOOK AT A 7.3 FILE. The 7.3 structure ends at 0x48 as you would expect by
// counting structure bytes. But, the "Infos" start at 0x50! because the PC
// compiler pads, the 360 compiler does NOT.
//-----------------------------------------------------------------------------

struct VTFFileBaseHeader_t
{
	char fileTypeString[4]; // "VTF" Valve texture file
	int version[2]; 		// version[0].version[1]
	int headerSize;
};

struct Vector { float x; float y; float z; };

struct VTFFileHeaderV7_1_t
{
	char fileTypeString[4]; // "VTF" Valve texture file
	int version[2]; 		// version[0].version[1]
	int headerSize;
	unsigned short	width;
	unsigned short	height;
	unsigned int	flags;
	unsigned short	numFrames;
	unsigned short	startFrame;
	// must manually align in order to maintain pack(1) expected layout with existing binaries
	char			pad1[4];
	struct Vector			reflectivity;
	char			pad2[4];
	float			bumpScale;
	enum ImageFormat		imageFormat;
	unsigned char	numMipLevels;
	enum ImageFormat lowResImageFormat;
	unsigned char	lowResImageWidth;
	unsigned char	lowResImageHeight;	
};

struct VTFFileHeaderV7_2_t
{
	char fileTypeString[4]; // "VTF" Valve texture file
	int version[2]; 		// version[0].version[1]
	int headerSize;
	unsigned short	width;
	unsigned short	height;
	unsigned int	flags;
	unsigned short	numFrames;
	unsigned short	startFrame;
	// must manually align in order to maintain pack(1) expected layout with existing binaries
	char			pad1[4];
	struct Vector			reflectivity;
	char			pad2[4];
	float			bumpScale;
	enum ImageFormat		imageFormat;
	unsigned char	numMipLevels;
	enum ImageFormat		lowResImageFormat;
	unsigned char	lowResImageWidth;
	unsigned char	lowResImageHeight;	

	unsigned short depth;
};

struct VTFFileHeaderV7_3_t
{
	char fileTypeString[4]; // "VTF" Valve texture file
	int version[2]; 		// version[0].version[1]
	int headerSize;
	unsigned short	width;
	unsigned short	height;
	unsigned int	flags;
	unsigned short	numFrames;
	unsigned short	startFrame;
	// must manually align in order to maintain pack(1) expected layout with existing binaries
	char			pad1[4];
	struct Vector			reflectivity;
	char			pad2[4];
	float			bumpScale;
	enum ImageFormat		imageFormat;
	unsigned char	numMipLevels;
	enum ImageFormat		lowResImageFormat;
	unsigned char	lowResImageWidth;
	unsigned char	lowResImageHeight;	

	unsigned short depth;

	char			pad4[3];
	unsigned int	numResources;

#if defined( _X360 )
	// must manually align in order to maintain pack(1) expected layout with existing binaries
	char			pad5[8];
#endif
	
	// AFTER THE IMPLICIT PADDING CAUSED BY THE COMPILER....
	// *** followed by *** ResourceEntryInfo resources[0];
	// Array of resource entry infos sorted ascending by type
};
END
	;
}

