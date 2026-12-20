/***
*
*	Copyright (c) 1996-2001, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
#ifndef PLAYER_H
#define PLAYER_H


#include "pm_materials.h"
#include "TypedEntityHandle.h"
#include "CToPlayerCollisions.h"

#include <unordered_map>
#include <unordered_set>
#include "EntityHandle.h"
#include "donid.h"
#include "VoteDefs.h"
#include "ServerCryptData.h"

enum DROP_TYPE : int;
class CObserver;
class CPortal;
class CEnvRenderIndividual;
class CTriggerCamera;
struct PlayerSlot;

#define PLAYER_FATAL_FALL_SPEED		1024// approx 60 feet
#define PLAYER_MAX_SAFE_FALL_SPEED	580// approx 20 feet
#define DAMAGE_FOR_FALL_SPEED		(float) 100 / ( PLAYER_FATAL_FALL_SPEED - PLAYER_MAX_SAFE_FALL_SPEED )// damage per unit per second.
#define PLAYER_MIN_BOUNCE_SPEED		200
#define PLAYER_FALL_PUNCH_THRESHHOLD (float)350 // won't punch player's screen/make scrape noise unless player falling at least this fast.
#define PLAYER_BODYTARGET_NEAR_DIST	128

//
// Player PHYSICS FLAGS bits
//
#define		PFLAG_ONLADDER		( 1<<0 )
#define		PFLAG_ONSWING		( 1<<0 )
#define		PFLAG_ONTRAIN		( 1<<1 )
#define		PFLAG_ONBARNACLE	( 1<<2 )
#define		PFLAG_DUCKING		( 1<<3 )		// In the process of ducking, but totally squatted yet
#define		PFLAG_USING			( 1<<4 )		// Using a continuous entity
#define		PFLAG_OBSERVER		( 1<<5 )		// player is locked in stationary cam mode. Spectators can move, observers can't.
#define		PFLAG_ONGRAPPLE	( 1 << 6 )

#define		PFLAG_CAMERA		( 1<<7 )
#define		PFLAG_CAMERA_FORCE_VIEW ( 1 << 8 )

// CBasePlayer::SetCheat bits
#define		PLAYER_CHEAT_GODMODE	( 1<<0 )
#define		PLAYER_CHEAT_NOCLIP		( 1<<1 )
#define		PLAYER_CHEAT_NOTARGET	( 1<<2 )
#define		PLAYER_CHEAT_NONSOLID	( 1<<3 )
#define		PLAYER_CHEAT_INVISIBLE	( 1<<4 )

#define		WEAPON_NONE_SELECTED	-1	// CurWeapon id when no weapon is active

//
// generic player
//
//-----------------------------------------------------
//This is Half-Life player entity
//-----------------------------------------------------
#define CSUITPLAYLIST	4		// max of 4 suit sentences queued up at any time

#define SUIT_GROUP			TRUE
#define	SUIT_SENTENCE		FALSE

#define	SUIT_REPEAT_OK		0
#define SUIT_NEXT_IN_30SEC	30
#define SUIT_NEXT_IN_1MIN	60
#define SUIT_NEXT_IN_5MIN	300
#define SUIT_NEXT_IN_10MIN	600
#define SUIT_NEXT_IN_30MIN	1800
#define SUIT_NEXT_IN_1HOUR	3600

#define CSUITNOREPEAT		32

#define	SOUND_FLASHLIGHT_ON		"items/flashlight1.wav"
#define	SOUND_FLASHLIGHT_OFF	"items/flashlight1.wav"

#define TEAM_NAME_LENGTH	64

typedef enum
{
	PLAYER_IDLE,
	PLAYER_WALK,
	PLAYER_JUMP,
	PLAYER_SUPERJUMP,
	PLAYER_DIE,
	PLAYER_ATTACK1,
	PLAYER_RELOAD,
	PLAYER_DEPLOY,
#ifndef CLIENT_DLL
	PLAYER_BARNACLE_HIT,
	PLAYER_BARNACLE_PULL,
	PLAYER_BARNACLE_CHOMP,
	PLAYER_BARNACLE_CHEW,
#endif
} PLAYER_ANIM;

#define MAX_ID_RANGE 2048
#define SBAR_STRING_SIZE 128

enum sbar_data
{
	SBAR_ID_TARGETNAME = 1,
	SBAR_ID_TARGETHEALTH,
	SBAR_ID_TARGETARMOR,
	SBAR_END,
};

#define CHAT_INTERVAL 1.0f

class CBasePlayer : public CBaseMonster
{
private:
	struct HideHUDHandleHash
	{
		size_t operator()( const EHANDLE &handle ) const;
	};

	struct HideHUDHandleEqual
	{
		bool operator()( const EHANDLE &left, const EHANDLE &right ) const;
	};

	typedef std::unordered_map<EHANDLE, int, HideHUDHandleHash, HideHUDHandleEqual> HideHUDMap;
	typedef std::unordered_map<EntityHandle<CBaseEntity>, EntityHandle<CEnvRenderIndividual>,
	                           EntityHandle<CBaseEntity>::Hash, EntityHandle<CBaseEntity>::Equal> EntityRenderOverrideMap;

	typedef std::unordered_set<EntityHandle<CPortal>, EntityHandle<CPortal>::Hash, EntityHandle<CPortal>::Equal> PortalSourceSet;
	typedef std::unordered_set<EntityHandle<CBaseEntity>, EntityHandle<CBaseEntity>::Hash, EntityHandle<CBaseEntity>::Equal> PortalEntitySet;

#ifndef CLIENT_DLL
	int GetHideHUD( void );
#endif

public:
	void SetOverriddenPlayerModel( const char *model );
	void ResetOverriddenPlayerModel( bool restorePreviousModel, bool forceRestore );

	void OnCreate( void );
	void OnDestroy( void );
	virtual bool IsRevivable( void );
	virtual void BeginRevive( float flTimeUntilRevive );
	virtual void Revive( void );
	void Teleport( Vector vecOrigin, Vector vecAngles );
	CBasePlayer *MyPlayerPointer( void ) { return this; }
	void Touch( CBaseEntity *pOther );

	CBasePlayer()
		: m_hSpawnPoint(), m_hChumtoad(), m_pentSndLast(), m_hVehicle(), m_hTank(),
		  m_rgpPlayerItems(), m_pActiveItem(), m_pClientActiveItem(), m_pLastItem(),
		  m_vecAutoAim( 0, 0, 0 ), m_EncryptedExtras(), m_hBarnacle(),
		  m_vecRepelStart( 0, 0, 0 ), m_hRepelBeam(), m_vecViewModelPos( 0, 0, 0 ),
		  m_vecClientViewModelPos( 0, 0, 0 ), m_hCamera()
	{
		m_bHideAllHUD = false;
		m_bCameraMousePanelOpen = false;
		m_flLastHUDMessageTime = 0;
		m_iTextMenuId = -1;

		ResetOverriddenPlayerModel( false, false );
	}

#ifndef CLIENT_DLL
	void OnDisconnect( void );
	void EXPORT ObserverThink( void );
	bool DropPlayerWeapon( void );
	bool CanSpawn( void );
	void EXPORT ForcedRespawnThink( void );
	void SpawnDead( CBaseEntity *point );
	static EntityHandle<CBaseEntity> SelectSpawnPoint( CBaseEntity *player );
	void StartRepelDown( float speed );
	void EndRepelDown( void );
	void RepelDownThink( void );

	void ClearVisiblePortalSources( void );
	const PortalSourceSet &GetVisiblePortals( void ) const;
	const PortalEntitySet &GetVisiblePortalSources( void ) const;
	bool HasVisiblePortals( bool sources ) const;
	void AddVisiblePortalSource( EntityHandle<CPortal> portal, EntityHandle<CBaseEntity> source, bool visibilityOnly );
	void SetPortalVisibilitySet( unsigned char *set );
	bool MatchesPortalVisibilitySet( const unsigned char *set ) const;
	unsigned int NextPortalVisibilityGeneration( void );
	unsigned int GetPortalVisibilityGeneration( void ) const;
	CObserver *GetObserver( void ) { return m_pObserver; }

	bool ShouldForcePlayerModel( void );

	void AddEntityRenderOverride( EntityHandle<CBaseEntity> entity, CEnvRenderIndividual *renderer );
	void RemoveEntityRenderOverride( EntityHandle<CBaseEntity> entity );
	bool HasEntityRenderOverride( EntityHandle<CBaseEntity> entity );
	bool HasEntityRenderOverride( edict_t *entity );
	CEnvRenderIndividual *GetEntityRenderOverride( EntityHandle<CBaseEntity> entity );
	CEnvRenderIndividual *GetEntityRenderOverride( edict_t *entity );

	int GetCheats( void );
	void KeyValue( KeyValueData *data );
	void OnKeyValueUpdate( const char *key );
	void BlockWeapons( CBaseEntity *actor );
	void UnblockWeapons( CBaseEntity *actor );
	void UpdatePlayerSpeed( void );
	void SetHideHUD( EHANDLE actor, int flags );
	void ClearHideHUD( EHANDLE actor );

	int GetMaxSpeed( void );
	void SetMaxSpeed( int iSpeed );
	int GetMaxSpeedOverride( void );
	void SetMaxSpeedOverride( int iSpeed );
	bool GetCheat( int iCheat );
	bool SetCheat( int iCheat, bool fEnable, bool fNotify );
	bool GetWeaponsBlocked( void );
	bool HasSuit( void ) const;
	void SetHasSuit( bool fHasSuit );
	void ClearTrain( void );
	void ClearGeiger( void );
	bool HasAmmo( void );
	static const char *GetAmmoName( int iAmmoIndex );
	bool CanDropPlayerItem( const char *pszItemName );
	CBaseEntity *CreatePlayerItem( const char *pszItemName );
	void SendCurrentWeapon( int iState, int iId, int iClip, int iClip2 );
	void SendNoCurrentWeapon( void );
	void SendWeaponList( void );
	void OpenVGUIMenu( int iMenu );
	void SetViewMode( int iMode );
	void ShowForcedRespawnMessage( int iSeconds );

	void CachePVS( unsigned char *pvs ) { SetPortalVisibilitySet( pvs ); }
	bool IsPVS( unsigned char *pvs ) const { return MatchesPortalVisibilitySet( pvs ); }
	void BeginFrame( void ) { NextPortalVisibilityGeneration(); }
	int GetFrame( void ) const { return GetPortalVisibilityGeneration(); }
#endif

	virtual float GetPointsForDamage( float flDamage );
	virtual int IsMoving( void ) const;

#ifndef CLIENT_DLL
	static float PlCountBalanceCalc( void );
	void InitScoreInfo( void );
	void SendScoreInfo( edict_t *recipient );
	void SendScoreInfoToOtherPlayer( edict_t *recipient, int playerIndex, const char *classificationTag );
#endif

	// Spectator camera
	void	Observer_FindNextPlayer( bool bReverse );
	void	Observer_HandleButtons();
	void	Observer_SetMode( int iMode );
	void	Observer_CheckTarget();
	void	Observer_CheckProperties();

	bool         m_bTextMenuInputReceived;
	int          m_iTextMenuId;
	unsigned int m_uiTextMenuPage;
	float        m_flTextMenuExpireTime;
	int          m_iTextMenuValidSlots;

	int					random_seed;    // See that is shared between client & server for shared weapons code
	bool                      m_bRespawnMessageShown;
	float m_flLastHUDMessageTime;
	float m_flNextSBarUpdateTime;
	float	m_flNextClientCommandTime;
	float     m_flNextMiscCommandTime;
	float                     m_flTimeOfLastDeath;
	float                     m_flRespawnDelayTime;
	EHANDLE                   m_hSpawnPoint;
	bool                      m_bDeadItemsPacked;
	bool      m_fDonorExtras;
	EHANDLE                    m_hChumtoad;
	float                     m_flLastMove;
	float     m_flNextNpcCommandTime;
	float m_flNextChatTime;

	int					m_iPlayerSound;// the index of the sound list slot reserved for this player
	int					m_iTargetVolume;// ideal sound volume. 
	int					m_iWeaponVolume;// how loud the player's weapon is right now.
	int					m_iExtraSoundTypes;// additional classification for this weapon's sound
	int					m_iWeaponFlash;// brightness of the weapon flash
	float				m_flStopExtraSoundTime;
	
	float				m_flFlashLightTime;	// Time until next battery draw/Recharge
	int					m_iFlashBattery;		// Flashlight Battery Draw

	int					m_afButtonLast;
	int					m_afButtonPressed;
	int					m_afButtonReleased;
	
	CEntityHandle<CBaseEntity> m_pentSndLast;
	float				m_flSndRoomtype;		// last roomtype set by sound entity
	float				m_flSndRange;			// dist from player to sound entity

	float				m_flFallVelocity;
	
	int					m_rgItems[MAX_ITEMS];
	bool					m_fKnownItem;
	int					m_fNewAmmo;			// True when a new item has been added

	unsigned int		m_afPhysicsFlags;	// physics flags - set when 'normal' physics should be revisited or overriden
	float				m_fNextSuicideTime; // the time after which the player can next use the suicide command


// these are time-sensitive things that we keep track of
	float				m_flTimeStepSound;	// when the last stepping sound was made
	float				m_flTimeWeaponIdle; // when to play another weapon idle animation.
	float				m_flSwimTime;		// how long player has been underwater
	float				m_flDuckTime;		// how long we've been ducking
	float				m_flWallJumpTime;	// how long until next walljump

	float	m_flMaxSpeed;
	float	m_flMaxSpeedOverride;

	float				m_flSuitUpdate;					// when to play next suit update
	int					m_rgSuitPlayList[CSUITPLAYLIST];// next sentencenum to play for suit update
	int					m_iSuitPlayNext;				// next sentence slot for queue storage;
	int					m_rgiSuitNoRepeat[CSUITNOREPEAT];		// suit sentence no repeat list
	float				m_rgflSuitNoRepeatTime[CSUITNOREPEAT];	// how long to wait before allowing repeat
	int					m_lastDamageAmount;		// Last damage taken
	float				m_tbdPrev;				// Time-based damage timer

	float				m_flgeigerRange;		// range to nearest radiation source
	float				m_flgeigerDelay;		// delay per update of range msg to client
	int					m_igeigerRangePrev;

	int					m_iStepLeft;			// alternate left/right foot stepping sound
	char				m_szTextureName[16];
	char				m_chTextureType;		// current texture type

	int					m_idrowndmg;			// track drowning damage taken
	int					m_idrownrestored;		// track drowning damage restored

	int					m_bitsHUDDamage;		// Damage bits for the current fame. These get sent to 
												// the hude via the DAMAGE message
	bool				m_fInitHUD;				// True when deferred HUD restart msg needs to be sent
	bool				m_fGameHUDInitialized;
	float				m_flHUDInitTime;
	int					m_iTrain;				// Train control position
	bool				m_fWeapon;

	CEntityHandle<CBaseEntity> m_hVehicle;
	PlayerSlot                *m_pVehicleSlot;
	CEntityHandle<CBaseEntity> m_hTank;

	float				m_fDeadTime;			// the time at which the player died  (used in PlayerDeathThink())

	bool			m_fNoPlayerSound;
	bool			m_fLongJump;

	float       m_tSneaking;
	int			m_iUpdateTime;		// stores the number of frame ticks before sending HUD update messages
	int			m_iClientHealth;	// the health currently known by the client.  If this changes, send a new
	int			m_iClientArmor;
	int			m_iClientBattery;	// the Battery currently known by the client.  If this changes, send a new
	int			m_iFOV;
	int			m_iClientFOV;
	int			m_iClientFrags;		// frags and armor last put on the scoreboard
	int		m_iKeyValueCheats;
	int		m_iCheats;

private:
	HideHUDMap m_ActorHideHUD;

public:
	int			m_iHideHUD;		// the players hud weapon info is to be hidden
	int			m_iClientHideHUD;
	bool                      m_bHideAllHUD;

	CEntityHandle<CBasePlayerItem> m_rgpPlayerItems[MAX_ITEM_TYPES];
	CEntityHandle<CBasePlayerItem> m_pActiveItem;
	CEntityHandle<CBasePlayerItem> m_pClientActiveItem;
	CEntityHandle<CBasePlayerItem> m_pLastItem;

	int m_rgAmmo[MAX_AMMO_SLOTS];
	int m_rgAmmoLast[MAX_AMMO_SLOTS];

	Vector m_vecAutoAim;
	bool m_fOnTarget;
	int m_iDeaths;
	int m_lastx;
	int m_lasty;
	int m_nCustomSprayFrames;
	float m_flNextDecalTime;
	float m_flNextTimeEndUpdate;
	char m_szTeamName[TEAM_NAME_LENGTH];

	bool m_bPlayerExtrasDirty;
	float m_flNextPlayerExtrasRefresh;
	extrasinfo_s m_Extras;
	servercryptdata_t m_EncryptedExtras;
	int m_iHideXtra;
	int m_iAdminLevel;
	int m_iHideAdmin;
	int m_iWeaponAutoSwitch;

	bool m_bBarnacleMouth;
	EHANDLE m_hBarnacle;
	bool m_fWeaponsBlocked;
	bool m_fOverridePlayerModel;
	bool m_fOverridePlayerModelAcknowledged;
	char m_szOverriddenPlayerModel[64];

	Vector m_vecRepelStart;
	float m_flRepelSpeed;
	CEntityHandle<CBaseEntity> m_hRepelBeam;
	bool m_fRepelling;
	int m_bitsLastDamageType = 0;
	bool m_fConnected;
	char m_szAnimExtention[32];
	CObserver *m_pObserver;
	unsigned char m_UnknownD30;
	float m_flNextWeaponPickup[MAX_WEAPONS];

	float m_flNextVoteTime;
	VOTEINPUT m_iLastVoteInput;
	bool m_bHasVoted;
	float m_flNextLogTime;
	CToPlayerCollisions m_PlayerCollisions;
	float m_flVoiceEnabled;
	bool m_fGrappleFired;
	bool m_fGrappleRappelMode;
	bool m_fGrappleActive;
	bool m_fIsImpostor;
	int m_iPlayerClass;
	Vector m_vecViewModelPos;
	Vector m_vecClientViewModelPos;
	bool m_bViewModelPos;
	bool m_bClientViewModelPos;
	int m_rgMaxAmmo[MAX_AMMO_SLOTS];

private:
	PortalSourceSet m_VisiblePortalSources;
	PortalEntitySet m_VisiblePortalEntities;
	unsigned char *m_pPortalVisibilitySet = NULL;
	bool m_bPortalVisibilityCached = false;
	unsigned int m_uiPortalVisibilityGeneration = 0;

public:
	float m_flLastClientPutInServerTime = 0;

private:
	EntityRenderOverrideMap m_EntityRenderOverrides;

public:
	CEntityHandle<CTriggerCamera> m_hCamera;
	bool m_bCameraMousePanelOpen;

	virtual void Spawn( void );
	virtual void SpecialSpawn( void );
	void Pain( void );

//	virtual void Think( void );
	virtual void Jump( void );
	virtual void Duck( void );
	virtual void PreThink( void );
	virtual void PostThink( void );
	virtual void EnteredObserver( void );
	virtual void LeftObserver( void );
	virtual bool IsObserver( void ) const { return pev->iuser1 != 0; }
	virtual bool IsConnected( void ) const { return m_fConnected; }
	virtual Vector GetGunPosition( void );
	virtual bool TakeHealth( float flHealth, int bitsDamageType, int health_cap = 0 );
	virtual bool TakeArmor( float flArmor, int bitsDamageType, int armor_cap = 0 );
	virtual void TraceAttack( entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType);
	virtual int TakeDamage( entvars_t* pevInflictor, entvars_t* pevAttacker, float flDamage, int bitsDamageType);
	virtual void	Killed( entvars_t *pevAttacker, int iGib );
	virtual Vector BodyTarget( const Vector &posSrc )		// position to shoot at
	{
		Vector vecCenter = Center();
		float flHeight;
		if ( ( vecCenter - posSrc ).Length2D() < PLAYER_BODYTARGET_NEAR_DIST )
			flHeight = 0.5f;
		else
			flHeight = RANDOM_FLOAT( 0.5f, 1.1f );

		return vecCenter + pev->view_ofs * flHeight;
	}
	virtual void StartSneaking( void ) { m_tSneaking = gpGlobals->time - 1; }
	virtual void StopSneaking( void ) { m_tSneaking = gpGlobals->time + 30; }
	virtual BOOL IsSneaking( void ) { return m_tSneaking <= gpGlobals->time; }
	virtual BOOL IsAlive( void ) { return (pev->deadflag == DEAD_NO) && pev->health > 0 && IsConnected(); }

	void DeployWeapon( void );
	void HolsterWeapon( void );
	virtual BOOL ShouldFadeOnDeath( void ) { return FALSE; }
	virtual	BOOL IsPlayer( void ) { return TRUE; }			// Spectators should return FALSE for this, they aren't "players" as far as game logic is concerned

	virtual BOOL IsNetClient( void ) { return TRUE; }		// Bots should return FALSE for this, they can't receive NET messages
															// Spectators should return TRUE for this
	virtual const char *TeamID( void );

	virtual int		Save( CSave &save );
	virtual int		Restore( CRestore &restore );
	void RenewItems(void);
	void PackDeadPlayerItems( void );
#ifdef CLIENT_DLL
	void RemoveAllItems( bool removeSuit );
#else
	void RemoveAllItems( bool removeSuit = false, bool removeLongJump = false );
#endif
	bool SwitchWeapon( CBasePlayerItem *pWeapon );

	// JOHN:  sends custom messages if player HUD data has changed  (eg health, ammo)
	virtual void UpdateClientData( void );
	
	static	TYPEDESCRIPTION m_playerSaveData[];

	// Player is moved across the transition by other means
	virtual int		ObjectCaps( void ) { return CBaseMonster :: ObjectCaps() & ~FCAP_ACROSS_TRANSITION; }
	virtual void	Precache( void );
	bool			IsOnLadder( void ) const;
	bool			FlashlightIsOn( void ) const;
	void			FlashlightTurnOn( void );
	void			FlashlightTurnOff( void );
	
	void UpdatePlayerSound ( void );
	void DeathSound ( void );

	int Classify ( void );
	void SetAnimation( PLAYER_ANIM playerAnim, int iParam = 0 );
	void SetWeaponAnimType( const char *szExtention );

	// custom player functions
	virtual void ImpulseCommands( void );
	void CheatImpulseCommands( int iImpulse );
	void SprayCustomDecal( void );

	void StartDeathCam( void );
#ifndef CLIENT_DLL
	void StartPlayerDeathView( const Vector &position, const Vector &viewAngle );
#endif
	void StartObserver( Vector vecPosition, Vector vecViewAngle );

	void AddPoints( int score, bool bAllowNegativeScore );
	void AddPointsToTeam( int score, bool bAllowNegativeScore );
	BOOL AddPlayerItem( CBasePlayerItem *pItem );
	bool RemovePlayerItem( CBasePlayerItem *pItem );
	CBaseEntity *DropPlayerItem( char *pszItemName );
#ifndef CLIENT_DLL
	CBasePlayerItem *DropPlayerAmmo( const char *itemName, bool giveToPlayer, bool secondary );
	CBasePlayerItem *FindPlayerItem( char *pszItemName );
	CBaseEntity *DropItem( CBaseEntity *item, int primaryAmmo, int secondaryAmmo,
		bool throwForward, DROP_TYPE dropType );
#endif
	bool HasPlayerItem( CBasePlayerItem *pCheckItem );
	CBasePlayerItem *HasNamedPlayerItem( const char *pszItemName );
	bool HasWeapons( void );
	void SelectPrevItem( int iItem );
	void SelectNextItem( int iItem );
	void SelectLastItem(void);
	void SelectItem(const char *pstr);
	void ItemPreFrame( void );
	void ItemPostFrame( void );
	void GiveNamedItem( const char *szName, int iFlags = 0, int iAmmoCount = 0 );
	void GiveItem( CBaseEntity *item );
	bool IsExclusiveHoldItemActive( void );
	void EnableControl( bool fControl );

	int  GiveAmmo( int iAmount, const char *szName, int iMax, bool fFromWeapon = true, int *piAmountGiven = NULL );
	void SendAmmoUpdate( void );

	void WaterMove( void );
	void EXPORT PlayerDeathThink( void );
	void PlayerUse( void );

	void CheckSuitUpdate();
	void SetSuitUpdate(const char *name, bool fgroup, int iNoRepeat);
	void UpdateGeigerCounter( void );
	void CheckTimeBasedDamage( void );

	bool FBecomeProne ( CBaseEntity *pOther );
	void BarnacleVictimBitten( entvars_t *pevBarnacle, float flDamage );
	void BarnacleVictimReleased ( void );
	static int GetAmmoIndex(const char *psz);
	int AmmoInventory( int iAmmoIndex );
	int GetMaxAmmo( unsigned int index ) const;
	int GetMaxAmmo( const char *name ) const;
	void SetMaxAmmo( unsigned int index, int maxAmmo );
	void SetMaxAmmo( const char *name, int maxAmmo );
	void ResetMaxAmmoToDefault( unsigned int index );
	void ResetMaxAmmoToDefault( const char *name );
	void ResetAllMaxAmmoToDefault( void );
	void RemoveExcessAmmo( unsigned int index );
	void RemoveExcessAmmo( const char *name );
	void RemoveAllExcessAmmo( void );
	int Illumination( void );

	void ResetAutoaim( void );
	Vector GetAutoaimVector( float flDelta  );
	Vector AutoaimDeflection( Vector &vecSrc, float flDist, float flDelta  );

	void ForceClientDllUpdate( void );  // Forces all client .dll specific data to be resent to client.

#ifndef CLIENT_DLL
	int GetPlayerExtras( bool force = false );
	bool HasExtra( int type );
#endif

	void DeathMessage( entvars_t *pevKiller );

	void SetCustomDecalFrames( int nFrames );
	int GetCustomDecalFrames( void );

	virtual bool IsValidInfoEntity( CBaseEntity *entity );
	virtual void LevelEnd( void );
	virtual void VoteStarted( VOTETYPE type );
	virtual bool CanStartNextVote( VOTETYPE type );
	virtual void Vote( VOTEINPUT input, const char *text );
	virtual bool HasVoted();
	virtual void ResetVote();
	virtual VOTEINPUT LastVoteInput();
	virtual void InitVote();
	virtual float TimeToStartNextVote();
	virtual void ResetView( void );
	virtual float GetLogFrequency( void );
	virtual bool LogPlayerStats( void );

#ifndef CLIENT_DLL
	void UpdateMonsterInfo( void );
	bool IsImpostor( const char *name );

	void ResetHUD( void );
	void InitHUD( bool reset, bool initGameRules );
	void SendMOTD( void );
	void SendGildedUzis( void );
	void SetVModelPos( const Vector &position );
	void ResetVModelPos( void );
	void SendVModelPos( int mode, const Vector &position );
	bool ShowOverheadSprite( const char *spriteName, float zOffset, float lifeTime );
	bool IntervalHUDMessage( int destination, const char *message );
	void ShowMenu( int validSlots, int displayTime, bool needMore, char *text );
	void ShowMenu( int validSlots, int displayTime, char *text, int menuId, unsigned int page );

	void SetItemPickupTimes( float time );
#endif
};

#define AUTOAIM_2DEGREES  0.0348994967025
#define AUTOAIM_5DEGREES  0.08715574274766
#define AUTOAIM_8DEGREES  0.1391731009601
#define AUTOAIM_10DEGREES 0.1736481776669


extern int	gmsgHudText;
extern bool gInitHUD;

#endif // PLAYER_H
