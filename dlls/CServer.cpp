#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "CServer.h"
#include "server_commands.h"
#include "CServerCrypto.h"
#include "ModelUtils.h"
#include "iengineserver.h"
#include "CPlayerDatabase.h"
#include "CPlayerExtrasList.h"
#include "server_support.h"
#include "user_messages.h"
#include "CVoteManager.h"
#include "game.h"
#include "CASServerManager.h"
#include "CASHook.h"
#include "CString.h"
#include <time.h>

#define EXTRAS_REFRESH_MIN_TIME	180.0f
#define EXTRAS_REFRESH_MAX_TIME	900.0f
#define EXTRAS_BAN_TIME_SCALE	10.0f

enum
{
	SERVER_PLAYER_SLOTS = 32 + 1
};

struct ServerPlayerData
{
	unsigned char      key[SERVER_CRYPTO_DIGEST_SIZE];
	int                serial;
	int                userId;
	bool               used;
	bool               keyReady;
};

struct ServerPlayerQuery
{
	ServerPlayerQuery( const char *authId, const char *ip, float now )
	    : database( authId, ip, (long long) time( NULL ), now ), next( NULL )
	{
	}

	CPlayerDatabase    database;
	ServerPlayerQuery  *next;
};

// Player storage
class CServerState
{
public:
	CServerState();
	~CServerState();
	CBasePlayer *Player( unsigned int slot ) const;
	bool BindPlayer( unsigned int slot, CBasePlayer *player, bool joining = false );
	void ResetPlayer( unsigned int slot );
	void CreatePlayerKey( unsigned int slot );
	void SendExtras( unsigned int source, unsigned int recipient );
	void ApplyExtras( unsigned int slot, const extrasinfo_s &info );
	void FinishQueries();

	unsigned int       playerCount;
	unsigned int       reservedSlots;
	CVoteManager       votes;
	ServerPlayerData   players[SERVER_PLAYER_SLOTS];
	CPlayerExtrasList  local;
	CServerCrypto      crypto;
	ServerPlayerQuery  *queries;
	bool               curlReady;
	char               ipAddress[EXTRAS_IP_ADDRESS_LENGTH + 1];
};

CServer *g_pServer;

CServerState::CServerState() : playerCount( 0 ), reservedSlots( 0 ), queries( NULL ), curlReady( false )
{
	memset( players, 0, sizeof( players ) );
	ipAddress[0] = 0;

	if ( !local.Load() )
		ALERT( at_error, "CServer: Unable to load the embedded player extras list.\n" );

	curlReady = CPlayerDatabase::Initialize();

	if ( !curlReady )
		ALERT( at_error, "CPlayerDatabase: cURL failed to initialize. Can't request extras.\n" );
}

CServerState::~CServerState()
{
	for ( ServerPlayerQuery *query = queries; query; query = query->next )
		query->database.Cancel();

	while ( queries )
	{
		ServerPlayerQuery *query = queries;

		queries = query->next;
		delete query;
	}

	if ( curlReady )
		CPlayerDatabase::Shutdown();
}

CBasePlayer *CServerState::Player( unsigned int slot ) const
{
	if ( !slot || slot >= SERVER_PLAYER_SLOTS || slot > (unsigned int) gpGlobals->maxClients
	     || !players[slot].used )
		return NULL;

	edict_t *entity = INDEXENT( slot );

	if ( !entity || entity->free || entity->serialnumber != players[slot].serial
	     || GETPLAYERUSERID( entity ) != players[slot].userId )
		return NULL;

	CBasePlayer *player = (CBasePlayer *) CBaseEntity::Instance( entity );

	return player && player->IsPlayer() && player->m_fConnected ? player : NULL;
}

bool CServerState::BindPlayer( unsigned int slot, CBasePlayer *player, bool joining )
{
	if ( !slot || slot >= SERVER_PLAYER_SLOTS || slot > (unsigned int) gpGlobals->maxClients
	     || !player || !player->pev || !player->IsPlayer() || !player->m_fConnected )
		return false;

	edict_t *entity = INDEXENT( slot );

	if ( !entity || entity->free || player->edict() != entity || CBaseEntity::Instance( entity ) != player )
		return false;

	if ( joining || Player( slot ) != player )
	{
		ResetPlayer( slot );

		ServerPlayerData &state = players[slot];

		player->m_bPlayerExtrasDirty = false;
		player->m_flNextPlayerExtrasRefresh = -1.0f;
		player->m_EncryptedExtras.Clear();
		memset( &player->m_Extras, 0, sizeof( player->m_Extras ) );
		player->m_Extras.iLevel = EXTRAS_INIT;
		player->m_Extras.flLastQuery = -1.0f;

		state.used = true;
		state.serial = entity->serialnumber;
		state.userId = GETPLAYERUSERID( entity );
	}

	return true;
}

void CServerState::ResetPlayer( unsigned int slot )
{
	ServerPlayerData &state = players[slot];

	memset( &state, 0, sizeof( state ) );
}

void CServerState::CreatePlayerKey( unsigned int slot )
{
	CBasePlayer *player = Player( slot );

	if ( !player )
		return;

	ServerPlayerData &state = players[slot];
	const char *identity;

	if ( CVAR_GET_POINTER( "sv_lan" )->value != 0.0f )
		identity = g_pEngineServer->GetAddressOfPlayer( player->edict(), 0 );
	else
		identity = GETPLAYERAUTHID( player->edict() );

	int userId = GETPLAYERUSERID( player->edict() );
	const char *hostname = CVAR_GET_POINTER( "hostname" )->string;
	const char *map = STRING( gpGlobals->mapname );
	char plain[2048];

	if ( !identity || !hostname || !map )
		return;

	UTIL_FormatString( plain, sizeof( plain ), "%u\n%s\n%u\n%s\n%s", slot, hostname, userId, map, identity );
	state.keyReady = crypto.Digest( state.key, (const unsigned char *) plain, (unsigned int) strlen( plain ) );
}

void CServerState::SendExtras( unsigned int source, unsigned int recipient )
{
	CBasePlayer *player = Player( source );
	CBasePlayer *target = Player( recipient );
	const ServerPlayerData &sender = players[source];
	const ServerPlayerData &receiver = players[recipient];

	if ( !player || !target || !player->m_EncryptedExtras.encryptedData )
		return;

	if ( !receiver.keyReady )
		CreatePlayerKey( recipient );

	if ( !receiver.keyReady )
		return;

	servercryptdata_t data = { 0 };

	if ( source != recipient && !crypto.Recrypt( player->m_EncryptedExtras, sender.key, sizeof( sender.key ),
	                                            data, receiver.key, sizeof( receiver.key ) ) )
		return;

	MESSAGE_BEGIN( MSG_ONE, gmsgClExtrasInfo, NULL, target->edict() );
		crypto.WriteCryptData( source == recipient ? player->m_EncryptedExtras : data );
	MESSAGE_END();

	crypto.ClearCryptData( data );
}

void CServerState::ApplyExtras( unsigned int slot, const extrasinfo_s &info )
{
	if ( !info.szAuthId[0] || info.iLevel < EXTRAS_BANNED )
		return;

	CBasePlayer *player = Player( slot );

	if ( !player )
		return;

	ServerPlayerData &state = players[slot];

	player->m_EncryptedExtras.Clear();
	player->m_Extras = info;
	player->m_flNextPlayerExtrasRefresh = gpGlobals->time + RANDOM_FLOAT( EXTRAS_REFRESH_MIN_TIME, EXTRAS_REFRESH_MAX_TIME );
	player->m_bPlayerExtrasDirty = true;

	char plain[220];

	if ( !state.keyReady )
		CreatePlayerKey( slot );

	if ( state.keyReady )
	{
		UTIL_FormatString( plain, sizeof( plain ), "%u\n%s\n\"%s\"\n\"%s\"\n%d", slot, info.szAuthId,
		                   info.szName[0] ? info.szName : "Player", info.szDescription[0] ? info.szDescription : "-", info.iLevel );

		crypto.Encrypt( player->m_EncryptedExtras, (const unsigned char *) plain, (unsigned int) strlen( plain ),
		                state.key, sizeof( state.key ) );
	}

	if ( info.iLevel == EXTRAS_BANNED )
		CServer::GetInstance()->BanPlayer( Player( slot ), info.szAuthId, RANDOM_FLOAT( EXTRAS_REFRESH_MIN_TIME, EXTRAS_REFRESH_MAX_TIME ) * EXTRAS_BAN_TIME_SCALE );
}

void CServerState::FinishQueries()
{
	ServerPlayerQuery **link = &queries;

	while ( *link )
	{
		ServerPlayerQuery *query = *link;

		if ( !query->database.IsFinished() )
		{
			link = &query->next;
			continue;
		}

		query->database.Join();
		*link = query->next;
		const extrasinfo_s &result = query->database.GetResult();
		CBasePlayer *player = UTIL_PlayerBySteamId( result.szAuthId );

		if ( player && player->pev )
		{
			unsigned int slot = player->entindex();

			if ( BindPlayer( slot, player ) )
			{
				if ( result.iLevel >= EXTRAS_BANNED && player->m_Extras != result )
					ApplyExtras( slot, result );
				else if ( query->database.GetError()[0] )
					ALERT( at_error, "CPlayerDatabase: %s\n", query->database.GetError() );
			}
		}

		delete query;
	}
}

CServer::CServer() : m_pState( new CServerState ), m_flRestartTime( 0 )
{
}

CServer::~CServer()
{
	delete m_pState;
}

CServer *CServer::GetInstance()
{
	if ( !g_pServer )
		g_pServer = new CServer;

	return g_pServer;
}

void CServer::DestroyInstance()
{
	delete g_pServer;
	g_pServer = NULL;
}

void CServer::MapInit()
{
	m_flRestartTime = 0;
	m_pState->playerCount = 0;
	m_pState->votes.MapInit();
}

bool CServer::ClientConnected( edict_s *client, const char *name, const char *address, char *rejectReason )
{
	if ( !CASServerManager::GetInstance()->IsScriptLifecycleEntered() )
		return true;

	CString playerName( name );
	CString playerAddress( address );
	int available = gpGlobals->maxClients - (int) m_pState->playerCount;

	if ( available <= (int) m_pState->reservedSlots )
	{
		bool allow = false;

		g_CanPlayerUseReservedSlotHook.Call( 0, client, &playerName, &playerAddress, &allow );

		if ( !allow )
		{
			UTIL_CopyString( rejectReason, "Kicked due to reserved slot", 128 );
			return false;
		}
	}

	return true;
}

void CServer::ClientPutInServer( CBasePlayer *player )
{
	unsigned int slot = player ? player->entindex() : 0;

	if ( !m_pState->BindPlayer( slot, player, true ) )
		return;

	const char *authId = GETPLAYERAUTHID( player->edict() );

	if ( authId && !strncmp( authId, "STEAM_666:", 10 ) )
	{
		BanPlayer( player, authId, RANDOM_FLOAT( EXTRAS_REFRESH_MIN_TIME, EXTRAS_REFRESH_MAX_TIME ) * EXTRAS_BAN_TIME_SCALE );
		return;
	}

	m_pState->playerCount++;

	MESSAGE_BEGIN( MSG_ONE, gmsgServerName, NULL, player->edict() );
		WRITE_STRING( CVAR_GET_POINTER( "hostname" )->string );
	MESSAGE_END();

	MESSAGE_BEGIN( MSG_ONE, gmsgClServerInfo, NULL, player->edict() );
		WRITE_BYTE( player->entindex() );
		WRITE_LONG( GETPLAYERUSERID( player->edict() ) );
		WRITE_STRING( CVAR_GET_POINTER( "sv_lan" )->value == 0.0f ? authId : g_pEngineServer->GetAddressOfPlayer( player->edict(), 0 ) );
	MESSAGE_END();

	m_pState->CreatePlayerKey( slot );
}

void CServer::ClientDisconnected( CBasePlayer *player )
{
	if ( !player )
		return;

	unsigned int slot = player->entindex();

	if ( slot && slot < SERVER_PLAYER_SLOTS )
	{
		player->m_EncryptedExtras.Clear();
		m_pState->ResetPlayer( slot );
	}

	if ( m_pState->playerCount )
		m_pState->playerCount--;
	else
		ALERT( at_error, "More players left than have joined!\n" );
}

int CServer::UpdatePlayerExtras( CBasePlayer *player, bool force )
{
	unsigned int slot = player ? player->entindex() : 0;

	if ( !m_pState->BindPlayer( slot, player ) )
		return EXTRAS_INIT;

	extrasinfo_s &extras = player->m_Extras;
	const char *id = GETPLAYERAUTHID( player->edict() );

	if ( !id || !*id )
		return EXTRAS_INIT;

	char authId[EXTRAS_AUTHID_LENGTH + 1];

	UTIL_CopyString( authId, id, sizeof( authId ) );
	bool lan = CVAR_GET_POINTER( "sv_lan" )->value != 0.0f;

	if ( !strcmp( authId, "STEAM_ID_PENDING" ) || !strcmp( authId, "VALVE_ID_PENDING" ) )
	{
		extrasinfo_s info = { 0 };

		UTIL_CopyString( info.szAuthId, "VALVE_ID_PENDING", sizeof( info.szAuthId ) );
		UTIL_CopyString( info.szName, "Player", sizeof( info.szName ) );
		info.iLevel = EXTRAS_INIT;
		info.flLastQuery = -1.0f;
		extras = info;
		return EXTRAS_INIT;
	}

	if ( lan || !strcmp( authId, "4294967295" )
	     || !strcmp( authId, "VALVE_ID_LOOPBACK" ) || !strcmp( authId, "VALVE_ID_LAN" )
	     || !strcmp( authId, "STEAM_ID_LOOPBACK" ) || !strcmp( authId, "STEAM_ID_LAN" ) )
	{
		extrasinfo_s info = { 0 };

		UTIL_CopyString( info.szAuthId, "VALVE_ID_LAN", sizeof( info.szAuthId ) );
		UTIL_CopyString( info.szName, "LAN player", sizeof( info.szName ) );
		info.iLevel = EXTRAS_GOLD_UZI;
		info.flLastQuery = -1.0f;

		if ( extras.iLevel == EXTRAS_INIT || force )
			m_pState->ApplyExtras( slot, info );
		else
			extras = info;

		return extras.iLevel;
	}

	if ( extras.iLevel == EXTRAS_ERROR && extras.flLastQuery + 10.0f > gpGlobals->time )
		return EXTRAS_ERROR;

	if ( extras.iLevel == EXTRAS_INIT || extras.iLevel == EXTRAS_ERROR || force )
	{
		float lastQuery = extras.flLastQuery < 0.0f ? -1.0f : extras.flLastQuery;

		player->m_bPlayerExtrasDirty = false;
		player->m_flNextPlayerExtrasRefresh = gpGlobals->time + RANDOM_FLOAT( 10.0f, 30.0f );

		extrasinfo_s info = { 0 };

		info.iLevel = EXTRAS_INIT;
		info.flLastQuery = lastQuery;
		extras = info;

		const extrasinfo_s *local = m_pState->local.Find( authId );

		if ( local && extras != *local )
			m_pState->ApplyExtras( slot, *local );

		if ( extras.iLevel == EXTRAS_INIT )
		{
			UTIL_CopyString( info.szAuthId, "VALVE_ID_PENDING", sizeof( info.szAuthId ) );
			UTIL_CopyString( info.szName, "Player", sizeof( info.szName ) );
			info.iLevel = EXTRAS_NONE;
			extras = info;
		}

		CVAR_SET_FLOAT( "sv_disable_online_api", 0.0f );

		if ( m_pState->curlReady && ( extras.flLastQuery < 0.0f || extras.flLastQuery + 10.0f <= gpGlobals->time ) )
		{
			if ( !m_pState->ipAddress[0] )
			{
				const char *ip = GetIpAddr();

				UTIL_CopyString( m_pState->ipAddress, ip ? ip : "NULL", sizeof( m_pState->ipAddress ) );
			}

			ServerPlayerQuery *query = new ServerPlayerQuery( authId, m_pState->ipAddress, gpGlobals->time );

			if ( query->database.Start() )
			{
				query->next = m_pState->queries;
				m_pState->queries = query;
			}
			else
			{
				ALERT( at_error, "CPlayerDatabase: Unable to start lookup thread.\n" );
				delete query;
			}
		}
	}

	return extras.iLevel;
}

const extrasinfo_s *CServer::GetPlayerExtras( const CBasePlayer *player ) const
{
	unsigned int slot = player ? ENTINDEX( ENT( player->pev ) ) : 0;

	return slot && slot < SERVER_PLAYER_SLOTS && m_pState->Player( slot ) == player ? &player->m_Extras : NULL;
}

void CServer::SendPlayerExtras( CBasePlayer *player, CBasePlayer *recipient )
{
	unsigned int source = player->entindex();
	unsigned int target = recipient->entindex();

	if ( !source || source >= SERVER_PLAYER_SLOTS || !target || target >= SERVER_PLAYER_SLOTS )
		return;

	if ( player != recipient || player->m_bPlayerExtrasDirty )
		m_pState->SendExtras( source, target );
}

void CServer::UpdateClientData( CBasePlayer *player )
{
	unsigned int slot = player ? player->entindex() : 0;

	if ( !slot || slot >= SERVER_PLAYER_SLOTS || m_pState->Player( slot ) != player )
		return;

	if ( player->m_flNextPlayerExtrasRefresh >= 0.0f && gpGlobals->time >= player->m_flNextPlayerExtrasRefresh )
		UpdatePlayerExtras( player, false );

	if ( player->m_bPlayerExtrasDirty )
	{
		player->SendGildedUzis();

		for ( unsigned int i = 1; i < SERVER_PLAYER_SLOTS; i++ )
			m_pState->SendExtras( slot, i );

		player->m_bPlayerExtrasDirty = false;
	}
}

void CServer::Think()
{
	if ( m_flRestartTime != 0 && gpGlobals->time > m_flRestartTime + 5 )
	{
		CHANGE_LEVEL( (char *) STRING( gpGlobals->mapname ), NULL );
		return;
	}

	m_pState->votes.Think();
	m_pState->FinishQueries();
}

CVoteManager &CServer::GetVoteManager()
{
	return m_pState->votes;
}

unsigned int CServer::GetPlayerCount() const
{
	return m_pState->playerCount;
}

unsigned int CServer::GetReservedSlots() const
{
	return m_pState->reservedSlots;
}

void CServer::SetReservedSlots( unsigned int slots )
{
	unsigned int maximum = (unsigned int) gpGlobals->maxClients;

	if ( slots > maximum )
		slots = maximum;

	m_pState->reservedSlots = slots;

	unsigned int remaining = maximum - slots;

	// This converts an unsigned -1 when every slot is reserved
	CVAR_SET_FLOAT( "sv_visiblemaxplayers", (float) ( remaining ? remaining : ~0u ) );
}

bool CServer::ClientCommand( CBasePlayer *player, const char *command )
{
	return m_pState->votes.ClientCommand( player, command );
}

void CServer::KillPlayer( CBasePlayer *player, float respawnDelay )
{
	if ( !player )
		return;

	player->m_flRespawnDelayTime = respawnDelay < 0.0f ? mp_votekill_respawndelay.value : respawnDelay;

	float damage = V_max( 65535.0f, player->pev->health + 1.0f );
	entvars_t *inflictor = VARS( INDEXENT( 0 ) );
	entvars_t *attacker = VARS( INDEXENT( 0 ) );

	player->TakeDamage( attacker, inflictor, damage, DMG_ALWAYSGIB );

	if ( !player->IsAlive() )
	{
		player->Killed( VARS( INDEXENT( 0 ) ), GIB_ALWAYS );
		player->m_afPhysicsFlags &= ~PFLAG_OBSERVER;
	}
}

bool CServer::KickPlayer( CBasePlayer *player, const char *authId, float minutes )
{
	return KickBanPlayer( player, authId, minutes == -1.0f ? mp_kickbantime.value : ( minutes > 0.0f ? (int) minutes : 0 ) );
}

bool CServer::BanPlayer( CBasePlayer *player, const char *authId, float minutes )
{
	return KickBanPlayer( player, authId, minutes == -1.0f ? mp_bantime.value : ( minutes > 0.0f ? (int) minutes : 0 ) );
}

bool CServer::KickBanPlayer( CBasePlayer *player, const char *authId, float minutes )
{
	if ( !authId || !*authId )
	{
		if ( !UTIL_IsPlayerConnected( player ) )
			return false;

		authId = GETPLAYERAUTHID( player->edict() );

		if ( !authId || !*authId )
			return false;
	}

	if ( UTIL_IsPlayerConnected( player ) )
		SERVER_COMMAND( UTIL_VarArgs( "kick \"#%d\"\n", GETPLAYERUSERID( player->edict() ) ) );

	float seconds = minutes == -1.0f ? -1.0f : minutes * 60.0f;

	AddPlayerBan( authId, seconds );
	SERVER_COMMAND( UTIL_VarArgs( "banid %0.1f %s\n", minutes, authId ) );
	UTIL_ClientPrintAll( HUD_PRINTNOTIFY, UTIL_VarArgs( "banid %0.1f %s\n", minutes, authId ) );
	return true;
}
