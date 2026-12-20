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
// Robin, 4-22-98: Moved set_suicide_frame() here from player.cpp to allow us to 
//				   have one without a hardcoded player.mdl in tf_client.cpp

/*

===== client.cpp ========================================================

  client/server game specific stuff

*/

#include "extdll.h"
#include "SvenVersion.h"
#include "server_sound.h"
#include "server_support.h"
#include "server_commands.h"
#include "ServerDLL.h"
#include "CServer.h"
#include "CNetworkProfiler.h"
#include "CCommand.h"
#include "CConCommandSystem.h"
#include "client_commands.h"
#include "ConCommandDefs.h"
#include "CSurvivalMode.h"
#include "CASHook.h"
#include "CMultiplayGameMgrHelper.h"
#include "CASServerManager.h"
#include "CMap.h"
#include "CHashStringPool.h"
#include "util.h"
#include "cbase.h"
#include "saverestore.h"
#include "player.h"
#include "AdminLevel.h"
#include "observer.h"
#include "portal.h"
#include "env_render_individual.h"
#include "iengineserver.h"
#include "ModelUtils.h"
#include "item_inventory.h"
#include "spectator.h"
#include "client.h"
#include "soundent.h"
#include "osprey.h"
#include "gamerules.h"
#include "game.h"
#include "skill.h"
#include "customentity.h"
#include "weapons.h"
#include "weaponinfo.h"
#include "usercmd.h"
#include "netadr.h"
#include "pm_shared.h"
#include "user_messages.h"
#include "CClassicMode.h"

#include <ctype.h>

extern DLL_GLOBAL bool		g_fGameOver;
extern DLL_GLOBAL ULONG		g_ulFrameCount;

extern int giPrecacheGrunt;

/*
 * used by kill command and disconnect command
 * ROBIN: Moved here from player.cpp, to allow multiple player models
 */
void set_suicide_frame(entvars_t* pev)
{       
	if (!FStrEq(STRING(pev->model), "models/player.mdl"))
		return; // allready gibbed

//	pev->frame		= $deatha11;
	pev->solid		= SOLID_NOT;
	pev->movetype	= MOVETYPE_TOSS;
	pev->deadflag	= DEAD_DEAD;
	pev->nextthink	= -1;
}


void UpdatePlayerCounters( edict_t *pEntity, USE_TYPE useType )
{
	CBaseEntity *counter = NULL;

	while ( ( counter = UTIL_FindEntityByClassname( counter, "game_player_counter" ) ) != NULL )
	{
		if ( counter->pev->message &&
		     ( !pEntity->v.targetname || strcmp( STRING( pEntity->v.targetname ), STRING( counter->pev->message ) ) ) )
			continue;

		counter->Use( NULL, NULL, useType, 0 );
	}
}

/*
===========
ClientConnect

called when a player connects to a server
============
*/
BOOL ClientConnect( edict_t *pEntity, const char *pszName, const char *pszAddress, char szRejectReason[ 128 ]  )
{
	unsigned char allowed = (unsigned char) g_pGameRules->ClientConnected( pEntity, pszName, pszAddress, szRejectReason );

	if ( !allowed )
	{
		ALERT( at_console, "Player %s (%s) cannot join server, reason: \"%s\"\n",
		       pszName, pszAddress, szRejectReason );
		return FALSE;
	}

	UpdatePlayerCounters( pEntity, USE_ON );
	return allowed;
}

/*
===========
ClientDisconnect

called when a player disconnects from a server

GLOBALS ASSUMED SET:  g_fGameOver
============
*/
void ClientDisconnect( edict_t *pEntity )
{
	CBasePlayer *player = GetClassPtr( (CBasePlayer *)VARS( pEntity ) );

	if ( !player )
		return;

	player->OnDisconnect();
	g_GameMgrHelper.ClearBansforListener( player->entindex() );
	g_GameMgrHelper.ClearBansforTalker( player->entindex() );

	if ( g_fGameOver )
		return;

	CServer::GetInstance()->ClientDisconnected( player );

	if ( g_pGameRules )
		g_pGameRules->ClientDisconnected( pEntity );

	g_ClientDisconnectHook.Call( 0, player );
	CSurvivalMode::GetInstance()->ClientDisconnect();
	UpdatePlayerCounters( pEntity, USE_OFF );

	char message[128];

	UTIL_FormatString( message, sizeof( message ), "- %s has left the game.\n", STRING( pEntity->v.netname ) );

	MESSAGE_BEGIN( MSG_BROADCAST, gmsgSayText );
		WRITE_BYTE( ENTINDEX( pEntity ) );
		WRITE_STRING( message );
	MESSAGE_END();

	UTIL_LogPrintf( "\"%s\" disconnected\n", PlayerLog( player->edict() ) );

	CSound *sound = CSoundEnt::SoundPointerForIndex( CSoundEnt::ClientSoundIndex( pEntity ) );

	if ( sound )
		sound->Reset();

	pEntity->v.flags = FL_NOTARGET;
	pEntity->v.takedamage = DAMAGE_NO;
	pEntity->v.solid = SOLID_NOT;
	UTIL_SetOrigin( &pEntity->v, pEntity->v.origin );
	player->GetObserver()->RemoveDeadBody();
}

/*
============
ClientKill

Player entered the suicide command

============
*/
void ClientKill( edict_t *pEntity )
{
	entvars_t *pev = &pEntity->v;
	CBasePlayer *player = (CBasePlayer *)CBaseEntity::Instance( pev );

	if ( !player || player->GetObserver()->IsObserver() || !player->IsAlive() )
		return;

	if ( player->m_fNextSuicideTime > gpGlobals->time )
		return;

	player->m_fNextSuicideTime = gpGlobals->time + 1.0f;
	pev->health -= pev->health + 10.0f;
	player->Killed( pev, GIB_NEVER );
}

/*
===========
ClientPutInServer

called each time a player is spawned
============
*/
void ClientPutInServer( edict_t *pEntity )
{
	CBasePlayer *pPlayer;

	entvars_t *pev = &pEntity->v;

	pPlayer = GetClassPtr((CBasePlayer *)pev);
	pPlayer->SetCustomDecalFrames(-1); // Assume none;

	pPlayer->m_fConnected = true;
	pPlayer->ResetOverriddenPlayerModel( true, true );

	CServer::GetInstance()->ClientPutInServer( pPlayer );

	if ( g_pGameRules )
		g_pGameRules->ClientPutIntoServer( pPlayer );

	const char *contact = CVAR_GET_STRING( "sv_contact" );

	if ( *contact )
		ClientPrint( pev, HUD_PRINTCONSOLE, "Administrative contact for this server is: %s\n", contact );

	if ( !IS_DEDICATED_SERVER() )
	{
		CBasePlayer *host = (CBasePlayer *)UTIL_PlayerByIndex( 1 );

		if ( host )
			ClientPrint( pev, HUD_PRINTCONSOLE, "Host player for this game is: \"%s\" <%s>\n", STRING( host->pev->netname ), GETPLAYERAUTHID( host->edict() ) );
	}

	pPlayer->m_iAdminLevel = ADMIN_INIT;
	pPlayer->m_iHideAdmin = 0;
	pPlayer->m_iHideXtra = 0;
	pPlayer->m_iWeaponAutoSwitch = 1;
	pPlayer->m_pInventory = NULL;

	MESSAGE_BEGIN( MSG_ONE, gmsgInvRemove, NULL, pPlayer->edict() );
		WRITE_LONG( 0 );
		WRITE_BYTE( 0 );
	MESSAGE_END();

	MESSAGE_BEGIN( MSG_ALL, gmsgSpectator );
		WRITE_BYTE( pPlayer->entindex() );
		WRITE_BYTE( 0 );
	MESSAGE_END();

	pPlayer->ResetEffects();
	pPlayer->ApplyEffects();

	char message[128];

	UTIL_FormatString( message, sizeof( message ), "- %s has joined the game.\n", STRING( pev->netname ) );

	MESSAGE_BEGIN( MSG_BROADCAST, gmsgSayText );
		WRITE_BYTE( ENTINDEX( pEntity ) );
		WRITE_STRING( message );
	MESSAGE_END();

	UTIL_LogPrintf( "\"%s\" has entered the game\n", PlayerLog( pPlayer->edict() ) );

	if ( pPlayer->CanSpawn() )
		pPlayer->Spawn();
	else
	{
		CObserver *observer = pPlayer->GetObserver();
		CBaseEntity *point = observer->FindObserverStartPoint();

		if ( observer->CanUseObserver() )
		{
			pPlayer->Spawn();
			observer->StartObserver( point->pev->origin, point->pev->angles, false );
		}
		else
			pPlayer->SpawnDead( point );
	}

	pev->effects |= EF_NOINTERP;

	g_ClientPutInServerHook.Call( 0, pPlayer );
	CSurvivalMode::GetInstance()->ClientPutInServer();
	pPlayer->m_flLastClientPutInServerTime = gpGlobals->time;
}

/*
===========
ClientCommand
called each time a player uses a "cmd" command
============
*/
void ClientCommand( edict_t *pEntity )
{
	const char *command = CMD_ARGV( 0 );

	if ( !pEntity || pEntity->free || FNullEnt( pEntity ) )
		return;

	CBasePlayer *player = dynamic_cast<CBasePlayer *>( CBaseEntity::Instance( pEntity ) );

	if ( !player )
		return;

	bool logCommand = true;

	if ( !stricmp( command, "say" ) )
		Host_Say( pEntity, 0 );
	else if ( !stricmp( command, "say_team" ) )
		Host_Say( pEntity, 1 );
	else if ( PlayerCommandResult result = PerformPlayerCommands( player, command ) )
	{
		if ( result == PLAYER_COMMAND_RETURN )
			return;

		logCommand = result == PLAYER_COMMAND_HANDLED;
	}
	else if ( !stricmp( command, "drop" ) )
	{
		if ( !player->IsAlive() )
			return;

		const char *itemName = CMD_ARGV( 1 );

		if ( !*itemName && player->m_pActiveItem )
			itemName = STRING( player->m_pActiveItem->pev->classname );

		if ( gpGlobals->time > player->m_flNextMiscCommandTime )
		{
			if ( player->m_iEffectBlockWeapons > 0 && Inventory_Count( player ) > 0 )
				Inventory_RemoveAllFromHolder( player, true, true, false );
			else
				player->DropPlayerItem( (char *)itemName );

			player->m_flNextMiscCommandTime = gpGlobals->time + 0.5f;
		}
	}
	else if ( !stricmp( command, "dropammo" ) || !stricmp( command, "dropsecammo" ) )
	{
		if ( !player->IsAlive() )
			return;

		if ( gpGlobals->time > player->m_flNextMiscCommandTime && NUMBER_OF_ENTITIES() < gpGlobals->maxEntities - 100 )
		{
			player->DropPlayerAmmo( CMD_ARGV( 1 ), true, !stricmp( command, "dropsecammo" ) );
			player->m_flNextMiscCommandTime = gpGlobals->time + 0.5f;
		}
	}
	else if ( !stricmp( command, "use" ) )
		player->SelectItem( CMD_ARGV( 1 ) );
	else if ( strstr( command, "weapon_" ) == command )
		player->SelectItem( command );
	else if ( !stricmp( command, "create" ) )
	{
		if ( !CheatsAllowed( player, "Create", false, false ) )
			logCommand = false;
		else if ( CMD_ARGC() <= 1 || !strcmp( CMD_ARGV( 1 ), "?" ) )
			ALERT( at_console, "Usage: create classname [hostile|ally (0|1)] [scale (0.0001 - 10000)]\n" );
		else
		{
			const char *className = CMD_ARGV( 1 );
			bool ally = atoi( CMD_ARGV( 2 ) ) > 0;
			CBaseEntity *entity = ClientCreateEntityByClassname( player, className, ally, (float)atof( CMD_ARGV( 3 ) ) );

			if ( entity )
				DispatchSpawn( entity->edict() );
		}
	}
	else if ( !stricmp( command, "create_grunt" ) )
	{
		if ( !CheatsAllowed( player, "Create Grunt", false, false ) )
			logCommand = false;
		else if ( !strcmp( CMD_ARGV( 1 ), "?" ) )
			ALERT( at_console, "Usage: create_grunt [hostile|ally (0|1)] [scale (0.0001 - 10000)] [weapons (64 - default)]\n" );
		else
		{
			bool ally = atoi( CMD_ARGV( 1 ) ) > 0;
			CBaseEntity *entity = ClientCreateEntityByClassname( player, "monster_human_grunt", ally, (float)atof( CMD_ARGV( 2 ) ) );

			if ( entity )
			{
				entity->pev->weapons = CMD_ARGC() > 3 ? atoi( CMD_ARGV( 3 ) ) : 64;
				DispatchSpawn( entity->edict() );
			}
		}
	}
	else if ( PerformDebugCommands( player ) || CServer::GetInstance()->ClientCommand( player, command ) ||
	          g_pGameRules->ClientCommand( player, command ) )
		logCommand = false;
	else if ( CConCommandSystem::GetInstance()->Execute( CCommand(), player, false ) != 0 )
	{
		ClientPrint( &pEntity->v, HUD_PRINTCONSOLE, "Unknown command: %s\n", command );
		logCommand = false;
	}

	LogClientCommand( player, logCommand ? command : "" );
}

/*
========================
ClientUserInfoChanged

called after the player changes
userinfo - gives dll a chance to modify it before
it gets sent into the rest of the engine.
========================
*/
void ClientUserInfoChanged( edict_t *pEntity, char *infobuffer )
{
	if ( !pEntity->pvPrivateData )
		return;

	if ( pEntity->v.netname && STRING( pEntity->v.netname )[0] &&
	     !FStrEq( STRING( pEntity->v.netname ), g_engfuncs.pfnInfoKeyValue( infobuffer, "name" ) ) )
	{
		char text[321];

		UTIL_FormatString( text, sizeof( text ), "* %s changed name to %s\n", STRING( pEntity->v.netname ),
		                   g_engfuncs.pfnInfoKeyValue( infobuffer, "name" ) );

		MESSAGE_BEGIN( MSG_ALL, gmsgSayText );
			WRITE_BYTE( ENTINDEX( pEntity ) );
			WRITE_STRING( text );
		MESSAGE_END();

		UTIL_LogPrintf( "\"%s\" changed name to \"%s<%i><%s><team1>\"\n", PlayerLog( pEntity ),
		                g_engfuncs.pfnInfoKeyValue( infobuffer, "name" ), GETPLAYERUSERID( pEntity ), GETPLAYERAUTHID( pEntity ) );
	}

	CBasePlayer *player = GetClassPtr( (CBasePlayer *) &pEntity->v );

	g_pGameRules->ClientUserInfoChanged( player, infobuffer );
}

int DispatchShouldCollide( edict_t *touched, edict_t *other )
{
	if ( !g_pGameRules )
		return 1;

	return g_pGameRules->ShouldCollide( touched, other );
}

bool g_bServerActive = false;
bool g_bMapStartCalled;

void OnMapChange( const char *nextMap )
{
	CASServerManager::GetInstance()->OnMapEnd( nextMap );
	CMap::DestroyInstance();
	g_StringPool.Clear();

	g_GameMgrHelper.ClearBans();
}

void ServerDeactivate( void )
{
	// It's possible that the engine will call this function more times than is necessary
	//  Therefore, only run it one time for each call to ServerActivate 
	if ( !g_bServerActive )
	{
		return;
	}

	g_GameMgrHelper.ClearBans();

	g_bServerActive = false;
	RemoveAllBans();

	delete g_pGameRules;
	g_pGameRules = NULL;
	g_fGameOver = TRUE;

	OnMapChange( g_szChangeLevelName );

	UTIL_CopyString( g_szChangeLevelName, "", sizeof( g_szChangeLevelName ) );
}

void ServerActivate( edict_t *pEdictList, int edictCount, int clientMax )
{
	int				i;
	CBaseEntity		*pClass;

	// Every call to ServerActivate should be matched by a call to ServerDeactivate
	g_bMapStartCalled = false;
	CNetworkProfiler::GetInstance()->Reset();
	g_bServerActive = true;

	UTIL_CopyString( g_szChangeLevelName, "", sizeof( g_szChangeLevelName ) );

	// Clients have not been initialized yet
	for ( i = 0; i < edictCount; i++ )
	{
		if ( pEdictList[i].free )
			continue;
		
		// Clients aren't necessarily initialized until ClientPutInServer()
		if ( i < clientMax || !pEdictList[i].pvPrivateData )
			continue;

		pClass = CBaseEntity::Instance( &pEdictList[i] );
		// Activate this entity if it's got a class & isn't dormant
		if ( pClass && !(pClass->pev->flags & FL_DORMANT) )
		{
			pClass->Activate();
		}
		else
		{
			ALERT( at_console, "Can't instance %s\n", STRING(pEdictList[i].v.classname) );
		}
	}

	// Link user messages here to make sure first client can get them...
	LinkUserMessages();

	MESSAGE_BEGIN( MSG_INIT, gmsgClassicMode );
		WRITE_BYTE( CClassicMode::GetInstance()->IsEnabled() );
	MESSAGE_END();

	CServer_SoundEngine::GetSoundEngine()->WriteSoundList(false);

	GlobalOspreyInitialize();

	CASServerManager::GetInstance()->MapActivate();
}


/*
================
PlayerPreThink

Called every frame before physics are run
================
*/
void PlayerPreThink( edict_t *pEntity )
{
	CBasePlayer *pPlayer = pEntity ? (CBasePlayer *) CBaseEntity::Instance( pEntity ) : NULL;

	if (pPlayer)
		pPlayer->PreThink( );
}

/*
================
PlayerPostThink

Called every frame after physics are run
================
*/
void PlayerPostThink( edict_t *pEntity )
{
	CBasePlayer *pPlayer = pEntity ? (CBasePlayer *) CBaseEntity::Instance( pEntity ) : NULL;

	if (pPlayer)
		pPlayer->PostThink( );
}



void ParmsNewLevel( void )
{
}


void ParmsChangeLevel( void )
{
	// retrieve the pointer to the save data
	SAVERESTOREDATA *pSaveData = (SAVERESTOREDATA *)gpGlobals->pSaveData;

	if ( pSaveData )
		pSaveData->connectionCount = BuildChangeList( pSaveData->levelList, MAX_LEVEL_CONNECTIONS );
}


//
// GLOBALS ASSUMED SET:  g_ulFrameCount
//
void StartFrame( void )
{
	CServer::GetInstance()->Think();

	if ( g_pGameRules )
		g_pGameRules->Think();

	if ( g_fGameOver )
		return;

	CNetworkProfiler::GetInstance()->Think();

	if ( !g_bMapStartCalled && gpGlobals->time >= 1.1f )
	{
		g_bMapStartCalled = true;
		CASServerManager::GetInstance()->MapStart();
	}

	CASServerManager *scripts = CASServerManager::GetInstance();

	if ( scripts->IsScriptLifecycleEntered() )
		scripts->Think();

	gpGlobals->teamplay = CVAR_GET_FLOAT( "teamplay" );
	g_iSkillLevel = SKILL_MEDIUM;
	g_ulFrameCount++;
}


void ClientPrecache( void )
{
	CServer_SoundEngine *sound = CServer_SoundEngine::GetSoundEngine();

	sound->PrecacheSound("player/sprayer.wav");

	sound->PrecacheSound("player/pl_fallpain3.wav");

	sound->PrecacheSound("misc/talk.wav");

	sound->PrecacheSound("common/npc_step1.wav");
	sound->PrecacheSound("common/npc_step2.wav");
	sound->PrecacheSound("common/npc_step3.wav");
	sound->PrecacheSound("common/npc_step4.wav");

	sound->PrecacheSound("items/ammopickup2.wav");

	sound->PrecacheSound("player/pl_step1.wav");
	sound->PrecacheSound("player/pl_step2.wav");
	sound->PrecacheSound("player/pl_step3.wav");
	sound->PrecacheSound("player/pl_step4.wav");
	sound->PrecacheSound("player/pl_step5.wav");
	sound->PrecacheSound("player/pl_step6.wav");
	sound->PrecacheSound("player/pl_step7.wav");
	sound->PrecacheSound("player/pl_step8.wav");

	sound->PrecacheSound("player/pl_metal1.wav");
	sound->PrecacheSound("player/pl_metal2.wav");
	sound->PrecacheSound("player/pl_metal3.wav");
	sound->PrecacheSound("player/pl_metal4.wav");

	sound->PrecacheSound("player/pl_dirt1.wav");
	sound->PrecacheSound("player/pl_dirt2.wav");
	sound->PrecacheSound("player/pl_dirt3.wav");
	sound->PrecacheSound("player/pl_dirt4.wav");
	sound->PrecacheSound("player/pl_dirt5.wav");
	sound->PrecacheSound("player/pl_dirt6.wav");
	sound->PrecacheSound("player/pl_dirt7.wav");
	sound->PrecacheSound("player/pl_dirt8.wav");

	sound->PrecacheSound("player/pl_duct1.wav");
	sound->PrecacheSound("player/pl_duct2.wav");
	sound->PrecacheSound("player/pl_duct3.wav");
	sound->PrecacheSound("player/pl_duct4.wav");

	sound->PrecacheSound("player/pl_grate1.wav");
	sound->PrecacheSound("player/pl_grate2.wav");
	sound->PrecacheSound("player/pl_grate3.wav");
	sound->PrecacheSound("player/pl_grate4.wav");

	sound->PrecacheSound("player/pl_slosh1.wav");
	sound->PrecacheSound("player/pl_slosh2.wav");
	sound->PrecacheSound("player/pl_slosh3.wav");
	sound->PrecacheSound("player/pl_slosh4.wav");

	sound->PrecacheSound("player/pl_tile1.wav");
	sound->PrecacheSound("player/pl_tile2.wav");
	sound->PrecacheSound("player/pl_tile3.wav");
	sound->PrecacheSound("player/pl_tile4.wav");
	sound->PrecacheSound("player/pl_tile5.wav");

	sound->PrecacheSound("player/pl_swim1.wav");
	sound->PrecacheSound("player/pl_swim2.wav");
	sound->PrecacheSound("player/pl_swim3.wav");
	sound->PrecacheSound("player/pl_swim4.wav");

	sound->PrecacheSound("player/pl_ladder1.wav");
	sound->PrecacheSound("player/pl_ladder2.wav");
	sound->PrecacheSound("player/pl_ladder3.wav");
	sound->PrecacheSound("player/pl_ladder4.wav");

	sound->PrecacheSound("player/pl_wood1.wav");
	sound->PrecacheSound("player/pl_wood2.wav");
	sound->PrecacheSound("player/pl_wood3.wav");
	sound->PrecacheSound("player/pl_wood4.wav");

	sound->PrecacheSound("player/pl_organic1.wav");
	sound->PrecacheSound("player/pl_organic2.wav");
	sound->PrecacheSound("player/pl_organic3.wav");
	sound->PrecacheSound("player/pl_organic4.wav");

	sound->PrecacheSound("player/pl_snow1.wav");
	sound->PrecacheSound("player/pl_snow2.wav");
	sound->PrecacheSound("player/pl_snow3.wav");
	sound->PrecacheSound("player/pl_snow4.wav");
	sound->PrecacheSound("player/pl_snow5.wav");
	sound->PrecacheSound("player/pl_snow6.wav");
	sound->PrecacheSound("player/pl_snow7.wav");
	sound->PrecacheSound("player/pl_snow8.wav");

	g_engfuncs.pfnPrecacheSound("player/pl_wade1.wav");
	g_engfuncs.pfnPrecacheSound("player/pl_wade2.wav");
	g_engfuncs.pfnPrecacheSound("player/pl_wade3.wav");
	g_engfuncs.pfnPrecacheSound("player/pl_wade4.wav");
	sound->PrecacheSound("player/pl_wade1.wav");
	sound->PrecacheSound("player/pl_wade2.wav");
	sound->PrecacheSound("player/pl_wade3.wav");
	sound->PrecacheSound("player/pl_wade4.wav");

	sound->PrecacheSound("debris/wood1.wav");
	sound->PrecacheSound("debris/wood2.wav");
	sound->PrecacheSound("debris/wood3.wav");

	sound->PrecacheSound("weapons/ric_grass1.wav");
	sound->PrecacheSound("weapons/ric_grass2.wav");
	sound->PrecacheSound("weapons/ric_grass3.wav");

	sound->PrecacheSound("debris/glass1.wav");
	sound->PrecacheSound("debris/glass2.wav");
	sound->PrecacheSound("debris/glass3.wav");

	sound->PrecacheSound("buttons/spark5.wav");
	sound->PrecacheSound("buttons/spark6.wav");

	sound->PrecacheSound("plats/train_use1.wav");

	sound->PrecacheSound("plats/vehicle_ignition.wav");

	sound->PrecacheSound("items/flashlight1.wav");
	sound->PrecacheSound("items/flashlight1.wav");

	sound->PrecacheSound("common/bodysplat.wav");

	PRECACHE_MODEL("models/player.mdl");

	sound->PrecacheSound("common/launch_glow1.wav");

	sound->PrecacheSound("common/wpn_hudoff.wav");

	sound->PrecacheSound("common/wpn_hudon.wav");

	sound->PrecacheSound("common/wpn_moveselect.wav");

	sound->PrecacheSound("common/wpn_select.wav");

	sound->PrecacheSound("common/wpn_denyselect.wav");

	sound->PrecacheSound("player/geiger6.wav");
	sound->PrecacheSound("player/geiger5.wav");
	sound->PrecacheSound("player/geiger4.wav");
	sound->PrecacheSound("player/geiger3.wav");
	sound->PrecacheSound("player/geiger2.wav");
	sound->PrecacheSound("player/geiger1.wav");

	PRECACHE_MODEL("sprites/saveme.spr");

	PRECACHE_MODEL("sprites/grenade.spr");

	sound->PrecacheSound("scientist/sci_dragoff.wav");

	sound->PrecacheSound("speech/saveme1.wav");

	sound->PrecacheSound("speech/grenade1.wav");

	sound->PrecacheSound("weapons/xbow_hitbod1.wav");
	sound->PrecacheSound("weapons/xbow_hitbod2.wav");

	sound->PrecacheSound("items/9mmclip1.wav");

	sound->PrecacheSound("weapons/357_cock1.wav");

	sound->PrecacheSound("weapons/scock1.wav");

	if (giPrecacheGrunt)
		UTIL_PrecacheOther("monster_human_grunt");

	PRECACHE_GENERIC("gfx/icons/1donor.tga");
	PRECACHE_GENERIC("gfx/icons/2donor.tga");
	PRECACHE_GENERIC("gfx/icons/3donor.tga");
	PRECACHE_GENERIC("gfx/icons/4contributor.tga");
	PRECACHE_GENERIC("gfx/icons/5artist.tga");
	PRECACHE_GENERIC("gfx/icons/6developer.tga");
	PRECACHE_GENERIC("gfx/icons/server_admin.tga");
	PRECACHE_GENERIC("gfx/icons/server_owner.tga");

	const char *adminIcon = CVAR_GET_STRING("sv_adminicon");

	if ( *adminIcon )
	{
		char path[128];

		UTIL_FormatString( path, sizeof( path ), "gfx/icons/%s.tga", adminIcon );
		PRECACHE_GENERIC((char *)STRING(AllocStringLocal(path)));
	}
}

/*
===============
GetGameDescription

Returns the descriptive name of this .dll.  E.g., Half-Life, or Team Fortress 2
===============
*/
char g_szGameDescription[64];

const char *GetGameDescription()
{
	UTIL_FormatString( g_szGameDescription, sizeof( g_szGameDescription ), "%s %s", "Sven Co-op", SVEN_GAME_VERSION_STRING );
	return g_szGameDescription;
}

/*
================
Sys_Error

Engine is going to shut down, allows setting a breakpoint in game .dll to catch that occasion
================
*/
void Sys_Error( const char *error_string )
{
	// Default case, do nothing.  MOD AUTHORS:  Add code ( e.g., _asm { int 3 }; here to cause a breakpoint for debugging your game .dlls
}

/*
================
PlayerCustomization

A new player customization has been registered on the server
UNDONE:  This only sets the # of frames of the spray can logo
animation right now.
================
*/
void PlayerCustomization( edict_t *pEntity, customization_t *pCust )
{
	CBasePlayer *pPlayer = pEntity ? (CBasePlayer *) CBaseEntity::Instance( pEntity ) : NULL;

	if (!pPlayer)
	{
		ALERT(at_console, "PlayerCustomization:  Couldn't get player!\n");
		return;
	}

	if (!pCust)
	{
		ALERT(at_console, "PlayerCustomization:  NULL customization!\n");
		return;
	}

	switch (pCust->resource.type)
	{
	case t_decal:
		pPlayer->SetCustomDecalFrames(pCust->nUserData2); // Second int is max # of frames.
		break;
	case t_sound:
	case t_skin:
	case t_model:
		// Ignore for now.
		break;
	default:
		ALERT(at_console, "PlayerCustomization:  Unknown customization type!\n");
		break;
	}
}

/*
================
SpectatorConnect

A spectator has joined the game
================
*/
void SpectatorConnect( edict_t *pEntity )
{
	CBaseSpectator *pPlayer = pEntity ? (CBaseSpectator *) CBaseEntity::Instance( pEntity ) : NULL;

	if (pPlayer)
		pPlayer->SpectatorConnect( );
}

/*
================
SpectatorConnect

A spectator has left the game
================
*/
void SpectatorDisconnect( edict_t *pEntity )
{
	CBaseSpectator *pPlayer = pEntity ? (CBaseSpectator *) CBaseEntity::Instance( pEntity ) : NULL;

	if (pPlayer)
		pPlayer->SpectatorDisconnect( );
}

/*
================
SpectatorConnect

A spectator has sent a usercmd
================
*/
void SpectatorThink( edict_t *pEntity )
{
	CBaseSpectator *pPlayer = pEntity ? (CBaseSpectator *) CBaseEntity::Instance( pEntity ) : NULL;

	if (pPlayer)
		pPlayer->SpectatorThink( );
}

////////////////////////////////////////////////////////
// PAS and PVS routines for client messaging
//

/*
================
SetupVisibility

A client can have a separate "view entity" indicating that his/her view should depend on the origin of that
view entity.  If that's the case, then pViewEntity will be non-NULL and will be used.  Otherwise, the current
entity's origin is used.  Either is offset by the view_ofs to get the eye position.

From the eye position, we set up the PAS and PVS to use for filtering network messages to the client.  At this point, we could
 override the actual PAS or PVS values, or use a different origin.

NOTE:  Do not cache the values of pas and pvs, as they depend on reusable memory in the engine, they are only good for this one frame
================
*/
void SetupVisibility( edict_t *pViewEntity, edict_t *pClient, unsigned char **pvs, unsigned char **pas )
{
	Vector org;
	edict_t *pView = pViewEntity ? pViewEntity : pClient;

	CBasePlayer *client = dynamic_cast<CBasePlayer *>( CBaseEntity::Instance( pClient ) );

	if ( !client )
		return;

	if ( client->pev->iuser2 )
	{
		CBasePlayer *target = client->GetObserver()->GetObserverTarget();

		if ( target )
			pView = target->edict();
	}

	org = pView->v.origin + pView->v.view_ofs;
	if ( pView->v.flags & FL_DUCKING )
	{
		org = org + ( VEC_HULL_MIN - VEC_DUCK_HULL_MIN );
	}

	*pvs = ENGINE_SET_PVS ( (float *)&org );
	*pas = ENGINE_SET_PAS ( (float *)&org );

	if ( client->NextPortalVisibilityGeneration() & 1 )
		client->ClearVisiblePortalSources();
	else
	{
		typedef std::unordered_set<EntityHandle<CBaseEntity>, EntityHandle<CBaseEntity>::Hash, EntityHandle<CBaseEntity>::Equal> PortalEntitySet;
		const PortalEntitySet &sources = client->GetVisiblePortalSources();

		for ( PortalEntitySet::const_iterator current = sources.begin(); current != sources.end(); ++current )
		{
			EntityHandle<CBaseEntity> handle = *current;
			CBaseEntity *source = handle;

			if ( source )
				*pvs = g_pEngineServer->AddPositionToFatPVS( source->pev->origin );
		}
	}

	client->SetPortalVisibilitySet( *pvs );
}

#include "entity_state.h"

/*
AddToFullPack

Return 1 if the entity state has been filled in for the ent and the entity will be propagated to the client, 0 otherwise

state is the server maintained copy of the state info that is transmitted to the client
a MOD could alter values copied into state to send the "host" a different look for a particular entity update, etc.
e and ent are the entity that is being added to the update, if 1 is returned
host is the player's edict of the player whom we are sending the update to
player is 1 if the ent/e is a player and 0 otherwise
pSet is either the PAS or PVS that we previous set up.  We can use it to ask the engine to filter the entity against the PAS or PVS.
we could also use the pas/ pvs that we set in SetupVisibility, if we wanted to.  Caching the value is valid in that case, but still only for the current frame
*/
int AddToFullPack( struct entity_state_s *state, int e, edict_t *ent, edict_t *host, int hostflags, int player, unsigned char *pSet )
{
	int					i;

	if ( ( ( ent->v.flags & FL_SPECTATOR ) || ent->v.effects == EF_NODRAW ) && ent != host )
		return 0;

	if ( !ent->v.modelindex || !STRING( ent->v.model ) )
		return 0;

	// Don't send entity to local client if the client says it's predicting the entity itself.
	if ( ent->v.flags & FL_SKIPLOCALHOST )
	{
		if ( ( hostflags & 1 ) && ( ent->v.owner == host ) )
			return 0;
	}
	
	if ( host->v.groupinfo )
	{
		UTIL_SetGroupTrace( host->v.groupinfo, GROUP_OP_AND );

		// Should always be set, of course
		if ( ent->v.groupinfo )
		{
			if ( g_groupop == GROUP_OP_AND )
			{
				if ( !(ent->v.groupinfo & host->v.groupinfo ) )
					return 0;
			}
			else if ( g_groupop == GROUP_OP_NAND )
			{
				if ( ent->v.groupinfo & host->v.groupinfo )
					return 0;
			}
		}

		UTIL_UnsetGroupTrace();
	}

	CBasePlayer *recipient = dynamic_cast<CBasePlayer *>( CBaseEntity::Instance( host ) );

	if ( ent != host && pSet && recipient )
	{
		bool visible = ENGINE_CHECK_VISIBILITY( ent, pSet ) != 0;
		unsigned int generation = recipient->GetPortalVisibilityGeneration();

		if ( recipient->MatchesPortalVisibilitySet( pSet ) )
		{
			CBaseEntity *entity = CBaseEntity::Instance( ent );

			if ( !( generation & 1 ) )
			{
				if ( !visible )
					return 0;

				if ( recipient->HasVisiblePortals( true ) )
					entity->m_uiPortalVisibilityGeneration[ENTINDEX( host ) - 1] = generation + 1;
			}
			else
			{
				bool visibilityOnly = false;

				if ( !visible )
				{
					if ( entity->m_uiPortalVisibilityGeneration[ENTINDEX( host ) - 1] != generation )
						return 0;

					visible = true;
					visibilityOnly = true;
				}

				if ( FClassnameIs( ent, "func_portal" ) || FClassnameIs( ent, "func_mirror" ) ||
					FClassnameIs( ent, "func_monitor" ) )
				{
					CPortal *portal = dynamic_cast<CPortal *>( entity );

					if ( portal && portal->IsActive() )
						recipient->AddVisiblePortalSource( EntityHandle<CPortal>( portal ), portal->GetSource(), visibilityOnly );
				}
			}
		}

		if ( !visible )
			return 0;
	}

	memset( state, 0, sizeof( *state ) );

	// Assign index so we can track this entity from frame to frame and
	//  delta from it.
	state->number	  = e;
	state->entityType = ENTITY_NORMAL;
	
	// Flag custom entities.
	if ( ent->v.flags & FL_CUSTOMENTITY )
	{
		state->entityType = ENTITY_BEAM;
	}

	// 
	// Copy state data
	//

	// Round animtime to nearest millisecond
	state->animtime   = (int)(1000.0 * ent->v.animtime ) / 1000.0;

	memcpy( state->origin, ent->v.origin, 3 * sizeof( float ) );
	memcpy( state->angles, ent->v.angles, 3 * sizeof( float ) );
	memcpy( state->mins, ent->v.mins, 3 * sizeof( float ) );
	memcpy( state->maxs, ent->v.maxs, 3 * sizeof( float ) );

	memcpy( state->startpos, ent->v.startpos, 3 * sizeof( float ) );
	memcpy( state->endpos, ent->v.endpos, 3 * sizeof( float ) );

	state->impacttime = ent->v.impacttime;
	state->starttime = ent->v.starttime;

	state->modelindex = ent->v.modelindex;
		
	state->frame      = ent->v.frame;

	state->skin       = ent->v.skin;
	state->effects    = ent->v.effects;

	// This non-player entity is being moved by the game .dll and not the physics simulation system
	//  make sure that we interpolate it's position on the client if it moves
	if ( !player &&
		 ent->v.animtime &&
		 ent->v.velocity[ 0 ] == 0 && 
		 ent->v.velocity[ 1 ] == 0 && 
		 ent->v.velocity[ 2 ] == 0 )
	{
		state->eflags |= EFLAG_SLERP;
	}

	state->scale	  = ent->v.scale;
	state->solid	  = ent->v.solid;
	state->colormap   = ent->v.colormap;

	state->movetype   = ent->v.movetype;
	state->sequence   = ent->v.sequence;
	state->framerate  = ent->v.framerate;
	state->body       = ent->v.body;

	for (i = 0; i < 4; i++)
	{
		state->controller[i] = ent->v.controller[i];
	}

	for (i = 0; i < 2; i++)
	{
		state->blending[i]   = ent->v.blending[i];
	}

	CEnvRenderIndividual *renderer = recipient ? recipient->GetEntityRenderOverride( ent ) : NULL;

	if ( renderer )
	{
		state->rendermode = renderer->GetRenderMode( ent->v.rendermode );
		state->renderamt = renderer->GetRenderAmt( (int) ent->v.renderamt );
		state->renderfx = renderer->GetRenderFx( ent->v.renderfx );

		const Vector &color = renderer->GetRenderColor( ent->v.rendercolor );

		state->rendercolor.r = (byte) (int) color.x;
		state->rendercolor.g = (byte) (int) color.y;
		state->rendercolor.b = (byte) (int) color.z;
	}
	else
	{
		state->rendermode = ent->v.rendermode;
		state->renderamt = (int) ent->v.renderamt;
		state->renderfx = ent->v.renderfx;
		state->rendercolor.r = (byte) (int) ent->v.rendercolor.x;
		state->rendercolor.g = (byte) (int) ent->v.rendercolor.y;
		state->rendercolor.b = (byte) (int) ent->v.rendercolor.z;
	}

	state->aiment = 0;
	if ( ent->v.aiment )
	{
		state->aiment = ENTINDEX( ent->v.aiment );
	}

	state->owner = 0;
	if ( ent->v.owner )
	{
		int owner = ENTINDEX( ent->v.owner );
		
		// Only care if owned by a player
		if ( owner >= 1 && owner <= gpGlobals->maxClients )
		{
			state->owner = owner;	
		}
	}

	if ( player )
	{
		state->basevelocity = ent->v.basevelocity;
		state->weaponmodel = MODEL_INDEX( STRING( ent->v.weaponmodel ) );
		state->spectator = ent->v.flags & FL_SPECTATOR;
		state->friction = ent->v.friction;
		state->gravity = ent->v.gravity;
		state->usehull = ( ent->v.flags & FL_DUCKING ) ? 1 : 0;
		state->health = (int) ent->v.health;
		state->iuser4 = ent->v.iuser4;
		state->fuser4 = ent->v.fuser4;

		if ( ent->v.groundentity )
			state->onground = ENTINDEX( ent->v.groundentity );
	}
	else
		state->spectator = 1;

	state->playerclass = ent->v.playerclass;
	state->gaitsequence = ent->v.gaitsequence;
	state->iuser1 = ent->v.iuser1;
	state->fuser1 = ent->v.fuser1;
	state->fuser2 = ent->v.fuser2;

	return 1;
}

// defaults for clientinfo messages
#define	DEFAULT_VIEWHEIGHT	28

/*
===================
CreateBaseline

Creates baselines used for network encoding, especially for player data since players are not spawned until connect time.
===================
*/
void CreateBaseline( int player, int eindex, struct entity_state_s *baseline, struct edict_s *entity, int playermodelindex, vec3_t player_mins, vec3_t player_maxs )
{
	baseline->origin = entity->v.origin;
	baseline->angles = entity->v.angles;
	baseline->velocity = entity->v.velocity;
	baseline->frame = entity->v.frame;
	baseline->skin = (short) entity->v.skin;
	baseline->basevelocity = entity->v.basevelocity;
	baseline->animtime = (int) ( 1000.0 * entity->v.animtime ) / 1000.0;
	baseline->effects = entity->v.effects;
	baseline->colormap = entity->v.colormap;
	baseline->sequence = entity->v.sequence;
	baseline->framerate = entity->v.framerate;
	baseline->body = entity->v.body;

	for ( int i = 0; i < 4; i++ )
		baseline->controller[i] = entity->v.controller[i];

	for ( int i = 0; i < 2; i++ )
		baseline->blending[i] = entity->v.blending[i];

	baseline->aiment = entity->v.aiment ? ENTINDEX( entity->v.aiment ) : 0;
	baseline->gaitsequence = entity->v.gaitsequence;
	baseline->iuser1 = entity->v.iuser1;
	baseline->fuser1 = entity->v.fuser1;
	baseline->fuser2 = entity->v.fuser2;

	baseline->rendermode = (byte) entity->v.rendermode;
	baseline->renderamt = (byte) (int) entity->v.renderamt;
	baseline->rendercolor.r = (byte) (int) entity->v.rendercolor.x;
	baseline->rendercolor.g = (byte) (int) entity->v.rendercolor.y;
	baseline->rendercolor.b = (byte) (int) entity->v.rendercolor.z;
	baseline->renderfx = (byte) entity->v.renderfx;

	baseline->weaponmodel = entity->v.weaponmodel;
	baseline->weaponanim = entity->v.weaponmodel;
	baseline->friction = 1.0;

	if ( player )
	{
		baseline->mins			= player_mins;
		baseline->maxs			= player_maxs;

		baseline->colormap		= eindex;
		baseline->modelindex	= playermodelindex;
		baseline->movetype		= MOVETYPE_WALK;

		baseline->scale			= entity->v.scale;
		baseline->solid			= SOLID_SLIDEBOX;
		baseline->framerate		= 1.0;
		baseline->gravity		= 1.0;
	}
	else
	{
		baseline->mins			= entity->v.mins;
		baseline->maxs			= entity->v.maxs;

		baseline->colormap		= 0;
		baseline->modelindex	= entity->v.modelindex;//SV_ModelIndex(pr_strings + entity->v.model);
		baseline->movetype		= entity->v.movetype;

		baseline->scale			= entity->v.scale;
		baseline->solid			= entity->v.solid;
		baseline->framerate		= entity->v.framerate;
		baseline->gravity		= entity->v.gravity;
	}

	baseline->fov = entity->v.fov;

	if ( entity->v.owner )
	{
		int owner = ENTINDEX( entity->v.owner );

		if ( owner >= 1 && owner <= gpGlobals->maxClients )
			baseline->owner = owner;
	}
	else
		baseline->owner = 0;

	if ( player )
	{
		baseline->basevelocity = entity->v.basevelocity;
		baseline->weaponmodel = MODEL_INDEX( STRING( entity->v.weaponmodel ) );
		baseline->gaitsequence = entity->v.gaitsequence;
		baseline->spectator = entity->v.flags & FL_SPECTATOR;
		baseline->friction = entity->v.friction;
		baseline->gravity = entity->v.gravity;
		baseline->usehull = ( entity->v.flags & FL_DUCKING ) ? 1 : 0;
		baseline->health = (int) entity->v.health;
		baseline->fuser4 = entity->v.fuser4;
	}
	else
		baseline->spectator = 1;

	baseline->playerclass = entity->v.playerclass;
}

typedef struct
{
	char name[32];
	int	 field;
} entity_field_alias_t;

#define FIELD_ORIGIN0			0
#define FIELD_ORIGIN1			1
#define FIELD_ORIGIN2			2
#define FIELD_ANGLES0			3
#define FIELD_ANGLES1			4
#define FIELD_ANGLES2			5

BOOL g_fEntityFieldsInitialized;
entity_field_alias_t entity_field_alias[]=
{
	{ "origin[0]",			0 },
	{ "origin[1]",			0 },
	{ "origin[2]",			0 },
	{ "angles[0]",			0 },
	{ "angles[1]",			0 },
	{ "angles[2]",			0 },
};

void Entity_FieldInit( struct delta_s *pFields )
{
	entity_field_alias[ FIELD_ORIGIN0 ].field		= DELTA_FINDFIELD( pFields, entity_field_alias[ FIELD_ORIGIN0 ].name );
	entity_field_alias[ FIELD_ORIGIN1 ].field		= DELTA_FINDFIELD( pFields, entity_field_alias[ FIELD_ORIGIN1 ].name );
	entity_field_alias[ FIELD_ORIGIN2 ].field		= DELTA_FINDFIELD( pFields, entity_field_alias[ FIELD_ORIGIN2 ].name );
	entity_field_alias[ FIELD_ANGLES0 ].field		= DELTA_FINDFIELD( pFields, entity_field_alias[ FIELD_ANGLES0 ].name );
	entity_field_alias[ FIELD_ANGLES1 ].field		= DELTA_FINDFIELD( pFields, entity_field_alias[ FIELD_ANGLES1 ].name );
	entity_field_alias[ FIELD_ANGLES2 ].field		= DELTA_FINDFIELD( pFields, entity_field_alias[ FIELD_ANGLES2 ].name );
}

/*
==================
Entity_Encode

Callback for sending entity_state_t info over network. 
FIXME:  Move to script
==================
*/
void Entity_Encode( struct delta_s *pFields, const unsigned char *from, const unsigned char *to )
{
	entity_state_t *f, *t;
	int localplayer = 0;

	if ( !g_fEntityFieldsInitialized )
	{
		Entity_FieldInit( pFields );
		g_fEntityFieldsInitialized = TRUE;
	}

	f = (entity_state_t *)from;
	t = (entity_state_t *)to;

	// Never send origin to local player, it's sent with more resolution in clientdata_t structure
	localplayer =  ( t->number - 1 ) == ENGINE_CURRENT_PLAYER();
	if ( localplayer )
	{
		DELTA_UNSETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN0 ].field );
		DELTA_UNSETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN1 ].field );
		DELTA_UNSETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN2 ].field );
	}

	if ( ( t->impacttime != 0 ) && ( t->starttime != 0 ) )
	{
		DELTA_UNSETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN0 ].field );
		DELTA_UNSETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN1 ].field );
		DELTA_UNSETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN2 ].field );

		DELTA_UNSETBYINDEX( pFields, entity_field_alias[ FIELD_ANGLES0 ].field );
		DELTA_UNSETBYINDEX( pFields, entity_field_alias[ FIELD_ANGLES1 ].field );
		DELTA_UNSETBYINDEX( pFields, entity_field_alias[ FIELD_ANGLES2 ].field );
	}

	if ( ( t->movetype == MOVETYPE_FOLLOW ) &&
		 ( t->aiment != 0 ) )
	{
		DELTA_UNSETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN0 ].field );
		DELTA_UNSETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN1 ].field );
		DELTA_UNSETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN2 ].field );
	}
	else if ( t->aiment != f->aiment )
	{
		DELTA_SETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN0 ].field );
		DELTA_SETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN1 ].field );
		DELTA_SETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN2 ].field );
	}
}

BOOL g_fPlayerFieldsInitialized;
entity_field_alias_t player_field_alias[]=
{
	{ "origin[0]",			0 },
	{ "origin[1]",			0 },
	{ "origin[2]",			0 },
};

void Player_FieldInit( struct delta_s *pFields )
{
	player_field_alias[ FIELD_ORIGIN0 ].field		= DELTA_FINDFIELD( pFields, player_field_alias[ FIELD_ORIGIN0 ].name );
	player_field_alias[ FIELD_ORIGIN1 ].field		= DELTA_FINDFIELD( pFields, player_field_alias[ FIELD_ORIGIN1 ].name );
	player_field_alias[ FIELD_ORIGIN2 ].field		= DELTA_FINDFIELD( pFields, player_field_alias[ FIELD_ORIGIN2 ].name );
}

/*
==================
Player_Encode

Callback for sending entity_state_t for players info over network. 
==================
*/
void Player_Encode( struct delta_s *pFields, const unsigned char *from, const unsigned char *to )
{
	entity_state_t *f, *t;
	int localplayer = 0;

	if ( !g_fPlayerFieldsInitialized )
	{
		Player_FieldInit( pFields );
		g_fPlayerFieldsInitialized = TRUE;
	}

	f = (entity_state_t *)from;
	t = (entity_state_t *)to;

	// Never send origin to local player, it's sent with more resolution in clientdata_t structure
	localplayer =  ( t->number - 1 ) == ENGINE_CURRENT_PLAYER();
	if ( localplayer )
	{
		DELTA_UNSETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN0 ].field );
		DELTA_UNSETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN1 ].field );
		DELTA_UNSETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN2 ].field );
	}

	if ( ( t->movetype == MOVETYPE_FOLLOW ) &&
		 ( t->aiment != 0 ) )
	{
		DELTA_UNSETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN0 ].field );
		DELTA_UNSETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN1 ].field );
		DELTA_UNSETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN2 ].field );
	}
	else if ( t->aiment != f->aiment )
	{
		DELTA_SETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN0 ].field );
		DELTA_SETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN1 ].field );
		DELTA_SETBYINDEX( pFields, entity_field_alias[ FIELD_ORIGIN2 ].field );
	}
}

#define CUSTOMFIELD_ORIGIN0			0
#define CUSTOMFIELD_ORIGIN1			1
#define CUSTOMFIELD_ORIGIN2			2
#define CUSTOMFIELD_ANGLES0			3
#define CUSTOMFIELD_ANGLES1			4
#define CUSTOMFIELD_ANGLES2			5
#define CUSTOMFIELD_SKIN			6
#define CUSTOMFIELD_SEQUENCE		7
#define CUSTOMFIELD_ANIMTIME		8

BOOL g_fCustomEntityFieldsInitialized;
entity_field_alias_t custom_entity_field_alias[]=
{
	{ "origin[0]",			0 },
	{ "origin[1]",			0 },
	{ "origin[2]",			0 },
	{ "angles[0]",			0 },
	{ "angles[1]",			0 },
	{ "angles[2]",			0 },
	{ "skin",				0 },
	{ "sequence",			0 },
	{ "animtime",			0 },
};

void Custom_Entity_FieldInit( struct delta_s *pFields )
{
	custom_entity_field_alias[ CUSTOMFIELD_ORIGIN0 ].field	= DELTA_FINDFIELD( pFields, custom_entity_field_alias[ CUSTOMFIELD_ORIGIN0 ].name );
	custom_entity_field_alias[ CUSTOMFIELD_ORIGIN1 ].field	= DELTA_FINDFIELD( pFields, custom_entity_field_alias[ CUSTOMFIELD_ORIGIN1 ].name );
	custom_entity_field_alias[ CUSTOMFIELD_ORIGIN2 ].field	= DELTA_FINDFIELD( pFields, custom_entity_field_alias[ CUSTOMFIELD_ORIGIN2 ].name );
	custom_entity_field_alias[ CUSTOMFIELD_ANGLES0 ].field	= DELTA_FINDFIELD( pFields, custom_entity_field_alias[ CUSTOMFIELD_ANGLES0 ].name );
	custom_entity_field_alias[ CUSTOMFIELD_ANGLES1 ].field	= DELTA_FINDFIELD( pFields, custom_entity_field_alias[ CUSTOMFIELD_ANGLES1 ].name );
	custom_entity_field_alias[ CUSTOMFIELD_ANGLES2 ].field	= DELTA_FINDFIELD( pFields, custom_entity_field_alias[ CUSTOMFIELD_ANGLES2 ].name );
	custom_entity_field_alias[ CUSTOMFIELD_SKIN ].field	= DELTA_FINDFIELD( pFields, custom_entity_field_alias[ CUSTOMFIELD_SKIN ].name );
	custom_entity_field_alias[ CUSTOMFIELD_SEQUENCE ].field= DELTA_FINDFIELD( pFields, custom_entity_field_alias[ CUSTOMFIELD_SEQUENCE ].name );
	custom_entity_field_alias[ CUSTOMFIELD_ANIMTIME ].field= DELTA_FINDFIELD( pFields, custom_entity_field_alias[ CUSTOMFIELD_ANIMTIME ].name );
}

/*
==================
Custom_Encode

Callback for sending entity_state_t info ( for custom entities ) over network. 
FIXME:  Move to script
==================
*/
void Custom_Encode( struct delta_s *pFields, const unsigned char *from, const unsigned char *to )
{
	entity_state_t *f, *t;
	int beamType;

	if ( !g_fCustomEntityFieldsInitialized )
	{
		Custom_Entity_FieldInit( pFields );
		g_fCustomEntityFieldsInitialized = TRUE;
	}

	f = (entity_state_t *)from;
	t = (entity_state_t *)to;

	beamType = t->rendermode & BEAM_TYPE_MASK;
		
	if ( beamType != BEAM_POINTS && beamType != BEAM_ENTPOINT )
	{
		DELTA_UNSETBYINDEX( pFields, custom_entity_field_alias[ CUSTOMFIELD_ORIGIN0 ].field );
		DELTA_UNSETBYINDEX( pFields, custom_entity_field_alias[ CUSTOMFIELD_ORIGIN1 ].field );
		DELTA_UNSETBYINDEX( pFields, custom_entity_field_alias[ CUSTOMFIELD_ORIGIN2 ].field );
	}

	if ( beamType != BEAM_POINTS )
	{
		DELTA_UNSETBYINDEX( pFields, custom_entity_field_alias[ CUSTOMFIELD_ANGLES0 ].field );
		DELTA_UNSETBYINDEX( pFields, custom_entity_field_alias[ CUSTOMFIELD_ANGLES1 ].field );
		DELTA_UNSETBYINDEX( pFields, custom_entity_field_alias[ CUSTOMFIELD_ANGLES2 ].field );
	}

	if ( beamType != BEAM_ENTS && beamType != BEAM_ENTPOINT )
	{
		DELTA_UNSETBYINDEX( pFields, custom_entity_field_alias[ CUSTOMFIELD_SKIN ].field );
		DELTA_UNSETBYINDEX( pFields, custom_entity_field_alias[ CUSTOMFIELD_SEQUENCE ].field );
	}

	// animtime is compared by rounding first
	// see if we really shouldn't actually send it
	if ( (int)f->animtime == (int)t->animtime )
	{
		DELTA_UNSETBYINDEX( pFields, custom_entity_field_alias[ CUSTOMFIELD_ANIMTIME ].field );
	}
}

/*
=================
RegisterEncoders

Allows game .dll to override network encoding of certain types of entities and tweak values, etc.
=================
*/
void RegisterEncoders( void )
{
	DELTA_ADDENCODER( "Entity_Encode", Entity_Encode );
	DELTA_ADDENCODER( "Custom_Encode", Custom_Encode );
	DELTA_ADDENCODER( "Player_Encode", Player_Encode );
}

int GetWeaponData( struct edict_s *player, struct weapon_data_s *info )
{
	CBasePlayer *pl = (CBasePlayer *)CBaseEntity::Instance( &player->v );

	memset( info, 0, MAX_WEAPONS * sizeof( weapon_data_t ) );

	if ( !pl )
		return 1;

	for ( int i = 0; i < MAX_ITEM_TYPES; ++i )
	{
		for ( CBasePlayerItem *item = pl->m_rgpPlayerItems[i]; item; item = item->m_pNext )
		{
			CBasePlayerWeapon *gun = (CBasePlayerWeapon *)item->GetWeaponPtr();

			if ( !gun )
				continue;

			ItemInfo II;
			memset( &II, 0, sizeof( II ) );
			gun->GetItemInfo( &II );

			if ( (unsigned int) II.iId >= MAX_WEAPONS )
				continue;

			weapon_data_t *data = &info[II.iId];

			data->m_iId = II.iId;
			data->m_iClip = gun->m_iClip;
			data->m_flTimeWeaponIdle = V_max( -0.001, gun->m_flTimeWeaponIdle );
			data->m_flNextPrimaryAttack = V_max( -0.001, gun->m_flNextPrimaryAttack );
			data->m_flNextSecondaryAttack = V_max( -0.001, gun->m_flNextSecondaryAttack );
			data->m_fInReload = gun->m_fInReload;
			data->m_fInZoom = gun->m_fInZoom;

			gun->GetWeaponData( data );
		}
	}

	return 1;
}

/*
=================
UpdateClientData

Data sent to current client only
engine sets cd to 0 before calling.
=================
*/
void UpdateClientData( const edict_t *ent, int sendweapons, struct clientdata_s *cd )
{
	if ( !ent || !ent->pvPrivateData )
		return;

	entvars_t *pev = (entvars_t *)&ent->v;
	CBasePlayer *pl = dynamic_cast<CBasePlayer *>( CBaseEntity::Instance( pev ) );
	entvars_t *pevOrg = NULL;

	if ( pl && pl->pev->iuser1 == OBS_IN_EYE )
	{
		CBasePlayer *target = pl->GetObserver()->GetObserverTarget();

		if ( target )
		{
			pevOrg = pev;
			pev = target->pev;

			CBaseEntity *entity = CBaseEntity::Instance( pev );
			pl = entity && entity->IsPlayer() ? dynamic_cast<CBasePlayer *>( entity ) : NULL;
		}
	}

	cd->flags			= pev->flags;
	cd->health			= pev->health;

	cd->viewmodel		= MODEL_INDEX( STRING( pev->viewmodel ) );

	cd->waterlevel		= pev->waterlevel;
	cd->watertype		= pev->watertype;
	cd->weapons			= pev->weapons;

	// Vectors
	cd->origin			= pev->origin;
	cd->velocity		= pev->velocity;
	cd->view_ofs		= pev->view_ofs;
	cd->punchangle		= pev->punchangle;

	cd->bInDuck			= pev->bInDuck;
	cd->flTimeStepSound = pev->flTimeStepSound;
	cd->flDuckTime		= pev->flDuckTime;
	cd->flSwimTime		= pev->flSwimTime;
	cd->waterjumptime	= pev->teleport_time;

	UTIL_CopyString( cd->physinfo, ENGINE_GETPHYSINFO( ent ), sizeof( cd->physinfo ) );

	cd->maxspeed		= pev->maxspeed;
	cd->fov				= pev->fov;
	cd->weaponanim		= pev->weaponanim;

	cd->pushmsec		= pev->pushmsec;

	//Spectator mode
	if ( pevOrg != NULL )
	{
		// don't use spec vars from chased player
		cd->iuser1			= pevOrg->iuser1;
		cd->iuser2			= pevOrg->iuser2;

		CBasePlayerItem *item = pl ? (CBasePlayerItem *)pl->m_pActiveItem : NULL;

		if ( item )
			cd->iuser3 = item->m_iBody;
	}
	else
	{
		cd->iuser1			= pev->iuser1;
		cd->iuser2			= pev->iuser2;
	}

	cd->fuser4			= pev->fuser4;

	if ( sendweapons && pl )
	{
		cd->m_flNextAttack = pl->m_flNextAttack;

		CBasePlayerItem *item = pl->m_pActiveItem;
		if ( item )
		{
			CBasePlayerWeapon *gun = (CBasePlayerWeapon *)item->GetWeaponPtr();
			if ( gun && gun->UseDecrement() )
			{
				ItemInfo II;
				memset( &II, 0, sizeof( II ) );
				gun->GetItemInfo( &II );
				cd->m_iId = II.iId;
			}
		}
	}
}

/*
=================
CmdStart

We're about to run this usercmd for the specified player.  We can set up groupinfo and masking here, etc.
This is the time to examine the usercmd for anything extra.  This call happens even if think does not.
=================
*/
void CmdStart( const edict_t *player, const struct usercmd_s *cmd, unsigned int random_seed )
{
	CBasePlayer *pl = (CBasePlayer *)CBaseEntity::Instance( (entvars_t *)&player->v );

	if ( !pl )
		return;

	if ( pl->pev->groupinfo != 0 )
	{
		UTIL_SetGroupTrace( pl->pev->groupinfo, GROUP_OP_AND );
	}

	pl->random_seed = random_seed;
}

/*
=================
CmdEnd

Each cmdstart is exactly matched with a cmd end, clean up any group trace flags, etc. here
=================
*/
void CmdEnd ( const edict_t *player )
{
	CBasePlayer *pl = (CBasePlayer *)CBaseEntity::Instance( (entvars_t *)&player->v );

	if ( !pl )
		return;

	if ( pl->pev->groupinfo != 0 )
	{
		UTIL_UnsetGroupTrace();
	}
}

/*
================================
ConnectionlessPacket

 Return 1 if the packet is valid.  Set response_buffer_size if you want to send a response packet.  Incoming, it holds the max
  size of the response_buffer, so you must zero it out if you choose not to respond.
================================
*/
int	ConnectionlessPacket( const struct netadr_s *net_from, const char *args, char *response_buffer, int *response_buffer_size )
{
	*response_buffer_size = 0;
	return 0;
}

/*
================================
GetHullBounds

  Engine calls this to enumerate player collision hulls, for prediction.  Return 0 if the hullnumber doesn't exist.
================================
*/
int GetHullBounds( int hullnumber, float *mins, float *maxs )
{
	return hullnumber >= 0 && hullnumber <= 2;
}

/*
================================
CreateInstancedBaselines

Create pseudo-baselines for items that aren't placed in the map at spawn time, but which are likely
to be created during play ( e.g., grenades, ammo packs, projectiles, corpses, etc. )
================================
*/
void CreateInstancedBaselines ( void )
{
}

/*
================================
InconsistentFile

One of the ENGINE_FORCE_UNMODIFIED files failed the consistency check for the specified player
 Return 0 to allow the client to continue, 1 to force immediate disconnection ( with an optional disconnect message of up to 256 characters )
================================
*/
int	InconsistentFile( const edict_t *player, const char *filename, char *disconnect_message )
{
	// The client DLL itself is always enforced
	if ( !stricmp( filename, "cl_dlls/client.dll" ) )
	{
		if ( player )
			UTIL_LogPrintf( "Dropped %s: Incorrect game version.\n", GETPLAYERAUTHID( (edict_t *)player ) );

		sprintf( disconnect_message, "Server is running a different game version (%s) than you.\n", SVEN_GAME_VERSION_STRING );
		return 1;
	}

	// Server doesn't care?
	if ( CVAR_GET_FLOAT( "mp_consistency" ) < 1.0f )
		return 0;

	// Default behavior is to kick the player
	sprintf( disconnect_message, "Server is enforcing file consistency for \"%s\".\n", filename );

	// Kick now with specified disconnect message.
	return 1;
}

/*
================================
AllowLagCompensation

 The game .dll should return 1 if lag compensation should be allowed ( could also just set
  the sv_unlag cvar.
 Most games right now should return 0, until client-side weapon prediction code is written
  and tested for them ( note you can predict weapons, but not do lag compensation, too, 
  if you want.
================================
*/
int AllowLagCompensation( void )
{
	return 0;
}
