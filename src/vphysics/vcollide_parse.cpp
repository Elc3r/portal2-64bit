//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//
#include "cbase.h"

#include "vcollide_parse_private.h"
#include "vphysics/collision_set.h"

#include "tier1/strtools.h"
#include "vphysics/constraints.h"
#include "vphysics/vehicles.h"
#include "filesystem_helpers.h"
#include "bspfile.h"
#include "utlbuffer.h"
#include <ctype.h>
#include <stddef.h>
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

static void ReadVector( const char *pString, Vector& out )
{
	float x, y, z;
	sscanf( pString, "%f %f %f", &x, &y, &z );
	out[0] = x;
	out[1] = y;
	out[2] = z;
}

static void ReadAngles( const char *pString, QAngle& out )
{
	float x, y, z;
	sscanf( pString, "%f %f %f", &x, &y, &z );
	out[0] = x;
	out[1] = y;
	out[2] = z;
}

static void ReadVector4D( const char *pString, Vector4D& out )
{
	float x, y, z, w;
	sscanf( pString, "%f %f %f %f", &x, &y, &z, &w );
	out[0] = x;
	out[1] = y;
	out[2] = z;
	out[3] = w;
}

class CVPhysicsParse : public IVPhysicsKeyParser
{
public:
	void		ParseCollisionRules( ragdollcollisionrules_t *pRules, IVPhysicsKeyHandler *unknownKeyHandler ) override;
	void		ParseRagdollAnimatedFriction( ragdollanimatedfriction_t *pFriction, IVPhysicsKeyHandler *unknownKeyHandler ) override;

				~CVPhysicsParse() {}

				CVPhysicsParse( const char *pKeyData );
	void		NextBlock( void );

	const char *GetCurrentBlockName( void );
	bool		Finished( void );
	void		ParseSolid( solid_t *pSolid, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseFluid( fluid_t *pFluid, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseRagdollConstraint( constraint_ragdollparams_t *pConstraint, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseSurfaceTable( int *table, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseSurfaceTablePacked( CUtlVector<char> &out );
	void		ParseVehicle( vehicleparams_t *pVehicle, IVPhysicsKeyHandler *unknownKeyHandler );
	void		ParseCustom( void *pCustom, IVPhysicsKeyHandler *unknownKeyHandler );
	void		SkipBlock( void ) { ParseCustom(NULL, NULL); }

private:
	void		ParseVehicleAxle( vehicle_axleparams_t &axle );
	void		ParseVehicleWheel( vehicle_wheelparams_t &wheel );
	void		ParseVehicleSuspension( vehicle_suspensionparams_t &suspension );
	void		ParseVehicleBody( vehicle_bodyparams_t &body );
	void		ParseVehicleEngine( vehicle_engineparams_t &engine );
	void		ParseVehicleEngineBoost( vehicle_engineparams_t &engine );
	void		ParseVehicleSteering( vehicle_steeringparams_t &steering );

	const char *m_pText;
	char m_blockName[MAX_KEYVALUE];
};


CVPhysicsParse::CVPhysicsParse( const char *pKeyData )
{
	m_pText = pKeyData;
	NextBlock();
}

void CVPhysicsParse::NextBlock( void )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( !Q_strcmp(value, "{") )
		{
			V_strncpy( m_blockName, key, sizeof(m_blockName) );
			return;
		}
	}

	// Make sure m_blockName is initialized -- should this be done?
	m_blockName[ 0 ] = 0;
}


const char *CVPhysicsParse::GetCurrentBlockName( void )
{
	if ( m_pText )
		return m_blockName;

	return NULL;
}


bool CVPhysicsParse::Finished( void )
{
	if ( m_pText )
		return false;

	return true;
}


void CVPhysicsParse::ParseSolid( solid_t *pSolid, IVPhysicsKeyHandler *unknownKeyHandler )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];
	key[0] = 0;

	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pSolid );
	}
	else
	{
		memset( pSolid, 0, sizeof(*pSolid) );
	}
	
	// disable these until the ragdoll is created
	pSolid->params.enableCollisions = false;

	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
		{
			NextBlock();
			return;
		}

		if ( !Q_stricmp( key, "index" ) )
		{
			pSolid->index = atoi(value);
		}
		else if ( !Q_stricmp( key, "name" ) )
		{
			Q_strncpy( pSolid->name, value, sizeof(pSolid->name) );
		}
		else if ( !Q_stricmp( key, "parent" ) )
		{
			Q_strncpy( pSolid->parent, value, sizeof(pSolid->parent) );
		}
		else if ( !Q_stricmp( key, "surfaceprop" ) )
		{
			Q_strncpy( pSolid->surfaceprop, value, sizeof(pSolid->surfaceprop) );
		}
		else if ( !Q_stricmp( key, "contents" ) )
		{
			pSolid->contents = atoi(value);
		}
		else if ( !Q_stricmp( key, "mass" ) )
		{
			pSolid->params.mass = atof(value);
		}
		else if ( !Q_stricmp( key, "massCenterOverride" ) )
		{
			ReadVector( value, pSolid->massCenterOverride );
			pSolid->params.massCenterOverride = &pSolid->massCenterOverride;
		}
		else if ( !Q_stricmp( key, "inertia" ) )
		{
			pSolid->params.inertia = atof(value);
		}
		else if ( !Q_stricmp( key, "damping" ) )
		{
			pSolid->params.damping = atof(value);
		}
		else if ( !Q_stricmp( key, "rotdamping" ) )
		{
			pSolid->params.rotdamping = atof(value);
		}
		else if ( !Q_stricmp( key, "volume" ) )
		{
			pSolid->params.volume = atof(value);
		}
		else if ( !Q_stricmp( key, "drag" ) )
		{
			pSolid->params.dragCoefficient = atof(value);
		}
		else if ( !Q_stricmp( key, "rollingdrag" ) )
		{
			//pSolid->params.rollingDrag = atof(value);
		}
		else
		{
			if ( unknownKeyHandler )
			{
				unknownKeyHandler->ParseKeyValue( pSolid, key, value );
			}
		}
	}
}

void CVPhysicsParse::ParseRagdollConstraint( constraint_ragdollparams_t *pConstraint, IVPhysicsKeyHandler *unknownKeyHandler )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pConstraint );
	}
	else
	{
		memset( pConstraint, 0, sizeof(*pConstraint) );
		pConstraint->childIndex = -1;
		pConstraint->parentIndex = -1;
	}

	// BUGBUG: xmin/xmax, ymin/ymax, zmin/zmax specify clockwise rotations.  
	// BUGBUG: HL rotations are counter-clockwise, so reverse these limits at some point!!!
	pConstraint->useClockwiseRotations = true;

	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
		{
			NextBlock();
			return;
		}

		if ( !Q_stricmp( key, "parent" ) )
		{
			pConstraint->parentIndex = atoi( value );
		}
		else if ( !Q_stricmp( key, "child" ) )
		{
			pConstraint->childIndex = atoi( value );
		}
		else if ( !Q_stricmp( key, "xmin" ) )
		{
			pConstraint->axes[0].minRotation = atof( value );
		}
		else if ( !Q_stricmp( key, "xmax" ) )
		{
			pConstraint->axes[0].maxRotation = atof( value );
		}
		else if ( !Q_stricmp( key, "xfriction" ) )
		{
			pConstraint->axes[0].angularVelocity = 0;
			pConstraint->axes[0].torque = atof( value );
		}
		else if ( !Q_stricmp( key, "ymin" ) )
		{
			pConstraint->axes[1].minRotation = atof( value );
		}
		else if ( !Q_stricmp( key, "ymax" ) )
		{
			pConstraint->axes[1].maxRotation = atof( value );
		}
		else if ( !Q_stricmp( key, "yfriction" ) )
		{
			pConstraint->axes[1].angularVelocity = 0;
			pConstraint->axes[1].torque = atof( value );
		}
		else if ( !Q_stricmp( key, "zmin" ) )
		{
			pConstraint->axes[2].minRotation = atof( value );
		}
		else if ( !Q_stricmp( key, "zmax" ) )
		{
			pConstraint->axes[2].maxRotation = atof( value );
		}
		else if ( !Q_stricmp( key, "zfriction" ) )
		{
			pConstraint->axes[2].angularVelocity = 0;
			pConstraint->axes[2].torque = atof( value );
		}
		else
		{
			if ( unknownKeyHandler )
			{
				unknownKeyHandler->ParseKeyValue( pConstraint, key, value );
			}
		}
	}
}


// VPHYSICS_RECONSTRUCTED: CVPhysicsParse::ParseCollisionRules @ 0x00042e00.
// Caller defaults, ordered pairs and unknown keys. Invalid indices are skipped.
void CVPhysicsParse::ParseCollisionRules( ragdollcollisionrules_t *pRules, IVPhysicsKeyHandler *unknownKeyHandler )
{
	char key[MAX_KEYVALUE] = {}, value[MAX_KEYVALUE];
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
		{
			NextBlock();
			return;
		}

		if ( !Q_stricmp( key, "selfcollisions" ) )
		{
			// Presence disables subsequent pairs, regardless of the value.
			pRules->bSelfCollisions = false;
		}
		else if ( !Q_stricmp( key, "collisionpair" ) )
		{
			if ( !pRules->bSelfCollisions || !pRules->pCollisionSet )
				continue;

			// CPhysicsCollisionSet stores 32 rows of 32 bits.
			char *end;
			long first = strtol( value, &end, 10 );
			if ( end == value || first < 0 || first >= 32 )
				continue;
			while ( *end == ' ' || *end == '\t' )
				++end;
			if ( *end != ',' )
				continue;
			const char *secondToken = end + 1;
			long second = strtol( secondToken, &end, 10 );
			if ( end != secondToken && second >= 0 && second < 32 )
				pRules->pCollisionSet->EnableCollisions( (int)first, (int)second );
		}
		else if ( unknownKeyHandler )
		{
			unknownKeyHandler->ParseKeyValue( pRules, key, value );
		}
	}
}

// VPHYSICS_RECONSTRUCTED: CVPhysicsParse::ParseRagdollAnimatedFriction @ 0x00043020.
// All five fields, handler defaults and unknown keys.
void CVPhysicsParse::ParseRagdollAnimatedFriction( ragdollanimatedfriction_t *pFriction, IVPhysicsKeyHandler *unknownKeyHandler )
{
	if ( unknownKeyHandler )
		unknownKeyHandler->SetDefaults( pFriction );
	else
		memset( pFriction, 0, sizeof( *pFriction ) );

	char key[MAX_KEYVALUE] = {}, value[MAX_KEYVALUE];
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
		{
			NextBlock();
			return;
		}

		if ( !Q_stricmp( key, "animfrictionmin" ) )
			pFriction->minFriction = atof( value );
		else if ( !Q_stricmp( key, "animfrictionmax" ) )
			pFriction->maxFriction = atof( value );
		else if ( !Q_stricmp( key, "animfrictiontimein" ) )
			pFriction->timeIn = atof( value );
		else if ( !Q_stricmp( key, "animfrictiontimeout" ) )
			pFriction->timeOut = atof( value );
		else if ( !Q_stricmp( key, "animfrictiontimehold" ) )
			pFriction->timeHold = atof( value );
		else if ( unknownKeyHandler )
			unknownKeyHandler->ParseKeyValue( pFriction, key, value );
	}
}

void CVPhysicsParse::ParseFluid( fluid_t *pFluid, IVPhysicsKeyHandler *unknownKeyHandler )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	pFluid->index = -1;
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pFluid );
	}
	else
	{
		memset( pFluid, 0, sizeof(*pFluid) );
		// HACKHACK: This is a reasonable default even though it is hardcoded
		V_strncpy( pFluid->surfaceprop, "water", sizeof(pFluid->surfaceprop) );
	}

	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
		{
			NextBlock();
			return;
		}

		if ( !Q_stricmp( key, "index" ) )
		{
			pFluid->index = atoi( value );
		}
		else if ( !Q_stricmp( key, "damping" ) )
		{
			pFluid->params.damping = atof( value );
		}
		else if ( !Q_stricmp( key, "surfaceplane" ) )
		{
			ReadVector4D( value, pFluid->params.surfacePlane );
		}
		else if ( !Q_stricmp( key, "currentvelocity" ) )
		{
			ReadVector( value, pFluid->params.currentVelocity );
		}
		else if ( !Q_stricmp( key, "contents" ) )
		{
			pFluid->params.contents = atoi( value );
		}
		else if ( !Q_stricmp( key, "surfaceprop" ) )
		{
			Q_strncpy( pFluid->surfaceprop, value, sizeof(pFluid->surfaceprop) );
		}
		else
		{
			if ( unknownKeyHandler )
			{
				unknownKeyHandler->ParseKeyValue( pFluid, key, value );
			}
		}
	}
}

void CVPhysicsParse::ParseSurfaceTable( int *table, IVPhysicsKeyHandler *unknownKeyHandler )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
		{
			NextBlock();
			return;
		}

		int propIndex = physprops->GetSurfaceIndex( key );
		int tableIndex = atoi(value);
		if ( tableIndex >= 0 && tableIndex < 128 )
		{
			table[tableIndex] = propIndex;
		}
	}
}

void CVPhysicsParse::ParseSurfaceTablePacked( CUtlVector<char> &out )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	int lastIndex = 0;
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
		{
			NextBlock();
			return;
		}

		int len = Q_strlen( key );
		int outIndex = out.AddMultipleToTail( len + 1 );
		memcpy( &out[outIndex], key, len+1 );
		int tableIndex = atoi(value);
		Assert( tableIndex == lastIndex + 1);
		lastIndex = tableIndex;
	}
}

void CVPhysicsParse::ParseVehicleAxle( vehicle_axleparams_t &axle )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	memset( &axle, 0, sizeof(axle) );
	key[0] = 0;
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
			return;

		// parse subchunks
		if ( value[0] == '{' )
		{
			if ( !Q_stricmp( key, "wheel" ) )
			{
				ParseVehicleWheel( axle.wheels );
			}
			else if ( !Q_stricmp( key, "suspension" ) )
			{
				ParseVehicleSuspension( axle.suspension );
			}
			else
			{
				SkipBlock();
			}
		}
		else if ( !Q_stricmp( key, "offset" ) )
		{
			ReadVector( value, axle.offset );
		}
		else if ( !Q_stricmp( key, "wheeloffset" ) )
		{
			ReadVector( value, axle.wheelOffset );
		}
		else if ( !Q_stricmp( key, "torquefactor" ) )
		{
			axle.torqueFactor = atof( value );
		}
		else if ( !Q_stricmp( key, "brakefactor" ) )
		{
			axle.brakeFactor = atof( value );
		}
	}
}

void CVPhysicsParse::ParseVehicleWheel( vehicle_wheelparams_t &wheel )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
			return;
		
		if ( !Q_stricmp( key, "radius" ) )
		{
			wheel.radius = atof( value );
		}
		else if ( !Q_stricmp( key, "mass" ) )
		{
			wheel.mass = atof( value );
		}
		else if ( !Q_stricmp( key, "inertia" ) )
		{
			wheel.inertia = atof(value);
		}
		else if ( !Q_stricmp( key, "damping" ) )
		{
			wheel.damping = atof( value );
		}
		else if ( !Q_stricmp( key, "rotdamping" ) )
		{
			wheel.rotdamping = atof( value );
		}
		else if ( !Q_stricmp( key, "frictionscale" ) )
		{
			wheel.frictionScale = atof( value );
		}
		else if ( !Q_stricmp( key, "material" ) )
		{
			wheel.materialIndex = physprops->GetSurfaceIndex( value );
		}
		else if ( !Q_stricmp( key, "skidmaterial" ) )
		{
			wheel.skidMaterialIndex = physprops->GetSurfaceIndex( value );
		}
		else if ( !Q_stricmp( key, "brakematerial" ) )
		{
			wheel.brakeMaterialIndex = physprops->GetSurfaceIndex( value );
		}
	}
}


void CVPhysicsParse::ParseVehicleSuspension( vehicle_suspensionparams_t &suspension )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
			return;
		
		if ( !Q_stricmp( key, "springconstant" ) )
		{
			suspension.springConstant = atof( value );
		}
		else if ( !Q_stricmp( key, "springdamping" ) )
		{
			suspension.springDamping = atof( value );
		}
		else if ( !Q_stricmp( key, "stabilizerconstant" ) )
		{
			suspension.stabilizerConstant = atof( value );
		}
		else if ( !Q_stricmp( key, "springdampingcompression" ) )
		{
			suspension.springDampingCompression = atof( value );
		}
		else if ( !Q_stricmp( key, "maxbodyforce" ) )
		{
			suspension.maxBodyForce = atof( value );
		}
	}
}


void CVPhysicsParse::ParseVehicleBody( vehicle_bodyparams_t &body )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
			return;
		
		if ( !Q_stricmp( key, "massCenterOverride" ) )
		{
			ReadVector( value, body.massCenterOverride );
		}
		else if ( !Q_stricmp( key, "addgravity" ) )
		{
			body.addGravity = atof( value );
		}
		else if ( !Q_stricmp( key, "maxAngularVelocity" ) )
		{
			body.maxAngularVelocity = atof( value );
		}
		else if ( !Q_stricmp( key, "massOverride" ) )
		{
			body.massOverride = atof( value );
		}
		else if ( !Q_stricmp( key, "tiltforce" ) )
		{
			body.tiltForce = atof( value );
		}
		else if ( !Q_stricmp( key, "tiltforceheight" ) )
		{
			body.tiltForceHeight = atof( value );
		}
		else if ( !Q_stricmp( key, "countertorquefactor" ) )
		{
			body.counterTorqueFactor = atof( value );
		}
		else if ( !Q_stricmp( key, "keepuprighttorque" ) )
		{
			body.keepUprightTorque = atof( value );
		}
	}
}


void CVPhysicsParse::ParseVehicleEngineBoost( vehicle_engineparams_t &engine )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
			return;
		// parse subchunks
		if ( !Q_stricmp( key, "force" ) )
		{
			engine.boostForce = atof( value );
		}
		else if ( !Q_stricmp( key, "duration" ) )
		{
			engine.boostDuration = atof( value );
		}
		else if ( !Q_stricmp( key, "delay" ) )
		{
			engine.boostDelay = atof( value );
		}
		else if ( !Q_stricmp( key, "maxspeed" ) )
		{
			engine.boostMaxSpeed = atof( value );
		}
		else if ( !Q_stricmp( key, "torqueboost" ) )
		{
			engine.torqueBoost = atoi( value ) != 0 ? true : false;
		}

	}
}

void CVPhysicsParse::ParseVehicleEngine( vehicle_engineparams_t &engine )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
			return;
		// parse subchunks
		if ( value[0] == '{' )
		{
			if ( !Q_stricmp( key, "boost" ) )
			{
				ParseVehicleEngineBoost( engine );
			}
			else
			{
				SkipBlock();
			}
		}
		else if ( !Q_stricmp( key, "gear" ) )
		{
			// Protect against exploits/overruns
			if ( engine.gearCount < ARRAYSIZE(engine.gearRatio) )
			{
				engine.gearRatio[engine.gearCount] = atof( value );
				engine.gearCount++;
			}
			else
			{
				Assert( 0 );
			}
		}
		else if ( !Q_stricmp( key, "horsepower" ) )
		{
			engine.horsepower = atof( value );
		}
		else if ( !Q_stricmp( key, "maxSpeed" ) )
		{
			engine.maxSpeed = atof( value );
		}
		else if ( !Q_stricmp( key, "maxReverseSpeed" ) )
		{
			engine.maxRevSpeed = atof( value );
		}
		else if ( !Q_stricmp( key, "axleratio" ) )
		{
			engine.axleRatio = atof( value );
		}
		else if ( !Q_stricmp( key, "maxRPM" ) )
		{
			engine.maxRPM = atof( value );
		}
		else if ( !Q_stricmp( key, "throttleTime" ) )
		{
			engine.throttleTime = atof( value );
		}
		else if ( !Q_stricmp( key, "AutoTransmission" ) )
		{
			engine.isAutoTransmission = atoi( value ) != 0 ? true : false;
		}
		else if ( !Q_stricmp( key, "shiftUpRPM" ) )
		{
			engine.shiftUpRPM = atof( value );
		}
		else if ( !Q_stricmp( key, "shiftDownRPM" ) )
		{
			engine.shiftDownRPM = atof( value );
		}
		else if ( !Q_stricmp( key, "autobrakeSpeedGain" ) )
		{
			engine.autobrakeSpeedGain = atof( value );
		}
		else if ( !Q_stricmp( key, "autobrakeSpeedFactor" ) )
		{
			engine.autobrakeSpeedFactor = atof( value );
		}
	}
}


void CVPhysicsParse::ParseVehicleSteering( vehicle_steeringparams_t &steering )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
			return;
		// parse subchunks
		if ( !Q_stricmp( key, "degreesSlow" ) )
		{
			steering.degreesSlow = atof( value );
		}
		else if ( !Q_stricmp( key, "degreesFast" ) )
		{
			steering.degreesFast = atof( value );
		}
		else if ( !Q_stricmp( key, "degreesBoost" ) )
		{
			steering.degreesBoost = atof( value );
		}
		else if ( !Q_stricmp( key, "fastcarspeed" ) )
		{
			steering.speedFast = atof( value );
		}
		else if ( !Q_stricmp( key, "slowcarspeed" ) )
		{
			steering.speedSlow = atof( value );
		}
		else if ( !Q_stricmp( key, "slowsteeringrate" ) )
		{
			steering.steeringRateSlow = atof( value );
		}
		else if ( !Q_stricmp( key, "faststeeringrate" ) )
		{
			steering.steeringRateFast = atof( value );
		}
		else if ( !Q_stricmp( key, "steeringRestRateSlow" ) )
		{
			steering.steeringRestRateSlow = atof( value );
		}
		else if ( !Q_stricmp( key, "steeringRestRateFast" ) )
		{
			steering.steeringRestRateFast = atof( value );
		}
		else if ( !Q_stricmp( key, "throttleSteeringRestRateFactor" ) )
		{
			steering.throttleSteeringRestRateFactor = atof( value );
		}
		else if ( !Q_stricmp( key, "boostSteeringRestRateFactor" ) )
		{
			steering.boostSteeringRestRateFactor = atof( value );
		}
		else if ( !Q_stricmp( key, "boostSteeringRateFactor" ) )
		{
			steering.boostSteeringRateFactor = atof( value );
		}
		else if ( !Q_stricmp( key, "steeringExponent" ) )
		{
			steering.steeringExponent = atof( value );
		}
		else if ( !Q_stricmp( key, "turnThrottleReduceSlow" ) )
		{
			steering.turnThrottleReduceSlow = atof( value );
		}
		else if ( !Q_stricmp( key, "turnThrottleReduceFast" ) )
		{
			steering.turnThrottleReduceFast = atof( value );
		}
		else if ( !Q_stricmp( key, "brakeSteeringRateFactor" ) )
		{
			steering.brakeSteeringRateFactor = atof( value );
		}
		else if ( !Q_stricmp( key, "powerSlideAccel" ) )
		{
			steering.powerSlideAccel = atof( value );
		}
		else if ( !Q_stricmp( key, "skidallowed" ) )
		{
			steering.isSkidAllowed = atoi( value ) != 0 ? true : false;
		}
		else if ( !Q_stricmp( key, "dustcloud" ) )
		{
			steering.dustCloud = atoi( value ) != 0 ? true : false;
		}
	}
}

void CVPhysicsParse::ParseVehicle( vehicleparams_t *pVehicle, IVPhysicsKeyHandler *unknownKeyHandler )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pVehicle );
	}
	else
	{
		memset( pVehicle, 0, sizeof(*pVehicle) );
	}

	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );
		if ( key[0] == '}' )
		{
			NextBlock();
			return;
		}

		// parse subchunks
		if ( value[0] == '{' )
		{
			if ( !Q_stricmp( key, "axle" ) )
			{
				// Protect against exploits/overruns
				if ( pVehicle->axleCount < ARRAYSIZE(pVehicle->axles) )
				{
					ParseVehicleAxle( pVehicle->axles[pVehicle->axleCount] );
					pVehicle->axleCount++;
				}
				else
				{
					Assert( 0 );
				}
			}
			else if ( !Q_stricmp( key, "body" ) )
			{
				ParseVehicleBody( pVehicle->body );
			}
			else if ( !Q_stricmp( key, "engine" ) )
			{
				ParseVehicleEngine( pVehicle->engine );
			}
			else if ( !Q_stricmp( key, "steering" ) )
			{
				ParseVehicleSteering( pVehicle->steering );
			}
			else
			{
				SkipBlock();
			}
		}
		else if ( !Q_stricmp( key, "wheelsperaxle" ) )
		{
			pVehicle->wheelsPerAxle = atoi( value );
		}
	}
}

void CVPhysicsParse::ParseCustom( void *pCustom, IVPhysicsKeyHandler *unknownKeyHandler )
{
	char key[MAX_KEYVALUE], value[MAX_KEYVALUE];

	key[0] = 0;
	int indent = 0;
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pCustom );
	}

	while ( m_pText )
	{
		m_pText = ParseKeyvalue( m_pText, key, value );

		if ( m_pText )
		{
			if ( key[0] == '{' )
			{
				indent++;
			}
			else if ( value[0] == '{' )
			{
				// They've got a named block here
				// Increase our indent, and let them parse the key
				indent++;
				if ( unknownKeyHandler )
				{
					unknownKeyHandler->ParseKeyValue( pCustom, key, value );
				}
			}
			else if ( key[0] == '}' )
			{
				indent--;
				if ( indent < 0 )
				{
					NextBlock();
					return;
				}
			}
			else
			{
				if ( unknownKeyHandler )
				{
					unknownKeyHandler->ParseKeyValue( pCustom, key, value );
				}
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Packed vcollide keyvalues format & parser
//-----------------------------------------------------------------------------

enum
{
	PACKED_KV_VERSION = 0x100,
	PACKED_BLOCK_UNKNOWN = 0xFFFF,
};

enum kventrytype_t
{
	KV_VALUE = 0,
	KV_BLOCK_OPEN = 1,
	KV_BLOCK_CLOSE = 2,
};

enum parsefieldtype_t
{
	PF_NONE = 0,
	PF_INT = 1,
	PF_FLOAT = 2,
	PF_VECTOR = 3,
	PF_STRING = 4,
	PF_SHORTPAIR = 5,
	PF_VECTOR4D = 6,
};

enum parsefieldflags_t
{
	PFF_CUSTOM = 0x1,
	PFF_UNKNOWN_MASK = 0x3,
};

typedef void (*postparsefunc_t)( void *pData );

struct parsefield_t
{
	const char			*pName;
	size_t				offset;
	parsefieldtype_t	type;
	int					flags;
	int					size;
	postparsefunc_t		pPostParseFunc;
};

struct parseblock_t
{
	const char			*pName;
	const parsefield_t	*pFields;
	int					fieldCount;
};

struct packedkvheader_t
{
	int				version;
	unsigned short	kvCount;
	unsigned short	stringCount;
	unsigned short	dataSize;
	unsigned short	dataOffset;
};

struct kventry_t
{
	unsigned short	type;
	unsigned short	blockType;
	unsigned short	key;
	unsigned short	value;
};

static_assert( sizeof( packedkvheader_t ) == 12, "packedkvheader_t size mismatch" );
static_assert( sizeof( kventry_t ) == 8, "kventry_t size mismatch" );

struct collision_rules_data_t
{
	short					pair[2];
	int						selfCollisions;
	ragdollcollisionrules_t	*pRules;
};

class CCollisionRulesKeyHandler : public IVPhysicsKeyHandler
{
public:
	CCollisionRulesKeyHandler( ragdollcollisionrules_t *pRules, IVPhysicsKeyHandler *pUnknown )
		: m_pRules( pRules ), m_pUnknown( pUnknown ) {}

	void ParseKeyValue( void *pData, const char *pKey, const char *pValue ) override
	{
		if ( m_pUnknown )
		{
			m_pUnknown->ParseKeyValue( m_pRules, pKey, pValue );
		}
	}

	void SetDefaults( void *pData ) override {}

private:
	ragdollcollisionrules_t	*m_pRules;
	IVPhysicsKeyHandler		*m_pUnknown;
};

// VPHYSICS_RECONSTRUCTED: SetMassCenterPointer @ 0x000432b0.
static void SetMassCenterPointer( void *pData )
{
	solid_t *pSolid = (solid_t *)pData;
	pSolid->params.massCenterOverride = &pSolid->massCenterOverride;
}

// VPHYSICS_RECONSTRUCTED: SetSelfCollisions @ 0x000432d0.
static void SetSelfCollisions( void *pData )
{
	collision_rules_data_t *pTemp = (collision_rules_data_t *)pData;
	if ( pTemp->pRules )
	{
		pTemp->pRules->bSelfCollisions = pTemp->selfCollisions;
	}
}

// VPHYSICS_RECONSTRUCTED: SetCollisionPair @ 0x000432f0.
// Native port adds null collision-set and 32-row bounds checks.
static void SetCollisionPair( void *pData )
{
	collision_rules_data_t *pTemp = (collision_rules_data_t *)pData;
	if ( pTemp->pRules && pTemp->pRules->bSelfCollisions && pTemp->pRules->pCollisionSet )
	{
		if ( pTemp->pair[0] >= 0 && pTemp->pair[0] < 32 && pTemp->pair[1] >= 0 && pTemp->pair[1] < 32 )
		{
			pTemp->pRules->pCollisionSet->EnableCollisions( pTemp->pair[0], pTemp->pair[1] );
		}
	}
}

// VPHYSICS_RECONSTRUCTED: _g_SolidBlock @ 0x0012c630 (init @ 0x000453d0).
static const parsefield_t g_SolidBlock[] =
{
	{ "index",              offsetof( solid_t, index ),                  PF_INT,    0,          sizeof( int ),                       NULL },
	{ "contents",           offsetof( solid_t, contents ),               PF_INT,    0,          sizeof( int ),                       NULL },
	{ "name",               offsetof( solid_t, name ),                   PF_STRING, 0,          sizeof( ((solid_t *)0)->name ),        NULL },
	{ "parent",             offsetof( solid_t, parent ),                 PF_STRING, 0,          sizeof( ((solid_t *)0)->parent ),      NULL },
	{ "mass",               offsetof( solid_t, params.mass ),            PF_FLOAT,  0,          sizeof( float ),                     NULL },
	{ "surfaceprop",        offsetof( solid_t, surfaceprop ),            PF_STRING, 0,          sizeof( ((solid_t *)0)->surfaceprop ), NULL },
	{ "massCenterOverride", offsetof( solid_t, massCenterOverride ),     PF_VECTOR, 0,          sizeof( Vector ),                    SetMassCenterPointer },
	{ "damping",            offsetof( solid_t, params.damping ),         PF_FLOAT,  0,          sizeof( float ),                     NULL },
	{ "rotdamping",         offsetof( solid_t, params.rotdamping ),      PF_FLOAT,  0,          sizeof( float ),                     NULL },
	{ "drag",               offsetof( solid_t, params.dragCoefficient ), PF_FLOAT,  0,          sizeof( float ),                     NULL },
	{ "rollingdrag",        0,                                           PF_FLOAT,  PFF_CUSTOM, 0,                                   NULL },
	{ "inertia",            offsetof( solid_t, params.inertia ),         PF_FLOAT,  0,          sizeof( float ),                     NULL },
	{ "rotInertiaLimit",    offsetof( solid_t, params.rotInertiaLimit ), PF_FLOAT,  0,          sizeof( float ),                     NULL },
	{ "volume",             offsetof( solid_t, params.volume ),          PF_FLOAT,  0,          sizeof( float ),                     NULL },
};

// VPHYSICS_RECONSTRUCTED: _g_FluidBlock @ 0x0012c780 (init @ 0x000453d0).
static const parsefield_t g_FluidBlock[] =
{
	{ "index",           offsetof( fluid_t, index ),                  PF_INT,      0, sizeof( int ),                       NULL },
	{ "surfaceprop",     offsetof( fluid_t, surfaceprop ),            PF_STRING,   0, sizeof( ((fluid_t *)0)->surfaceprop ), NULL },
	{ "damping",         offsetof( fluid_t, params.damping ),         PF_FLOAT,    0, sizeof( float ),                     NULL },
	{ "surfaceplane",    offsetof( fluid_t, params.surfacePlane ),    PF_VECTOR4D, 0, sizeof( Vector4D ),                  NULL },
	{ "currentvelocity", offsetof( fluid_t, params.currentVelocity ), PF_VECTOR,   0, sizeof( Vector ),                    NULL },
	{ "contents",        offsetof( fluid_t, params.contents ),        PF_INT,      0, sizeof( int ),                       NULL },
};

// VPHYSICS_RECONSTRUCTED: _g_RagdollConstraintBlock @ 0x0012c810 (init @ 0x000453d0).
static const parsefield_t g_RagdollConstraintBlock[] =
{
	{ "parent",    offsetof( constraint_ragdollparams_t, parentIndex ),         PF_INT,   0, sizeof( int ),   NULL },
	{ "child",     offsetof( constraint_ragdollparams_t, childIndex ),          PF_INT,   0, sizeof( int ),   NULL },
	{ "xmin",      offsetof( constraint_ragdollparams_t, axes[0].minRotation ), PF_FLOAT, 0, sizeof( float ), NULL },
	{ "xmax",      offsetof( constraint_ragdollparams_t, axes[0].maxRotation ), PF_FLOAT, 0, sizeof( float ), NULL },
	{ "xfriction", offsetof( constraint_ragdollparams_t, axes[0].torque ),      PF_FLOAT, 0, sizeof( float ), NULL },
	{ "ymin",      offsetof( constraint_ragdollparams_t, axes[1].minRotation ), PF_FLOAT, 0, sizeof( float ), NULL },
	{ "ymax",      offsetof( constraint_ragdollparams_t, axes[1].maxRotation ), PF_FLOAT, 0, sizeof( float ), NULL },
	{ "yfriction", offsetof( constraint_ragdollparams_t, axes[1].torque ),      PF_FLOAT, 0, sizeof( float ), NULL },
	{ "zmin",      offsetof( constraint_ragdollparams_t, axes[2].minRotation ), PF_FLOAT, 0, sizeof( float ), NULL },
	{ "zmax",      offsetof( constraint_ragdollparams_t, axes[2].maxRotation ), PF_FLOAT, 0, sizeof( float ), NULL },
	{ "zfriction", offsetof( constraint_ragdollparams_t, axes[2].torque ),      PF_FLOAT, 0, sizeof( float ), NULL },
};

// VPHYSICS_RECONSTRUCTED: _g_RagdollAnimatedFrictionBlock @ 0x0012c918 (init @ 0x000453d0).
static const parsefield_t g_RagdollAnimatedFrictionBlock[] =
{
	{ "animfrictionmin",      offsetof( ragdollanimatedfriction_t, minFriction ), PF_FLOAT, 0, sizeof( float ), NULL },
	{ "animfrictionmax",      offsetof( ragdollanimatedfriction_t, maxFriction ), PF_FLOAT, 0, sizeof( float ), NULL },
	{ "animfrictiontimein",   offsetof( ragdollanimatedfriction_t, timeIn ),      PF_FLOAT, 0, sizeof( float ), NULL },
	{ "animfrictiontimeout",  offsetof( ragdollanimatedfriction_t, timeOut ),     PF_FLOAT, 0, sizeof( float ), NULL },
	{ "animfrictiontimehold", offsetof( ragdollanimatedfriction_t, timeHold ),    PF_FLOAT, 0, sizeof( float ), NULL },
};

// VPHYSICS_RECONSTRUCTED: _g_CollisionRulesBlock @ 0x0012c990 (init @ 0x000453d0).
static const parsefield_t g_CollisionRulesBlock[] =
{
	{ "selfcollisions", offsetof( collision_rules_data_t, selfCollisions ), PF_INT,       0, sizeof( int ),      SetSelfCollisions },
	{ "collisionpair",  offsetof( collision_rules_data_t, pair ),           PF_SHORTPAIR, 0, sizeof( short[2] ), SetCollisionPair },
};

// VPHYSICS_RECONSTRUCTED: _g_ParseBlocks @ 0x00120b84.
static const parseblock_t g_ParseBlocks[] =
{
	{ "solid",             g_SolidBlock,                   ARRAYSIZE( g_SolidBlock ) },
	{ "fluid",             g_FluidBlock,                   ARRAYSIZE( g_FluidBlock ) },
	{ "ragdollconstraint", g_RagdollConstraintBlock,       ARRAYSIZE( g_RagdollConstraintBlock ) },
	{ "animatedfriction",  g_RagdollAnimatedFrictionBlock, ARRAYSIZE( g_RagdollAnimatedFrictionBlock ) },
	{ "collisionrules",    g_CollisionRulesBlock,          ARRAYSIZE( g_CollisionRulesBlock ) },
	{ "staticsolid",       g_SolidBlock,                   ARRAYSIZE( g_SolidBlock ) },
};

static const char *NextToken( char *pToken, size_t maxLen, const char *pStr, char sep )
{
	if ( maxLen == 0 )
		return NULL;
	if ( !pStr || !*pStr )
	{
		pToken[0] = 0;
		return NULL;
	}

	size_t out = 0;
	while ( *pStr && *pStr != sep && out + 1 < maxLen )
	{
		pToken[out++] = *pStr++;
	}
	pToken[out] = 0;
	if ( *pStr )
		++pStr;
	return pStr;
}

// VPHYSICS_RECONSTRUCTED: CStringTable::AddString @ 0x00043330.
class CStringTable
{
public:
	CStringTable() : m_bOverflow( false ) {}

	unsigned short AddString( const char *pString )
	{
		for ( int i = 0; i < m_offsets.Count(); i++ )
		{
			if ( !V_stricmp( &m_strings[m_offsets[i]], pString ) )
				return (unsigned short)i;
		}

		int len = V_strlen( pString );
		if ( m_offsets.Count() >= 0xFFFF || m_strings.Count() > 0xFFFF || m_strings.Count() + len + 1 > 0x10000 )
		{
			m_bOverflow = true;
			return 0;
		}

		unsigned short offset = (unsigned short)m_strings.Count();
		m_offsets.AddToTail( offset );
		int start = m_strings.AddMultipleToTail( len + 1 );
		for ( int i = 0; i <= len; i++ )
		{
			m_strings[start + i] = (char)tolower( (unsigned char)pString[i] );
		}
		return (unsigned short)( m_offsets.Count() - 1 );
	}

	bool HasOverflowed() const { return m_bOverflow; }

	CUtlVector<unsigned short>	m_offsets;
	CUtlVector<char>			m_strings;

private:
	bool						m_bOverflow;
};

// VPHYSICS_RECONSTRUCTED: CVPhysicsPackedParser @ 0x00043450..0x00043eda.
class CVPhysicsPackedParser : public IVPhysicsKeyParser
{
public:
	explicit CVPhysicsPackedParser( const char *pKeyData );
	~CVPhysicsPackedParser() override {}

	const char *GetCurrentBlockName( void ) override;
	bool		Finished( void ) override;
	void		ParseSolid( solid_t *pSolid, IVPhysicsKeyHandler *unknownKeyHandler ) override;
	void		ParseFluid( fluid_t *pFluid, IVPhysicsKeyHandler *unknownKeyHandler ) override;
	void		ParseRagdollConstraint( constraint_ragdollparams_t *pConstraint, IVPhysicsKeyHandler *unknownKeyHandler ) override;
	void		ParseSurfaceTable( int *table, IVPhysicsKeyHandler *unknownKeyHandler ) override;
	void		ParseCustom( void *pCustom, IVPhysicsKeyHandler *unknownKeyHandler ) override;
	void		ParseVehicle( vehicleparams_t *pVehicle, IVPhysicsKeyHandler *unknownKeyHandler ) override;
	void		SkipBlock( void ) override;
	void		ParseCollisionRules( ragdollcollisionrules_t *pRules, IVPhysicsKeyHandler *unknownKeyHandler ) override;
	void		ParseRagdollAnimatedFriction( ragdollanimatedfriction_t *pFriction, IVPhysicsKeyHandler *unknownKeyHandler ) override;

private:
	void		NextBlock( void );
	const char *GetString( unsigned short index ) const { return m_pStringData + m_pStringOffsets[index]; }
	const char *GetDataPtr( unsigned short byteOffset ) const { return (const char *)m_pHeader + m_pHeader->dataOffset + byteOffset; }
	const char *GetKeyName( const kventry_t &entry ) const;
	void		ParseFields( unsigned char *pOutput, const parsefield_t *pFields, int fieldCount, IVPhysicsKeyHandler *unknownKeyHandler );

	const packedkvheader_t	*m_pHeader;
	const kventry_t			*m_pEntries;
	const unsigned short	*m_pStringOffsets;
	const char				*m_pStringData;
	int						m_currentIndex;
	int						m_currentBlock;
};

CVPhysicsPackedParser::CVPhysicsPackedParser( const char *pKeyData )
{
	m_currentIndex = 0;
	m_currentBlock = -1;
	m_pHeader = (const packedkvheader_t *)pKeyData;
	if ( !m_pHeader )
	{
		m_pEntries = NULL;
		m_pStringOffsets = NULL;
		m_pStringData = NULL;
		return;
	}

	m_pEntries = (const kventry_t *)( m_pHeader + 1 );
	m_pStringOffsets = (const unsigned short *)( m_pEntries + m_pHeader->kvCount );
	m_pStringData = (const char *)( m_pStringOffsets + m_pHeader->stringCount );
	if ( m_pHeader->version != PACKED_KV_VERSION )
	{
		Error( "Bad packed vcollide!\n" );
	}
	NextBlock();
}

void CVPhysicsPackedParser::NextBlock( void )
{
	if ( !m_pHeader )
		return;

	while ( m_currentIndex < m_pHeader->kvCount )
	{
		if ( m_pEntries[m_currentIndex].type == KV_BLOCK_OPEN )
		{
			m_currentBlock = m_currentIndex;
			m_currentIndex++;
			return;
		}
		m_currentIndex++;
	}
}

const char *CVPhysicsPackedParser::GetKeyName( const kventry_t &entry ) const
{
	if ( entry.blockType < ARRAYSIZE( g_ParseBlocks ) )
	{
		if ( entry.type == KV_VALUE )
			return g_ParseBlocks[entry.blockType].pFields[entry.key].pName;
		return g_ParseBlocks[entry.blockType].pName;
	}
	return GetString( entry.key );
}

// VPHYSICS_RECONSTRUCTED: CVPhysicsPackedParser::GetCurrentBlockName @ 0x000436c0.
const char *CVPhysicsPackedParser::GetCurrentBlockName( void )
{
	if ( Finished() || m_currentBlock < 0 )
		return NULL;
	return GetKeyName( m_pEntries[m_currentBlock] );
}

// VPHYSICS_RECONSTRUCTED: CVPhysicsPackedParser::Finished @ 0x00043720.
bool CVPhysicsPackedParser::Finished( void )
{
	if ( !m_pHeader )
		return true;
	return m_currentIndex >= m_pHeader->kvCount;
}

// VPHYSICS_RECONSTRUCTED: CVPhysicsPackedParser::ParseFields @ 0x00043450.
void CVPhysicsPackedParser::ParseFields( unsigned char *pOutput, const parsefield_t *pFields, int fieldCount, IVPhysicsKeyHandler *unknownKeyHandler )
{
	if ( !m_pHeader )
		return;

	while ( m_currentIndex < m_pHeader->kvCount )
	{
		const kventry_t &entry = m_pEntries[m_currentIndex];
		if ( entry.type == KV_BLOCK_CLOSE )
		{
			m_currentIndex++;
			NextBlock();
			return;
		}

		if ( entry.type == KV_VALUE )
		{
			if ( entry.blockType < ARRAYSIZE( g_ParseBlocks ) &&
				 g_ParseBlocks[entry.blockType].pFields == pFields &&
				 entry.key < fieldCount )
			{
				const parsefield_t &field = pFields[entry.key];
				if ( field.flags & PFF_UNKNOWN_MASK )
				{
					if ( unknownKeyHandler )
					{
						unknownKeyHandler->ParseKeyValue( pOutput, field.pName, GetString( entry.value ) );
					}
				}
				else
				{
					switch ( field.type )
					{
					case PF_INT:
						memcpy( pOutput + field.offset, GetDataPtr( entry.value ), sizeof( int ) );
						break;
					case PF_FLOAT:
						memcpy( pOutput + field.offset, GetDataPtr( entry.value ), sizeof( float ) );
						break;
					case PF_VECTOR:
						memcpy( pOutput + field.offset, GetDataPtr( entry.value ), sizeof( float ) * 3 );
						break;
					case PF_STRING:
						V_strncpy( (char *)( pOutput + field.offset ), GetString( entry.value ), field.size );
						break;
					case PF_SHORTPAIR:
						memcpy( pOutput + field.offset, GetDataPtr( entry.value ), sizeof( short ) * 2 );
						break;
					case PF_VECTOR4D:
						memcpy( pOutput + field.offset, GetDataPtr( entry.value ), sizeof( float ) * 4 );
						break;
					default:
						break;
					}

					if ( field.pPostParseFunc )
					{
						field.pPostParseFunc( pOutput );
					}
				}
			}
			else if ( entry.blockType >= ARRAYSIZE( g_ParseBlocks ) && unknownKeyHandler )
			{
				const char *pKey = GetKeyName( entry );
				const char *pVal = GetString( entry.value );
				unknownKeyHandler->ParseKeyValue( pOutput, pKey, pVal );
			}
		}

		m_currentIndex++;
	}
}

// VPHYSICS_RECONSTRUCTED: CVPhysicsPackedParser::ParseSolid @ 0x00043740.
void CVPhysicsPackedParser::ParseSolid( solid_t *pSolid, IVPhysicsKeyHandler *unknownKeyHandler )
{
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pSolid );
	}
	else
	{
		memset( pSolid, 0, sizeof( *pSolid ) );
	}

	pSolid->params.enableCollisions = false;
	ParseFields( (unsigned char *)pSolid, g_SolidBlock, ARRAYSIZE( g_SolidBlock ), unknownKeyHandler );
}

// VPHYSICS_RECONSTRUCTED: CVPhysicsPackedParser::ParseFluid @ 0x000437a0.
void CVPhysicsPackedParser::ParseFluid( fluid_t *pFluid, IVPhysicsKeyHandler *unknownKeyHandler )
{
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pFluid );
	}
	else
	{
		memset( pFluid, 0, sizeof( *pFluid ) );
	}

	ParseFields( (unsigned char *)pFluid, g_FluidBlock, ARRAYSIZE( g_FluidBlock ), unknownKeyHandler );
}

// VPHYSICS_RECONSTRUCTED: CVPhysicsPackedParser::ParseRagdollConstraint @ 0x00043800.
void CVPhysicsPackedParser::ParseRagdollConstraint( constraint_ragdollparams_t *pConstraint, IVPhysicsKeyHandler *unknownKeyHandler )
{
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pConstraint );
	}
	else
	{
		memset( pConstraint, 0, sizeof( *pConstraint ) );
		pConstraint->childIndex = -1;
		pConstraint->parentIndex = -1;
	}

	pConstraint->useClockwiseRotations = true;
	ParseFields( (unsigned char *)pConstraint, g_RagdollConstraintBlock, ARRAYSIZE( g_RagdollConstraintBlock ), unknownKeyHandler );
}

// VPHYSICS_RECONSTRUCTED: CVPhysicsPackedParser::ParseSurfaceTable @ 0x00043870.
void CVPhysicsPackedParser::ParseSurfaceTable( int *table, IVPhysicsKeyHandler *unknownKeyHandler )
{
	if ( !m_pHeader )
		return;

	while ( m_currentIndex < m_pHeader->kvCount )
	{
		const kventry_t &entry = m_pEntries[m_currentIndex];
		if ( entry.type == KV_BLOCK_CLOSE )
		{
			m_currentIndex++;
			NextBlock();
			return;
		}

		if ( entry.type == KV_VALUE )
		{
			const char *pKey = GetKeyName( entry );
			int propIndex = physprops->GetSurfaceIndex( pKey );
			int tableIndex = atoi( GetString( entry.value ) );
			if ( tableIndex >= 0 && tableIndex < 128 )
			{
				table[tableIndex] = propIndex;
			}
		}

		m_currentIndex++;
	}
}

// VPHYSICS_RECONSTRUCTED: CVPhysicsPackedParser::ParseCustom @ 0x00043970.
void CVPhysicsPackedParser::ParseCustom( void *pCustom, IVPhysicsKeyHandler *unknownKeyHandler )
{
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pCustom );
	}

	if ( !m_pHeader )
		return;

	int indent = 0;
	char tmpBuf[512];
	while ( m_currentIndex < m_pHeader->kvCount )
	{
		const kventry_t &entry = m_pEntries[m_currentIndex];
		if ( entry.type == KV_BLOCK_CLOSE )
		{
			if ( indent <= 0 )
			{
				m_currentIndex++;
				NextBlock();
				return;
			}
			indent--;
		}
		else if ( entry.type == KV_BLOCK_OPEN )
		{
			indent++;
			if ( unknownKeyHandler )
			{
				unknownKeyHandler->ParseKeyValue( pCustom, GetKeyName( entry ), "{" );
			}
		}
		else if ( entry.type == KV_VALUE )
		{
			if ( unknownKeyHandler )
			{
				const char *pVal = NULL;
				if ( entry.blockType < ARRAYSIZE( g_ParseBlocks ) )
				{
					const parsefield_t &field = g_ParseBlocks[entry.blockType].pFields[entry.key];
					if ( !( field.flags & PFF_UNKNOWN_MASK ) )
					{
						switch ( field.type )
						{
						case PF_INT:
							{
								int v = 0;
								memcpy( &v, GetDataPtr( entry.value ), sizeof( v ) );
								V_snprintf( tmpBuf, sizeof( tmpBuf ), "%d", v );
								pVal = tmpBuf;
							}
							break;
						case PF_FLOAT:
							{
								float v = 0.0f;
								memcpy( &v, GetDataPtr( entry.value ), sizeof( v ) );
								V_snprintf( tmpBuf, sizeof( tmpBuf ), "%f", v );
								pVal = tmpBuf;
							}
							break;
						case PF_VECTOR:
							{
								float v[3] = {};
								memcpy( v, GetDataPtr( entry.value ), sizeof( v ) );
								V_snprintf( tmpBuf, sizeof( tmpBuf ), "%f %f %f ", v[0], v[1], v[2] );
								pVal = tmpBuf;
							}
							break;
						case PF_STRING:
							pVal = GetString( entry.value );
							break;
						case PF_SHORTPAIR:
							{
								short v[2] = {};
								memcpy( v, GetDataPtr( entry.value ), sizeof( v ) );
								V_snprintf( tmpBuf, sizeof( tmpBuf ), "%d,%d", v[0], v[1] );
								pVal = tmpBuf;
							}
							break;
						case PF_VECTOR4D:
							{
								float v[4] = {};
								memcpy( v, GetDataPtr( entry.value ), sizeof( v ) );
								V_snprintf( tmpBuf, sizeof( tmpBuf ), "%f %f %f %f ", v[0], v[1], v[2], v[3] );
								pVal = tmpBuf;
							}
							break;
						default:
							break;
						}
					}
				}
				if ( !pVal )
				{
					pVal = GetString( entry.value );
				}
				unknownKeyHandler->ParseKeyValue( pCustom, GetKeyName( entry ), pVal );
			}
		}

		m_currentIndex++;
	}
}

// VPHYSICS_RECONSTRUCTED: CVPhysicsPackedParser::ParseVehicle @ 0x00043dd0.
void CVPhysicsPackedParser::ParseVehicle( vehicleparams_t *pVehicle, IVPhysicsKeyHandler *unknownKeyHandler )
{
}

// VPHYSICS_RECONSTRUCTED: CVPhysicsPackedParser::ParseCollisionRules @ 0x00043de0.
void CVPhysicsPackedParser::ParseCollisionRules( ragdollcollisionrules_t *pRules, IVPhysicsKeyHandler *unknownKeyHandler )
{
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pRules );
	}

	collision_rules_data_t temp = {};
	temp.pRules = pRules;
	CCollisionRulesKeyHandler handler( pRules, unknownKeyHandler );
	ParseFields( (unsigned char *)&temp, g_CollisionRulesBlock, ARRAYSIZE( g_CollisionRulesBlock ), unknownKeyHandler ? &handler : NULL );
}

// VPHYSICS_RECONSTRUCTED: CVPhysicsPackedParser::ParseRagdollAnimatedFriction @ 0x00043e40.
void CVPhysicsPackedParser::ParseRagdollAnimatedFriction( ragdollanimatedfriction_t *pFriction, IVPhysicsKeyHandler *unknownKeyHandler )
{
	if ( unknownKeyHandler )
	{
		unknownKeyHandler->SetDefaults( pFriction );
	}
	else
	{
		memset( pFriction, 0, sizeof( *pFriction ) );
	}

	ParseFields( (unsigned char *)pFriction, g_RagdollAnimatedFrictionBlock, ARRAYSIZE( g_RagdollAnimatedFrictionBlock ), unknownKeyHandler );
}

// VPHYSICS_RECONSTRUCTED: CVPhysicsPackedParser::SkipBlock @ 0x00043ea0.
// Uses ParseCustom(NULL, NULL) so nested custom sub-blocks are skipped cleanly like CVPhysicsParse.
void CVPhysicsPackedParser::SkipBlock( void )
{
	ParseCustom( NULL, NULL );
}

// VPHYSICS_RECONSTRUCTED: CreateVPhysicsKeyParser @ 0x00043ee0.
IVPhysicsKeyParser *CreateVPhysicsKeyParser( const char *pKeyData, bool isPacked )
{
	if ( isPacked )
	{
		return new CVPhysicsPackedParser( pKeyData );
	}
	return new CVPhysicsParse( pKeyData );
}

// VPHYSICS_RECONSTRUCTED: DestroyVPhysicsKeyParser @ 0x00044090.
void DestroyVPhysicsKeyParser( IVPhysicsKeyParser *pParser )
{
	delete pParser;
}

// VPHYSICS_RECONSTRUCTED: PackVCollideText @ 0x000440b0.
// Returns NULL if the packed representation would exceed 16-bit header/descSize limits.
char *PackVCollideText( const char *pTextIn, int sizeIn, int *pSizeOut )
{
	CUtlVector<kventry_t> kvList;
	CStringTable stringTable;
	CUtlVector<uint32> dataList;
	CUtlVector<int> blockStack;
	blockStack.AddToTail( PACKED_BLOCK_UNKNOWN );

	CUtlVector<char> nullTermCopy;
	const char *pText = NULL;
	if ( pTextIn && sizeIn > 0 )
	{
		if ( pTextIn[sizeIn - 1] != '\0' )
		{
			nullTermCopy.SetCount( sizeIn + 1 );
			memcpy( nullTermCopy.Base(), pTextIn, sizeIn );
			nullTermCopy[sizeIn] = '\0';
			pText = nullTermCopy.Base();
		}
		else
		{
			pText = pTextIn;
		}
	}

	char key[MAX_KEYVALUE];
	char value[MAX_KEYVALUE];
	key[0] = 0;

	while ( pText )
	{
		key[0] = 0;
		value[0] = 0;
		pText = ParseKeyvalue( pText, key, value );

		if ( key[0] == '}' )
		{
			kventry_t entry;
			entry.type = KV_BLOCK_CLOSE;
			entry.blockType = (unsigned short)blockStack.Tail();
			entry.key = 0;
			entry.value = 0;
			kvList.AddToTail( entry );

			if ( blockStack.Count() <= 1 )
				break;
			blockStack.Remove( blockStack.Count() - 1 );
			continue;
		}

		if ( value[0] == '{' )
		{
			int blockIndex = PACKED_BLOCK_UNKNOWN;
			for ( int i = 0; i < ARRAYSIZE( g_ParseBlocks ); i++ )
			{
				if ( !V_stricmp( key, g_ParseBlocks[i].pName ) )
				{
					blockIndex = i;
					break;
				}
			}

			blockStack.AddToTail( blockIndex );

			kventry_t entry;
			entry.type = KV_BLOCK_OPEN;
			entry.blockType = (unsigned short)blockIndex;
			entry.key = ( blockIndex == PACKED_BLOCK_UNKNOWN ) ? stringTable.AddString( key ) : 0;
			entry.value = 0;
			kvList.AddToTail( entry );
			continue;
		}

		if ( key[0] == '\0' )
			continue;

		int curBlock = blockStack.Tail();
		int matchedField = -1;
		if ( curBlock < ARRAYSIZE( g_ParseBlocks ) )
		{
			const parseblock_t &block = g_ParseBlocks[curBlock];
			for ( int f = 0; f < block.fieldCount; f++ )
			{
				if ( !V_stricmp( key, block.pFields[f].pName ) )
				{
					matchedField = f;
					break;
				}
			}
		}

		kventry_t entry;
		entry.type = KV_VALUE;

		if ( matchedField >= 0 )
		{
			const parsefield_t &field = g_ParseBlocks[curBlock].pFields[matchedField];
			entry.blockType = (unsigned short)curBlock;
			entry.key = (unsigned short)matchedField;

			if ( ( field.flags & PFF_UNKNOWN_MASK ) || field.type == PF_STRING ||
				 field.type < PF_INT || field.type > PF_VECTOR4D )
			{
				entry.value = stringTable.AddString( value );
			}
			else
			{
				uint32 words[4] = {};
				int wordCount = 0;
				switch ( field.type )
				{
				case PF_INT:
					{
						int v = atoi( value );
						memcpy( &words[0], &v, sizeof( v ) );
						wordCount = 1;
					}
					break;
				case PF_FLOAT:
					{
						float v = (float)atof( value );
						memcpy( &words[0], &v, sizeof( v ) );
						wordCount = 1;
					}
					break;
				case PF_VECTOR:
					{
						float v[3] = {};
						sscanf( value, "%f %f %f", &v[0], &v[1], &v[2] );
						memcpy( words, v, sizeof( v ) );
						wordCount = 3;
					}
					break;
				case PF_SHORTPAIR:
					{
						char token[256];
						const char *p = NextToken( token, sizeof( token ), value, ',' );
						short pair[2];
						pair[0] = (short)atoi( token );
						NextToken( token, sizeof( token ), p, ',' );
						pair[1] = (short)atoi( token );
						memcpy( &words[0], pair, sizeof( pair ) );
						wordCount = 1;
					}
					break;
				case PF_VECTOR4D:
					{
						float v[4] = {};
						sscanf( value, "%f %f %f %f", &v[0], &v[1], &v[2], &v[3] );
						memcpy( words, v, sizeof( v ) );
						wordCount = 4;
					}
					break;
				default:
					break;
				}

				int dataIndex = -1;
				if ( wordCount == 1 )
				{
					for ( int i = 0; i < dataList.Count(); i++ )
					{
						if ( dataList[i] == words[0] )
						{
							dataIndex = i;
							break;
						}
					}
				}
				if ( dataIndex < 0 )
				{
					dataIndex = dataList.Count();
					for ( int i = 0; i < wordCount; i++ )
					{
						dataList.AddToTail( words[i] );
					}
				}

				if ( dataIndex * (int)sizeof( uint32 ) > 0xFFFF )
				{
					if ( pSizeOut )
						*pSizeOut = 0;
					return NULL;
				}
				entry.value = (unsigned short)( dataIndex * sizeof( uint32 ) );
			}
		}
		else
		{
			entry.blockType = PACKED_BLOCK_UNKNOWN;
			entry.key = stringTable.AddString( key );
			entry.value = stringTable.AddString( value );
		}

		kvList.AddToTail( entry );

		if ( stringTable.HasOverflowed() )
		{
			if ( pSizeOut )
				*pSizeOut = 0;
			return NULL;
		}
	}

	int kvCount = kvList.Count();
	int stringCount = stringTable.m_offsets.Count();
	int stringBytes = stringTable.m_strings.Count();
	int dataOffset = (int)sizeof( packedkvheader_t ) + kvCount * (int)sizeof( kventry_t ) + stringCount * (int)sizeof( unsigned short ) + stringBytes;
	if ( dataOffset & 3 )
	{
		dataOffset += 4 - ( dataOffset & 3 );
	}
	int dataSize = dataList.Count() * (int)sizeof( uint32 );
	int totalSize = dataOffset + dataSize;

	if ( stringTable.HasOverflowed() || kvCount > 0xFFFF || stringCount > 0xFFFF ||
		 dataOffset > 0xFFFF || dataSize > 0xFFFF || totalSize > 0xFFFF )
	{
		if ( pSizeOut )
			*pSizeOut = 0;
		return NULL;
	}

	char *pOut = new char[totalSize];
	memset( pOut, 0, totalSize );

	packedkvheader_t *pHeader = (packedkvheader_t *)pOut;
	pHeader->version = PACKED_KV_VERSION;
	pHeader->kvCount = (unsigned short)kvCount;
	pHeader->stringCount = (unsigned short)stringCount;
	pHeader->dataSize = (unsigned short)dataSize;
	pHeader->dataOffset = (unsigned short)dataOffset;

	char *pCursor = pOut + sizeof( packedkvheader_t );
	if ( kvCount > 0 )
	{
		V_memcpy( pCursor, kvList.Base(), kvCount * sizeof( kventry_t ) );
		pCursor += kvCount * sizeof( kventry_t );
	}
	if ( stringCount > 0 )
	{
		V_memcpy( pCursor, stringTable.m_offsets.Base(), stringCount * sizeof( unsigned short ) );
		pCursor += stringCount * sizeof( unsigned short );
	}
	if ( stringBytes > 0 )
	{
		V_memcpy( pCursor, stringTable.m_strings.Base(), stringBytes );
	}
	if ( dataSize > 0 )
	{
		V_memcpy( pOut + dataOffset, dataList.Base(), dataSize );
	}

	if ( pSizeOut )
	{
		*pSizeOut = totalSize;
	}
	return pOut;
}

//-----------------------------------------------------------------------------
// Helper functions for parsing script file
//-----------------------------------------------------------------------------

const char *ParseKeyvalue( const char *pBuffer, char (&key)[MAX_KEYVALUE], char (&value)[MAX_KEYVALUE] )
{
	// Make sure value is always null-terminated.
	value[0] = 0;

	pBuffer = ParseFile( pBuffer, key, NULL );

	// no value on a close brace
	if ( key[0] == '}' && key[1] == 0 )
	{
		value[0] = 0;
		return pBuffer;
	}

	Q_strlower( key );
	
	pBuffer = ParseFile( pBuffer, value, NULL );

	Q_strlower( value );

	return pBuffer;
}
