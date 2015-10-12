#ifndef C_ASW_PLAYER_H
#define C_ASW_PLAYER_H
#ifdef _WIN32
#pragma once
#endif

#include "asw_player_shared.h"
#include "asw_playeranimstate.h"
#include "c_baseplayer.h"
#include "asw_shareddefs.h"
#include "c_asw_playerlocaldata.h"
#include "baseparticleentity.h"
#include "asw_info_message_shared.h"
#include <vgui_controls/PHandle.h>
#include "steam/ISteamUserItems.h"
#include "steam/steam_api.h"

class C_ASW_Game_Resource;

namespace vgui
{
	class Frame;
};

class C_ASW_Marine;
class IASW_Client_Vehicle;
class C_ASW_PointCamera;
class C_ASW_Voting_Missions;
class C_ASW_Marine_Resource;
class C_EnvAmbientLight;
class C_ASW_Item_Store;

class C_ASW_Player : public C_BasePlayer, public IASWPlayerAnimStateHelpers
{
public:
	DECLARE_CLASS( C_ASW_Player, C_BasePlayer );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();
	DECLARE_INTERPOLATION();

	C_ASW_Player();
	virtual ~C_ASW_Player();
	virtual void Precache();
	virtual void UpdateOnRemove();

	static C_ASW_Player* GetLocalASWPlayer( int nSlot = -1 );

	virtual const QAngle& GetRenderAngles();
	virtual void UpdateClientSideAnimation();
	virtual void PostDataUpdate( DataUpdateType_t updateType );
	void DriveMarineMovement( CUserCmd *ucmd, IMoveHelper *moveHelper );
	virtual void AvoidPhysicsProps( CUserCmd *pCmd );
	virtual Vector EyePosition(void);
	virtual Vector	EarPosition( void ) const;
	Vector m_vecLastMarineOrigin; 	// remember last known position to keep camera there when gibbing	
	virtual void SmoothCameraZ(Vector &CameraPos);		// smooth the Z motion of the camera;
	virtual void SmoothCameraYaw(float &yaw);	// smooth the yaw angle of the camera when controlling a vehicle
	virtual bool SmoothMarineChangeCamera(Vector &CameraPos);	// slide the camera from one marine to another when we change
	virtual float ASW_ClampYaw( float yawSpeedPerSec, float current, float target, float time );		
	void SmoothAimingFloorZ(float &FloorZ);
	virtual const QAngle& GetPunchAngle() { return vec3_angle; }
	virtual fogparams_t		*GetFogParams( void );
	virtual bool ShouldRegenerateOriginFromCellBits() const;

	virtual int GetHealth() const;

	float m_fLastFloorZ;
	CHandle<C_ASW_Marine> m_hLastMarine;
	CHandle<C_ASW_Marine> m_hLastTurningMarine;	
	CHandle<C_ASW_Marine> m_hLastAimingFloorZMarine;
	float m_fLastVehicleYaw;
	bool m_bLastInVehicle;
	float m_fMarineChangeSmooth;
	Vector m_vecMarineChangeCameraPos;
	float m_fCameraShiftFraction;	// stores the last camera fraction calculated when we had a marine

	// Camera data.
	int m_nLastCameraFrame;
	Vector m_vecLastCameraPosition;
	QAngle m_angLastCamera;
	
	// briefing
	void LaunchBriefingFrame();
	void LaunchCampaignFrame();
	void LaunchOutroFrame();
	void LaunchMissionCompleteFrame(bool bSuccess);
	void CloseBriefingFrame();
	void LaunchMissionGridFrame();
	
	// contacting the server for briefing stuff
	void StartReady();	// player is ready to start the mission
	void StartReady( bool bReady );

	// campaign
	virtual void CampaignLaunchMission(int iTargetMission);
	virtual void NextCampaignMission(int iTargetMission);
	virtual void CampaignSaveAndShow();
	void LaunchCredits();
	void LaunchCainMail();	// cain mail message to show in outro

	virtual void PreThink( void );
	virtual void ClientThink();
	virtual void OnDataChanged( DataUpdateType_t updateType );
	void MarinePerformClientSideObstacleAvoidance( float flFrameTime, CUserCmd *pCmd );
	void MarineStopMoveIfBlocked(float flFrameTime, CUserCmd *pCmd, C_ASW_Marine* pMarine);
	virtual bool	CreateMove( float flInputSampleTime, CUserCmd *pCmd );

	virtual bool				ShouldDraw();

	// inventory stuff
	void ActivateInventoryItem( int slot, bool bAllowOffhandActive );
	virtual void HandleSuitAbilitySelection();
	bool ShouldAutoReload();
	C_BaseCombatWeapon *GetActiveWeapon( void ) const;
	virtual bool Weapon_CanUse( CBaseCombatWeapon *pWeapon );
	virtual CBaseCombatWeapon*	Weapon_OwnsThisType( const char *pszWeapon, int iSubType = 0 ) const;  // True if already owns a weapon of this class
	virtual int Weapon_GetSlot( const char *pszWeapon, int iSubType = 0 ) const;  // Returns -1 if they don't have one

	// horde sounds
	CNetworkVar( float, m_flHordeDistance );
	CNetworkVar( float, m_flHordeSize );

	// combat arena music
	void UpdateCombatArenaSound();
	bool m_bPlayingCombatArenaMusic;

// Called by shared code.
public:
	void ItemPostFrame();

	void DoAnimationEvent( PlayerAnimEvent_t event );

	IPlayerAnimState *m_PlayerAnimState;
	
	virtual const QAngle &EyeAngles();		// Direction of eyes
	virtual const QAngle& EyeAnglesWithCursorRoll();
	QAngle	m_angEyeAngles;
	CInterpolatedVar< QAngle >	m_iv_angEyeAngles;
	CNetworkVar( float, m_fCursorPosX );		// the centered Height relative position of the cursor
	CNetworkVar( float, m_fCursorPosY );		// the centered Height relative position of the cursor
	CNetworkHandle( C_ASW_Marine, m_hMarine );    // our currently controlled marine
	CNetworkHandle( C_ASW_Marine, m_hSpectatingMarine );    // the marine we're spectating when dead
	const Vector& GetCrosshairTracePos() { return m_vecCrosshairTracePos; }
	void SetCrosshairTracePos( const Vector &vecPos ) { m_vecCrosshairTracePos = vecPos; }
	Vector m_vecCrosshairTracePos;			// the world location directly beneath the player's crosshair

	C_ASW_Marine* GetMarine();
	C_ASW_Marine* GetMarine() const;
	C_ASW_Marine* GetSpectatingMarine();
	bool HasLiveMarines();
	virtual bool IsAlive( void );

	// anim state helper
	CBaseCombatWeapon* ASWAnim_GetActiveWeapon();
	bool ASWAnim_CanMove();

	virtual Vector GetAutoaimVectorForMarine( C_ASW_Marine* marine, float flDelta, float flNearMissDelta  );

	// searches for nearby entities that we can use (pickups, buttons, etc)
	virtual void PlayerUse();
	virtual void FindUseEntities();
	int FindUseEntitySlot(CBaseEntity *pEnt);
	void SortUsePair(int index);
	int GetUsePriority(CBaseEntity* pEnt);
	//void SendUseIconMessage(int UseEntityIndex, int UseIconType);	// send a client cmd to the server
	C_BaseEntity* GetWorldUseEntity( void ) const;
	CBaseEntity* GetUseEntity(int i) { return m_hUseEntities[i].Get(); }
	virtual C_BaseEntity* GetUseEntity( void ) const;
	virtual C_BaseEntity* GetPotentialUseEntity( void ) const;
	int GetNumUseEntities() { return m_iUseEntities; }
	EHANDLE m_hUseEntities[ ASW_PLAYER_MAX_USE_ENTS ];
	int m_iUseEntities;

	// the HUD fills in these arrays based on the use entities above
	EHANDLE UseIconTarget[3];

	void ASWSelectWeapon(C_BaseCombatWeapon* pWeapon, int subtype);	// for switching weapons on the current marine

	// viewing info messages
	void ShowPreviousInfoMessage(C_ASW_Info_Message *pMessage);
	void ShowMessageLog();
	CNetworkHandle(C_ASW_Info_Message, m_pCurrentInfoMessage);	

	virtual void SetAnimation( PLAYER_ANIM playerAnim );

	virtual void OnMissionRestart();
	float GetLastRestartTime() { return m_fLastRestartTime; }
	float m_fLastRestartTime;
	virtual void RequestMissionRestart();	// sends the server a request to restart the mission

	virtual void RequestSkillUp();
	virtual void RequestSkillDown();

	virtual void SendBlipSpeech(int iMarine);
	
	void CreateStimCamera();
	C_ASW_PointCamera* GetStimCam() { return m_pStimCam; }
	C_ASW_PointCamera* m_pStimCam;
	float m_fStimYaw;
	bool m_bPlayingSingleBreathSound, m_bStartedStimMusic, m_bStimSlowSounds;
	void StopStimSound();

	virtual CBaseEntity		*GetSoundscapeListener();
	
	// hacking
	virtual void SelectHackOption(int iHackOption);
	virtual void StopUsing();	// stop using a computer
	virtual void SelectTumbler(int iTumblerImpulse);	// sending impulse command to flip tumblers

	C_ASW_Marine* FindMarineToHoldOrder(const Vector &pos);
	C_ASW_Marine* FindMarineToFollowOrder(const Vector &pos);
	
	CNetworkHandle(C_ASW_Marine, m_hOrderingMarine);

	// voting
	CNetworkVar(int, m_iLeaderVoteIndex);	// entindex of the player we want to be leader
	CNetworkVar(int, m_iKickVoteIndex);		// entindex of the player we want to be kicked

	// music	
	void StartStimMusic();
	void StopStimMusic(bool bInstantly = false);
	void ClearStimMusic();
	CSoundPatch		*m_pStimMusic;
	float m_flStimMusicStartTime, m_flStimPlayedSoFar; // remove these if asw_stim_music_continuous is removed.

	C_ASWPlayerLocalData		m_ASWLocal;

	// Walking
	void StartWalking( void );
	void StopWalking( void );
	bool IsWalking( void ) { return m_fIsWalking; }
	virtual void HandleSpeedChanges( void );
	bool m_fIsWalking;

	float m_fMapGenerationProgress;		// how far this player is through generating their local copy of the next random map

	static CASW_Player* GetPlayerBySteamID( CSteamID &steamID );

	// entity this player is highlighting with his mouse cursor
	void SetHighlightEntity( C_BaseEntity* pEnt ) { m_hHighlightEntity = pEnt; }
	C_BaseEntity* GetHighlightEntity() const { return m_hHighlightEntity.Get(); }
	EHANDLE m_hHighlightEntity;

	// slow time on melee hits
	float m_flSlowEndTime;

	// item store
	C_ASW_Item_Store* GetItemStore();
	CNetworkHandle( C_ASW_Item_Store, m_hItemStore );

private:	

	// subroutines to ClientThink():
	void UpdateStims(); 
	void UpdateBriefing();
	void UpdateInfoMessage();
	void UpdateObstaclePushaway();
	void UpdateDebugPrints(); // asw_show_mouse_entity, asw_particle_count, asw_dlight_list
	void UpdateLocalMarineGlow();
	void UpdateHordeBuildUpSound();
	void UpdateHordeSound();
	void UpdateRoomDetails();

	bool m_bCheckedLevel;	// have we checked the level name to see if this is a tutorial yet?
	float m_fNextThinkPushAway;
	bool m_bGuidingMarine;	// are we overriding the player's movement direction to guide him around an NPC?
	Vector m_vecGuiding;
	CNetworkHandle(C_ASW_Voting_Missions, m_hVotingMissions);		
	float	m_flStepSoundTime;
	dlight_t* m_pLocalMarineGlow;

	CSoundPatch	*m_pHordeBuildUpSound;
	CSoundPatch	*m_pHordeHighFreqSound;
	CSoundPatch	*m_pHordeMidFreqSound;
	CSoundPatch *m_pCombatArenaMusic;
	CSoundPatch *m_pCombatArenaSuccessMusic;
	float m_flHordeSoundUpdateTime;
	bool m_bFadingOutArenaMusic;

	// Marine avoidance.
	void AvoidMarines( CUserCmd *pCmd );

	// setting soundscape per room in randomly generated maps
	char m_szSoundscape[64];
	char m_szTheme[128];
	CountdownTimer m_roomDetailsCheckTimer;		///< for simulating swimming motions

	static ClientShadowHandle_t sm_LocalFlashlightHandle;
	CHandle<C_EnvAmbientLight> m_hAmbientLight;

	C_ASW_Player( const C_ASW_Player & );

public:
#if !defined(NO_STEAM)
	STEAM_CALLBACK( C_ASW_Player, Steam_OnUserItemCount, UserItemCount_t, m_CallbackUserItemCount );
#endif
};

inline C_ASW_Player* ToASW_Player( CBaseEntity *pEntity )
{
	if ( !pEntity )
		return NULL;
	Assert( dynamic_cast< C_ASW_Player* >( pEntity ) != NULL );
	return static_cast< C_ASW_Player* >( pEntity );
}


#endif // C_ASW_PLAYER_H
