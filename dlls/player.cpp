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
/*

===== player.cpp ========================================================

  functions dealing with the player

*/

#include "extdll.h"
#include "util.h"

#include "cbase.h"
#include "player.h"
#include "customentity.h"
#include "trigger_camera.h"
#include "portal.h"
#include "env_render_individual.h"
#include "item_inventory.h"
#include "CClassicMode.h"
#include "trains.h"
#include "func_vehicle.h"
#include "CAdvFuncVehicle.h"
#include "nodes.h"
#include "weapons.h"
#include "uzi.h"
#include "playerammo.h"
#include "soundent.h"
#include "monsters.h"
#include "shake.h"
#include "decals.h"
#include "gamerules.h"
#include "game.h"
#include "pm_shared.h"
#include "hltv.h"
#include "user_messages.h"
#include "CServer.h"
#include "server_support.h"
#include "server_sound.h"
#include "client_commands.h"
#include "AdminLevel.h"
#include "ConCommandDefs.h"
#include "observer.h"
#include "CSpawnPoints.h"
#include "CSurvivalMode.h"
#include "DamageInfo.h"
#include "CCVarSystem.h"
#include "CASHook.h"
#include "effects.h"
#include "env_fog.h"
#include <limits.h>

#define TIME_END_UPDATE_DELAY	60.0f
#define MAX_MOTD_CHUNK			48
#define MAX_MOTD_LENGTH			4096
#define MENU_MAPBRIEFING		4
#define TE_CUSTOM_GILDED_UZI	3

// #define DUCKFIX

extern DLL_GLOBAL ULONG		g_ulModelIndexPlayer;
extern DLL_GLOBAL bool		g_fGameOver;
extern DLL_GLOBAL	BOOL	g_fDrawLines;
bool gEvilImpulse101;
extern DLL_GLOBAL int		g_iSkillLevel;
extern DLL_GLOBAL bool		gDisplayTitle;
extern bool PM_HACK_GetBarnacleParalyze( void );


bool gInitHUD = true;

extern Vector VecBModelOrigin(entvars_t *pevBModel );

// the world node graph
extern CGraph	WorldGraph;

#define PlrHook_SkipVehicles	1
#define PlrHook_SkipUse			2

#define TRAIN_ACTIVE	0x80 
#define TRAIN_NEW		0xc0
#define TRAIN_OFF		0x00
#define TRAIN_NEUTRAL	0x01
#define TRAIN_SLOW		0x02
#define TRAIN_MEDIUM	0x03
#define TRAIN_FAST		0x04 
#define TRAIN_BACK		0x05

#define	FLASH_DRAIN_TIME	 1.2 //100 units/3 minutes
#define	FLASH_CHARGE_TIME	 0.2 // 100 units/20 seconds  (seconds per unit)

// Global Savedata for player
TYPEDESCRIPTION	CBasePlayer::m_playerSaveData[] = 
{
	DEFINE_FIELD( CBasePlayer, m_flFlashLightTime, FIELD_TIME ),
	DEFINE_FIELD( CBasePlayer, m_iFlashBattery, FIELD_INTEGER ),

	DEFINE_FIELD( CBasePlayer, m_afButtonLast, FIELD_INTEGER ),
	DEFINE_FIELD( CBasePlayer, m_afButtonPressed, FIELD_INTEGER ),
	DEFINE_FIELD( CBasePlayer, m_afButtonReleased, FIELD_INTEGER ),

	DEFINE_ARRAY( CBasePlayer, m_rgItems, FIELD_INTEGER, MAX_ITEMS ),
	DEFINE_FIELD( CBasePlayer, m_afPhysicsFlags, FIELD_INTEGER ),

	DEFINE_FIELD( CBasePlayer, m_flTimeStepSound, FIELD_TIME ),
	DEFINE_FIELD( CBasePlayer, m_flTimeWeaponIdle, FIELD_TIME ),
	DEFINE_FIELD( CBasePlayer, m_flSwimTime, FIELD_TIME ),
	DEFINE_FIELD( CBasePlayer, m_flDuckTime, FIELD_TIME ),
	DEFINE_FIELD( CBasePlayer, m_flWallJumpTime, FIELD_TIME ),

	DEFINE_FIELD( CBasePlayer, m_flSuitUpdate, FIELD_TIME ),
	DEFINE_ARRAY( CBasePlayer, m_rgSuitPlayList, FIELD_INTEGER, CSUITPLAYLIST ),
	DEFINE_FIELD( CBasePlayer, m_iSuitPlayNext, FIELD_INTEGER ),
	DEFINE_ARRAY( CBasePlayer, m_rgiSuitNoRepeat, FIELD_INTEGER, CSUITNOREPEAT ),
	DEFINE_ARRAY( CBasePlayer, m_rgflSuitNoRepeatTime, FIELD_TIME, CSUITNOREPEAT ),
	DEFINE_FIELD( CBasePlayer, m_lastDamageAmount, FIELD_INTEGER ),

	{ FIELD_EHANDLE, "m_rghPlayerItems", (int) offsetof( CBasePlayer, m_rgpPlayerItems ), MAX_ITEM_TYPES, 0 },
	{ FIELD_EHANDLE, "m_hActiveItem", (int) offsetof( CBasePlayer, m_pActiveItem ), 1, 0 },
	{ FIELD_EHANDLE, "m_hLastItem", (int) offsetof( CBasePlayer, m_pLastItem ), 1, 0 },
	
	DEFINE_ARRAY( CBasePlayer, m_rgAmmo, FIELD_INTEGER, MAX_AMMO_SLOTS ),
	DEFINE_FIELD( CBasePlayer, m_idrowndmg, FIELD_INTEGER ),
	DEFINE_FIELD( CBasePlayer, m_idrownrestored, FIELD_INTEGER ),
	DEFINE_FIELD( CBasePlayer, m_tSneaking, FIELD_TIME ),

	DEFINE_FIELD( CBasePlayer, m_iTrain, FIELD_INTEGER ),
	DEFINE_FIELD( CBasePlayer, m_bitsHUDDamage, FIELD_INTEGER ),
	DEFINE_FIELD( CBasePlayer, m_flFallVelocity, FIELD_FLOAT ),
	DEFINE_FIELD( CBasePlayer, m_iTargetVolume, FIELD_INTEGER ),
	DEFINE_FIELD( CBasePlayer, m_iWeaponVolume, FIELD_INTEGER ),
	DEFINE_FIELD( CBasePlayer, m_iExtraSoundTypes, FIELD_INTEGER ),
	DEFINE_FIELD( CBasePlayer, m_iWeaponFlash, FIELD_INTEGER ),
	DEFINE_FIELD( CBasePlayer, m_fLongJump, FIELD_CHARACTER ),
	DEFINE_FIELD( CBasePlayer, m_fInitHUD, FIELD_CHARACTER ),
	DEFINE_FIELD( CBasePlayer, m_tbdPrev, FIELD_TIME ),

	DEFINE_FIELD( CBasePlayer, m_hTank, FIELD_EHANDLE ),
	DEFINE_FIELD( CBasePlayer, m_hVehicle, FIELD_EHANDLE ),
	DEFINE_FIELD( CBasePlayer, m_iFOV, FIELD_INTEGER ),
	
	//DEFINE_FIELD( CBasePlayer, m_fDeadTime, FIELD_FLOAT ), // only used in multiplayer games
	//DEFINE_FIELD( CBasePlayer, m_flStopExtraSoundTime, FIELD_TIME ),
	//DEFINE_FIELD( CBasePlayer, m_fKnownItem, FIELD_INTEGER ), // reset to zero on load
	//DEFINE_FIELD( CBasePlayer, m_iPlayerSound, FIELD_INTEGER ),	// Don't restore, set in Precache()
	//DEFINE_FIELD( CBasePlayer, m_pentSndLast, FIELD_EDICT ),	// Don't restore, client needs reset
	//DEFINE_FIELD( CBasePlayer, m_flSndRoomtype, FIELD_FLOAT ),	// Don't restore, client needs reset
	//DEFINE_FIELD( CBasePlayer, m_flSndRange, FIELD_FLOAT ),	// Don't restore, client needs reset
	//DEFINE_FIELD( CBasePlayer, m_fNewAmmo, FIELD_INTEGER ), // Don't restore, client needs reset
	//DEFINE_FIELD( CBasePlayer, m_flgeigerRange, FIELD_FLOAT ),	// Don't restore, reset in Precache()
	//DEFINE_FIELD( CBasePlayer, m_flgeigerDelay, FIELD_FLOAT ),	// Don't restore, reset in Precache()
	//DEFINE_FIELD( CBasePlayer, m_igeigerRangePrev, FIELD_FLOAT ),	// Don't restore, reset in Precache()
	//DEFINE_FIELD( CBasePlayer, m_iStepLeft, FIELD_INTEGER ), // Don't need to restore
	//DEFINE_ARRAY( CBasePlayer, m_szTextureName, FIELD_CHARACTER, CBTEXTURENAMEMAX ), // Don't need to restore
	//DEFINE_FIELD( CBasePlayer, m_chTextureType, FIELD_CHARACTER ), // Don't need to restore
	//DEFINE_FIELD( CBasePlayer, m_fNoPlayerSound, FIELD_BOOLEAN ), // Don't need to restore, debug
	//DEFINE_FIELD( CBasePlayer, m_iUpdateTime, FIELD_INTEGER ), // Don't need to restore
	//DEFINE_FIELD( CBasePlayer, m_iClientHealth, FIELD_INTEGER ), // Don't restore, client needs reset
	//DEFINE_FIELD( CBasePlayer, m_iClientBattery, FIELD_INTEGER ), // Don't restore, client needs reset
	//DEFINE_FIELD( CBasePlayer, m_iClientHideHUD, FIELD_INTEGER ), // Don't restore, client needs reset
	//DEFINE_FIELD( CBasePlayer, m_fWeapon, FIELD_BOOLEAN ),  // Don't restore, client needs reset
	//DEFINE_FIELD( CBasePlayer, m_nCustomSprayFrames, FIELD_INTEGER ), // Don't restore, depends on server message after spawning and only matters in multiplayer
	//DEFINE_FIELD( CBasePlayer, m_vecAutoAim, FIELD_VECTOR ), // Don't save/restore - this is recomputed
	//DEFINE_ARRAY( CBasePlayer, m_rgAmmoLast, FIELD_INTEGER, MAX_AMMO_SLOTS ), // Don't need to restore
	//DEFINE_FIELD( CBasePlayer, m_fOnTarget, FIELD_BOOLEAN ), // Don't need to restore
	//DEFINE_FIELD( CBasePlayer, m_nCustomSprayFrames, FIELD_INTEGER ), // Don't need to restore
	
};	


int giPrecacheGrunt = 0;

LINK_ENTITY_TO_CLASS( player, CBasePlayer );



void CBasePlayer :: Pain( void )
{
}

/* 
 *
 */
Vector VecVelocityForDamage(float flDamage)
{
	Vector vec(RANDOM_FLOAT(-100,100), RANDOM_FLOAT(-100,100), RANDOM_FLOAT(200,300));

	if (flDamage > -50)
		vec = vec * 0.7;
	else if (flDamage > -200)
		vec = vec * 2;
	else
		vec = vec * 10;
	
	return vec;
}

#if 0 /*
static void ThrowGib(entvars_t *pev, char *szGibModel, float flDamage)
{
	edict_t *pentNew = CREATE_ENTITY();
	entvars_t *pevNew = VARS(pentNew);

	pevNew->origin = pev->origin;
	SET_MODEL(ENT(pevNew), szGibModel);
	UTIL_SetSize(pevNew, g_vecZero, g_vecZero);

	pevNew->velocity		= VecVelocityForDamage(flDamage);
	pevNew->movetype		= MOVETYPE_BOUNCE;
	pevNew->solid			= SOLID_NOT;
	pevNew->avelocity.x		= RANDOM_FLOAT(0,600);
	pevNew->avelocity.y		= RANDOM_FLOAT(0,600);
	pevNew->avelocity.z		= RANDOM_FLOAT(0,600);
	CHANGE_METHOD(ENT(pevNew), em_think, SUB_Remove);
	pevNew->ltime		= gpGlobals->time;
	pevNew->nextthink	= gpGlobals->time + RANDOM_FLOAT(10,20);
	pevNew->frame		= 0;
	pevNew->flags		= 0;
}
	
	
static void ThrowHead(entvars_t *pev, char *szGibModel, floatflDamage)
{
	SET_MODEL(ENT(pev), szGibModel);
	pev->frame			= 0;
	pev->nextthink		= -1;
	pev->movetype		= MOVETYPE_BOUNCE;
	pev->takedamage		= DAMAGE_NO;
	pev->solid			= SOLID_NOT;
	pev->view_ofs		= Vector(0,0,8);
	UTIL_SetSize(pev, Vector(-16,-16,0), Vector(16,16,56));
	pev->velocity		= VecVelocityForDamage(flDamage);
	pev->avelocity		= RANDOM_FLOAT(-1,1) * Vector(0,600,0);
	pev->origin.z -= 24;
	ClearBits(pev->flags, FL_ONGROUND);
}


*/ 
#endif

int TrainSpeed(int iSpeed, int iMax)
{
	float fSpeed, fMax;
	int iRet = 0;

	fMax = (float)iMax;
	fSpeed = iSpeed;

	fSpeed = fSpeed/fMax;

	if (iSpeed < 0)
		iRet = TRAIN_BACK;
	else if (iSpeed == 0)
		iRet = TRAIN_NEUTRAL;
	else if (fSpeed < 0.33)
		iRet = TRAIN_SLOW;
	else if (fSpeed < 0.66)
		iRet = TRAIN_MEDIUM;
	else
		iRet = TRAIN_FAST;

	return iRet;
}

void CBasePlayer :: DeathSound( void )
{
	// play one of the suit death alarms
	EMIT_GROUPNAME_SUIT(ENT(pev), "HEV_DEAD");
}

// override takehealth
// bitsDamageType indicates type of damage healed. 

bool CBasePlayer :: TakeHealth( float flHealth, int bitsDamageType, int health_cap )
{
	if ( pev->health >= pev->max_health && HasNamedPlayerItem( "weapon_medkit" )
	     && g_pGameRules->CanHaveAmmo( this, "health", 100 ) )
		GiveAmmo( (int) flHealth, "health", 100, true, NULL );

	return CBaseMonster :: TakeHealth (flHealth, bitsDamageType, health_cap );

}

bool CBasePlayer::TakeArmor( float flArmor, int bitsDamageType, int armor_cap )
{
	if ( !( pev->weapons & ( 1 << WEAPON_SUIT ) ) )
		return false;

	return CBaseMonster::TakeArmor( flArmor, bitsDamageType, armor_cap );
}

Vector CBasePlayer :: GetGunPosition( )
{
//	UTIL_MakeVectors(pev->v_angle);
//	m_HackedGunPos = pev->view_ofs;
	Vector origin;
	
	origin = pev->origin + pev->view_ofs;

	return origin;
}

extern cvar_t sk_player_arm;
extern cvar_t sk_player_chest;
extern cvar_t sk_player_head;
extern cvar_t sk_player_leg;
extern cvar_t sk_player_stomach;

//=========================================================
// TraceAttack
//=========================================================
void CBasePlayer :: TraceAttack( entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType)
{
	if ( pev->takedamage )
	{
		m_LastHitGroup = ptr->iHitgroup;

		switch ( ptr->iHitgroup )
		{
		case HITGROUP_GENERIC:
			break;
		case HITGROUP_HEAD:
			flDamage *= sk_player_head.value;
			break;
		case HITGROUP_CHEST:
			flDamage *= sk_player_chest.value;
			break;
		case HITGROUP_STOMACH:
			flDamage *= sk_player_stomach.value;
			break;
		case HITGROUP_LEFTARM:
		case HITGROUP_RIGHTARM:
			flDamage *= sk_player_arm.value;
			break;
		case HITGROUP_LEFTLEG:
		case HITGROUP_RIGHTLEG:
			flDamage *= sk_player_leg.value;
			break;
		default:
			break;
		}

		if ( bitsDamageType == DMG_SNIPER )
			UTIL_BloodStream( ptr->vecEndPos, ptr->vecPlaneNormal, 72, flDamage * 3 );

		if ( BloodColor() != DONT_BLEED && ( bitsDamageType == DMG_BULLET || bitsDamageType == DMG_SNIPER ) )
		{
			RANDOM_LONG( 0, 1 );
			EMIT_SOUND_DYN( ENT( pev ), CHAN_BODY, "weapons/bullet_hit1.wav", 1.0, ATTN_NORM, 0, PITCH_NORM, 0, false, g_vecZero );
		}

		int bloodColor = BloodColor();
		SpawnBlood(ptr->vecEndPos, bloodColor, flDamage);// a little surface blood.
		TraceBleed( flDamage, vecDir, ptr, bitsDamageType );
		AddMultiDamage( pevAttacker, this, flDamage, bitsDamageType );
	}
}

/*
	Take some damage.  
	NOTE: each call to TakeDamage with bitsDamageType set to a time-based damage
	type will cause the damage time countdown to be reset.  Thus the ongoing effects of poison, radiation
	etc are implemented with subsequent calls to TakeDamage using DMG_GENERIC.
*/

#define ARMOR_RATIO	 0.05f	// Armor Takes 95% of the damage
#define ARMOR_BONUS  0.2f	// Each Point of Armor is worth 1/x points of health

int CBasePlayer :: TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType )
{
	if ( !pev->takedamage )
		return 0;

	CBaseEntity *pInflictor = CBaseEntity::Instance( pevInflictor );
	CBaseEntity *pAttacker = CBaseEntity::Instance( pevAttacker );
	DamageInfo info;

	SetDamageInfo( &info, this, pInflictor, pAttacker, flDamage, bitsDamageType );
	g_PlayerTakeDamageHook.Call( 0, &info );
	GetDamageInfo( &info, NULL, &pInflictor, &pAttacker, &flDamage, &bitsDamageType );

	pevInflictor = pInflictor ? pInflictor->pev : NULL;
	pevAttacker = pAttacker ? pAttacker->pev : NULL;
	m_bitsLastDamageType = bitsDamageType;

	// have suit diagnose the problem - ie: report damage type
	int bitsDamage = bitsDamageType;
	int ffound = TRUE;
	int fmajor;
	int fcritical;
	int fTookDamage;
	int ftrivial;
	float flRatio;
	float flBonus;
	float flHealthPrev = pev->health;

	flBonus = ARMOR_BONUS;
	flRatio = ARMOR_RATIO;

	if ( ( bitsDamageType & DMG_BLAST ) && g_pGameRules->IsMultiplayer() )
	{
		// blasts damage armor more.
		flBonus *= 2;
	}

	if ( pev->waterlevel > WATERLEVEL_DRY )
	{
		if ( bitsDamageType & DMG_ACID )
			flBonus *= pev->waterlevel;
		else if ( bitsDamageType & DMG_BURN )
			flBonus *= 2 * pev->waterlevel;
	}

	// Already dead
	if ( !IsAlive() || IsObserver() )
		return 0;
	// go take the damage first

	
	if ( !g_pGameRules->FPlayerCanTakeDamage( this, pAttacker ) )
	{
		// Refuse the damage
		return 0;
	}

	if ( pAttacker && pAttacker->IsMonster() )
		flDamage *= pAttacker->MyMonsterPointer()->m_flEffectDamage;

	GetDamagePoints( pevAttacker, pevInflictor, flDamage );

	// keep track of amount of damage last sustained
	m_lastDamageAmount = flDamage > (float) INT_MAX ? INT_MAX : (int) flDamage;

	// Armor. 
	if (pev->armorvalue && !(bitsDamageType & (DMG_FALL | DMG_DROWN | DMG_SNIPER)) )// armor doesn't protect against fall, drown or sniper damage!
	{
		float flNew = flDamage * flRatio;

		float flArmor;

		flArmor = (flDamage - flNew) * flBonus;

		// Does this use more armor than we have?
		if (flArmor > pev->armorvalue)
		{
			flArmor = pev->armorvalue;
			flArmor *= (1/flBonus);
			flNew = flDamage - flArmor;
			pev->armorvalue = 0;
		}
		else
			pev->armorvalue -= flArmor;
		
		flDamage = flNew;
	}

	// this cast to INT is critical!!! If a player ends up with 0.5 health, the engine will get that
	// as an int (zero) and think the player is dead! (this will incite a clientside screentilt, etc)
	fTookDamage = CBaseMonster::TakeDamage(pevInflictor, pevAttacker, (int)flDamage, bitsDamageType);

	// reset damage time countdown for each type of time based damage player just sustained

	{
		for (int i = 0; i < CDMG_TIMEBASED; i++)
			if (bitsDamageType & (DMG_PARALYZE << i))
				m_rgbTimeBasedDamage[i] = 0;
	}


	// how bad is it, doc?

	ftrivial = (pev->health > 75 || m_lastDamageAmount < 5);
	fmajor = (m_lastDamageAmount > 25);
	fcritical = (pev->health < 30);

	// handle all bits set in this damage message,
	// let the suit give player the diagnosis

	// UNDONE: add sounds for types of damage sustained (ie: burn, shock, slash )

	// UNDONE: still need to record damage and heal messages for the following types

		// DMG_BURN	
		// DMG_FREEZE
		// DMG_BLAST
		// DMG_SHOCK

	m_bitsDamageType |= bitsDamage; // Save this so we can report it to the client
	m_bitsHUDDamage = -1;  // make sure the damage bits get resent

	while (fTookDamage && (!ftrivial || (bitsDamage & DMG_TIMEBASED)) && ffound && bitsDamage)
	{
		ffound = FALSE;

		if (bitsDamage & DMG_CLUB)
		{
			if (fmajor)
				SetSuitUpdate("!HEV_DMG4", FALSE, SUIT_NEXT_IN_30SEC);	// minor fracture
			bitsDamage &= ~DMG_CLUB;
			ffound = TRUE;
		}
		if (bitsDamage & (DMG_FALL | DMG_CRUSH))
		{
			if (fmajor)
				SetSuitUpdate("!HEV_DMG5", FALSE, SUIT_NEXT_IN_30SEC);	// major fracture
			else
				SetSuitUpdate("!HEV_DMG4", FALSE, SUIT_NEXT_IN_30SEC);	// minor fracture
	
			bitsDamage &= ~(DMG_FALL | DMG_CRUSH);
			ffound = TRUE;
		}
		
		if (bitsDamage & DMG_BULLET)
		{
			if (m_lastDamageAmount > 5)
				SetSuitUpdate("!HEV_DMG6", FALSE, SUIT_NEXT_IN_30SEC);	// blood loss detected
			//else
			//	SetSuitUpdate("!HEV_DMG0", FALSE, SUIT_NEXT_IN_30SEC);	// minor laceration
			
			bitsDamage &= ~DMG_BULLET;
			ffound = TRUE;
		}

		if (bitsDamage & DMG_SLASH)
		{
			if (fmajor)
				SetSuitUpdate("!HEV_DMG1", FALSE, SUIT_NEXT_IN_30SEC);	// major laceration
			else
				SetSuitUpdate("!HEV_DMG0", FALSE, SUIT_NEXT_IN_30SEC);	// minor laceration

			bitsDamage &= ~DMG_SLASH;
			ffound = TRUE;
		}
		
		if (bitsDamage & DMG_SONIC)
		{
			if (fmajor)
				SetSuitUpdate("!HEV_DMG2", FALSE, SUIT_NEXT_IN_1MIN);	// internal bleeding
			bitsDamage &= ~DMG_SONIC;
			ffound = TRUE;
		}

		if (bitsDamage & (DMG_POISON | DMG_PARALYZE))
		{
			SetSuitUpdate("!HEV_DMG3", FALSE, SUIT_NEXT_IN_1MIN);	// blood toxins detected
			bitsDamage &= ~(DMG_POISON | DMG_PARALYZE);
			ffound = TRUE;
		}

		if (bitsDamage & DMG_ACID)
		{
			SetSuitUpdate("!HEV_DET1", FALSE, SUIT_NEXT_IN_1MIN);	// hazardous chemicals detected
			bitsDamage &= ~DMG_ACID;
			ffound = TRUE;
		}

		if (bitsDamage & DMG_NERVEGAS)
		{
			SetSuitUpdate("!HEV_DET0", FALSE, SUIT_NEXT_IN_1MIN);	// biohazard detected
			bitsDamage &= ~DMG_NERVEGAS;
			ffound = TRUE;
		}

		if (bitsDamage & DMG_RADIATION)
		{
			SetSuitUpdate("!HEV_DET2", FALSE, SUIT_NEXT_IN_1MIN);	// radiation detected
			bitsDamage &= ~DMG_RADIATION;
			ffound = TRUE;
		}
		if (bitsDamage & DMG_SHOCK)
		{
			bitsDamage &= ~DMG_SHOCK;
			ffound = TRUE;
		}
	}

	if (!(bitsDamage & DMG_FALL))
		pev->punchangle.x = -2;

	if (fTookDamage && !ftrivial && fmajor && flHealthPrev >= 75) 
	{
		// first time we take major damage...
		// turn automedic on if not on
		SetSuitUpdate("!HEV_MED1", FALSE, SUIT_NEXT_IN_30MIN);	// automedic on

		// give morphine shot if not given recently
		SetSuitUpdate("!HEV_HEAL7", FALSE, SUIT_NEXT_IN_30MIN);	// morphine shot
	}
	
	if (fTookDamage && !ftrivial && fcritical && flHealthPrev < 75)
	{

		// already took major damage, now it's critical...
		if (pev->health < 6)
			SetSuitUpdate("!HEV_HLTH3", FALSE, SUIT_NEXT_IN_10MIN);	// near death
		else if (pev->health < 20)
			SetSuitUpdate("!HEV_HLTH2", FALSE, SUIT_NEXT_IN_10MIN);	// health critical
	
		// give critical health warnings
		if (!RANDOM_LONG(0,3) && flHealthPrev < 50)
			SetSuitUpdate("!HEV_DMG7", FALSE, SUIT_NEXT_IN_5MIN); //seek medical attention
	}

	// if we're taking time based damage, warn about its continuing effects
	if (fTookDamage && (bitsDamageType & DMG_TIMEBASED) && flHealthPrev < 75)
		{
			if (flHealthPrev < 50)
			{
				if (!RANDOM_LONG(0,3))
					SetSuitUpdate("!HEV_DMG7", FALSE, SUIT_NEXT_IN_5MIN); //seek medical attention
			}
			else
				SetSuitUpdate("!HEV_HLTH1", FALSE, SUIT_NEXT_IN_10MIN);	// health dropping
		}

	return fTookDamage;
}

//=========================================================
// PackDeadPlayerItems - drop the weapons and ammo selected by the game rules
//=========================================================
void CBasePlayer::PackDeadPlayerItems( void )
{
	int weaponRules = g_pGameRules->DeadPlayerWeapons( this );
	int ammoRules = g_pGameRules->DeadPlayerAmmo( this );

	if ( !CanDropPlayerItem( NULL ) )
		return;

	if ( weaponRules != GR_PLR_DROP_GUN_NO )
	{
		if ( m_pActiveItem )
		{
			CBasePlayerWeapon *weapon = (CBasePlayerWeapon *) m_pActiveItem->GetWeaponPtr();

			if ( weapon )
				weapon->FinishReload();
		}

		if ( m_pActiveItem && m_pActiveItem->m_iId == WEAPON_SHOCKRIFLE )
			DropPlayerItem( (char *) STRING( m_pActiveItem->pev->classname ) );
	}

	if ( weaponRules == GR_PLR_DROP_GUN_ACTIVE )
	{
		if ( !m_pActiveItem )
			return;

		CBasePlayerItem *weapon = m_pActiveItem->GetWeaponPtr();

		if ( !weapon )
			return;

		int primaryAmmo = 0;
		int secondaryAmmo = 0;

		if ( ammoRules == GR_PLR_DROP_AMMO_ACTIVE )
		{
			int ammoIndex = weapon->PrimaryAmmoIndex();

			if ( ammoIndex >= 0 )
			{
				primaryAmmo = m_rgAmmo[ammoIndex];
				m_rgAmmo[ammoIndex] = 0;
			}

			ammoIndex = weapon->SecondaryAmmoIndex();

			if ( ammoIndex >= 0 )
			{
				secondaryAmmo = m_rgAmmo[ammoIndex];
				m_rgAmmo[ammoIndex] = 0;
			}
		}

		weapon->DetachFromPlayer();
		DropItem( weapon, primaryAmmo, secondaryAmmo, false, static_cast<DROP_TYPE>( 2 ) );
		return;
	}

	if ( weaponRules == GR_PLR_DROP_GUN_NO && ammoRules == GR_PLR_DROP_AMMO_NO )
		return;

	if ( !HasWeapons() && !HasAmmo() )
		return;

	CWeaponBox *pWeaponBox = (CWeaponBox *)CBaseEntity::Create( "weaponbox", pev->origin, pev->angles, false, edict() );

	if ( !pWeaponBox )
		return;

	pWeaponBox->m_dropType = DROP_PLAYER_DEATH;

	pWeaponBox->pev->angles.x = 0;// don't let weaponbox tilt.
	pWeaponBox->pev->angles.z = 0;

	pWeaponBox->pev->spawnflags |= SF_CREATEDWEAPON;
	pWeaponBox->pev->velocity = pev->velocity;

	PackWeapons( this, pWeaponBox );
	PackAmmo( this, pWeaponBox );// now strip off everything that wasn't handled by the code above.
}

void CBasePlayer::RemoveAllItems( bool removeSuit, bool removeLongJump )
{
	DeactivateSatchels( this );

	if ( m_pActiveItem )
	{
		ResetAutoaim();

		if ( m_pActiveItem )
			m_pActiveItem->Holster();

		m_pActiveItem = NULL;
	}

	m_pLastItem = NULL;

	for ( int slot = 0; slot < MAX_ITEM_TYPES; ++slot )
	{
		CBasePlayerItem *item = m_rgpPlayerItems[slot];

		while ( item )
		{
			item->Kill();
			item = item->m_pNext;
		}

		m_rgpPlayerItems[slot] = NULL;
	}

	m_pActiveItem = NULL;

	pev->viewmodel = 0;
	pev->weaponmodel = 0;

	if ( removeSuit )
		pev->weapons = 0;

	if ( removeLongJump )
	{
		m_fLongJump = FALSE;
		g_engfuncs.pfnSetPhysicsKeyValue( edict(), "slj", "0" );
		g_engfuncs.pfnSetPhysicsKeyValue( edict(), "nolj", "0" );
	}

	memset( m_rgAmmo, 0, sizeof( m_rgAmmo ) );

	UpdateClientData();
}

/*
 * GLOBALS ASSUMED SET:  g_ulModelIndexPlayer
 *
 * ENTITY_METHOD(PlayerDie)
 */
entvars_t *g_pevLastInflictor;  // Set in combat.cpp.  Used to pass the damage inflictor for death messages.
								// Better solution:  Add as parameter to all Killed() functions.

void CBasePlayer::Killed( entvars_t *pevAttacker, int iGib )
{
	edict_t *attacker = ENT( pevAttacker );
	g_PlayerKilledHook.Call( 0, this, attacker ? CBaseEntity::Instance( attacker ) : NULL, iGib );
	CSurvivalMode::GetInstance()->PlayerKilled();

	CSound *pSound;

	STOP_SOUND( edict(), CHAN_STATIC, "weapons/egon_run3.wav" );

	if ( pev->health > 0 )
		pev->health = 0;

	if ( m_afPhysicsFlags & PFLAG_ONBARNACLE )
		BarnacleVictimReleased();

	// Holster weapon immediately, to allow it to cleanup
	if ( m_pActiveItem )
		m_pActiveItem->Holster( );

	if ( m_flRespawnDelayTime < 0 )
		m_flRespawnDelayTime = 0;

	if ( iGib != GIB_NOPENALTY )
		g_pGameRules->PlayerKilled( this, pevAttacker, g_pevLastInflictor );

	if ( m_hTank != NULL )
	{
		m_hTank->Use( this, this, USE_OFF, 0 );
	}

	if ( m_hVehicle )
		( (CAdvFuncVehicle *) (CBaseEntity *) m_hVehicle )->PlayerExit( this, true );

	// this client isn't going to be thinking for a while, so reset the sound until they respawn
	pSound = CSoundEnt::SoundPointerForIndex( CSoundEnt::ClientSoundIndex( edict() ) );
	{
		if ( pSound )
		{
			pSound->Reset();
		}
	}

	if ( pev->flags & FL_DUCKING )
		pev->bInDuck = TRUE;

	ClearBits( pev->flags, FL_DUCKING );
	pev->button &= ~IN_DUCK;
	UTIL_SetSize( pev, VEC_HULL_MIN, VEC_HULL_MAX );

	SetAnimation( PLAYER_DIE );
	
	pev->modelindex = g_ulModelIndexPlayer;    // don't use eyes

	pev->deadflag		= DEAD_DYING;
	pev->solid			= SOLID_NOT;
	ClearBits( pev->flags, FL_ONGROUND );

	// clear out the suit message cache so we don't keep chattering
	SetSuitUpdate(NULL, FALSE, 0);

	// send "health" update message to zero
	m_iClientHealth = 0;
	MESSAGE_BEGIN( MSG_ONE, gmsgHealth, NULL, pev );
		WRITE_LONG( m_iClientHealth );
	MESSAGE_END();

	m_iClientArmor = -1;

	// Tell Ammo Hud that the player is dead
	SendNoCurrentWeapon();

	// reset FOV
	m_iFOV = m_iClientFOV = 0;

	MESSAGE_BEGIN( MSG_ONE, gmsgSetFOV, NULL, pev );
		WRITE_BYTE(0);
	MESSAGE_END();

	SendVModelPos( 0, g_vecZero );

	// UNDONE: Put this in, but add FFADE_PERMANENT and make fade time 8.8 instead of 4.12
	// UTIL_ScreenFade( edict(), Vector(128,0,0), 6, 15, 255, FFADE_OUT | FFADE_MODULATE );

	FlashlightTurnOff();
	m_afPhysicsFlags &= ~PFLAG_ONTRAIN;
	m_iTrain = TRAIN_NEW | TRAIN_OFF;
	pev->flags &= ~FL_ONTRAIN;
	m_flTimeOfLastDeath = gpGlobals->time;

	if ( ( pev->health < -50 && iGib != GIB_NEVER ) || iGib == GIB_ALWAYS )
	{
		pev->solid			= SOLID_NOT;
		GibMonster();	// This clears pev->model
		pev->effects |= EF_NODRAW;
	}
	else
	{
		DeathSound();
	}
	
	pev->angles.x = 0;
	pev->angles.z = 0;

	SetThink(&CBasePlayer::PlayerDeathThink);
	pev->nextthink = gpGlobals->time + 0.1;
}


// Set the activity based on an event or current state
void CBasePlayer::SetAnimation( PLAYER_ANIM playerAnim, int iParam )
{
	int animDesired = -1;
	float speed = pev->velocity.Length2D();
	char szAnim[64];

	if ( pev->flags & FL_FROZEN )
	{
		speed = 0;
		playerAnim = PLAYER_IDLE;
	}

	if ( !IsAlive() )
		playerAnim = PLAYER_DIE;

	switch ( playerAnim )
	{
	case PLAYER_IDLE:
		m_IdealActivity = ACT_IDLE;
		break;
	case PLAYER_WALK:
		if ( pev->waterlevel > WATERLEVEL_FEET || ( pev->waterlevel == WATERLEVEL_FEET && !( pev->flags & FL_ONGROUND ) ) )
			m_IdealActivity = speed > 32 || ( pev->flags & FL_DUCKING ) ? ACT_SWIM : ACT_HOVER;
		else if ( pev->waterlevel < WATERLEVEL_FEET && !( pev->flags & FL_ONGROUND )
			&& ( m_Activity == ACT_HOP || m_Activity == ACT_LEAP ) )
			m_IdealActivity = m_Activity;
		else
			m_IdealActivity = ACT_WALK;
		break;
	case PLAYER_JUMP:
		m_IdealActivity = ACT_HOP;
		break;
	case PLAYER_SUPERJUMP:
		m_IdealActivity = ACT_LEAP;
		break;
	case PLAYER_DIE:
		m_IdealActivity = ACT_DIESIMPLE;
		m_IdealActivity = GetDeathActivity();
		break;
	case PLAYER_ATTACK1:
	case PLAYER_RELOAD:
	case PLAYER_DEPLOY:
		if ( m_Activity == ACT_HOVER || m_Activity == ACT_SWIM || m_Activity == ACT_LEAP
			|| m_Activity == ACT_DIESIMPLE || ( m_Activity == ACT_HOP && playerAnim != PLAYER_ATTACK1 ) )
			m_IdealActivity = m_Activity;
		else if ( playerAnim == PLAYER_ATTACK1 )
			m_IdealActivity = ACT_RANGE_ATTACK1;
		else if ( playerAnim == PLAYER_RELOAD )
			m_IdealActivity = ACT_RELOAD;
		else
			m_IdealActivity = ACT_ARM;
		break;
	case PLAYER_BARNACLE_HIT:
		m_IdealActivity = ACT_BARNACLE_HIT;
		break;
	case PLAYER_BARNACLE_PULL:
		m_IdealActivity = ACT_BARNACLE_PULL;
		break;
	case PLAYER_BARNACLE_CHOMP:
		m_IdealActivity = ACT_BARNACLE_CHOMP;
		break;
	case PLAYER_BARNACLE_CHEW:
		m_IdealActivity = ACT_BARNACLE_CHEW;
		break;
	}

	switch ( m_IdealActivity )
	{
	case ACT_RANGE_ATTACK1:
	case ACT_RELOAD:
	case ACT_ARM:
		if ( m_pActiveItem )
		{
			const char *action = "shoot_";
			const char *extension = m_szAnimExtention;
			CUzi *uzi = NULL;

			if ( m_IdealActivity != ACT_ARM && m_pActiveItem->m_iId == WEAPON_UZI )
				uzi = dynamic_cast<CUzi *>( m_pActiveItem->GetWeaponPtr() );

			if ( m_IdealActivity == ACT_ARM )
			{
				action = "draw_";
			}
			else if ( m_IdealActivity == ACT_RELOAD )
			{
				action = "reload_";

				if ( uzi && uzi->m_fIsAkimbo )
				{
					if ( uzi->m_iNextReloadAnim == UZI_AKIMBO_RELOAD_LEFT
						|| ( uzi->m_iNextReloadAnim == -1 && uzi->m_iReloadSide == UZI_AKIMBO_RELOAD_RIGHT ) )
						extension = "uzis_left";
					else
						extension = "uzis_right";
				}
			}
			else
			{
				switch ( m_pActiveItem->m_iId )
				{
				case WEAPON_UZI:
					if ( uzi && uzi->m_fIsAkimbo )
					{
						if ( uzi->m_iClip <= 0 )
							extension = "uzis_left";
						else if ( uzi->m_iClip2 <= 0 )
							extension = "uzis_right";
						else
							extension = "uzis_both";
						break;
					}
				case WEAPON_PIPEWRENCH:
					if ( iParam >= 1 && iParam <= 3 )
					{
						if ( iParam == 1 )
							action = "cock_";
						else if ( iParam == 2 )
							action = "hold_";

						extension = "wrench";
					}
					break;
				case WEAPON_HANDGRENADE:
					if ( iParam == 1 || iParam == 2 )
					{
						action = iParam == 1 ? "cock_" : "hold_";
						extension = "gren";
					}
					break;
				case WEAPON_M16:
					if ( iParam == 1 || iParam == 2 )
					{
						action = iParam == 1 ? "reload_" : "shoot_";
						extension = "m203";
					}
					break;
				}
			}

			UTIL_CopyString( szAnim, ( pev->flags & FL_DUCKING ) ? "crouch_" : "ref_", sizeof( szAnim ) );
			UTIL_AppendString( szAnim, action, sizeof( szAnim ) );
			UTIL_AppendString( szAnim, extension, sizeof( szAnim ) );
			animDesired = LookupSequence( szAnim );

			if ( animDesired == -1 )
				animDesired = 0;

			if ( m_IdealActivity != ACT_RANGE_ATTACK1 || pev->sequence != animDesired || !m_fSequenceLoops )
				pev->frame = 0;

			pev->effects |= EF_NOINTERP;
			m_Activity = m_IdealActivity;
			pev->sequence = animDesired;
			ResetSequenceInfo();
		}
		break;
	case ACT_IDLE:
	case ACT_WALK:
		if ( ( m_Activity == ACT_RANGE_ATTACK1 || m_Activity == ACT_ARM || m_Activity == ACT_RELOAD )
			&& !m_fSequenceFinished )
		{
			animDesired = pev->sequence;
		}
		else
		{
			if ( HasWeapons() )
			{
				UTIL_CopyString( szAnim, ( pev->flags & FL_DUCKING ) ? "crouch_aim_" : "ref_aim_", sizeof( szAnim ) );
				UTIL_AppendString( szAnim, m_szAnimExtention, sizeof( szAnim ) );
			}
			else if ( m_IdealActivity == ACT_IDLE )
				UTIL_CopyString( szAnim, "Idle", sizeof( szAnim ) );
			else if ( pev->flags & FL_DUCKING )
				UTIL_CopyString( szAnim, "crawl", sizeof( szAnim ) );
			else
				UTIL_CopyString( szAnim, speed > 220 ? "Run2" : "walk2handed", sizeof( szAnim ) );

			animDesired = LookupSequence( szAnim );

			if ( animDesired == -1 )
				animDesired = 0;

			m_Activity = m_IdealActivity;
			m_GaitActivity = ACT_RESET;
		}
		break;
	case ACT_BARNACLE_HIT:
	case ACT_BARNACLE_PULL:
	case ACT_BARNACLE_CHOMP:
	case ACT_BARNACLE_CHEW:
	case ACT_SWIM:
	case ACT_HOP:
	case ACT_HOVER:
		if ( m_IdealActivity == ACT_BARNACLE_PULL && m_Activity == ACT_BARNACLE_HIT
			&& pev->frame < 9.0f )
			return;

		if ( m_IdealActivity == ACT_BARNACLE_CHEW && m_Activity == ACT_BARNACLE_CHOMP
			&& pev->frame < 36.0f )
			return;

		if ( m_Activity == m_IdealActivity )
			return;

		animDesired = LookupActivity( m_IdealActivity );

		if ( pev->sequence != animDesired )
		{
			m_Activity = m_IdealActivity;
			m_GaitActivity = ACT_RESET;
			pev->gaitsequence = 0;
			pev->sequence = animDesired;
			pev->frame = 0;
			ResetSequenceInfo();
		}
		return;
	default:
		if ( m_Activity == m_IdealActivity )
			return;

		m_Activity = m_IdealActivity;
		animDesired = LookupActivity( m_IdealActivity );

		if ( pev->sequence != animDesired )
		{
			pev->gaitsequence = 0;
			pev->sequence = animDesired;
			pev->frame = 0;
			ResetSequenceInfo();
		}
		return;
	}

	if ( pev->flags & FL_DUCKING )
		pev->gaitsequence = LookupActivity( speed == 0 ? ACT_CROUCHIDLE : ACT_CROUCH );
	else if ( speed > 220 && ( IsOnLadder() || ( pev->flags & FL_ONGROUND ) ) && pev->groundentity )
		pev->gaitsequence = LookupActivity( ACT_RUN );
	else if ( !( pev->flags & FL_ONGROUND ) || !pev->groundentity )
		pev->gaitsequence = LookupActivity( ACT_HOP );
	else if ( speed > 0 )
		pev->gaitsequence = LookupActivity( ACT_WALK );
	else
		pev->gaitsequence = 0;

	if ( pev->sequence != animDesired )
	{
		pev->sequence = animDesired;
		pev->frame = 0;
		m_Activity = m_IdealActivity;
		ResetSequenceInfo();

		if ( m_Activity == ACT_RELOAD && m_pActiveItem )
		{
			switch ( m_pActiveItem->m_iId )
			{
			case WEAPON_PYTHON:
			case WEAPON_CROSSBOW:
				break;
			case WEAPON_RPG:
			case WEAPON_UZI:
				pev->framerate = 0.6f;
				break;
			default:
				pev->framerate = 1;
				break;
			}
		}
	}
}

/*
===========
WaterMove
============
*/
#define AIRTIME	12		// lung full of air lasts this many seconds

void CBasePlayer::WaterMove()
{
	if (pev->movetype == MOVETYPE_NOCLIP)
		return;

	if (pev->health <= 0)
		return;

	// waterlevel 0 - not in water
	// waterlevel 1 - feet in water
	// waterlevel 2 - waist in water
	// waterlevel 3 - head in water

	if (pev->waterlevel != WATERLEVEL_HEAD) 
	{
		// not underwater
		
		// play 'up for air' sound
		if (pev->air_finished < gpGlobals->time)
			EMIT_SOUND(ENT(pev), CHAN_VOICE, "player/pl_wade1.wav", 1, ATTN_NORM);
		else if (pev->air_finished < gpGlobals->time + 9)
			EMIT_SOUND(ENT(pev), CHAN_VOICE, "player/pl_wade2.wav", 1, ATTN_NORM);

		pev->air_finished = ( m_flEffectRespiration + AIRTIME ) + gpGlobals->time;
		pev->dmg = 2;

		// if we took drowning damage, give it back slowly
		if (m_idrowndmg > m_idrownrestored)
		{
			// set drowning damage bit.  hack - dmg_drownrecover actually
			// makes the time based damage code 'give back' health over time.
			// make sure counter is cleared so we start count correctly.
			
			// NOTE: this actually causes the count to continue restarting
			// until all drowning damage is healed.

			m_bitsDamageType |= DMG_DROWNRECOVER;
			m_bitsDamageType &= ~DMG_DROWN;
			m_rgbTimeBasedDamage[itbd_DrownRecover] = 0;
		}

	}
	else
	{	// fully under water
		// stop restoring damage while underwater
		m_bitsDamageType &= ~DMG_DROWNRECOVER;
		m_rgbTimeBasedDamage[itbd_DrownRecover] = 0;

		if (pev->air_finished < gpGlobals->time)		// drown!
		{
			if (pev->pain_finished < gpGlobals->time)
			{
				// take drowning damage
				pev->dmg += 1;
				if (pev->dmg > 5)
					pev->dmg = 5;
				TakeDamage(VARS(eoNullEntity), VARS(eoNullEntity), pev->dmg, DMG_DROWN);
				pev->pain_finished = gpGlobals->time + 1;
				
				// track drowning damage, give it back when
				// player finally takes a breath

				m_idrowndmg += pev->dmg;
			} 
		}
		else
		{
			m_bitsDamageType &= ~DMG_DROWN;
		}
	}

	if (!pev->waterlevel)
	{
		if (FBitSet(pev->flags, FL_INWATER))
		{       
			ClearBits(pev->flags, FL_INWATER);
		}
		return;
	}
	
	// make bubbles

	if (pev->waterlevel == WATERLEVEL_HEAD)
	{
		int air = (int)(pev->air_finished - gpGlobals->time);
		if (!RANDOM_LONG(0,0x1f) && RANDOM_LONG(0,(int)(m_flEffectRespiration + AIRTIME - 1)) >= air)
		{
			switch (RANDOM_LONG(0,3))
			{
			case 0:	EMIT_SOUND(ENT(pev), CHAN_BODY, "player/pl_swim1.wav", 0.8, ATTN_NORM); break;
			case 1:	EMIT_SOUND(ENT(pev), CHAN_BODY, "player/pl_swim2.wav", 0.8, ATTN_NORM); break;
			case 2:	EMIT_SOUND(ENT(pev), CHAN_BODY, "player/pl_swim3.wav", 0.8, ATTN_NORM); break;
			case 3:	EMIT_SOUND(ENT(pev), CHAN_BODY, "player/pl_swim4.wav", 0.8, ATTN_NORM); break;
			}
		}
	}

	if (!FBitSet(pev->flags, FL_INWATER))
	{
		SetBits(pev->flags, FL_INWATER);
		pev->dmgtime = 0;
	}

	if (pev->dmgtime < gpGlobals->time)
	{
		if (pev->watertype == CONTENT_LAVA)		// do damage
			TakeDamage(VARS(eoNullEntity), VARS(eoNullEntity), 20 * pev->waterlevel, DMG_BURN);
		else if (pev->watertype == CONTENT_SLIME)	// do damage
			TakeDamage(VARS(eoNullEntity), VARS(eoNullEntity), 8 * pev->waterlevel, DMG_ACID);
		pev->dmgtime = gpGlobals->time + 0.4;
	}

	if (!FBitSet(pev->flags, FL_WATERJUMP))
		pev->velocity = pev->velocity - pev->velocity * (pev->waterlevel * 0.8 * gpGlobals->frametime);
}


// TRUE if the player is attached to a ladder
bool CBasePlayer::IsOnLadder( void ) const
{ 
	return !( m_afPhysicsFlags & PFLAG_ONGRAPPLE ) && pev->movetype == MOVETYPE_FLY;
}

void CBasePlayer::PlayerDeathThink(void)
{
	if (pev->flags & FL_ONGROUND )
	{
		float flForward = pev->velocity.Length();
		if (flForward > 20 )
			pev->velocity = pev->velocity.Normalize() * ( flForward - 20 );
		else
			pev->velocity = g_vecZero;
	}

	if ( !m_bDeadItemsPacked )
		m_bDeadItemsPacked = DropPlayerWeapon();

	if (pev->deadflag == DEAD_DYING)
	{
		if ( pev->modelindex )
		{
			StudioFrameAdvance();

			if ( m_fSequenceFinished )
			{
				pev->framerate = 0;
				pev->deadflag = DEAD_DEAD;
			}

			return;
		}

		pev->deadflag = DEAD_DEAD;
	}

	if (pev->deadflag != DEAD_RESPAWNABLE )
	{
		if ( !( m_afPhysicsFlags & ( PFLAG_OBSERVER | PFLAG_CAMERA_FORCE_VIEW ) ) && g_pGameRules->FPlayerCanRespawn( this ) )
		{
			m_fDeadTime = gpGlobals->time;
			pev->deadflag = DEAD_RESPAWNABLE;
		}

		return;
	}

	pev->effects |= EF_NOINTERP;

	int buttons = pev->button & ~IN_SCORE;
	float deadline = ( CVAR_GET_FLOAT( "mp_respawndelay" ) + m_fDeadTime ) + m_flRespawnDelayTime;
	int remaining = (int) ceil( deadline - gpGlobals->time );

	if ( !m_pObserver || !m_pObserver->CanUseObserver() || !m_pObserver->IsObserverCyclic() )
	{
		if ( remaining > 0 )
		{
			char message[128];

			if ( remaining == 1 )
				strcpy( message, "Respawn allowed in 1 second" );
			else
				snprintf( message, sizeof( message ), "Respawn allowed in %d seconds", remaining );

			IntervalHUDMessage( HUD_PRINTCENTER, message );
			return;
		}
	}

	if ( g_pGameRules->IsMultiplayer() && gpGlobals->time > deadline + 1 && !(m_afPhysicsFlags & ( PFLAG_OBSERVER | PFLAG_CAMERA_FORCE_VIEW ) ) )
		StartDeathCam();

	if ( !(CBaseEntity *) m_hSpawnPoint )
		m_hSpawnPoint = (CBaseEntity *) SelectSpawnPoint( this );

	CBaseEntity *point = m_hSpawnPoint;

	if ( CVAR_GET_FLOAT( "mp_observer_cyclic" ) != 0 || !point || !UTIL_IsSpawnPointValid( point, this ) )
	{
		m_hSpawnPoint = NULL;

		if ( m_pObserver && m_pObserver->CanUseObserver() )
		{
			if ( buttons )
			{
				m_pObserver->StartObserver( pev->origin, pev->angles, true );
				m_bRespawnMessageShown = false;
				return;
			}

			if ( CSurvivalMode::GetInstance()->IsActive() )
			{
				const char *message;

				if ( pev->effects & EF_NODRAW )
					message = "You must wait until the next checkpoint\n" "is reached.\n\nClick to enter observer mode";
				else
					message = "You must wait to be revived\n" "or until the next checkpoint is reached.\n\n" "Click to enter observer mode";

				IntervalHUDMessage( HUD_PRINTCENTER, message );
			}
			else
			{
				IntervalHUDMessage( HUD_PRINTCENTER, "No spawn points available.\n\nClick to enter observer mode" );
			}
		}
		else
		{
			IntervalHUDMessage( HUD_PRINTCENTER, "No spawn points available.\n\nPlease wait..." );
		}

		m_bRespawnMessageShown = false;
		return;
	}

	if (!m_bRespawnMessageShown )
	{
		ClientPrint( pev, HUD_PRINTCENTER, "You can respawn now!" );
		m_bRespawnMessageShown = true;
	}

	if ( buttons || ( g_pGameRules->IsMultiplayer() && SvenForceRespawn ) )
	{
		m_bRespawnMessageShown = false;

		if ( HasWeapons() && !m_bDeadItemsPacked )
		{
			PackDeadPlayerItems();
			m_bDeadItemsPacked = true;
		}

		pev->button = 0;
		RemoveAllItems( true, true );
		Spawn();
		pev->nextthink = -1;
	}
}

//=========================================================
// StartDeathCam - find an intermission spot and send the
// player off into observer mode
//=========================================================
void CBasePlayer::StartDeathCam( void )
{
	edict_t *pSpot, *pNewSpot;
	int iRand;

	if ( pev->view_ofs == g_vecZero )
	{
		// don't accept subsequent attempts to StartDeathCam()
		return;
	}

	pSpot = FIND_ENTITY_BY_CLASSNAME( NULL, "info_intermission");	

	if ( pSpot && !pSpot->free && !FNullEnt( pSpot ) )
	{
		// at least one intermission spot in the world.
		iRand = RANDOM_LONG( 0, 3 );

		while ( iRand > 0 )
		{
			pNewSpot = FIND_ENTITY_BY_CLASSNAME( pSpot, "info_intermission");
			
			if ( pNewSpot )
			{
				pSpot = pNewSpot;
			}

			iRand--;
		}

		StartPlayerDeathView( pSpot->v.origin, pSpot->v.v_angle );
	}
	else
	{
		StartPlayerDeathView( pev->origin, pev->angles );
	}
}

void CBasePlayer::StartObserver( Vector vecPosition, Vector vecViewAngle )
{
	m_pObserver->StartObserver( vecPosition, vecViewAngle );
}

// 
// PlayerUse - handles USE keypress
//
#define	PLAYER_SEARCH_RADIUS	(float)64

void CBasePlayer::PlayerUse ( void )
{
	unsigned int hookFlags = 0;

	g_PlayerUseHook.Call( 0, this, &hookFlags );

	if ( hookFlags & PlrHook_SkipUse )
		return;

	// Was use pressed or released?
	if ( ! ((pev->button | m_afButtonPressed | m_afButtonReleased) & IN_USE) )
		return;

	if ( m_hVehicle )
	{
		( (CAdvFuncVehicle *) (CBaseEntity *) m_hVehicle )->PlayerExit( this, false );
		return;
	}

	// Hit Use on a train?
	if ( m_afButtonPressed & IN_USE )
	{
		if ( m_hTank != NULL )
		{
			// Stop controlling the tank
			// TODO: Send HUD Update
			m_hTank->Use( this, this, USE_OFF, 0 );
			return;
		}
		else
		{
			if ( m_afPhysicsFlags & PFLAG_ONTRAIN )
			{
				m_afPhysicsFlags &= ~PFLAG_ONTRAIN;
				m_iTrain = TRAIN_NEW|TRAIN_OFF;

				CBaseEntity *train = CBaseEntity::Instance( pev->groundentity );

				if ( train && train->Classify() == CLASS_VEHICLE )
				{
					CFuncVehicle *vehicle = dynamic_cast<CFuncVehicle *>( train );

					if ( vehicle )
						vehicle->SetDriver( NULL );
				}

				return;
			}
			else
			{	// Start controlling the train!
				CBaseEntity *pTrain = CBaseEntity::Instance( pev->groundentity );

				if ( pTrain && !(pev->button & IN_JUMP) && FBitSet(pev->flags, FL_ONGROUND) && (pTrain->ObjectCaps() & FCAP_DIRECTIONAL_USE) && pTrain->OnControls(pev) )
				{
					if ( pTrain->Classify() == CLASS_VEHICLE )
					{
						EMIT_SOUND( ENT(pev), CHAN_ITEM, "plats/vehicle_ignition.wav", 0.8, ATTN_NORM );

						CFuncVehicle *vehicle = dynamic_cast<CFuncVehicle *>( pTrain );

						CBasePlayer *driver;

						if ( vehicle )
							driver = vehicle->GetDriver();
						else
							driver = NULL;

						if ( vehicle && ( !driver || driver == this ) )
						{
							vehicle->SetDriver( this );
							m_afPhysicsFlags |= PFLAG_ONTRAIN;
							m_iTrain = TrainSpeed( vehicle->pev->speed, vehicle->pev->impulse ) | TRAIN_NEW;
							return;
						}
					}
					else
					{
						m_afPhysicsFlags |= PFLAG_ONTRAIN;
						m_iTrain = TrainSpeed( pTrain->pev->speed, pTrain->pev->impulse ) | TRAIN_NEW;
						EMIT_SOUND( ENT( pTrain->pev ), CHAN_ITEM, "plats/train_use1.wav", 0.8, ATTN_NORM );
						return;
					}
				}
			}
		}
	}

	CBaseEntity *pObject = NULL;
	CBaseEntity *pClosest = NULL;
	Vector		vecLOS;
	float flMaxDot = VIEW_FIELD_NARROW;
	float flDot;

	UTIL_MakeVectors ( pev->v_angle );// so we know which way we are facing
	
	while ((pObject = UTIL_FindEntityInSphere( pObject, pev->origin, PLAYER_SEARCH_RADIUS )) != NULL)
	{

		if (pObject->ObjectCaps() & (FCAP_IMPULSE_USE | FCAP_CONTINUOUS_USE | FCAP_ONOFF_USE))
		{
			// !!!PERFORMANCE- should this check be done on a per case basis AFTER we've determined that
			// this object is actually usable? This dot is being done for every object within PLAYER_SEARCH_RADIUS
			// when player hits the use key. How many objects can be in that area, anyway? (sjb)
			vecLOS = (VecBModelOrigin( pObject->pev ) - (pev->origin + pev->view_ofs));
			
			// This essentially moves the origin of the target to the corner nearest the player to test to see 
			// if it's "hull" is in the view cone
			vecLOS = UTIL_ClampVectorToBox( vecLOS, pObject->pev->size * 0.5 );
			
			flDot = DotProduct (vecLOS , gpGlobals->v_forward);
			if (flDot > flMaxDot )
			{// only if the item is in front of the user
				pClosest = pObject;
				flMaxDot = flDot;
//				ALERT( at_console, "%s : %f\n", STRING( pObject->pev->classname ), flDot );
			}
//			ALERT( at_console, "%s : %f\n", STRING( pObject->pev->classname ), flDot );
		}
	}
	pObject = pClosest;

	// Found an object
	if (pObject )
	{
		//!!!UNDONE: traceline here to prevent USEing buttons through walls			
		int caps = pObject->ObjectCaps();

		if ( m_afButtonPressed & IN_USE )
			EMIT_SOUND( ENT(pev), CHAN_ITEM, "common/wpn_select.wav", 0.4, ATTN_NORM);

		if ( ( (pev->button & IN_USE) && (caps & FCAP_CONTINUOUS_USE) ) ||
			 ( (m_afButtonPressed & IN_USE) && (caps & (FCAP_IMPULSE_USE|FCAP_ONOFF_USE)) ) )
		{
			if ( caps & FCAP_CONTINUOUS_USE )
				m_afPhysicsFlags |= PFLAG_USING;

			pObject->Use( this, this, USE_SET, 1 );
		}
		// UNDONE: Send different USE codes for ON/OFF.  Cache last ONOFF_USE object to send 'off' if you turn away
		else if ( (m_afButtonReleased & IN_USE) && (pObject->ObjectCaps() & FCAP_ONOFF_USE) )	// BUGBUG This is an "off" use
		{
			pObject->Use( this, this, USE_SET, 0 );
		}
	}
	else
	{
		if ( m_afButtonPressed & IN_USE )
			EMIT_SOUND( ENT(pev), CHAN_ITEM, "common/wpn_denyselect.wav", 0.4, ATTN_NORM);
	}
}



void CBasePlayer::Jump()
{
	Vector		vecWallCheckDir;// direction we're tracing a line to find a wall when walljumping
	Vector		vecAdjustedVelocity;
	Vector		vecSpot;
	TraceResult	tr;
	
	if (FBitSet(pev->flags, FL_WATERJUMP))
		return;
	
	if (pev->waterlevel >= WATERLEVEL_WAIST)
	{
		return;
	}

	// jump velocity is sqrt( height * gravity * 2)

	// If this isn't the first frame pressing the jump button, break out.
	if ( !FBitSet( m_afButtonPressed, IN_JUMP ) )
		return;         // don't pogo stick

	if ( !(pev->flags & FL_ONGROUND) || !pev->groundentity )
	{
		return;
	}

// many features in this function use v_forward, so makevectors now.
	UTIL_MakeVectors (pev->angles);

	// ClearBits(pev->flags, FL_ONGROUND);		// don't stairwalk
	
	SetAnimation( PLAYER_JUMP );

	if ( m_fLongJump &&
		(pev->button & IN_DUCK) &&
		( pev->flDuckTime > 0 ) &&
		pev->velocity.Length() > 50 )
	{
		SetAnimation( PLAYER_SUPERJUMP );
	}

	// If you're standing on a conveyor, add it's velocity to yours (for momentum)
	entvars_t *pevGround = VARS(pev->groundentity);
	if ( pevGround && (pevGround->flags & FL_CONVEYOR) )
	{
		pev->velocity = pev->velocity + pev->basevelocity;
	}

	if ( pevGround && ( FClassnameIs( pevGround, "func_tracktrain" ) || FClassnameIs( pevGround, "func_train" )
		|| FClassnameIs( pevGround, "func_vehicle" ) ) )
	{
		pev->velocity = pev->velocity + pevGround->velocity;
	}
}



// This is a glorious hack to find free space when you've crouched into some solid space
// Our crouching collisions do not work correctly for some reason and this is easier
// than fixing the problem :(
void FixPlayerCrouchStuck( edict_t *pPlayer )
{
	TraceResult trace;

	// Move up as many as 18 pixels if the player is stuck.
	for ( int i = 0; i < 18; i++ )
	{
		UTIL_TraceHull( pPlayer->v.origin, pPlayer->v.origin, dont_ignore_monsters, head_hull, pPlayer, &trace );
		if ( trace.fStartSolid )
			pPlayer->v.origin.z ++;
		else
			break;
	}
}

void CBasePlayer::Duck( )
{
	if (pev->button & IN_DUCK) 
	{
		if ( m_IdealActivity != ACT_LEAP )
		{
			SetAnimation( PLAYER_WALK );
		}
	}
}

//
// ID's player as such.
//
int  CBasePlayer::Classify ( void )
{
	return m_fOverrideClass ? m_iClassSelection : CLASS_PLAYER;
}

void WritePlayerScoreFloat( float value )
{
	const unsigned char *bytes = (const unsigned char *) &value;

	WRITE_BYTE( bytes[0] );
	WRITE_BYTE( bytes[1] );
	WRITE_BYTE( bytes[2] );
	WRITE_BYTE( bytes[3] );
}

void CBasePlayer::SendScoreInfoToOtherPlayer( edict_t *recipient, int classification, const char *teamName )
{
	if ( !recipient || recipient->free || !recipient->pvPrivateData )
		return;

	CBaseEntity *other = (CBaseEntity *) recipient->pvPrivateData;
	int relationship = other == this ? -127 : IRelationship( other, true );
	int hideHUD = m_iHideHUD;

	MESSAGE_BEGIN( MSG_ONE, gmsgScoreInfo, NULL, recipient );
	WRITE_BYTE( entindex() );
	WritePlayerScoreFloat( pev->frags );
	WRITE_LONG( m_iDeaths );

	float health = -128.0f;

	if ( !( ( hideHUD & HIDEHUD_HEALTH ) && IsAlive() ) && relationship < R_NO )
		health = IsAlive() ? V_max( 0.001f, pev->health ) : -1.0f;

	WritePlayerScoreFloat( health );

	float armor = -128.0f;

	if ( !( hideHUD & HIDEHUD_SUITPOWER ) && relationship < R_NO )
		armor = pev->weapons < 0 ? V_max( 0.0f, pev->armorvalue ) : -1.0f;

	WritePlayerScoreFloat( armor );
	WRITE_BYTE( classification );
	WRITE_BYTE( m_iHideXtra == 0 );
	WRITE_BYTE( m_iHideAdmin ? 0 : m_iAdminLevel );
	MESSAGE_END();

	MESSAGE_BEGIN( MSG_ONE, gmsgTeamInfo, NULL, recipient );
	WRITE_BYTE( entindex() );
	WRITE_STRING( teamName );
	MESSAGE_END();
}

void CBasePlayer::InitScoreInfo( void )
{
	MESSAGE_BEGIN( MSG_ONE, gmsgScoreInfo, NULL, pev );
	WRITE_BYTE( entindex() );
	WritePlayerScoreFloat( 0.0f );
	WRITE_LONG( 0 );
	WritePlayerScoreFloat( -128.0f );
	WritePlayerScoreFloat( -128.0f );
	WRITE_BYTE( CLASS_PLAYER );
	WRITE_BYTE( 0 );
	WRITE_BYTE( 0 );
	MESSAGE_END();

	MESSAGE_BEGIN( MSG_ONE, gmsgTeamInfo, NULL, pev );
	WRITE_BYTE( entindex() );
	WRITE_STRING( "" );
	MESSAGE_END();
}

void CBasePlayer::SendScoreInfo( edict_t *recipient )
{
	int classification = Classify();
	char teamName[64];

	UTIL_CopyString( teamName, "", sizeof( teamName ) );

	// The team-name switch falls through each remaining case
	switch ( classification )
	{
		case CLASS_TEAM1:
			UTIL_CopyString( teamName, "Blue", sizeof( teamName ) );
		case CLASS_TEAM2:
			UTIL_CopyString( teamName, "Red", sizeof( teamName ) );
		case CLASS_TEAM3:
			UTIL_CopyString( teamName, "Yellow", sizeof( teamName ) );
		case CLASS_TEAM4:
			UTIL_CopyString( teamName, "Green", sizeof( teamName ) );
	}

	if ( recipient )
	{
		SendScoreInfoToOtherPlayer( recipient, classification, teamName );
		return;
	}

	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBaseEntity *player = UTIL_PlayerByIndex( i );

		if ( player )
			SendScoreInfoToOtherPlayer( player->edict(), classification, teamName );
	}
}

float CBasePlayer::GetPointsForDamage( float flDamage )
{
	//ScoreIncrement = (Damage / MonsterCustomHealth) * (MonstersDefaultScore * (MonstersCustomHealth / MonstersDefaultHealth) )
	return 0 * flDamage;
}

void CBasePlayer::AddPoints( int score, bool bAllowNegativeScore )
{
	// Positive score always adds
	if ( score < 0 )
	{
		if ( !bAllowNegativeScore )
		{
			if ( pev->frags < 0 )		// Can't go more negative
				return;
			
			if ( -score > pev->frags )	// Will this go negative?
			{
				score = -pev->frags;		// Sum will be 0
			}
		}
	}

	pev->frags += score;
}


void CBasePlayer::AddPointsToTeam( int score, bool bAllowNegativeScore )
{
	int index = entindex();

	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBaseEntity *pPlayer = UTIL_PlayerByIndex( i );

		if ( pPlayer && i != index )
		{
			if ( g_pGameRules->PlayerRelationship( this, pPlayer ) == GR_TEAMMATE )
			{
				pPlayer->AddPoints( score, bAllowNegativeScore );
			}
		}
	}
}

#define CLIMB_SHAKE_FREQUENCY	22	// how many frames in between screen shakes when climbing
#define	MAX_CLIMB_SPEED			200	// fastest vertical climbing speed possible
#define	CLIMB_SPEED_DEC			15	// climbing deceleration rate
#define	CLIMB_PUNCH_X			-7  // how far to 'punch' client X axis when climbing
#define CLIMB_PUNCH_Z			7	// how far to 'punch' client Z axis when climbing

void CBasePlayer::PreThink(void)
{
	if ( pev->health > 10000000 )
		pev->health = 10000000;

	if ( pev->armorvalue > 10000000 )
		pev->armorvalue = 10000000;

	unsigned int hookFlags = 0;

	g_PlayerPreThinkHook.Call( 0, this, &hookFlags );

	if ( !( hookFlags & PlrHook_SkipVehicles ) && m_hVehicle )
	{
		if ( m_afButtonPressed & IN_USE )
		{
			( (CAdvFuncVehicle *) (CBaseEntity *) m_hVehicle )->PlayerExit( this, false );
		}
		else
		{
			if ( m_afButtonPressed & IN_RELOAD )
				( (CAdvFuncVehicle *) (CBaseEntity *) m_hVehicle )->PlayerSwitchSlot( this );

			if ( m_afButtonPressed & ~( IN_USE | IN_RELOAD ) )
				( (CAdvFuncVehicle *) (CBaseEntity *) m_hVehicle )->PlayerUse( this, USE_ON, m_afButtonPressed );

			if ( m_afButtonReleased )
				( (CAdvFuncVehicle *) (CBaseEntity *) m_hVehicle )->PlayerUse( this, USE_OFF, m_afButtonReleased );
		}
	}

	if ( m_fRepelling )
		RepelDownThink();

	if ( m_fShockGlow && gpGlobals->time > m_flShockGlowTime )
		ShockGlowEffect( false );

	int buttonsChanged = (m_afButtonLast ^ pev->button);	// These buttons have changed this frame
	
	// Debounced button codes for pressed/released
	// UNDONE: Do we need auto-repeat?
	m_afButtonPressed =  buttonsChanged & pev->button;		// The changed ones still down are "pressed"
	m_afButtonReleased = buttonsChanged & (~pev->button);	// The ones not down are "released"

	g_pGameRules->PlayerThink( this );

	if ( g_fGameOver )
		return;         // intermission or finale

	UpdatePlayerSpeed();         // intermission or finale

	UTIL_MakeVectors(pev->v_angle);             // is this still used?
	
	ItemPreFrame( );
	WaterMove();

	// JOHN: checks if new client data (for HUD and view control) needs to be sent to the client
	UpdateClientData();
	
	CheckTimeBasedDamage();

	// Observer Button Handling
	if ( m_pObserver && m_pObserver->IsObserver() )
	{
		m_pObserver->HandleButtons();
		m_pObserver->CheckTarget();
		m_pObserver->CheckProperties();
		pev->impulse = 0;
		return;
	}

	CheckSuitUpdate();

	if (pev->deadflag >= DEAD_DYING)
	{
		PlayerDeathThink();
		return;
	}

	if ( !pev->groundentity )
		ENT( 0 );

	if ( !( hookFlags & PlrHook_SkipVehicles ) )
	{
		// So the correct flags get sent to client asap.
		//
		if ( m_afPhysicsFlags & PFLAG_ONTRAIN )
		pev->flags |= FL_ONTRAIN;
	else
		pev->flags &= ~FL_ONTRAIN;

	// Train speed control
	if ( m_afPhysicsFlags & PFLAG_ONTRAIN )
	{
		CBaseEntity *pTrain = CBaseEntity::Instance( pev->groundentity );
		float vel;

		if ( !pTrain )
		{
			TraceResult trainTrace;
			trainTrace.vecEndPos = g_vecZero;
			trainTrace.vecPlaneNormal = g_vecZero;
			// Maybe this is on the other side of a level transition
			UTIL_TraceLine( pev->origin, pev->origin + Vector(0,0,-38), ignore_monsters, ENT(pev), &trainTrace );

			// HACKHACK - Just look for the func_tracktrain classname
			if ( trainTrace.flFraction != 1.0 && trainTrace.pHit )
			pTrain = CBaseEntity::Instance( trainTrace.pHit );


			if ( !pTrain || !(pTrain->ObjectCaps() & FCAP_DIRECTIONAL_USE) || !pTrain->OnControls(pev) )
			{
				//ALERT( at_error, "In train mode with no train!\n" );
				m_afPhysicsFlags &= ~PFLAG_ONTRAIN;
				m_iTrain = TRAIN_NEW|TRAIN_OFF;

					CFuncVehicle *vehicle = dynamic_cast<CFuncVehicle *>( pTrain );

					if ( vehicle )
						vehicle->SetDriver( NULL );

					return;
			}
		}
		else if ( !FBitSet( pev->flags, FL_ONGROUND ) || FBitSet( pTrain->pev->spawnflags, SF_TRACKTRAIN_NOCONTROL ) )
		{
			// Turn off the train if you jump, strafe, or the train controls go dead
			m_afPhysicsFlags &= ~PFLAG_ONTRAIN;
			m_iTrain = TRAIN_NEW|TRAIN_OFF;

				CFuncVehicle *vehicle = dynamic_cast<CFuncVehicle *>( pTrain );

				if ( vehicle )
					vehicle->SetDriver( NULL );
			return;
		}

		pev->velocity = g_vecZero;
		vel = 0;
			if ( pTrain->Classify() == CLASS_VEHICLE )
			{
				if ( pev->button & IN_FORWARD )
				{
					vel = 1;
					pTrain->Use( this, this, USE_SET, vel );
				}

				if ( pev->button & IN_BACK )
				{
					vel = -1;
					pTrain->Use( this, this, USE_SET, vel );
				}

				if ( pev->button & IN_MOVELEFT )
				{
					vel = 20;
					pTrain->Use( this, this, USE_SET, vel );
				}

				if ( pev->button & IN_MOVERIGHT )
				{
					vel = 30;
					pTrain->Use( this, this, USE_SET, vel );
				}
			}
			else if ( m_afButtonPressed & IN_FORWARD )
		{
			vel = 1;
			pTrain->Use( this, this, USE_SET, (float)vel );
		}
		else if ( m_afButtonPressed & IN_BACK )
		{
			vel = -1;
			pTrain->Use( this, this, USE_SET, (float)vel );
		}

		if (vel)
		{
			m_iTrain = TrainSpeed(pTrain->pev->speed, pTrain->pev->impulse);
			m_iTrain |= TRAIN_ACTIVE|TRAIN_NEW;
		}

	} else if (m_iTrain & TRAIN_ACTIVE)
		m_iTrain = TRAIN_NEW; // turn off train
	}

	if (pev->button & IN_JUMP)
	{
		// If on a ladder, jump off the ladder
		// else Jump
		Jump();
	}

	if ( !m_pActiveItem )
		g_pGameRules->GetNextBestWeapon( this, m_pActiveItem );

	// If trying to duck, already ducked, or in the process of ducking
	if ((pev->button & IN_DUCK) || FBitSet(pev->flags,FL_DUCKING) || (m_afPhysicsFlags & PFLAG_DUCKING) )
		Duck();

	if ( !FBitSet ( pev->flags, FL_ONGROUND ) )
	{
		m_flFallVelocity = -pev->velocity.z;
	}

	// StudioFrameAdvance( );//!!!HACKHACK!!! Can't be hit by traceline when not animating?

	// Clear out ladder pointer
	m_hEnemy = NULL;

	if ( m_afPhysicsFlags & PFLAG_ONBARNACLE )
	{
		pev->velocity = g_vecZero;
	}
}
/* Time based Damage works as follows: 
	1) There are several types of timebased damage:

		#define DMG_PARALYZE		(1 << 14)	// slows affected creature down
		#define DMG_NERVEGAS		(1 << 15)	// nerve toxins, very bad
		#define DMG_POISON			(1 << 16)	// blood poisioning
		#define DMG_RADIATION		(1 << 17)	// radiation exposure
		#define DMG_DROWNRECOVER	(1 << 18)	// drown recovery
		#define DMG_ACID			(1 << 19)	// toxic chemicals or acid burns
		#define DMG_SLOWBURN		(1 << 20)	// in an oven
		#define DMG_SLOWFREEZE		(1 << 21)	// in a subzero freezer

	2) A new hit inflicting tbd restarts the tbd counter - each monster has an 8bit counter,
		per damage type. The counter is decremented every second, so the maximum time 
		an effect will last is 255/60 = 4.25 minutes.  Of course, staying within the radius
		of a damaging effect like fire, nervegas, radiation will continually reset the counter to max.

	3) Every second that a tbd counter is running, the player takes damage.  The damage
		is determined by the type of tdb.  
			Paralyze		- 1/2 movement rate, 30 second duration.
			Nervegas		- 5 points per second, 16 second duration = 80 points max dose.
			Poison			- 2 points per second, 25 second duration = 50 points max dose.
			Radiation		- 1 point per second, 50 second duration = 50 points max dose.
			Drown			- 5 points per second, 2 second duration.
			Acid/Chemical	- 5 points per second, 10 second duration = 50 points max.
			Burn			- 10 points per second, 2 second duration.
			Freeze			- 3 points per second, 10 second duration = 30 points max.

	4) Certain actions or countermeasures counteract the damaging effects of tbds:

		Armor/Heater/Cooler - Chemical(acid),burn, freeze all do damage to armor power, then to body
							- recharged by suit recharger
		Air In Lungs		- drowning damage is done to air in lungs first, then to body
							- recharged by poking head out of water
							- 10 seconds if swiming fast
		Air In SCUBA		- drowning damage is done to air in tanks first, then to body
							- 2 minutes in tanks. Need new tank once empty.
		Radiation Syringe	- Each syringe full provides protection vs one radiation dosage
		Antitoxin Syringe	- Each syringe full provides protection vs one poisoning (nervegas or poison).
		Health kit			- Immediate stop to acid/chemical, fire or freeze damage.
		Radiation Shower	- Immediate stop to radiation damage, acid/chemical or fire damage.
		
	
*/

// If player is taking time based damage, continue doing damage to player -
// this simulates the effect of being poisoned, gassed, dosed with radiation etc -
// anything that continues to do damage even after the initial contact stops.
// Update all time based damage counters, and shut off any that are done.

// The m_bitsDamageType bit MUST be set if any damage is to be taken.
// This routine will detect the initial on value of the m_bitsDamageType
// and init the appropriate counter.  Only processes damage every second.

//#define PARALYZE_DURATION	30		// number of 2 second intervals to take damage
//#define PARALYZE_DAMAGE		0.0		// damage to take each 2 second interval

//#define NERVEGAS_DURATION	16
//#define NERVEGAS_DAMAGE		5.0

//#define POISON_DURATION		25
//#define POISON_DAMAGE		2.0

//#define RADIATION_DURATION	50
//#define RADIATION_DAMAGE	1.0

//#define ACID_DURATION		10
//#define ACID_DAMAGE			5.0

//#define SLOWBURN_DURATION	2
//#define SLOWBURN_DAMAGE		1.0

//#define SLOWFREEZE_DURATION	1.0
//#define SLOWFREEZE_DAMAGE	3.0

/* */


void CBasePlayer::CheckTimeBasedDamage() 
{
	int i;
	BYTE bDuration = 0;

	// only check for time based damage approx. every 2 seconds
	if ( fabs(gpGlobals->time - m_tbdPrev) < 2.0)
		return;
	
	m_tbdPrev = gpGlobals->time;

	if (pev->health > pev->max_health)
		pev->health -= 1;
	if (pev->armorvalue > pev->armortype)
		pev->armorvalue -= 1;

	if (!(m_bitsDamageType & DMG_TIMEBASED))
		return;

	for (i = 0; i < CDMG_TIMEBASED; i++)
	{
		// make sure bit is set for damage type
		if (m_bitsDamageType & (DMG_PARALYZE << i))
		{
			switch (i)
			{
			case itbd_Paralyze:
				// UNDONE - flag movement as half-speed
				bDuration = PARALYZE_DURATION;
				break;
			case itbd_NerveGas:
//				TakeDamage(pev, pev, NERVEGAS_DAMAGE, DMG_GENERIC);	
				bDuration = NERVEGAS_DURATION;
				break;
			case itbd_Poison:
				TakeDamage(pev, CWorld::GetInstance()->pev, POISON_DAMAGE, DMG_GENERIC);
				bDuration = POISON_DURATION;
				break;
			case itbd_Radiation:
//				TakeDamage(pev, pev, RADIATION_DAMAGE, DMG_GENERIC);
				bDuration = RADIATION_DURATION;
				break;
			case itbd_DrownRecover:
				// NOTE: this hack is actually used to RESTORE health
				// after the player has been drowning and finally takes a breath
				if (m_idrowndmg > m_idrownrestored)
				{
					int idif = V_min(m_idrowndmg - m_idrownrestored, 10);

					TakeHealth(idif, DMG_GENERIC);
					m_idrownrestored += idif;
				}
				bDuration = 4;	// get up to 5*10 = 50 points back
				break;
			case itbd_Acid:
//				TakeDamage(pev, pev, ACID_DAMAGE, DMG_GENERIC);
				bDuration = ACID_DURATION;
				break;
			case itbd_SlowBurn:
//				TakeDamage(pev, pev, SLOWBURN_DAMAGE, DMG_GENERIC);
				bDuration = SLOWBURN_DURATION;
				break;
			case itbd_SlowFreeze:
//				TakeDamage(pev, pev, SLOWFREEZE_DAMAGE, DMG_GENERIC);
				bDuration = SLOWFREEZE_DURATION;
				break;
			default:
				bDuration = 0;
			}

			if (m_rgbTimeBasedDamage[i])
			{
				// use up an antitoxin on poison or nervegas after a few seconds of damage					
				if (((i == itbd_NerveGas) && (m_rgbTimeBasedDamage[i] < NERVEGAS_DURATION)) ||
					((i == itbd_Poison)   && (m_rgbTimeBasedDamage[i] < POISON_DURATION)))
				{
					if (m_rgItems[ITEM_ANTIDOTE])
					{
						m_rgbTimeBasedDamage[i] = 0;
						m_rgItems[ITEM_ANTIDOTE]--;
						SetSuitUpdate("!HEV_HEAL4", FALSE, SUIT_REPEAT_OK);
					}
				}


				// decrement damage duration, detect when done.
				if (!m_rgbTimeBasedDamage[i] || --m_rgbTimeBasedDamage[i] == 0)
				{
					m_rgbTimeBasedDamage[i] = 0;
					// if we're done, clear damage bits
					m_bitsDamageType &= ~(DMG_PARALYZE << i);	
				}
			}
			else
				// first time taking this damage type - init damage duration
				m_rgbTimeBasedDamage[i] = bDuration;
		}
	}
}

/*
THE POWER SUIT

The Suit provides 3 main functions: Protection, Notification and Augmentation. 
Some functions are automatic, some require power. 
The player gets the suit shortly after getting off the train in C1A0 and it stays
with him for the entire game.

Protection

	Heat/Cold
		When the player enters a hot/cold area, the heating/cooling indicator on the suit 
		will come on and the battery will drain while the player stays in the area. 
		After the battery is dead, the player starts to take damage. 
		This feature is built into the suit and is automatically engaged.
	Radiation Syringe
		This will cause the player to be immune from the effects of radiation for N seconds. Single use item.
	Anti-Toxin Syringe
		This will cure the player from being poisoned. Single use item.
	Health
		Small (1st aid kits, food, etc.)
		Large (boxes on walls)
	Armor
		The armor works using energy to create a protective field that deflects a
		percentage of damage projectile and explosive attacks. After the armor has been deployed,
		it will attempt to recharge itself to full capacity with the energy reserves from the battery.
		It takes the armor N seconds to fully charge. 

Notification (via the HUD)

x	Health
x	Ammo  
x	Automatic Health Care
		Notifies the player when automatic healing has been engaged. 
x	Geiger counter
		Classic Geiger counter sound and status bar at top of HUD 
		alerts player to dangerous levels of radiation. This is not visible when radiation levels are normal.
x	Poison
	Armor
		Displays the current level of armor. 

Augmentation 

	Reanimation (w/adrenaline)
		Causes the player to come back to life after he has been dead for 3 seconds. 
		Will not work if player was gibbed. Single use.
	Long Jump
		Used by hitting the ??? key(s). Caused the player to further than normal.
	SCUBA	
		Used automatically after picked up and after player enters the water. 
		Works for N seconds. Single use.	
	
Things powered by the battery

	Armor		
		Uses N watts for every M units of damage.
	Heat/Cool	
		Uses N watts for every second in hot/cold area.
	Long Jump	
		Uses N watts for every jump.
	Alien Cloak	
		Uses N watts for each use. Each use lasts M seconds.
	Alien Shield	
		Augments armor. Reduces Armor drain by one half
 
*/

// if in range of radiation source, ping geiger counter

#define GEIGERDELAY 0.25

void CBasePlayer :: UpdateGeigerCounter( void )
{
	BYTE range;

	// delay per update ie: don't flood net with these msgs
	if (gpGlobals->time < m_flgeigerDelay)
		return;

	m_flgeigerDelay = gpGlobals->time + GEIGERDELAY;
		
	// send range to radition source to client

	range = (BYTE) (m_flgeigerRange / 4);

	if (range != m_igeigerRangePrev)
	{
		m_igeigerRangePrev = range;

		MESSAGE_BEGIN( MSG_ONE, gmsgGeigerRange, NULL, pev );
			WRITE_BYTE( range );
		MESSAGE_END();
	}

	// reset counter and semaphore
	if (!RANDOM_LONG(0,3))
		m_flgeigerRange = 1000;

}

/*
================
CheckSuitUpdate

Play suit update if it's time
================
*/

#define SUITUPDATETIME	3.5
#define SUITFIRSTUPDATETIME 0.1

void CBasePlayer::CheckSuitUpdate()
{
	int i;
	int isentence = 0;
	int isearch = m_iSuitPlayNext;
	
	// Ignore suit updates if no suit
	if ( !(pev->weapons & (1<<WEAPON_SUIT)) )
		return;

	// if in range of radiation source, ping geiger counter
	UpdateGeigerCounter();

	if ( mp_hevsuit_voice.value == 0 )
		return;

	if ( gpGlobals->time >= m_flSuitUpdate && m_flSuitUpdate > 0)
	{
		// play a sentence off of the end of the queue
		for (i = 0; i < CSUITPLAYLIST; i++)
			{
			if (isentence = m_rgSuitPlayList[isearch])
				break;
			
			if (++isearch == CSUITPLAYLIST)
				isearch = 0;
			}

		if (isentence)
		{
			m_rgSuitPlayList[isearch] = 0;
			if (isentence > 0)
			{
				// play sentence number

				const char *name = CServer_SoundEngine::GetSoundEngine()->LookupSentenceName( isentence );

				if ( name )
				{
					char sentence[MAX_SENTENCE_NAME + 1];
					strcpy( sentence, "!" );
					strcat( sentence, name );
					EMIT_SOUND_SUIT( ENT(pev), sentence );
				}
			}
			else
			{
				// play sentence group
				EMIT_GROUPID_SUIT(ENT(pev), -isentence);
			}
		m_flSuitUpdate = gpGlobals->time + SUITUPDATETIME;
		}
		else
			// queue is empty, don't check 
			m_flSuitUpdate = 0;
	}
}
 
// add sentence to suit playlist queue. if fgroup is true, then
// name is a sentence group (!HEV_AA), otherwise name is a specific
// sentence name ie: !HEV_AA0.  If iNoRepeat is specified in
// seconds, then we won't repeat playback of this word or sentence
// for at least that number of seconds.

void CBasePlayer::SetSuitUpdate(const char *name, bool fgroup, int iNoRepeatTime)
{
	int i;
	int isentence;
	int iempty = -1;
	
	
	// Ignore suit updates if no suit
	if ( !(pev->weapons & (1<<WEAPON_SUIT)) )
		return;

	if ( mp_hevsuit_voice.value == 0 )
		return;

	// if name == NULL, then clear out the queue

	if (!name)
	{
		for (i = 0; i < CSUITPLAYLIST; i++)
			m_rgSuitPlayList[i] = 0;
		return;
	}
	// get sentence or group number
	if (!fgroup)
	{
		isentence = CServer_SoundEngine::GetSoundEngine()->LookupSentenceIndex( (char *) name + 1 );
		if (isentence < 0)
			return;
	}
	else
		// mark group number as negative
		isentence = -CServer_SoundEngine::GetSoundEngine()->LookupSentenceGroupIndex( name + 1 );

	// check norepeat list - this list lets us cancel
	// the playback of words or sentences that have already
	// been played within a certain time.

	for (i = 0; i < CSUITNOREPEAT; i++)
	{
		if (isentence == m_rgiSuitNoRepeat[i])
			{
			// this sentence or group is already in 
			// the norepeat list

			if (m_rgflSuitNoRepeatTime[i] < gpGlobals->time)
				{
				// norepeat time has expired, clear it out
				m_rgiSuitNoRepeat[i] = 0;
				m_rgflSuitNoRepeatTime[i] = 0.0;
				iempty = i;
				break;
				}
			else
				{
				// don't play, still marked as norepeat
				return;
				}
			}
		// keep track of empty slot
		if (!m_rgiSuitNoRepeat[i])
			iempty = i;
	}

	// sentence is not in norepeat list, save if norepeat time was given

	if (iNoRepeatTime)
	{
		if (iempty < 0)
			iempty = RANDOM_LONG(0, CSUITNOREPEAT-1); // pick random slot to take over
		m_rgiSuitNoRepeat[iempty] = isentence;
		m_rgflSuitNoRepeatTime[iempty] = iNoRepeatTime + gpGlobals->time;
	}

	// find empty spot in queue, or overwrite last spot
	
	m_rgSuitPlayList[m_iSuitPlayNext++] = isentence;
	if (m_iSuitPlayNext == CSUITPLAYLIST)
		m_iSuitPlayNext = 0;

	if (m_flSuitUpdate <= gpGlobals->time)
	{
		if (m_flSuitUpdate == 0)
			// play queue is empty, don't delay too long before playback
			m_flSuitUpdate = gpGlobals->time + SUITFIRSTUPDATETIME;
		else 
			m_flSuitUpdate = gpGlobals->time + SUITUPDATETIME; 
	}

}

/*
================
CheckPowerups

Check for turning off powerups

GLOBALS ASSUMED SET:  g_ulModelIndexPlayer
================
*/
void CheckPowerups( entvars_t *pev )
{
	if (pev->health <= 0)
		return;

	pev->modelindex = g_ulModelIndexPlayer;    // don't use eyes
}


//=========================================================
// UpdatePlayerSound - updates the position of the player's
// reserved sound slot in the sound list.
//=========================================================
void CBasePlayer :: UpdatePlayerSound ( void )
{
	int iBodyVolume;
	int iVolume;
	CSound *pSound;

	pSound = CSoundEnt::SoundPointerForIndex( CSoundEnt :: ClientSoundIndex( edict() ) );

	if ( !pSound )
	{
		ALERT ( at_console, "Client lost reserved sound!\n" );
		return;
	}

	pSound->m_iType = bits_SOUND_NONE;

	// now calculate the best target volume for the sound. If the player's weapon
	// is louder than his body/movement, use the weapon volume, else, use the body volume.
	
	if ( FBitSet ( pev->flags, FL_ONGROUND ) )
	{	
		iBodyVolume = pev->velocity.Length(); 

		// clamp the noise that can be made by the body, in case a push trigger,
		// weapon recoil, or anything shoves the player abnormally fast. 
		if ( iBodyVolume > 512 )
		{
			iBodyVolume = 512;
		}
	}
	else
	{
		iBodyVolume = 0;
	}

	if ( pev->button & IN_JUMP )
	{
		iBodyVolume += 100;
	}

// convert player move speed and actions into sound audible by monsters.
	if ( m_iWeaponVolume > iBodyVolume )
	{
		m_iTargetVolume = m_iWeaponVolume;

		// OR in the bits for COMBAT sound if the weapon is being louder than the player. 
		pSound->m_iType |= bits_SOUND_COMBAT;
	}
	else
	{
		m_iTargetVolume = iBodyVolume;
	}

	// decay weapon volume over time so bits_SOUND_COMBAT stays set for a while
	m_iWeaponVolume -= 250 * gpGlobals->frametime;

	// if target volume is greater than the player sound's current volume, we paste the new volume in 
	// immediately. If target is less than the current volume, current volume is not set immediately to the
	// lower volume, rather works itself towards target volume over time. This gives monsters a much better chance
	// to hear a sound, especially if they don't listen every frame.
	iVolume = pSound->m_iVolume;

	if ( m_iTargetVolume > iVolume )
	{
		iVolume = m_iTargetVolume;
	}
	else if ( iVolume > m_iTargetVolume )
	{
		iVolume -= 250 * gpGlobals->frametime;

		if ( iVolume < m_iTargetVolume )
		{
			iVolume = 0;
		}
	}

	if ( m_fNoPlayerSound )
	{
		// debugging flag, lets players move around and shoot without monsters hearing.
		iVolume = 0;
	}

	if ( gpGlobals->time > m_flStopExtraSoundTime )
	{
		// since the extra sound that a weapon emits only lasts for one client frame, we keep that sound around for a server frame or two 
		// after actual emission to make sure it gets heard.
		m_iExtraSoundTypes = 0;
	}

	if ( pSound )
	{
		pSound->m_vecOrigin = pev->origin;
		pSound->m_iType |= ( bits_SOUND_PLAYER | m_iExtraSoundTypes );
		pSound->m_iVolume = iVolume;
		pSound->m_hOwner = this;
	}

	// keep track of virtual muzzle flash
	m_iWeaponFlash -= 256 * gpGlobals->frametime;
	if (m_iWeaponFlash < 0)
		m_iWeaponFlash = 0;

	UTIL_MakeVectors( pev->angles );
	gpGlobals->v_forward.z = 0;

	// Below are a couple of useful little bits that make it easier to determine just how much noise the 
	// player is making. 
	// UTIL_ParticleEffect ( pev->origin + gpGlobals->v_forward * iVolume, g_vecZero, 255, 25 );
	//ALERT ( at_console, "%d/%d\n", iVolume, m_iTargetVolume );
}


void CBasePlayer::PostThink()
{
	g_PlayerPostThinkHook.Call( 0, this );

	if ( pev->button & ( IN_JUMP | IN_DUCK | IN_FORWARD | IN_BACK |
	                     IN_LEFT | IN_RIGHT | IN_MOVELEFT | IN_MOVERIGHT ) )
		m_flLastMove = gpGlobals->time;

	if ( g_fGameOver )
		goto pt_end;         // intermission or finale

	if (!IsAlive())
		goto pt_end;

	// Handle Tank controlling
	if ( m_hTank != NULL )
	{ // if they've moved too far from the gun,  or selected a weapon, unuse the gun
		if ( m_hTank->OnControls( pev ) && !pev->weaponmodel )
		{  
			m_hTank->Use( this, this, USE_SET, 2 );	// try fire the gun
		}
		else
		{  // they've moved off the platform
			m_hTank->Use( this, this, USE_OFF, 0 );
		}
	}

// do weapon stuff
	ItemPostFrame( );

// check to see if player landed hard enough to make a sound
// falling farther than half of the maximum safe distance, but not as far a max safe distance will
// play a bootscrape sound, and no damage will be inflicted. Fallling a distance shorter than half
// of maximum safe distance will make no sound. Falling farther than max safe distance will play a 
// fallpain sound, and damage will be inflicted based on how far the player fell

	if ( (FBitSet(pev->flags, FL_ONGROUND)) && (pev->health > 0) && m_flFallVelocity >= PLAYER_FALL_PUNCH_THRESHHOLD )
	{
		// ALERT ( at_console, "%f\n", m_flFallVelocity );

		if (pev->watertype == CONTENT_WATER)
		{
			// Did he hit the world or a non-moving entity?
			// BUG - this happens all the time in water, especially when 
			// BUG - water has current force
			if ( !pev->groundentity || VARS(pev->groundentity)->velocity.z == 0 )
				EMIT_SOUND(ENT(pev), CHAN_BODY, "player/pl_wade1.wav", 1, ATTN_NORM);
		}
		else if ( m_flFallVelocity > PLAYER_MAX_SAFE_FALL_SPEED )
		{// after this point, we start doing damage
			
			float flFallDamage = g_pGameRules->FlPlayerFallDamage( this );

			if ( flFallDamage > pev->health )
			{//splat
				// note: play on item channel because we play footstep landing on body channel
				EMIT_SOUND(ENT(pev), CHAN_ITEM, "common/bodysplat.wav", 1, ATTN_NORM);
			}

			if ( flFallDamage > 0 )
			{
				TakeDamage(VARS(eoNullEntity), VARS(eoNullEntity), flFallDamage, DMG_FALL ); 
				UTIL_ScreenShake( pev->origin, flFallDamage, flFallDamage * 4.0f, 0.5f, 16.0f );

				if ( pev->groundentity )
				{
					CBaseEntity *pGround = CBaseEntity::Instance( pev->groundentity );

					if ( pGround && FBitSet( pGround->pev->flags, FL_CLIENT | FL_MONSTER ) )
					{
						pGround->TakeDamage( pev, pev, flFallDamage * 2.5f, DMG_CRUSH );

						pev->groundentity = NULL;
						pev->flags &= ~FL_ONGROUND;
						pev->velocity.z -= 1.0f;
					}
				}
			}
		}

		if ( IsAlive() )
		{
			SetAnimation( PLAYER_WALK );
		}
    }

	if (FBitSet(pev->flags, FL_ONGROUND))
	{		
		if (m_flFallVelocity > 64 && !g_pGameRules->IsMultiplayer())
		{
			CSoundEnt::InsertSound( bits_SOUND_PLAYER, pev->origin, (int) m_flFallVelocity, 0.2f, this );
			// ALERT( at_console, "fall %f\n", m_flFallVelocity );
		}
		m_flFallVelocity = 0;
	}

	// select the proper animation for the player character	
	if ( IsAlive() )
	{
		if ( m_afPhysicsFlags & PFLAG_ONBARNACLE )
			SetAnimation( m_bBarnacleMouth ? PLAYER_BARNACLE_CHEW : PLAYER_BARNACLE_PULL );
		else if (!pev->velocity.x && !pev->velocity.y)
			SetAnimation( PLAYER_IDLE );
		else if ((pev->velocity.x || pev->velocity.y) && (FBitSet(pev->flags, FL_ONGROUND)))
			SetAnimation( PLAYER_WALK );
		else if (pev->waterlevel > WATERLEVEL_FEET)
			SetAnimation( PLAYER_WALK );
	}

	StudioFrameAdvance( );
	CheckPowerups(pev);

	UpdatePlayerSound();
	UpdateMonsterInfo();

pt_end:
#if defined( CLIENT_WEAPONS )
	m_afButtonLast = pev->button;

	for ( int i = 0 ; i < MAX_ITEM_TYPES ; i++ )
		{
			CBasePlayerItem *pPlayerItem = m_rgpPlayerItems[ i ];

			while ( pPlayerItem )
			{
				CBasePlayerWeapon *gun = (CBasePlayerWeapon *)pPlayerItem->GetWeaponPtr();

				if ( gun && gun->UseDecrement() )
				{
					gun->m_flNextPrimaryAttack		= V_max( gun->m_flNextPrimaryAttack - gpGlobals->frametime, -1.0 );
					gun->m_flNextSecondaryAttack	= V_max( gun->m_flNextSecondaryAttack - gpGlobals->frametime, -0.001 );

				gun->m_flNextTertiaryAttack = V_max( gun->m_flNextTertiaryAttack - gpGlobals->frametime, -0.001 );

				if ( gun->m_flTimeWeaponIdle != 1000 )
					gun->m_flTimeWeaponIdle		= V_max( gun->m_flTimeWeaponIdle - gpGlobals->frametime, -0.001 );

				gun->CustomDecrement( gpGlobals->frametime );
			}

				pPlayerItem = pPlayerItem->m_pNext;
		}
	}

	m_flNextAttack -= gpGlobals->frametime;
	if ( m_flNextAttack < -0.001 )
		m_flNextAttack = -0.001;

#endif

#if !defined( CLIENT_WEAPONS )
	// Track button info so we can detect 'pressed' and 'released' buttons next frame
	m_afButtonLast = pev->button;
#endif
}

int CBasePlayer::IsMoving( void ) const
{
	return pev->velocity != g_vecZero;
}

bool CBasePlayer::IsRevivable( void )
{
	return AreBaseReviveConditionsMet() && !( pev->effects & EF_NODRAW );
}

void CBasePlayer::BeginRevive( float flTimeUntilRevive )
{
}

void CBasePlayer::Revive( void )
{
	SetThink( NULL );
	pev->rendermode = m_iOriginalRenderMode;
	pev->renderfx = m_iOriginalRenderFX;
	pev->renderamt = m_flOriginalRenderAmount;
	pev->rendercolor = m_vecOriginalRenderColor;

	SpecialSpawn();
	pev->flags &= ~FL_FROZEN;
	g_PlayerRevivedHook.Call( 0, this );
}

void CBasePlayer::SpecialSpawn( void )
{
	memset( m_flNextWeaponPickup, 0, sizeof( m_flNextWeaponPickup ) );
	pev->deadflag = DEAD_NO;
	m_pObserver->StopObserver( false );

	pev->health = pev->max_health * 0.5f;

	if ( pev->health < 1.0f )
		pev->health = 1.0f;

	if ( pev->health > pev->max_health )
		pev->health = pev->max_health;

	pev->takedamage = DAMAGE_AIM;
	pev->solid = SOLID_SLIDEBOX;
	pev->movetype = MOVETYPE_WALK;
	pev->flags = ( pev->flags & FL_FAKECLIENT ) | FL_CLIENT;
	pev->air_finished = gpGlobals->time + 12.0f;
	pev->dmg = 2;
	pev->effects = 0;
	pev->dmg_take = 0;
	pev->dmg_save = 0;
	pev->friction = 1.0f;
	m_bitsHUDDamage = -1;
	m_bitsDamageType = 0;
	m_afPhysicsFlags = 0;
	m_fWeaponsBlocked = false;
	m_hBarnacle = NULL;
	m_UnknownD30 = 0;

	g_engfuncs.pfnSetPhysicsKeyValue( edict(), "nolj", "0" );
	g_engfuncs.pfnSetPhysicsKeyValue( edict(), "hl", "1" );

	m_flMaxSpeedOverride = -1.0f;
	UpdatePlayerSpeed();
	m_flMaxSpeed = (float) (int) ceil( (double) CVAR_GET_FLOAT( "sv_maxspeed" ) );
	UpdatePlayerSpeed();

	pev->iuser4 = 0;
	pev->fuser4 = -1.0f;
	m_iFOV = 0;
	m_iClientFOV = -1;
	m_flgeigerDelay = gpGlobals->time + 2.0f;
	m_flTimeStepSound = 0;
	m_iStepLeft = 0;
	m_flFieldOfView = 0.5f;
	m_flNextAttack = UTIL_WeaponTimeBase();
	StartSneaking();

	m_iFlashBattery = 99;
	m_flFlashLightTime = 1;
	m_flFallVelocity = 0;
	m_vecViewModelPos = g_vecZero;
	m_bViewModelPos = false;
	m_bDeadItemsPacked = false;

	SET_MODEL( ENT( pev ), "models/player.mdl" );
	g_ulModelIndexPlayer = pev->modelindex;
	pev->sequence = LookupActivity( ACT_IDLE );

	TraceResult trace;

	UTIL_TraceHull( pev->origin, pev->origin, dont_ignore_monsters, human_hull, edict(), &trace );

	if ( FBitSet( pev->flags, FL_DUCKING ) || !trace.fInOpen )
	{
		pev->button |= IN_DUCK;
		m_afPhysicsFlags |= PFLAG_DUCKING;
		pev->flags |= FL_DUCKING;
		pev->view_ofs = Vector( 0, 0, 12 );
		UTIL_SetSize( pev, VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX );
	}
	else
	{
		UTIL_SetSize( pev, VEC_HULL_MIN, VEC_HULL_MAX );
		pev->view_ofs = VEC_VIEW;
	}

	m_fNoPlayerSound = FALSE;
	m_pLastItem = NULL;
	m_iClientHideHUD = -1;
	m_fWeapon = FALSE;
	m_pClientActiveItem = NULL;
	m_iClientBattery = -1;
	m_bRespawnMessageShown = false;
	m_lastx = m_lasty = 0;
	m_flNextClientCommandTime = gpGlobals->time;
	m_flNextNpcCommandTime = gpGlobals->time;
	m_flNextMiscCommandTime = gpGlobals->time;
	m_flNextSBarUpdateTime = 0;
	m_flRespawnDelayTime = 0;

	g_engfuncs.pfnSetView( edict(), edict() );
	UTIL_TraceLine( pev->origin + Vector( 0, 0, 32 ), pev->origin, ignore_monsters, edict(), &trace );
	pev->origin = trace.vecEndPos;
	FixPlayerCrouchStuck( edict() );
	FixPlayerStuck( edict() );

	pev->v_angle = g_vecZero;
	pev->velocity = g_vecZero;
	pev->punchangle = g_vecZero;
	pev->fixangle = FAM_FORCEVIEWANGLES;
	pev->angles.z = 0;

	if ( m_pActiveItem && !m_fWeaponsBlocked )
		m_pActiveItem->Deploy();

	ClearTimeBasedDamage();
	m_idrowndmg = 0;
	m_idrownrestored = 0;
	m_hHealer = NULL;
	pev->air_finished = ( ( m_flEffectRespiration + 12.0f ) + 0.0f ) + gpGlobals->time;
	ApplyEffects();
}

float CBasePlayer::GetLogFrequency( void )
{
	float frequency = CVAR_GET_FLOAT( "sv_log_player_frequency" );

	if ( frequency <= 1.0f )
		return frequency == 0.0f ? 30.0f : 1.0f;

	return frequency;
}

void CBasePlayer::Spawn( void )
{
	m_pObserver->StopObserver( false );
	m_PlayerCollisions.Reset();

	if ( !ShouldForcePlayerModel() )
		ResetOverriddenPlayerModel( true, false );

	m_flNextLogTime = gpGlobals->time + GetLogFrequency();

	pev->classname		= MAKE_STRING("player");
	pev->team			= MAKE_STRING( GetClassificationTag() );
	pev->scale			= 1.0f;
	pev->health			= 100;
	pev->armorvalue		= 0;
	pev->armortype		= 100.0f;
	pev->takedamage		= DAMAGE_AIM;
	pev->solid			= SOLID_SLIDEBOX;
	pev->movetype		= MOVETYPE_WALK;
	pev->max_health		= pev->health;
	pev->flags		   &= FL_FAKECLIENT;
	pev->flags		   |= FL_CLIENT;
	pev->air_finished	= gpGlobals->time + 12;
	pev->dmg			= 2;				// initial water damage
	pev->effects		= 0;
	pev->deadflag		= DEAD_NO;
	pev->dmg_take		= 0;
	pev->dmg_save		= 0;
	pev->friction		= 1.0;
	pev->gravity		= 1.0;
	m_bitsHUDDamage		= -1;
	m_bitsDamageType	= 0;
	m_afPhysicsFlags	= 0;

	m_iKeyValueCheats	= 0;
	m_iCheats			= 0;
	m_fLongJump			= FALSE;
	m_fRepelling		= false;
	m_bitsLastDamageType = 0;
	m_bBarnacleMouth = false;
	m_fWeaponsBlocked	= false;
	m_hBarnacle = NULL;

	ResetAllMaxAmmoToDefault();
	memset( m_flNextWeaponPickup, 0, sizeof( m_flNextWeaponPickup ) );
	m_UnknownD30 = 0;

	g_engfuncs.pfnSetPhysicsKeyValue( edict(), "slj", "0" );
	g_engfuncs.pfnSetPhysicsKeyValue( edict(), "nolj", "0" );
	g_engfuncs.pfnSetPhysicsKeyValue( edict(), "hl", "1" );

	m_flMaxSpeedOverride = -1.0f;
	UpdatePlayerSpeed();
	m_flMaxSpeed = (float) (int) ceil( (double) CVAR_GET_FLOAT( "sv_maxspeed" ) );
	UpdatePlayerSpeed();

	pev->iuser4			= 0;
	pev->fuser4			= -1.0f;
	m_iFOV				= 0;
	m_iClientFOV		= -1; // make sure fov reset is sent

	m_flgeigerDelay = gpGlobals->time + 2.0;	// wait a few seconds until user-defined message registrations
												// are recieved by all clients
	
	m_flTimeStepSound	= 0;
	m_iStepLeft = 0;
	m_flFieldOfView		= 0.5;// some monsters use this to determine whether or not the player is looking at them.

	m_bloodColor	= BLOOD_COLOR_RED;
	m_flNextAttack	= UTIL_WeaponTimeBase();
	StartSneaking();

	m_iFlashBattery = 99;
	m_flFlashLightTime = 1; // force first message

// dont let uninitialized value here hurt the player
	m_flFallVelocity = 0;
	m_vecViewModelPos = g_vecZero;
	m_bViewModelPos = false;
	m_bDeadItemsPacked = false;
	Inventory_RemoveAllFromHolder( this, false, false, true );

	ResetEffects();
	ApplyEffects();

	g_pGameRules->SetDefaultPlayerTeam( this );
	g_pGameRules->GetPlayerSpawnSpot( this );

    SET_MODEL(ENT(pev), "models/player.mdl");
    g_ulModelIndexPlayer = pev->modelindex;
	pev->sequence		= LookupActivity( ACT_IDLE );
	ResetSequenceInfo();

	TraceResult tr;

	UTIL_TraceHull( pev->origin, pev->origin, dont_ignore_monsters, human_hull, edict(), &tr );

	if ( FBitSet( pev->flags, FL_DUCKING ) || !tr.fInOpen )
	{
		pev->view_ofs = Vector( 0, 0, 12 );
		pev->button |= IN_DUCK;
		pev->flags |= FL_DUCKING;
		m_afPhysicsFlags |= PFLAG_DUCKING;
		UTIL_SetSize(pev, VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX);
	}
	else
	{
		pev->view_ofs = VEC_VIEW;
		UTIL_SetSize(pev, VEC_HULL_MIN, VEC_HULL_MAX);
	}
	Precache();
	m_HackedGunPos		= Vector( 0, 32, 0 );

	if ( m_iPlayerSound == SOUNDLIST_EMPTY )
	{
		ALERT ( at_console, "Couldn't alloc player sound slot!\n" );
	}

	m_fNoPlayerSound = FALSE;// normal sound behavior.

	m_pLastItem = NULL;
	m_fInitHUD = TRUE;
	m_iClientHideHUD = -1;  // force this to be recalculated
	m_fWeapon = FALSE;
	m_pClientActiveItem = NULL;
	m_iClientBattery = -1;
	m_bRespawnMessageShown = false;
	m_lastx = m_lasty = 0;
	m_flNextClientCommandTime = gpGlobals->time;
	m_flNextNpcCommandTime = gpGlobals->time;
	m_flNextMiscCommandTime = gpGlobals->time;
	m_flNextSBarUpdateTime = 0;

	if ( pev->health > 0 )
		g_pGameRules->PlayerSpawn( this );

	pev->origin.z += CVAR_GET_FLOAT( "mp_startoffset" );

	SET_VIEW( edict(), edict() );

	m_flRespawnDelayTime = 0;
	m_flVoiceEnabled = 0;

	const char *voice = g_engfuncs.pfnInfoKeyValue( g_engfuncs.pfnGetInfoKeyBuffer( edict() ), "voice_enable" );
	const char *modVoice = g_engfuncs.pfnInfoKeyValue( g_engfuncs.pfnGetInfoKeyBuffer( edict() ), "voice_modenable" );
	m_flVoiceEnabled = (float) ( atoi( voice ) + atoi( modVoice ) );

	m_hSpawnPoint = NULL;
	m_iAdminLevel = AdminLevel( this );
	m_iHideAdmin = atoi( g_engfuncs.pfnInfoKeyValue( g_engfuncs.pfnGetInfoKeyBuffer( edict() ), "cl_hideadmin" ) );

	GetPlayerExtras();
	m_iHideXtra = atoi( g_engfuncs.pfnInfoKeyValue( g_engfuncs.pfnGetInfoKeyBuffer( edict() ), "cl_hidextra" ) );
	m_iWeaponAutoSwitch = atoi( g_engfuncs.pfnInfoKeyValue( g_engfuncs.pfnGetInfoKeyBuffer( edict() ), "hud_weaponautoswitch" ) );

	EMIT_SOUND( ENT(pev), CHAN_VOICE, "common/null.wav", 1, ATTN_NORM );

	if ( CVAR_GET_FLOAT( "mp_disable_pcbalancing" ) == 1.0f )
		g_plCountBalance = 1.0f;
	else
		g_plCountBalance = PlCountBalanceCalc();

	ClearTimeBasedDamage();
	m_idrowndmg = 0;
	m_idrownrestored = 0;
	m_hHealer = NULL;
	pev->air_finished = ( ( m_flEffectRespiration + 12.0f ) + 0.0f ) + gpGlobals->time;
}


void CBasePlayer :: Precache( void )
{
	// in the event that the player JUST spawned, and the level node graph
	// was loaded, fix all of the node graph pointers before the game starts.
	
	// !!!BUGBUG - now that we have multiplayer, this needs to be moved!
	if ( WorldGraph.m_fGraphPresent && !WorldGraph.m_fGraphPointersSet )
	{
		if ( !WorldGraph.FSetGraphPointers() )
		{
			ALERT ( at_console, "**Graph pointers were not set!\n");
		}
		else
		{
			ALERT ( at_console, "**Graph Pointers Set!\n" );
		} 
	}

	// SOUNDS / MODELS ARE PRECACHED in ClientPrecache() (game specific)
	// because they need to precache before any clients have connected

	// init geiger counter vars during spawn and each time
	// we cross a level transition

	m_flgeigerRange = 1000;
	m_igeigerRangePrev = 1000;

	m_bitsDamageType = 0;
	m_bitsHUDDamage = -1;

	m_iClientBattery = -1;

	m_iTrain = TRAIN_NEW;

	// Make sure any necessary user messages have been registered
	LinkUserMessages();

	m_iUpdateTime = 5;  // won't update for 1/2 a second

	if ( gInitHUD )
		m_fInitHUD = TRUE;
}


int CBasePlayer::Save( CSave &save )
{
	if ( !CBaseMonster::Save(save) )
		return 0;

	return save.WriteFields( "PLAYER", this, m_playerSaveData, ARRAYSIZE(m_playerSaveData) );
}


//
// Marks everything as new so the player will resend this to the hud.
//
void CBasePlayer::RenewItems(void)
{

}


int CBasePlayer::Restore( CRestore &restore )
{
	if ( !CBaseMonster::Restore(restore) )
		return 0;

	int status = restore.ReadFields( "PLAYER", this, m_playerSaveData, ARRAYSIZE(m_playerSaveData) );

	SAVERESTOREDATA *pSaveData = (SAVERESTOREDATA *)gpGlobals->pSaveData;
	// landmark isn't present.
	if ( !pSaveData->fUseLandmark )
	{
		ALERT( at_console, "No Landmark:%s\n", pSaveData->szLandmarkName );

		EntityHandle<CBaseEntity> spawnPoint = SelectSpawnPoint( this );
		pev->origin = GetSpawnSpotPlace( spawnPoint ) + Vector( 0, 0, 1 );

		CBaseEntity *point = spawnPoint;
		if ( point )
		{
			if ( point->pev->netname )
				pev->targetname = point->pev->netname;

			pev->angles = point->pev->angles;
		}
	}
	pev->v_angle.z = 0;	// Clear out roll
	pev->angles = pev->v_angle;

	pev->fixangle = FAM_FORCEVIEWANGLES;           // turn this way immediately

// Copied from spawn() for now
	m_bloodColor	= BLOOD_COLOR_RED;

    g_ulModelIndexPlayer = pev->modelindex;

	if ( FBitSet(pev->flags, FL_DUCKING) ) 
	{
		// Use the crouch HACK
		//FixPlayerCrouchStuck( edict() );
		// Don't need to do this with new player prediction code.
		UTIL_SetSize(pev, VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX);
	}
	else
	{
		UTIL_SetSize(pev, VEC_HULL_MIN, VEC_HULL_MAX);
	}

	RenewItems();

	return status;
}



void CBasePlayer::SelectNextItem( int iItem )
{
	CBasePlayerItem *pItem;

	pItem = m_rgpPlayerItems[ iItem ];
	
	if (!pItem)
		return;

	if (pItem == m_pActiveItem)
	{
		// select the next one in the chain
		pItem = m_pActiveItem->m_pNext; 
		if (! pItem)
		{
			return;
		}

		CBasePlayerItem *pLast;
		pLast = pItem;
		while (pLast->m_pNext)
			pLast = pLast->m_pNext;

		// relink chain
		pLast->m_pNext = pItem;
		pItem->m_pNext = NULL;
		m_rgpPlayerItems[ iItem ] = pItem;
	}

	ResetAutoaim( );

	// FIX, this needs to queue them up and delay
	if (m_pActiveItem)
	{
		m_pActiveItem->Holster( );
	}
	
	m_pActiveItem = pItem;

	DeployWeapon();
	pItem->UpdateItemInfo( );
}

void CBasePlayer::SelectItem(const char *pstr)
{
	if ( !IsAlive() || !pstr )
		return;

	if ( IsExclusiveHoldItemActive() )
		return;

	CBasePlayerItem *pItem = NULL;

	for (int i = 0; i < MAX_ITEM_TYPES; i++)
	{
		if (m_rgpPlayerItems[i])
		{
			pItem = m_rgpPlayerItems[i];
	
			while (pItem)
			{
				if (FClassnameIs(pItem->pev, pstr))
					break;
				pItem = pItem->m_pNext;
			}
		}

		if (pItem)
			break;
	}

	if (!pItem)
		return;

	
	if (pItem == m_pActiveItem)
		return;

	ResetAutoaim( );

	// FIX, this needs to queue them up and delay
	if (m_pActiveItem)
		m_pActiveItem->Holster( );
	
	m_pLastItem = m_pActiveItem;
	m_pActiveItem = pItem;

	DeployWeapon();

	pItem->UpdateItemInfo( );
}


void CBasePlayer::SelectLastItem(void)
{
	if ( !IsAlive() || !m_pActiveItem || !m_pLastItem )
	{
		return;
	}

	CBasePlayerItem *pActive = m_pActiveItem;
	CBasePlayerItem *pLast = m_pLastItem;

	if ( pActive->m_bExclusiveHold || !pActive->CanHolster() || !pLast->CanDeploy() )
	{
		return;
	}

	ResetAutoaim( );

	if ( !pLast->m_hPlayer || !pActive->m_hPlayer )
	{
		return;
	}

	// FIX, this needs to queue them up and delay
	pActive->Holster( );

	m_pLastItem = pActive;
	m_pActiveItem = pLast;

	DeployWeapon();
	pLast->UpdateItemInfo( );
}

//==============================================
// HasWeapons - do I have any weapons at all?
//==============================================
bool CBasePlayer::HasWeapons( void )
{
	int i;

	for ( i = 0 ; i < MAX_ITEM_TYPES ; i++ )
	{
		if ( m_rgpPlayerItems[ i ] )
		{
			return TRUE;
		}
	}

	return FALSE;
}

void CBasePlayer::SelectPrevItem( int iItem )
{
}

void CBasePlayer::Touch( CBaseEntity *pOther )
{
}

const char *CBasePlayer::TeamID( void )
{
	if ( pev == NULL )		// Not fully connected yet
		return "";

	// return their team name
	return m_szTeamName;
}


//==============================================
// !!!UNDONE:ultra temporary SprayCan entity to apply
// decal frame at a time. For PreAlpha CD
//==============================================
class CSprayCan : public CBaseEntity
{
public:
	void	Spawn ( entvars_t *pevOwner );
	void	Think( void );

	virtual int	ObjectCaps( void ) { return FCAP_DONT_SAVE; }
};

void CSprayCan::Spawn ( entvars_t *pevOwner )
{
	pev->origin = pevOwner->origin + Vector ( 0 , 0 , 32 );
	pev->angles = pevOwner->v_angle;
	pev->owner = ENT(pevOwner);
	pev->frame = 0;

	pev->nextthink = gpGlobals->time + 0.1;
	EMIT_SOUND(ENT(pev), CHAN_VOICE, "player/sprayer.wav", 1, ATTN_NORM);
}

void CSprayCan::Think( void )
{
	TraceResult tr;
	tr.vecEndPos = g_vecZero;
	tr.vecPlaneNormal = g_vecZero;
	int playernum;
	int nFrames;
	CBasePlayer *pPlayer;
	
	pPlayer = pev->owner && !pev->owner->free ? (CBasePlayer *)GET_PRIVATE( pev->owner ) : NULL;

	if (pPlayer)
		nFrames = pPlayer->GetCustomDecalFrames();
	else
		nFrames = -1;

	playernum = ENTINDEX(pev->owner);
	
	// ALERT(at_console, "Spray by player %i, %i of %i\n", playernum, (int)(pev->frame + 1), nFrames);

	UTIL_MakeVectors(pev->angles);
	UTIL_TraceLine ( pev->origin, pev->origin + gpGlobals->v_forward * 128, ignore_monsters, pev->owner, & tr);

	// No customization present.
	if (nFrames == -1)
	{
		UTIL_DecalTrace( &tr, DECAL_LAMBDA6 );
		UTIL_Remove( this );
	}
	else
	{
		UTIL_PlayerDecalTrace( &tr, playernum, pev->frame, TRUE );
		// Just painted last custom frame.
		if ( pev->frame++ >= (nFrames - 1))
			UTIL_Remove( this );
	}

	pev->nextthink = gpGlobals->time + 0.1;
}

class	CBloodSplat : public CBaseEntity
{
public:
	void	Spawn ( entvars_t *pevOwner );
	void	EXPORT Spray ( void );
};

void CBloodSplat::Spawn ( entvars_t *pevOwner )
{
	pev->origin = pevOwner->origin + Vector ( 0 , 0 , 32 );
	pev->angles = pevOwner->v_angle;
	pev->owner = ENT(pevOwner);

	SetThink ( &CBloodSplat::Spray );
	pev->nextthink = gpGlobals->time + 0.1;
}

void CBloodSplat::Spray ( void )
{
	TraceResult tr;
	tr.vecEndPos = g_vecZero;
	tr.vecPlaneNormal = g_vecZero;
	
	if ( g_Language != LANGUAGE_GERMAN )
	{
		UTIL_MakeVectors(pev->angles);
		UTIL_TraceLine ( pev->origin, pev->origin + gpGlobals->v_forward * 128, ignore_monsters, pev->owner, & tr);

		UTIL_BloodDecalTrace( &tr, BLOOD_COLOR_RED );
	}
	SetThink ( &CBloodSplat::SUB_Remove );
	pev->nextthink = gpGlobals->time + 0.1;
}

//==============================================

void CBasePlayer::GiveItem( CBaseEntity *item )
{
	if ( !item )
		return;

	CBasePlayerItem *playerItem = item->MyItemPointer();

	item->pev->origin = pev->origin;
	SetBits( item->pev->spawnflags, SF_NORESPAWN );

	if ( gEvilImpulse101 )
		SetBits( item->pev->spawnflags, SF_GIVENITEM );

	DispatchSpawn( item->edict() );

	if ( FBitSet( item->pev->spawnflags, SF_GIVENITEM ) )
		SetBits( item->pev->effects, EF_NODRAW );

	if ( FBitSet( item->pev->spawnflags, SF_NODEFAULTAMMO ) && playerItem )
	{
		CBasePlayerWeapon *weapon = dynamic_cast<CBasePlayerWeapon *>( playerItem );

		if ( weapon )
		{
			weapon->m_iDefaultAmmo = 0;
			weapon->m_iDefaultSecAmmo = 0;
		}
	}

	DispatchTouch( item->edict(), edict() );

	if ( playerItem && !(CBasePlayer *) playerItem->m_hPlayer )
		UTIL_Remove( playerItem );
}

void CBasePlayer::GiveNamedItem( const char *pszName, int iFlags, int iAmmoCount )
{
	const CString &mappedName = CClassicMode::GetInstance()->FindMappedItem( pszName );

	int istr;

	if ( mappedName.Length() )
		istr = AllocStringLocal( mappedName.Data() );
	else
		istr = MAKE_STRING(pszName);

	edict_t *pent = CREATE_NAMED_ENTITY(istr);
	if ( !pent || pent->free || !OFFSET( pent ) )
	{
		ALERT ( at_console, "NULL Ent in GiveNamedItem!\n" );
		return;
	}

	CBaseEntity *pEntity = CBaseEntity::Instance( pent );

	if ( !pEntity )
	{
		ALERT( at_console, "NULL Ent in GiveNamedItem!\n" );
		return;
	}

	pEntity->pev->spawnflags |= iFlags;
	GiveItem( pEntity );
}

bool CBasePlayer::IsExclusiveHoldItemActive( void )
{
	CBasePlayerItem *activeItem = m_pActiveItem;
	return activeItem && activeItem->m_bExclusiveHold;
}

bool CBasePlayer :: FlashlightIsOn( void ) const
{
	return FBitSet(pev->effects, EF_DIMLIGHT);
}


void CBasePlayer :: FlashlightTurnOn( void )
{
	if ( !g_pGameRules->FAllowFlashlight() )
	{
		return;
	}

	if ( (pev->weapons & (1<<WEAPON_SUIT)) )
	{
		EMIT_SOUND_DYN( ENT(pev), CHAN_AUTO, SOUND_FLASHLIGHT_ON, 1.0, ATTN_NORM, 0, PITCH_NORM );
		SetBits(pev->effects, EF_DIMLIGHT);
		MESSAGE_BEGIN( MSG_ONE, gmsgFlashlight, NULL, pev );
		WRITE_BYTE(1);
		WRITE_BYTE(m_iFlashBattery);
		MESSAGE_END();

		m_flFlashLightTime = FLASH_DRAIN_TIME + gpGlobals->time;

	}
}


void CBasePlayer :: FlashlightTurnOff( void )
{
	EMIT_SOUND_DYN( ENT(pev), CHAN_AUTO, SOUND_FLASHLIGHT_OFF, 1.0, ATTN_NORM, 0, PITCH_NORM );
    ClearBits(pev->effects, EF_DIMLIGHT);
	MESSAGE_BEGIN( MSG_ONE, gmsgFlashlight, NULL, pev );
	WRITE_BYTE(0);
	WRITE_BYTE(m_iFlashBattery);
	MESSAGE_END();

	m_flFlashLightTime = FLASH_CHARGE_TIME + gpGlobals->time;

}

/*
===============
ForceClientDllUpdate

When recording a demo, we need to have the server tell us the entire client state
so that the client side .dll can behave correctly.
Reset stuff so that the state is transmitted.
===============
*/
void CBasePlayer :: ForceClientDllUpdate( void )
{
	m_iClientHealth = -1;
	m_iClientArmor = -1;
	m_iClientBattery = -1;
	m_iTrain |= TRAIN_NEW;
	m_fWeapon = FALSE;
	m_fKnownItem = false;

	UpdateClientData();
}

/*
============
ImpulseCommands
============
*/
void CBasePlayer::ImpulseCommands( void )
{
	switch ( pev->impulse )
	{
	case 50:
		m_bHideAllHUD = !m_bHideAllHUD;
		break;

	case 100:
		if ( FlashlightIsOn() )
			FlashlightTurnOff();
		else
			FlashlightTurnOn();
		break;

	case 201:
		SprayCustomDecal();
		break;

	case 204:
		ForceClientDllUpdate();
		break;

	default:
		CheatImpulseCommands( pev->impulse );
		break;
	}

	pev->impulse = 0;
}

void CBasePlayer::SprayCustomDecal( void )
{
	if ( CVAR_GET_FLOAT( "decalfrequency" ) <= -1.0f || gpGlobals->time < m_flNextDecalTime )
		return;

	UTIL_MakeVectors( pev->v_angle );

	Vector origin = pev->origin + pev->view_ofs;
	TraceResult tr;
	tr.vecEndPos = g_vecZero;
	tr.vecPlaneNormal = g_vecZero;
	UTIL_TraceLine( origin, origin + gpGlobals->v_forward * 128, ignore_monsters, edict(), &tr );

	if ( tr.flFraction >= 1.0f )
		return;

	bool canSpray = true;
	g_PlayerPreDecalHook.Call( 0, this, &tr, &canSpray );

	if ( !canSpray )
	{
		m_flNextDecalTime = gpGlobals->time + 0.1f;
		return;
	}

	g_PlayerDecalHook.Call( 0, this, &tr );

	CSprayCan *pCan = GetClassPtr( (CSprayCan *)NULL );
	pCan->Spawn( pev );
	m_flNextDecalTime = gpGlobals->time + CVAR_GET_FLOAT( "decalfrequency" );
}

//=========================================================
//=========================================================
void CBasePlayer::CheatImpulseCommands( int iImpulse )
{
	if ( !iImpulse )
		return;

	char szImpulse[17];
	snprintf( szImpulse, sizeof( szImpulse ), "Impulse %d", iImpulse );

	if ( !CheatsAllowed( this, szImpulse, true, false ) )
		return;

	CBaseEntity *pEntity;

	switch ( iImpulse )
	{
	case 76:
		{
			if (!giPrecacheGrunt)
			{
				giPrecacheGrunt = 1;
				ALERT(at_console, "You must now restart to use Grunt-o-matic.\n");
			}
			else
			{
				UTIL_MakeVectors( Vector( 0, pev->v_angle.y, 0 ) );
				Create("monster_human_grunt", pev->origin + gpGlobals->v_forward * 128, pev->angles, false);
			}
			break;
		}


	case 101:
		if ( !IsAlive() )
			break;

		gEvilImpulse101 = TRUE;
		GiveNamedItem( "item_suit" );
		GiveNamedItem( "item_battery" );
		GiveNamedItem( "weapon_crowbar" );
		GiveNamedItem( "weapon_pipewrench" );
		GiveNamedItem( "weapon_medkit" );
		GiveNamedItem( "weapon_grapple" );
		GiveNamedItem( "weapon_9mmhandgun" );
		GiveNamedItem( "ammo_9mmclip" );
		GiveNamedItem( "weapon_357" );
		GiveNamedItem( "ammo_357" );
		GiveNamedItem( "weapon_uziakimbo" );
		GiveNamedItem( "weapon_uzi" );
		GiveNamedItem( "weapon_eagle" );
		GiveNamedItem( "weapon_9mmAR" );
		GiveNamedItem( "ammo_9mmAR" );
		GiveNamedItem( "weapon_shotgun" );
		GiveNamedItem( "ammo_buckshot" );
		GiveNamedItem( "weapon_m16" );
		GiveNamedItem( "ammo_556" );
		GiveNamedItem( "ammo_ARgrenades" );
		GiveNamedItem( "weapon_crossbow" );
		GiveNamedItem( "ammo_crossbow" );
		GiveNamedItem( "weapon_rpg" );
		GiveNamedItem( "ammo_rpgclip" );
		GiveNamedItem( "weapon_gauss" );
		GiveNamedItem( "ammo_gaussclip" );
		GiveNamedItem( "weapon_egon" );
		GiveNamedItem( "weapon_hornetgun" );
		GiveNamedItem( "weapon_handgrenade" );
		GiveNamedItem( "weapon_satchel" );
		GiveNamedItem( "weapon_tripmine" );
		GiveNamedItem( "weapon_snark" );
		GiveNamedItem( "weapon_sniperrifle" );
		GiveNamedItem( "ammo_762" );
		GiveNamedItem( "weapon_m249" );
		GiveNamedItem( "weapon_sporelauncher" );
		GiveNamedItem( "ammo_sporeclip" );
		GiveNamedItem( "ammo_sporeclip" );
		GiveNamedItem( "ammo_sporeclip" );
		GiveNamedItem( "ammo_sporeclip" );
		GiveNamedItem( "ammo_sporeclip" );
		GiveNamedItem( "weapon_displacer" );
		gEvilImpulse101 = FALSE;
		break;

	case 102:
		// Gibbage!!!
		CGib::SpawnRandomGibs( pev, 1, 1 );
		break;

	case 103:
		// What the hell are you doing?
		pEntity = FindEntityForward( this, 12048.0f );
		if ( pEntity )
		{
			CBaseMonster *pMonster = pEntity->MyMonsterPointer();
			if ( pMonster )
				pMonster->ReportAIState();
			else
				ALERT( at_console, "Classname: '%s' Targetname: '%s' Target: '%s'", STRING( pEntity->pev->classname ),
				       STRING( pEntity->pev->targetname ), STRING( pEntity->pev->target ) );
		}
		break;

	case 104:
		// Dump all of the global state varaibles (and global entity names)
		gGlobalState.DumpGlobals();
		break;

	case	105:// player makes no sound for monsters to hear.
		{
			if ( m_fNoPlayerSound )
			{
				ALERT ( at_console, "Player is audible\n" );
				m_fNoPlayerSound = FALSE;
			}
			else
			{
				ALERT ( at_console, "Player is silent\n" );
				m_fNoPlayerSound = TRUE;
			}
			break;
		}

	case 106:
		// Give me the classname and targetname of this entity.
		pEntity = FindEntityForward( this, 12048.0f );
		if ( pEntity )
		{
			ALERT ( at_console, "Classname: %s", STRING( pEntity->pev->classname ) );
			
			if ( !FStringNull ( pEntity->pev->targetname ) )
			{
				ALERT ( at_console, " - Targetname: %s\n", STRING( pEntity->pev->targetname ) );
			}
			else
			{
				ALERT ( at_console, " - TargetName: No Targetname\n" );
			}

			ALERT ( at_console, "Model: %s\n", STRING( pEntity->pev->model ) );
			if ( pEntity->pev->globalname )
				ALERT ( at_console, "Globalname: %s\n", STRING( pEntity->pev->globalname ) );
		}
		break;

	case 107:
		{
			TraceResult tr;
			tr.vecEndPos = g_vecZero;
			tr.vecPlaneNormal = g_vecZero;

			edict_t		*pWorld = g_engfuncs.pfnPEntityOfEntIndex( 0 );

			Vector start = pev->origin + pev->view_ofs;
			Vector end = start + gpGlobals->v_forward * 1024;
			UTIL_TraceLine( start, end, ignore_monsters, edict(), &tr );
			if ( tr.pHit )
				pWorld = tr.pHit;
			const char *pTextureName = TRACE_TEXTURE( pWorld, start, end );
			if ( pTextureName )
				ALERT( at_console, "Texture: %s\n", pTextureName );
		}
		break;
	case	195:// show shortest paths for entire level to nearest node
		{
			Create("node_viewer_fly", pev->origin, pev->angles, false);
		}
		break;
	case	196:// show shortest paths for entire level to nearest node
		{
			Create("node_viewer_large", pev->origin, pev->angles, false);
		}
		break;
	case	197:// show shortest paths for entire level to nearest node
		{
			Create("node_viewer_human", pev->origin, pev->angles, false);
		}
		break;
	case	199:// show nearest node and all connections
		{
			int nodeTypes = bits_NODE_GROUP_REALM | bits_NODE_LADDER | bits_NODE_ELEVATOR;
			ALERT ( at_console, "%d\n", WorldGraph.FindNearestNode ( pev->origin, nodeTypes ) );
			WorldGraph.ShowNodeConnections ( WorldGraph.FindNearestNode ( pev->origin, nodeTypes ) );
		}
		break;
	case	202:// Random blood splatter
		{
			TraceResult tr;
			tr.vecEndPos = g_vecZero;
			tr.vecPlaneNormal = g_vecZero;

			UTIL_MakeVectors( pev->v_angle );
			Vector start = pev->origin + pev->view_ofs;
			UTIL_TraceLine( start, start + gpGlobals->v_forward * 128, ignore_monsters, edict(), &tr );

			if ( tr.flFraction != 1.0 )
			{
				CBloodSplat *pBlood = GetClassPtr( (CBloodSplat *)NULL );
				pBlood->Spawn( pev );
			}
		}
		break;
	case	203:// remove creature.
		pEntity = FindEntityForward( this, 12048.0f );
		if ( pEntity )
			pEntity->SetThink( &CBaseEntity::SUB_Remove );
		break;
	}
}

//
// Add a weapon to the player (Item == Weapon == Selectable Object)
//
int CBasePlayer::AddPlayerItem( CBasePlayerItem *pItem )
{
	CBasePlayerItem *pInsert = m_rgpPlayerItems[pItem->iItemSlot()];

	while (pInsert)
	{
		if (FClassnameIs( pInsert->pev, STRING( pItem->pev->classname) ))
		{
			int result;

			if (pItem->AddDuplicate( pInsert ))
			{
				g_pGameRules->PlayerGotWeapon ( this, pItem );
				pItem->CheckRespawn();

				// ugly hack to update clip w/o an update clip message
				pInsert->UpdateItemInfo( );
				if (m_pActiveItem)
					m_pActiveItem->UpdateItemInfo( );

				pItem->Kill( );
				result = APIR_DuplicateAdd;
			}
			else
				result = pItem->AddAmmoFromItem( pInsert ) ? 1 : APIR_NotAdded;

			if (gEvilImpulse101)
				pItem->Kill( );

			return result;
		}
		pInsert = pInsert->m_pNext;
	}


	if (pItem->AddToPlayer( this ))
	{
		g_pGameRules->PlayerGotWeapon ( this, pItem );
		pItem->CheckRespawn();

		pItem->m_pNext = m_rgpPlayerItems[pItem->iItemSlot()];
		m_rgpPlayerItems[pItem->iItemSlot()] = pItem;

		// should we switch to this item?
		if ( g_pGameRules->FShouldSwitchWeapon( this, pItem ) )
			SwitchWeapon( pItem );

		pItem->UpdateCustomSpriteDir( this );
		return APIR_Added;
	}

	if (gEvilImpulse101)
		pItem->Kill( );

	return APIR_NotAdded;
}



bool CBasePlayer::RemovePlayerItem( CBasePlayerItem *pItem )
{
	if ( !pItem )
		return false;

	if (m_pActiveItem == pItem)
	{
		ResetAutoaim( );
		pItem->Holster( );
		pItem->pev->nextthink = 0;// crowbar may be trying to swing again, etc.
		pItem->SetThink( NULL );
		m_pActiveItem = NULL;
		pev->viewmodel = 0;
		pev->weaponmodel = 0;
	}
	else if ( m_pLastItem == pItem )
		m_pLastItem = NULL;

	CBasePlayerItem *pPrev = m_rgpPlayerItems[pItem->iItemSlot()];

	if (pPrev == pItem)
	{
		m_rgpPlayerItems[pItem->iItemSlot()] = pItem->m_pNext;
		return TRUE;
	}
	else
	{
		while (pPrev && pPrev->m_pNext != pItem)
		{
			pPrev = pPrev->m_pNext;
		}
		if (pPrev)
		{
			pPrev->m_pNext = pItem->m_pNext;
			return TRUE;
		}
	}
	return FALSE;
}


//
// Returns the unique ID for the ammo, or -1 if error
//
void CBasePlayer :: DeployWeapon( void )
{
	if ( !m_fWeaponsBlocked && m_pActiveItem )
		m_pActiveItem->Deploy();
}

size_t CBasePlayer::HideHUDHandleHash::operator()( const EHANDLE &handle ) const
{
	return (size_t) handle.m_pent ^ (size_t) handle.m_serialnumber;
}

bool CBasePlayer::HideHUDHandleEqual::operator()( const EHANDLE &left, const EHANDLE &right ) const
{
	return left.m_pent == right.m_pent && left.m_serialnumber == right.m_serialnumber;
}

void CBasePlayer::SetHideHUD( EHANDLE actor, int flags )
{
	m_ActorHideHUD[actor] = flags;
}

void CBasePlayer::ClearHideHUD( EHANDLE actor )
{
	HideHUDMap::iterator entry = m_ActorHideHUD.find( actor );

	if ( entry != m_ActorHideHUD.end() )
		m_ActorHideHUD.erase( entry );
}

int CBasePlayer::GetHideHUD( void )
{
	int flags = m_iHideHUD;
	HideHUDMap::iterator entry = m_ActorHideHUD.begin();

	while ( entry != m_ActorHideHUD.end() )
	{
		EHANDLE actor = entry->first;
		edict_t *actorEdict = actor.Get();

		if ( !actorEdict || actorEdict->free || !actorEdict->pvPrivateData )
			entry = m_ActorHideHUD.erase( entry );
		else
		{
			flags |= entry->second;
			++entry;
		}
	}

	if ( m_afPhysicsFlags & PFLAG_OBSERVER )
		flags |= HIDEHUD_WEAPONS | HIDEHUD_FLASHLIGHT | HIDEHUD_HEALTH | HIDEHUD_SUITPOWER;

	if ( pev->deadflag != DEAD_NO )
		flags |= HIDEHUD_WEAPONS | HIDEHUD_FLASHLIGHT;

	if ( !g_pGameRules || !g_pGameRules->FAllowFlashlight() )
		flags |= HIDEHUD_FLASHLIGHT;

	if ( CVAR_GET_FLOAT( "mp_suitpower" ) == 0 )
		flags |= HIDEHUD_SUITPOWER;

	if ( m_bHideAllHUD )
		flags |= HIDEHUD_ALL;

	if ( ( m_afPhysicsFlags & PFLAG_CAMERA ) && m_hCamera )
		flags |= m_hCamera->GetHideHUD();

	if ( flags & HIDEHUD_WEAPONS )
		flags &= ~HIDEHUD_WEAPON_SELECT;
	else if ( m_pActiveItem && m_pActiveItem->m_bExclusiveHold )
		flags |= HIDEHUD_WEAPON_SELECT;

	return flags;
}

EHANDLE PlayerHUDActorHandle( CBaseEntity *actor )
{
	EHANDLE handle = {};

	if ( actor && actor->pev )
	{
		edict_t *actorEdict = actor->edict();

		if ( actorEdict && !actorEdict->free )
			handle.Set( actorEdict );
	}

	return handle;
}

int CBasePlayer::GetCheats( void )
{
	return m_iCheats;
}

int CBasePlayer::GetMaxSpeed( void )
{
	return (int) m_flMaxSpeed;
}

bool CBasePlayer::ShouldForcePlayerModel( void )
{
	return mp_modelselection.value == 0;
}

void CBasePlayer::ResetOverriddenPlayerModel( bool restorePreviousModel, bool forceRestore )
{
	memset( m_szOverriddenPlayerModel, 0, sizeof( m_szOverriddenPlayerModel ) );

	if ( ( restorePreviousModel && m_fOverridePlayerModel ) || forceRestore )
	{
		int index = entindex();
		char *info = g_engfuncs.pfnGetInfoKeyBuffer( edict() );
		char *previousModel = g_engfuncs.pfnInfoKeyValue( info, (char *) "cl_model" );

		if ( previousModel[0] )
		{
			g_engfuncs.pfnSetClientKeyValue( index, info, (char *) "model", previousModel );
			g_engfuncs.pfnSetClientKeyValue( index, info, (char *) "cl_model", (char *) "" );
		}
	}

	m_fOverridePlayerModel = false;
	m_fOverridePlayerModelAcknowledged = false;
}

void CBasePlayer::SetOverriddenPlayerModel( const char *model )
{
	m_fOverridePlayerModel = true;
	m_fOverridePlayerModelAcknowledged = false;

	char *info = g_engfuncs.pfnGetInfoKeyBuffer( edict() );

	g_engfuncs.pfnSetClientKeyValue( entindex(), info, (char *) "model", (char *) model );
	UTIL_CopyString( m_szOverriddenPlayerModel, model, sizeof( m_szOverriddenPlayerModel ) );
}

void CBasePlayer::AddEntityRenderOverride( EntityHandle<CBaseEntity> entity, CEnvRenderIndividual *renderer )
{
	m_EntityRenderOverrides[entity] = EntityHandle<CEnvRenderIndividual>( renderer );
}

void CBasePlayer::RemoveEntityRenderOverride( EntityHandle<CBaseEntity> entity )
{
	m_EntityRenderOverrides.erase( entity );
}

bool CBasePlayer::HasEntityRenderOverride( EntityHandle<CBaseEntity> entity )
{
	if ( !(CBaseEntity *) entity )
		return false;

	return m_EntityRenderOverrides.find( entity ) != m_EntityRenderOverrides.end();
}

bool CBasePlayer::HasEntityRenderOverride( edict_t *entity )
{
	if ( !entity || entity->free || FNullEnt( entity ) )
		return false;

	CBaseEntity *actor = CBaseEntity::Instance( entity );

	if ( !actor )
		return false;

	return HasEntityRenderOverride( EntityHandle<CBaseEntity>( actor ) );
}

CEnvRenderIndividual *CBasePlayer::GetEntityRenderOverride( EntityHandle<CBaseEntity> entity )
{
	EntityRenderOverrideMap::iterator entry = m_EntityRenderOverrides.find( entity );

	if ( entry == m_EntityRenderOverrides.end() )
		return NULL;

	CEnvRenderIndividual *renderer = entry->second;

	if ( !renderer || !FClassnameIs( renderer->pev, "env_render_individual" ) )
	{
		m_EntityRenderOverrides.erase( entry );
		return NULL;
	}

	return renderer;
}

CEnvRenderIndividual *CBasePlayer::GetEntityRenderOverride( edict_t *entity )
{
	if ( !entity || entity->free || FNullEnt( entity ) )
		return NULL;

	CBaseEntity *actor = CBaseEntity::Instance( entity );

	return GetEntityRenderOverride( EntityHandle<CBaseEntity>( actor ) );
}

void CBasePlayer::OnCreate( void )
{
	CBaseMonster::OnCreate();

	m_pObserver = new CObserver( this );

	m_vecViewModelPos = m_vecClientViewModelPos = g_vecZero;
	m_bViewModelPos = m_bClientViewModelPos = false;
}

void CBasePlayer::OnDestroy( void )
{
	m_EncryptedExtras.Clear();

	if ( m_pObserver )
	{
		delete m_pObserver;
		m_pObserver = NULL;
	}

	CBaseMonster::OnDestroy();
}

void CBasePlayer::OnDisconnect( void )
{
	m_fConnected = false;

	if ( m_hTank )
		m_hTank->Use( this, this, USE_OFF, 0 );

	if ( m_hVehicle )
		( (CAdvFuncVehicle *) (CBaseEntity *) m_hVehicle )->PlayerExit( this, true );

	if ( m_hCamera )
		m_hCamera->Use( this, this, USE_OFF, 0 );

	Inventory_RemoveAllFromHolder( this, false, false, false );
}

void CBasePlayer::ObserverThink( void )
{
	m_pObserver->Think();
}

void CBasePlayer::EnteredObserver( void )
{
	g_PlayerEnteredObserverHook.Call( 0, this );
	CSurvivalMode::GetInstance()->PlayerKilled();
}

void CBasePlayer::LeftObserver( void )
{
	g_PlayerLeftObserverHook.Call( 0, this );
}

void CBasePlayer::ClearVisiblePortalSources( void )
{
	m_VisiblePortalSources.clear();
	m_VisiblePortalEntities.clear();
	m_bPortalVisibilityCached = false;
}

const CBasePlayer::PortalSourceSet &CBasePlayer::GetVisiblePortals( void ) const
{
	return m_VisiblePortalSources;
}

const CBasePlayer::PortalEntitySet &CBasePlayer::GetVisiblePortalSources( void ) const
{
	return m_VisiblePortalEntities;
}

bool CBasePlayer::HasVisiblePortals( bool sources ) const
{
	return sources ? m_bPortalVisibilityCached : !m_VisiblePortalSources.empty();
}

void CBasePlayer::AddVisiblePortalSource( EntityHandle<CPortal> portal,
	EntityHandle<CBaseEntity> source, bool visibilityOnly )
{
	m_VisiblePortalSources.insert( portal );

	if ( (CBaseEntity *) source )
		m_VisiblePortalEntities.insert( source );
	else
	{
		CPortal *resolvedPortal = portal;

		m_VisiblePortalEntities.insert( EntityHandle<CBaseEntity>( resolvedPortal ) );
	}

	if ( !visibilityOnly )
		m_bPortalVisibilityCached = true;
}

void CBasePlayer::SetPortalVisibilitySet( unsigned char *set )
{
	m_pPortalVisibilitySet = set;
}

bool CBasePlayer::MatchesPortalVisibilitySet( const unsigned char *set ) const
{
	return set && m_pPortalVisibilitySet == set;
}

unsigned int CBasePlayer::NextPortalVisibilityGeneration( void )
{
	return ++m_uiPortalVisibilityGeneration;
}

unsigned int CBasePlayer::GetPortalVisibilityGeneration( void ) const
{
	return m_uiPortalVisibilityGeneration;
}

void CBasePlayer::Teleport( Vector origin, Vector angles )
{
	ClearVisiblePortalSources();
	pev->v_angle = angles;
	CBaseEntity::Teleport( origin, angles );
}

bool CBasePlayer::DropPlayerWeapon( void )
{
	if ( IsAlive() )
		return false;

	if ( !HasWeapons() )
		return true;

	bool pack = true;

	if ( m_pActiveItem && g_pGameRules->DeadPlayerWeapons( this ) == GR_PLR_DROP_GUN_ACTIVE )
		pack = ( m_pActiveItem->iFlags() & ITEM_FLAG_ESSENTIAL ) == 0;

	if ( ( ( m_bitsLastDamageType & ( DMG_CRUSH | DMG_FALL | DMG_BLAST | DMG_CLUB | DMG_SHOCK | DMG_SONIC ) ) && ( pev->effects & EF_NODRAW ) ) || pack )
	{
		PackDeadPlayerItems();
		return true;
	}

	return false;
}

EntityHandle<CBaseEntity> CBasePlayer::SelectSpawnPoint( CBaseEntity *player )
{
	CBaseEntity *point = NULL;
	EntityHandle<CBaseEntity> result;

	if ( g_GetPlayerSpawnSpotHook.Call( 0, player, &point ) != 0 )
	{
		result = point;
		return result;
	}

	{
		CSpawnPoints points;

		points.Collect( player );
		point = points.GetRandomSpawnPoint( true );

		if ( !point )
			point = points.GetRandomSpawnPoint( false );
	}

	if ( point )
	{
		if ( point == CWorld::GetInstance() || FClassnameIs( point->pev, "worldspawn" ) )
		{
			point = NULL;
		}
	}

	result = point;
	return result;
}

bool CBasePlayer::CanSpawn( void )
{
	if ( !( CVAR_GET_FLOAT( "mp_observer_mode" ) > 0 ) || CVAR_GET_FLOAT( "mp_observer_cyclic" ) == 0 )
		return (CBaseEntity *) SelectSpawnPoint( this ) != NULL;

	return false;
}

void CBasePlayer::ForcedRespawnThink( void )
{
	float delay = CVAR_GET_FLOAT( "mp_respawndelay" );

	if ( delay < 0.1 )
		delay = 0;

	float deadline = ( delay + m_fDeadTime ) + m_flRespawnDelayTime;

	if ( gpGlobals->time <= deadline - 1.0f )
	{
		ShowForcedRespawnMessage( (int) ( deadline - gpGlobals->time ) );
	}
	else
	{
		if ( CanSpawn() && !m_pObserver->IsObserverCyclic() )
		{
			SetThink( NULL );
			m_pObserver->StopObserver( true );
			return;
		}

		if ( CVAR_GET_FLOAT( "mp_observer_mode" ) > 0 )
		{
			SetThink( &CBasePlayer::ObserverThink );
		}
		else
		{
			m_pObserver->StopObserver( false );
			SpawnDead( m_pObserver->FindObserverStartPoint() );
			return;
		}
	}

	pev->nextthink = gpGlobals->time + 0.1;
}

void CBasePlayer::SpawnDead( CBaseEntity *point )
{
	if ( !point )
		point = CBaseEntity::Instance( INDEXENT( 0 ) );

	Spawn();
	RemoveAllItems( false, false );
	Teleport( point->pev->origin, point->pev->angles );
	Killed( pev, GIB_ALWAYS );
}

void CBasePlayer::StartRepelDown( float speed )
{
	m_flRepelSpeed = speed <= 0 ? -64.0f : -speed;
	EndRepelDown();
	m_vecRepelStart = pev->origin;
	pev->movetype = MOVETYPE_FLY;
	pev->basevelocity = g_vecZero;
	pev->velocity = g_vecZero;
	pev->velocity.z = m_flRepelSpeed;
	pev->flags &= ~FL_ONGROUND;

	CBeam *beam = CBeam::BeamCreate( "sprites/rope.spr", 10 );

	UTIL_MakeVectors( pev->angles );
	beam->PointsInit( m_vecRepelStart - gpGlobals->v_forward * 9, pev->origin - gpGlobals->v_forward * 9 );
	beam->SetFlags( BEAM_FSOLID );
	beam->SetColor( 255, 255, 255 );
	m_hRepelBeam = beam;
	m_fRepelling = true;
}

void CBasePlayer::EndRepelDown( void )
{
	pev->movetype = MOVETYPE_WALK;
	pev->basevelocity = g_vecZero;
	pev->velocity = g_vecZero;
	pev->origin.z += 1;

	if ( m_hRepelBeam )
	{
		m_hRepelBeam->SetThink( &CBaseEntity::SUB_Remove );
		m_hRepelBeam->pev->nextthink = gpGlobals->time;
	}

	m_fRepelling = false;
}

void CBasePlayer::RepelDownThink( void )
{
	if ( FBitSet( pev->flags, FL_ONGROUND ) || pev->deadflag != DEAD_NO )
	{
		EndRepelDown();
		return;
	}

	if ( m_hRepelBeam )
	{
		UTIL_MakeVectors( pev->angles );

		CBeam *beam = (CBeam *) (CBaseEntity *) m_hRepelBeam;
		beam->pev->origin = m_vecRepelStart - gpGlobals->v_forward * 9;
		beam->pev->angles = pev->origin - gpGlobals->v_forward * 9;
		beam->RelinkBeam();
	}

	pev->basevelocity = g_vecZero;
	pev->velocity = g_vecZero;
	pev->velocity.z = m_flRepelSpeed;
	pev->origin.x = m_vecRepelStart.x;
	pev->origin.y = m_vecRepelStart.y;
	m_fRepelling = true;
}

void CBasePlayer::SetMaxSpeed( int iSpeed )
{
	m_flMaxSpeed = (float) iSpeed;

	UpdatePlayerSpeed();
}

int CBasePlayer::GetMaxSpeedOverride( void )
{
	return (int) m_flMaxSpeedOverride;
}

void CBasePlayer::SetMaxSpeedOverride( int iSpeed )
{
	m_flMaxSpeedOverride = (float) ( iSpeed < 0 ? -1 : iSpeed );

	UpdatePlayerSpeed();
}

bool CBasePlayer::GetCheat( int iCheat )
{
	return ( m_iCheats & iCheat ) != 0;
}

bool CBasePlayer::SetCheat( int iCheat, bool fEnable, bool fNotify )
{
	const char *pszName;

	switch ( iCheat )
	{
	case PLAYER_CHEAT_GODMODE:		pszName = "God mode"; break;
	case PLAYER_CHEAT_NOCLIP:		pszName = "No clip"; break;
	case PLAYER_CHEAT_NOTARGET:		pszName = "No target"; break;
	case PLAYER_CHEAT_NONSOLID:		pszName = "Non-solid"; break;
	case PLAYER_CHEAT_INVISIBLE:	pszName = "Invisibility"; break;
	default:
		return false;
	}

	bool fAllowed = CheatsAllowed( this, pszName, true, !fNotify );

	if ( fAllowed && fEnable )
		m_iCheats |= iCheat;
	else
		m_iCheats &= ~iCheat;

	ApplyEffects();

	return fAllowed;
}

bool CBasePlayer::GetWeaponsBlocked( void )
{
	return m_fWeaponsBlocked;
}

bool CBasePlayer::HasSuit( void ) const
{
	return ( pev->weapons & ( 1 << WEAPON_SUIT ) ) != 0;
}

void CBasePlayer::SetHasSuit( bool fHasSuit )
{
	if ( fHasSuit )
		pev->weapons |= ( 1 << WEAPON_SUIT );
	else
		pev->weapons &= ~( 1 << WEAPON_SUIT );

	SendScoreInfo( NULL );
}

void CBasePlayer::ClearTrain( void )
{
	m_iTrain = TRAIN_NEW | TRAIN_OFF;
	m_afPhysicsFlags &= ~PFLAG_ONTRAIN;
	pev->flags &= ~FL_ONTRAIN;
}

void CBasePlayer::ClearGeiger( void )
{
	m_flgeigerRange = 1000;
	m_igeigerRangePrev = 1000;
	m_flgeigerDelay = gpGlobals->time;

	UpdateGeigerCounter();
}

bool CBasePlayer::HasAmmo( void )
{
	for ( int i = 0; i < MAX_AMMO_SLOTS; i++ )
	{
		if ( m_rgAmmo[i] > 0 )
			return true;
	}

	return false;
}

const char *CBasePlayer::GetAmmoName( int iAmmoIndex )
{
	if ( iAmmoIndex < 0 || iAmmoIndex >= MAX_AMMO_SLOTS )
		return NULL;

	return CBasePlayerItem::AmmoInfoArray[iAmmoIndex].pszName;
}

int CBasePlayer::GetMaxAmmo( unsigned int index ) const
{
	if ( index >= MAX_AMMO_SLOTS )
	{
		ALERT( at_error, "CBasePlayer::GetMaxAmmo: index out of range!\n" );
		return -1;
	}

	return m_rgMaxAmmo[index];
}

int CBasePlayer::GetMaxAmmo( const char *name ) const
{
	if ( !name || !*name )
		return -1;

	int index = GetAmmoIndex( name );

	if ( (unsigned int) index >= MAX_AMMO_SLOTS )
		return -1;

	return GetMaxAmmo( (unsigned int) index );
}

void CBasePlayer::SetMaxAmmo( unsigned int index, int maxAmmo )
{
	if ( index >= MAX_AMMO_SLOTS )
	{
		ALERT( at_error, "CBasePlayer::SetMaxAmmo: index out of range!\n" );
		return;
	}

	if ( maxAmmo >= 0 )
		m_rgMaxAmmo[index] = maxAmmo;
}

void CBasePlayer::SetMaxAmmo( const char *name, int maxAmmo )
{
	if ( !name || !*name )
		return;

	int index = GetAmmoIndex( name );

	if ( (unsigned int) index < MAX_AMMO_SLOTS )
		SetMaxAmmo( (unsigned int) index, maxAmmo );
}

void CBasePlayer::ResetMaxAmmoToDefault( unsigned int index )
{
	if ( index >= MAX_AMMO_SLOTS )
	{
		ALERT( at_error, "CBasePlayer::SetMaxAmmo: index out of range!\n" );
		return;
	}

	m_rgMaxAmmo[index] = CBasePlayerItem::AmmoInfoArray[index].iMaxCarry;
}

void CBasePlayer::ResetMaxAmmoToDefault( const char *name )
{
	if ( !name || !*name )
		return;

	int index = GetAmmoIndex( name );

	if ( (unsigned int) index < MAX_AMMO_SLOTS )
		ResetMaxAmmoToDefault( (unsigned int) index );
}

void CBasePlayer::ResetAllMaxAmmoToDefault( void )
{
	for ( unsigned int index = 0; index < MAX_AMMO_SLOTS; ++index )
		m_rgMaxAmmo[index] = CBasePlayerItem::AmmoInfoArray[index].iMaxCarry;
}

void CBasePlayer::RemoveExcessAmmo( unsigned int index )
{
	if ( index >= MAX_AMMO_SLOTS )
	{
		ALERT( at_error, "CBasePlayer::SetMaxAmmo: index out of range!\n" );
		return;
	}

	if ( m_rgAmmo[index] > m_rgMaxAmmo[index] )
		m_rgAmmo[index] = m_rgMaxAmmo[index];
}

void CBasePlayer::RemoveExcessAmmo( const char *name )
{
	if ( !name || !*name )
		return;

	int index = GetAmmoIndex( name );

	if ( (unsigned int) index < MAX_AMMO_SLOTS )
		RemoveExcessAmmo( (unsigned int) index );
}

void CBasePlayer::RemoveAllExcessAmmo( void )
{
	for ( unsigned int index = 0; index < MAX_AMMO_SLOTS; ++index )
		RemoveExcessAmmo( index );
}

bool CBasePlayer::CanDropPlayerItem( const char *pszItemName )
{
	// the shock rifle is a creature and can always be let go
	if ( pszItemName && !stricmp( pszItemName, "weapon_shockrifle" ) )
		return true;

	int iDropWeapons = (int) CVAR_GET_POINTER( "mp_dropweapons" )->value;

	if ( iDropWeapons < 0 )
		return false;

	// with dropping disabled, the minigun still can be put down
	if ( iDropWeapons == 0 && ( !pszItemName || stricmp( pszItemName, "weapon_minigun" ) ) )
		return false;

	return true;
}

CBaseEntity *CBasePlayer::CreatePlayerItem( const char *pszItemName )
{
	UTIL_MakeVectors( pev->v_angle );

	CBaseEntity *pItem = CBaseEntity::Create( pszItemName, pev->origin, pev->angles, true, edict() );

	if ( !pItem )
	{
		ALERT( at_console, "CreatePlayerItem: Can't create '%s'!\n", pszItemName );
		return NULL;
	}

	if ( !dynamic_cast<CBasePickupObject *>( pItem ) )
	{
		ALERT( at_console, "CreatePlayerItem: '%s' is not a valid player item!\n", pszItemName );
		UTIL_Remove( pItem );
		return NULL;
	}

	pItem->pev->spawnflags |= SF_DELAYREMOVE | SF_CREATEDWEAPON;
	DispatchSpawn( pItem->edict() );

	return pItem;
}

void CBasePlayer::SendCurrentWeapon( int iState, int iId, int iClip, int iClip2 )
{
	MESSAGE_BEGIN( MSG_ONE, gmsgCurWeapon, NULL, ENT( pev ) );
		WRITE_BYTE( iState );
		WRITE_SHORT( iId );
		WRITE_LONG( iClip );
		WRITE_LONG( iClip2 );
	MESSAGE_END();
}

void CBasePlayer::SendNoCurrentWeapon( void )
{
	SendCurrentWeapon( 0, WEAPON_NONE_SELECTED, 0, 0 );
}

void CBasePlayer::LevelEnd( void )
{
}

void CBasePlayer::ResetView( void )
{
	SET_VIEW( edict(), edict() );
}

void CBasePlayer::ResetHUD( void )
{
	MESSAGE_BEGIN( MSG_ONE, gmsgResetHUD, NULL, pev );
		WRITE_BYTE( 0 );
	MESSAGE_END();

	m_iClientHideHUD = -1;
	m_iClientBattery = -1;
	m_iClientFOV = -1;
}

void CBasePlayer::InitHUD( bool reset, bool initGameRules )
{
	if ( reset )
		ResetHUD();

	MESSAGE_BEGIN( MSG_ONE, gmsgInitHUD, NULL, pev );
	MESSAGE_END();

	if ( initGameRules )
		g_pGameRules->InitHUD( this );

	m_flHUDInitTime = gpGlobals->time;
}

void CBasePlayer::SendMOTD( void )
{
	int length = 0;
	char *text = (char *)LOAD_FILE_FOR_ME( (char *)CVAR_GET_STRING( "motdfile" ), &length );

	if ( length > 0 )
	{
		int offset = 0;

		while ( text && offset < MAX_MOTD_LENGTH && text[offset] )
		{
			char chunk[MAX_MOTD_CHUNK];
			UTIL_CopyString( chunk, text + offset, sizeof( chunk ) );
			offset += strlen( chunk );

			MESSAGE_BEGIN( MSG_ONE, gmsgMOTD, NULL, pev );
				WRITE_BYTE( offset >= MAX_MOTD_LENGTH || !text[offset] );
				WRITE_STRING( chunk );
			MESSAGE_END();
		}

		OpenVGUIMenu( MENU_MAPBRIEFING );
	}

	FREE_FILE( text );
}

void CBasePlayer::OpenVGUIMenu( int iMenu )
{
	MESSAGE_BEGIN( MSG_ONE, gmsgVGUIMenu, NULL, pev );
		WRITE_BYTE( iMenu );
	MESSAGE_END();
}

void CBasePlayer::SetViewMode( int iMode )
{
	MESSAGE_BEGIN( MSG_ONE, gmsgViewMode, NULL, pev );
		WRITE_BYTE( iMode );
	MESSAGE_END();
}

void CBasePlayer::ShowForcedRespawnMessage( int iSeconds )
{
	char szMessage[128];

	if ( iSeconds == 1 )
		UTIL_CopyString( szMessage, "You will be respawned in 1 second\n", sizeof( szMessage ) );
	else
		UTIL_FormatString( szMessage, sizeof( szMessage ), "You will be respawned in %d seconds\n", iSeconds );

	ClientPrint( pev, HUD_PRINTCENTER, szMessage );
}

void CBasePlayer::KeyValue( KeyValueData *data )
{
	if ( FStrEq( data->szKeyName, "maxspeed" ) )
	{
		m_flMaxSpeed = (float) (int) atof( data->szValue );
		UpdatePlayerSpeed();
		data->fHandled = TRUE;
	}
	else if ( FStrEq( data->szKeyName, "maxspeed_override" ) )
	{
		int speed = (int) atof( data->szValue );

		m_flMaxSpeedOverride = (float) ( speed > -1 ? speed : -1 );
		UpdatePlayerSpeed();
		data->fHandled = TRUE;
	}
	else
	{
		data->fHandled = FALSE;
		CBaseEntity::KeyValue( data );
	}
}

void CBasePlayer::OnKeyValueUpdate( const char *key )
{
	if ( FStrEq( key, "classify" ) )
	{
		SendScoreInfo( NULL );

		for ( int i = 1; i <= gpGlobals->maxClients; i++ )
		{
			CBasePlayer *other = (CBasePlayer *) UTIL_PlayerByIndex( i );

			if ( other && other != this )
				other->SendScoreInfo( edict() );
		}
	}
	else if ( FStrEq( key, "maxspeed" ) )
	{
		m_flMaxSpeed = (float) (int) pev->maxspeed;
		UpdatePlayerSpeed();
	}
	else if ( FStrEq( key, "solid" ) )
	{
		if ( pev->solid == SOLID_NOT )
			m_iKeyValueCheats |= PLAYER_CHEAT_NONSOLID;
		else
			m_iKeyValueCheats &= ~PLAYER_CHEAT_NONSOLID;
	}

	CBaseMonster::OnKeyValueUpdate( key );
}

void CBasePlayer::BlockWeapons( CBaseEntity *actor )
{
	if ( m_fWeaponsBlocked )
		return;

	m_fWeaponsBlocked = true;

	HolsterWeapon();

	if ( m_pActiveItem )
	{
		pev->viewmodel = 0;
		pev->weaponmodel = 0;
	}

	if ( actor )
		SetHideHUD( PlayerHUDActorHandle( actor ), HIDEHUD_WEAPONS );
}

void CBasePlayer::UnblockWeapons( CBaseEntity *actor )
{
	if ( !m_fWeaponsBlocked )
		return;

	if ( !m_hTank && !m_hVehicle && !( pev->flags & FL_NOWEAPONS ) )
	{
		m_fWeaponsBlocked = false;
		DeployWeapon();
	}

	if ( actor )
		ClearHideHUD( PlayerHUDActorHandle( actor ) );
}

void CBasePlayer::UpdatePlayerSpeed( void )
{
	int oldSpeed = (int) pev->maxspeed;
	float baseSpeed = m_flMaxSpeedOverride > -1.0f ? m_flMaxSpeedOverride : m_flMaxSpeed;
	int speed = (int) ceilf( baseSpeed * m_flEffectSpeed );
	double friction = (double) m_flEffectFriction * m_flOriginalFriction;

	if ( friction > 1.0 )
		speed = (int) ceilf( (float) ( speed / friction ) );

	pev->maxspeed = (float) speed;

	if ( oldSpeed != speed )
		g_engfuncs.pfnSetClientMaxspeed( edict(), pev->maxspeed );
}

void CBasePlayer :: HolsterWeapon( void )
{
	if ( m_pActiveItem )
		m_pActiveItem->Holster();
}

// piAmountGiven receives how much was added
int CBasePlayer :: GiveAmmo( int iCount, const char *szName, int iMax, bool fFromWeapon, int *piAmountGiven )
{
	if ( piAmountGiven )
		*piAmountGiven = 0;

	if ( !szName )
	{
		// no ammo.
		return -1;
	}

	int i = GetAmmoIndex( szName );

	if ( !g_pGameRules->CanHaveAmmo( this, i, iMax, &iMax ) )
	{
		// game rules say I can't have any more of this ammo type.
		return -1;
	}

	if ( i < 0 || i >= MAX_AMMO_SLOTS )
		return -1;

	int iAdd = V_min( iCount, iMax - m_rgAmmo[i] );
	if ( iAdd == 0 )
		return i;

	if ( iAdd < 0 )
		return -1;

	if ( !fFromWeapon )
	{
		const char *weaponName = CBasePlayerItem::AmmoInfoArray[i].pszWeapon;

		if ( weaponName && !HasNamedPlayerItem( weaponName ) )
			GiveNamedItem( weaponName, SF_GIVENITEM | SF_NODEFAULTAMMO, 0 );
	}

	m_rgAmmo[ i ] += iAdd;

	if ( piAmountGiven )
		*piAmountGiven = iAdd;

	if ( !strcmp( szName, "health" ) )
		return i;

	if ( !CClassicMode::GetInstance()->IsEnabled() && g_iARGrenadesHack >= 0 && !HasNamedPlayerItem( "weapon_m16" ) )
	{
		if ( !strncmp( szName, "ARgrenades", 10 ) )
		{
			g_iARGrenadesHack = 1;
			GiveNamedItem( "weapon_m16", SF_GIVENITEM, 0 );
		}
	}

	if ( gmsgAmmoPickup )  // make sure the ammo messages have been linked first
	{
		// Send the message that ammo has been picked up
		MESSAGE_BEGIN( MSG_ONE, gmsgAmmoPickup, NULL, ENT( pev ) );
			WRITE_BYTE( GetAmmoIndex(szName) );		// ammo ID
			WRITE_LONG( iAdd );		// amount
		MESSAGE_END();
	}

	if ( !m_pActiveItem )
		g_pGameRules->GetNextBestWeapon( this, NULL );

	return i;
}

void UpdatePlayerInactiveItemsPreFrame( CBasePlayer *player, CBasePlayerItem *item )
{
	if ( item != player->m_pActiveItem )
		item->InactiveItemPreFrame();
}

void UpdatePlayerInactiveItemsPostFrame( CBasePlayer *player, CBasePlayerItem *item )
{
	if ( item != player->m_pActiveItem )
		item->InactiveItemPostFrame();
}

void UpdatePlayerInactiveItems( CBasePlayer *player, void ( *update )( CBasePlayer *, CBasePlayerItem * ) )
{
	for ( int slot = 0; slot < MAX_ITEM_TYPES; ++slot )
	{
		for ( CBasePlayerItem *item = player->m_rgpPlayerItems[slot]; item; item = item->m_pNext )
			update( player, item );
	}
}

/*
============
ItemPreFrame

Called every frame by the player PreThink
============
*/
void CBasePlayer::ItemPreFrame()
{
	UpdatePlayerInactiveItems( this, UpdatePlayerInactiveItemsPreFrame );

	if ( m_flNextAttack > 0 )
		return;

	CBasePlayerItem *item = m_pActiveItem;

	if ( item )
		item->ItemPreFrame( );
}


/*
============
ItemPostFrame

Called every frame by the player PostThink
============
*/
void CBasePlayer::ItemPostFrame()
{
	UpdatePlayerInactiveItems( this, UpdatePlayerInactiveItemsPostFrame );

	if ( m_flNextAttack <= 0 )
	{
		CBasePlayerItem *item = m_pActiveItem;

		if ( item && m_hTank == NULL && m_hVehicle == NULL && !item->m_bIsBeingRemoved )
			item->ItemPostFrame( );
	}

	PlayerUse();
	ImpulseCommands();
}

int CBasePlayer::AmmoInventory( int iAmmoIndex )
{
	if (iAmmoIndex == -1)
	{
		return -1;
	}

	return m_rgAmmo[ iAmmoIndex ];
}

int CBasePlayer::GetAmmoIndex(const char *psz)
{
	int i;

	if (!psz || !*psz)
		return -1;

	for (i = 1; i < MAX_AMMO_SLOTS; i++)
	{
		if ( !CBasePlayerItem::AmmoInfoArray[i].pszName || !*CBasePlayerItem::AmmoInfoArray[i].pszName )
			continue;

		if (stricmp( psz, CBasePlayerItem::AmmoInfoArray[i].pszName ) == 0)
			return i;
	}

	return -1;
}

// Called from UpdateClientData
// makes sure the client has all the necessary ammo info,  if values have changed
void CBasePlayer::SendWeaponList( void )
{
	for ( int i = 0; i < MAX_WEAPONS; i++ )
	{
		ItemInfo &info = CBasePlayerItem::ItemInfoArray[i];

		if ( !info.iId )
			continue;

		const char *name = info.pszName ? info.pszName : "Empty";

		MESSAGE_BEGIN( MSG_ONE, gmsgWeaponList, NULL, pev );
			WRITE_STRING( name );
			WRITE_BYTE( GetAmmoIndex( info.pszAmmo1 ) );
			WRITE_LONG( info.iMaxAmmo1 );
			WRITE_BYTE( GetAmmoIndex( info.pszAmmo2 ) );
			WRITE_LONG( info.iMaxAmmo2 );
			WRITE_BYTE( info.iSlot );
			WRITE_BYTE( info.iPosition );
			WRITE_SHORT( info.iId );
			WRITE_BYTE( info.iFlags );
		MESSAGE_END();

		CBasePlayerItem *item = HasNamedPlayerItem( name );

		if ( item )
			item->UpdateCustomSpriteDir( this );
	}
}

void CBasePlayer::SendAmmoUpdate( void )
{
	for ( int i = 0; i < MAX_AMMO_SLOTS; i++ )
	{
		if ( m_rgAmmo[i] == m_rgAmmoLast[i] )
			continue;

		m_rgAmmoLast[i] = m_rgAmmo[i];

		MESSAGE_BEGIN( MSG_ONE, gmsgAmmoX, NULL, pev );
			WRITE_BYTE( i );
			WRITE_LONG( V_max( V_min( m_rgAmmo[i], MAX_NETWORKED_AMMO ), 0 ) );
		MESSAGE_END();
	}
}

int CBasePlayer::GetPlayerExtras( bool force )
{
	edict_t *entity = edict();

	if ( !entity || entity->free || !OFFSET( entity ) || !IsPlayer() )
		return EXTRAS_INIT;

	return CServer::GetInstance()->UpdatePlayerExtras( this, force );
}

void CBasePlayer::SendGildedUzis( void )
{
	MESSAGE_BEGIN( MSG_ONE, TE_CUSTOM, NULL, pev );
		WRITE_BYTE( TE_CUSTOM_GILDED_UZI );
		WRITE_BYTE( CanHaveXtra( XTRA_GOLDEN_UZI, this ) );
	MESSAGE_END();
}

bool CBasePlayer::HasExtra( int type )
{
	int level = GetPlayerExtras();

	switch ( type )
	{
	case 1:
	case 3:
		return level >= 1;
	case 2:
		return level >= 2;
	case 4:
		return level >= 3;
	case 5:
		return level >= 4;
	default:
		return false;
	}
}

/*
=========================================================
	UpdateClientData

resends any changed player HUD info to the client.
Called every frame by PlayerPreThink
Also called at start of demo recording and playback by
ForceClientDllUpdate to ensure the demo gets messages
reflecting all of the HUD state info.
=========================================================
*/
#define MAX_NETWORKED_BATTERY	32767

void CBasePlayer :: UpdateClientData( void )
{
	if ( m_fInitHUD )
	{
		m_fInitHUD = false;
		gInitHUD = false;
		m_flHUDInitTime = 0;
		ResetHUD();

		if ( !m_fGameHUDInitialized )
		{
			InitHUD( false, true );
			SendMOTD();
			m_fGameHUDInitialized = true;

			if ( g_pGameRules->IsMultiplayer() )
			{
				FireTargets( "game_playerjoin", this, this, USE_TOGGLE, 0 );
			}
		}

		CBaseEntity *fog = NULL;

		while ( ( fog = UTIL_FindEntityByClassname( fog, "env_fog" ) ) != NULL )
		{
			CEnvFog *envFog = dynamic_cast<CEnvFog *>( fog );

			if ( envFog && envFog->IsActive() )
				envFog->UpdatePlayer( this );
		}

		FireTargets( "game_playerspawn", this, this, USE_TOGGLE, 0 );

		SendScoreInfo( NULL );
	}

	if ( CVAR_GET_FLOAT( "mp_suitpower" ) == 0.0f && pev->armorvalue > 0.0f )
		pev->armorvalue = 0.0f;

	if ( m_iClientFrags != (int) pev->frags || m_iClientHealth != (int) pev->health || m_iClientArmor != (int) pev->armorvalue )
	{
		SendScoreInfo( NULL );

		pev->health = (float) (int) fmaxf( pev->health, 0.0f );
		m_iClientHealth = (int) pev->health;

		MESSAGE_BEGIN( MSG_ONE, gmsgHealth, NULL, pev );
			WRITE_LONG( m_iClientHealth );
		MESSAGE_END();

		m_iClientFrags = (int) pev->frags;
		m_iClientHealth = (int) pev->health;
		m_iClientArmor = (int) pev->armorvalue;
	}

	CServer::GetInstance()->UpdateClientData( this );

	int hideHUD = GetHideHUD();

	if ( hideHUD != m_iClientHideHUD )
	{
		MESSAGE_BEGIN( MSG_ONE, gmsgHideHUD, NULL, pev );
			WRITE_SHORT(hideHUD);
		MESSAGE_END();

		m_iClientHideHUD = hideHUD;
	}

	if ( m_iFOV != m_iClientFOV )
	{
		MESSAGE_BEGIN( MSG_ONE, gmsgSetFOV, NULL, pev );
			WRITE_BYTE( m_iFOV );
		MESSAGE_END();

		// cache FOV change at end of function, so weapon updates can see that FOV has changed
	}

	if ( m_vecViewModelPos != m_vecClientViewModelPos || m_bViewModelPos != m_bClientViewModelPos )
	{
		SendVModelPos( m_bViewModelPos ? 1 : 0, m_vecViewModelPos );
		m_vecClientViewModelPos = m_vecViewModelPos;
		m_bClientViewModelPos = m_bViewModelPos;
	}

	// HACKHACK -- send the message to display the game title
	if (gDisplayTitle)
	{
		MESSAGE_BEGIN( MSG_ONE, gmsgShowGameTitle, NULL, pev );
		WRITE_BYTE( 0 );
		MESSAGE_END();
		gDisplayTitle = 0;
	}

	if ( m_iClientBattery != (int) pev->armorvalue )
	{
		pev->armorvalue = (float) (int) fmaxf( pev->armorvalue, 0.0f );
		m_iClientBattery = (int) pev->armorvalue;

		ASSERT( gmsgBattery > 0 );
		// send "health" update message
		MESSAGE_BEGIN( MSG_ONE, gmsgBattery, NULL, pev );
			WRITE_SHORT( V_min( m_iClientBattery, MAX_NETWORKED_BATTERY ) );
		MESSAGE_END();
	}

	if (pev->dmg_take || pev->dmg_save || m_bitsHUDDamage != m_bitsDamageType)
	{
		// Comes from inside me if not set
		Vector damageOrigin = pev->origin;
		// send "damage" message
		// causes screen to flash, and pain compass to show direction of damage
		edict_t *other = pev->dmg_inflictor;
		if ( other )
		{
			CBaseEntity *pEntity = CBaseEntity::Instance(other);
			if ( pEntity )
				damageOrigin = pEntity->Center();
		}

		// only send down damage type that have hud art
		int visibleDamageBits = m_bitsDamageType & DMG_SHOWNHUD;

		MESSAGE_BEGIN( MSG_ONE, gmsgDamage, NULL, pev );
			WRITE_BYTE( pev->dmg_save );
			WRITE_BYTE( pev->dmg_take );
			WRITE_LONG( visibleDamageBits );
			WRITE_COORD( damageOrigin.x );
			WRITE_COORD( damageOrigin.y );
			WRITE_COORD( damageOrigin.z );
		MESSAGE_END();
	
		pev->dmg_take = 0;
		pev->dmg_save = 0;
		m_bitsHUDDamage = m_bitsDamageType;
		
		// Clear off non-time-based damage indicators
		m_bitsDamageType &= DMG_TIMEBASED;
	}

	// Update Flashlight
	if ((m_flFlashLightTime) && (m_flFlashLightTime <= gpGlobals->time))
	{
		if (FlashlightIsOn())
		{
			if (m_iFlashBattery)
			{
				m_flFlashLightTime = FLASH_DRAIN_TIME + gpGlobals->time;
				m_iFlashBattery--;
				
				if (!m_iFlashBattery)
					FlashlightTurnOff();
			}
		}
		else
		{
			if (m_iFlashBattery < 100)
			{
				m_flFlashLightTime = FLASH_CHARGE_TIME + gpGlobals->time;
				m_iFlashBattery++;
			}
			else
				m_flFlashLightTime = 0;
		}

		MESSAGE_BEGIN( MSG_ONE, gmsgFlashBattery, NULL, pev );
		WRITE_BYTE(m_iFlashBattery);
		MESSAGE_END();
	}


	if (m_iTrain & TRAIN_NEW)
	{
		ASSERT( gmsgTrain > 0 );
		// send "health" update message
		MESSAGE_BEGIN( MSG_ONE, gmsgTrain, NULL, pev );
			WRITE_BYTE(m_iTrain & 0xF);
		MESSAGE_END();

		m_iTrain &= ~TRAIN_NEW;
	}

	if ( !m_fKnownItem )
	{
		m_fKnownItem = true;
		SendWeaponList();
	}

	SendAmmoUpdate();

	if ( !m_pActiveItem && m_pClientActiveItem )
		SendNoCurrentWeapon();

	// Update all the items
	for ( int i = 0; i < MAX_ITEM_TYPES; i++ )
	{
		if ( m_rgpPlayerItems[i] )  // each item updates it's successors
			m_rgpPlayerItems[i]->UpdateClientData( this );
	}

	// Cache and client weapon change
	m_pClientActiveItem = m_pActiveItem;
	m_iClientFOV = m_iFOV;

	if ( gpGlobals->time >= m_flNextTimeEndUpdate )
	{
		MESSAGE_BEGIN( MSG_ONE, gmsgTimeEnd, NULL, pev );
			WRITE_LONG( (int) ( CVAR_GET_FLOAT( "mp_timelimit" ) * 60.0f - gpGlobals->time ) );
		MESSAGE_END();

		MESSAGE_BEGIN( MSG_ONE, gmsgNextMap, NULL, pev );
			WRITE_STRING( CVAR_GET_STRING( "mp_nextmap_cycle" ) );
		MESSAGE_END();

		m_flNextTimeEndUpdate = gpGlobals->time + TIME_END_UPDATE_DELAY;
	}
}


//=========================================================
// FBecomeProne - Overridden for the player to set the proper
// physics flags when a barnacle grabs player.
//=========================================================
bool CBasePlayer :: FBecomeProne ( CBaseEntity *pOther )
{
	if ( !pOther )
		return false;

	m_afPhysicsFlags |= PFLAG_ONBARNACLE;
	SetAnimation( PLAYER_BARNACLE_HIT );

	if ( PM_HACK_GetBarnacleParalyze() )
	{
		BlockWeapons( pOther );
		m_hBarnacle = pOther;
	}

	return true;
}

//=========================================================
// BarnacleVictimBitten - bad name for a function that is called
// by Barnacle victims when the barnacle pulls their head
// into its mouth
//=========================================================
void CBasePlayer :: BarnacleVictimBitten ( entvars_t *pevBarnacle, float flDamage )
{
	if ( !m_bBarnacleMouth )
	{
		SetAnimation( PLAYER_BARNACLE_CHOMP );
		m_bBarnacleMouth = true;
	}

	TakeDamage ( pevBarnacle, pevBarnacle, flDamage, DMG_SLASH | DMG_ALWAYSGIB );
}

//=========================================================
// BarnacleVictimReleased - overridden for player who has
// physics flags concerns. 
//=========================================================
void CBasePlayer :: BarnacleVictimReleased ( void )
{
	m_afPhysicsFlags &= ~PFLAG_ONBARNACLE;
	m_bBarnacleMouth = false;

	if ( m_hBarnacle != NULL )
	{
		UnblockWeapons( m_hBarnacle );
		m_hBarnacle = NULL;
	}
}


//=========================================================
// Illumination 
// return player light level plus virtual muzzle flash
//=========================================================
int CBasePlayer :: Illumination( void )
{
	int iIllum = CBaseEntity::Illumination( );

	iIllum += m_iWeaponFlash;
	if (iIllum > 255)
		return 255;
	return iIllum;
}


void CBasePlayer :: EnableControl( bool fControl )
{
	if (!fControl)
		pev->flags |= FL_FROZEN;
	else
		pev->flags &= ~FL_FROZEN;

}


#define DOT_1DEGREE   0.9998476951564
#define DOT_2DEGREE   0.9993908270191
#define DOT_3DEGREE   0.9986295347546
#define DOT_4DEGREE   0.9975640502598
#define DOT_5DEGREE   0.9961946980917
#define DOT_6DEGREE   0.9945218953683
#define DOT_7DEGREE   0.9925461516413
#define DOT_8DEGREE   0.9902680687416
#define DOT_9DEGREE   0.9876883405951
#define DOT_10DEGREE  0.9848077530122
#define DOT_15DEGREE  0.9659258262891
#define DOT_20DEGREE  0.9396926207859
#define DOT_25DEGREE  0.9063077870367

//=========================================================
// Autoaim
// set crosshair position to point to enemey
//=========================================================
Vector CBasePlayer :: GetAutoaimVector( float flDelta )
{
	Vector vecSrc = GetGunPosition( );
	m_vecAutoAim = Vector( 0, 0, 0 );

	bool fOldTargeting = m_fOnTarget;
	Vector angles = AutoaimDeflection( vecSrc, 8192, flDelta );

	// update ontarget if changed
	if ( !g_pGameRules->AllowAutoTargetCrosshair() )
		m_fOnTarget = false;
	else if ( fOldTargeting != m_fOnTarget && m_pActiveItem )
	{
		m_pActiveItem->UpdateItemInfo( );
	}

	if (angles.x > 180)
		angles.x -= 360;
	if (angles.x < -180)
		angles.x += 360;
	if (angles.y > 180)
		angles.y -= 360;
	if (angles.y < -180)
		angles.y += 360;

	if (angles.x > 25)
		angles.x = 25;
	if (angles.x < -25)
		angles.x = -25;
	if (angles.y > 12)
		angles.y = 12;
	if (angles.y < -12)
		angles.y = -12;

	m_vecAutoAim = angles * 0.9f;

	// Don't send across network if sv_aim is 0
	if ( CVAR_GET_FLOAT( "sv_aim" ) != 0 )
	{
		if ( m_vecAutoAim.x != m_lastx ||
			 m_vecAutoAim.y != m_lasty )
		{
			SET_CROSSHAIRANGLE( edict(), -m_vecAutoAim.x, m_vecAutoAim.y );
			
			m_lastx = m_vecAutoAim.x;
			m_lasty = m_vecAutoAim.y;
		}
	}

	// ALERT( at_console, "%f %f\n", angles.x, angles.y );

	UTIL_MakeVectors( pev->v_angle + pev->punchangle + m_vecAutoAim );
	return gpGlobals->v_forward;
}


Vector CBasePlayer :: AutoaimDeflection( Vector &vecSrc, float flDist, float flDelta  )
{
	edict_t		*pEdict = g_engfuncs.pfnPEntityOfEntIndex( 1 );
	CBaseEntity	*pEntity;
	float		bestdot;
	Vector		bestdir;
	edict_t		*bestent;
	TraceResult tr;

	if ( CVAR_GET_FLOAT( "sv_aim" ) == 0 )
	{
		m_fOnTarget = FALSE;
		return g_vecZero;
	}

	UTIL_MakeVectors( pev->v_angle + pev->punchangle + m_vecAutoAim );

	// try all possible entities
	bestdir = gpGlobals->v_forward;
	bestdot = flDelta; // +- 10 degrees
	bestent = NULL;

	m_fOnTarget = FALSE;

	UTIL_TraceLine( vecSrc, vecSrc + bestdir * flDist, dont_ignore_monsters, edict(), &tr );


	if ( tr.pHit && tr.pHit->v.takedamage != DAMAGE_NO)
	{
		// don't look through water
		if (!((pev->waterlevel != WATERLEVEL_HEAD && tr.pHit->v.waterlevel == WATERLEVEL_HEAD) 
			|| (pev->waterlevel == WATERLEVEL_HEAD && tr.pHit->v.waterlevel == WATERLEVEL_DRY)))
		{
			if (tr.pHit->v.takedamage == DAMAGE_AIM)
				m_fOnTarget = TRUE;

			return m_vecAutoAim;
		}
	}

	for ( int i = 1; i < gpGlobals->maxEntities; i++, pEdict++ )
	{
		Vector center;
		Vector dir;
		float dot;

		if ( pEdict->free )	// Not in use
			continue;
		
		if (pEdict->v.takedamage != DAMAGE_AIM)
			continue;
		if (pEdict == edict())
			continue;
//		if (pev->team > 0 && pEdict->v.team == pev->team)
//			continue;	// don't aim at teammate
		if ( !g_pGameRules->ShouldAutoAim( this, pEdict ) )
			continue;

		pEntity = Instance( pEdict );
		if (pEntity == NULL)
			continue;

		if (!pEntity->IsAlive())
			continue;

		// don't look through water
		if ((pev->waterlevel != WATERLEVEL_HEAD && pEntity->pev->waterlevel == WATERLEVEL_HEAD) 
			|| (pev->waterlevel == WATERLEVEL_HEAD && pEntity->pev->waterlevel == WATERLEVEL_DRY))
			continue;

		center = pEntity->BodyTarget( vecSrc );

		dir = (center - vecSrc).Normalize( );

		// make sure it's in front of the player
		if (DotProduct (dir, gpGlobals->v_forward ) < 0)
			continue;

		dot = fabs( DotProduct (dir, gpGlobals->v_right ) ) 
			+ fabs( DotProduct (dir, gpGlobals->v_up ) ) * 0.5;

		// tweek for distance
		dot *= 1.0 + 0.2 * ((center - vecSrc).Length() / flDist);

		if (dot > bestdot)
			continue;	// to far to turn

		UTIL_TraceLine( vecSrc, center, dont_ignore_monsters, edict(), &tr );
		if (tr.flFraction != 1.0 && tr.pHit != pEdict)
		{
			// ALERT( at_console, "hit %s, can't see %s\n", STRING( tr.pHit->v.classname ), STRING( pEdict->v.classname ) );
			continue;
		}

		// don't shoot at friends
		if (IRelationship( pEntity ) < 0)
		{
			if ( !pEntity->IsPlayer() && !g_pGameRules->IsDeathmatch())
				// ALERT( at_console, "friend\n");
				continue;
		}

		// can shoot at this one
		bestdot = dot;
		bestent = pEdict;
		bestdir = dir;
	}

	if (bestent)
	{
		bestdir = UTIL_VecToAngles (bestdir);
		bestdir.x = -bestdir.x;
		bestdir = bestdir - pev->v_angle - pev->punchangle;

		if (bestent->v.takedamage == DAMAGE_AIM)
			m_fOnTarget = TRUE;

		return bestdir;
	}

	return Vector( 0, 0, 0 );
}


void CBasePlayer :: ResetAutoaim( )
{
	if (m_vecAutoAim.x != 0 || m_vecAutoAim.y != 0)
	{
		m_vecAutoAim = Vector( 0, 0, 0 );
		SET_CROSSHAIRANGLE( edict(), 0, 0 );
	}
	m_fOnTarget = FALSE;
}

/*
=============
SetCustomDecalFrames

  UNDONE:  Determine real frame limit, 8 is a placeholder.
  Note:  -1 means no custom frames present.
=============
*/
void CBasePlayer :: SetCustomDecalFrames( int nFrames )
{
	if (nFrames > 0 &&
		nFrames < 8)
		m_nCustomSprayFrames = nFrames;
	else
		m_nCustomSprayFrames = -1;
}

/*
=============
GetCustomDecalFrames

  Returns the # of custom frames this player's custom clan logo contains.
=============
*/
int CBasePlayer :: GetCustomDecalFrames( void )
{
	return m_nCustomSprayFrames;
}


CBasePlayerItem *CBasePlayer::FindPlayerItem( char *pszItemName )
{
	for ( int slot = 0; slot < MAX_ITEM_TYPES; ++slot )
	{
		CBasePlayerItem *item = m_rgpPlayerItems[slot];

		while ( item )
		{
			if ( pszItemName ? !strcmp( pszItemName, STRING( item->pev->classname ) ) : item == m_pActiveItem )
			{
				const char *className = STRING( item->pev->classname );
				bool isMinigun = !strcmp( className, "weapon_minigun" );

				if ( isMinigun && !static_cast<CMinigun *>( item )->m_fSpinning )
					return NULL;

				if ( !pszItemName && strcmp( className, "weapon_shockrifle" ) && !CanDropPlayerItem( NULL ) )
					return NULL;

				if ( isMinigun )
					EMIT_SOUND( ENT( pev ), CHAN_ITEM, "common/null.wav", 1.0, ATTN_NORM );

				return item;
			}

			item = item->m_pNext;
		}
	}

	return NULL;
}

CBaseEntity *CBasePlayer::DropItem( CBaseEntity *item, int primaryAmmo, int secondaryAmmo,
	bool throwForward, DROP_TYPE dropType )
{
	UTIL_MakeVectors( pev->v_angle );

	if ( !item )
	{
		ALERT( at_console, "DropPlayerItem: Invalid item!\n" );
		return NULL;
	}

	if ( throwForward )
	{
		item->pev->origin = pev->origin + gpGlobals->v_forward * 10.0f;
		item->pev->velocity = gpGlobals->v_forward * 400.0f;
	}
	else
	{
		item->pev->origin = pev->origin;
		item->pev->velocity = pev->velocity;
	}

	item->pev->angles = Vector( 0, pev->angles.y, 0 );
	item->pev->spawnflags |= SF_NORESPAWN | SF_CREATEDWEAPON;

	CBasePickupObject *pickup = dynamic_cast<CBasePickupObject *>( item );

	if ( pickup )
	{
		CPlayerAmmo *ammo = dynamic_cast<CPlayerAmmo *>( item );

		if ( ammo )
			ammo->m_iAmmoGive = primaryAmmo;
		else
		{
			CBasePlayerWeapon *weapon = dynamic_cast<CBasePlayerWeapon *>( item );

			if ( weapon )
			{
				weapon->m_iDefaultAmmo = primaryAmmo;
				weapon->m_iDefaultSecAmmo = secondaryAmmo;
			}
		}

		pickup->m_dropType = (int) dropType;
		pickup->Dropped( this );
	}

	return item;
}

//=========================================================
// DropPlayerItem - drop the named item, or if no name,
// the active item.
//=========================================================
CBaseEntity *CBasePlayer::DropPlayerItem ( char *pszItemName )
{
	if ( pszItemName && *pszItemName )
	{
		if ( !CanDropPlayerItem( pszItemName ) )
			return NULL;
	}
	else
		pszItemName = NULL;

	CBasePlayerItem *item = FindPlayerItem( pszItemName );

	if ( !item )
		return NULL;

	CBasePlayerItem *weapon = item->GetWeaponPtr();

	if ( !weapon )
		return NULL;

	CBaseEntity *pWeapon = weapon->DropItem();

	if ( !pWeapon )
		return NULL;

	int primaryAmmo = 0;
	CBasePlayerWeapon *droppedWeapon = dynamic_cast<CBasePlayerWeapon *>( pWeapon );

	if ( droppedWeapon )
	{
		int iAmmoIndex = GetAmmoIndex( weapon->pszAmmo1() );
		int id = droppedWeapon->m_iId;
		float pickupTime = 0;

		if ( !( droppedWeapon->iFlags() & ITEM_FLAG_EXHAUSTIBLE ) )
		{
			pickupTime = gpGlobals->time;
			pickupTime += droppedWeapon->GetRespawnTime();
		}

		m_flNextWeaponPickup[id] = pickupTime;

		if ( iAmmoIndex != -1 )
		{
			int reserve = m_rgAmmo[ iAmmoIndex ];

			if ( weapon->iFlags() & ITEM_FLAG_EXHAUSTIBLE )
				primaryAmmo = reserve;
			else
				primaryAmmo = reserve / 2;

			m_rgAmmo[ iAmmoIndex ] = reserve - primaryAmmo;
		}
	}

	if ( pWeapon == weapon )
		weapon->DetachFromPlayer();

	if ( DropItem( pWeapon, primaryAmmo, 0, true, static_cast<DROP_TYPE>( 1 ) ) )
		return pWeapon;

	return NULL;
}

//=========================================================
// HasPlayerItem Does the player already have this item?
//=========================================================
bool CBasePlayer::HasPlayerItem( CBasePlayerItem *pCheckItem )
{
	CBasePlayerItem *pItem = m_rgpPlayerItems[pCheckItem->iItemSlot()];

	while (pItem)
	{
		if (FClassnameIs( pItem->pev, STRING( pCheckItem->pev->classname) ))
		{
			return true;
		}
		pItem = pItem->m_pNext;
	}

	return false;
}

//=========================================================
// HasNamedPlayerItem Does the player already have this item?
//=========================================================
CBasePlayerItem *CBasePlayer::HasNamedPlayerItem( const char *pszItemName )
{
	CBasePlayerItem *pItem;
	int i;
 
	for ( i = 0 ; i < MAX_ITEM_TYPES ; i++ )
	{
		pItem = m_rgpPlayerItems[ i ];
		
		while (pItem)
		{
			if ( !strcmp( pszItemName, STRING( pItem->pev->classname ) ) )
			{
				return pItem;
			}
			pItem = pItem->m_pNext;
		}
	}

	return NULL;
}

//=========================================================
// 
//=========================================================
bool CBasePlayer :: SwitchWeapon( CBasePlayerItem *pWeapon )
{
	if ( !pWeapon || ( !pWeapon->CanDeploy() && !pWeapon->m_bExclusiveHold ) || m_fWeaponsBlocked )
	{
		return false;
	}
	
	ResetAutoaim( );
	
	if (m_pActiveItem)
	{
		m_pActiveItem->Holster( );
	}

	m_pActiveItem = pWeapon;
	DeployWeapon();

	return true;
}

//=========================================================
// Dead HEV suit prop
//=========================================================
class CDeadHEV : public CBaseMonster
{
public:
	void Spawn( void );
	int Classify( void ) { return GetClassification( CLASS_HUMAN_MILITARY ); }

	void KeyValue( KeyValueData *pkvd );

	int	m_iPose;// which sequence to display	-- temporary, don't need to save
	static const char *m_szPoses[4];
};

const char *CDeadHEV::m_szPoses[] = { "deadback", "deadsitting", "deadstomach", "deadtable" };

void CDeadHEV::KeyValue( KeyValueData *pkvd )
{
	if (FStrEq(pkvd->szKeyName, "pose"))
	{
		int pose = atoi( pkvd->szValue );
		m_iPose = V_max( 0, V_min( pose, (int) ARRAYSIZE( m_szPoses ) - 1 ) );
		pkvd->fHandled = TRUE;
	}
	else 
		CBaseMonster::KeyValue( pkvd );
}

LINK_ENTITY_TO_CLASS( monster_hevsuit_dead, CDeadHEV );

//=========================================================
// ********** DeadHEV SPAWN **********
//=========================================================
void CDeadHEV :: Spawn( void )
{
	const char *model;

	if ( pev->model )
	{
		UTIL_PrecacheModel( this, STRING( pev->model ) );
		model = STRING( pev->model );
	}
	else
	{
		model = "models/player.mdl";
		UTIL_PrecacheModel( this, model );
	}

	SET_MODEL( ENT( pev ), model );

	m_bloodColor = BLOOD_COLOR_RED;
	pev->health = 8;
	pev->skin = 0;
	pev->effects = 0;
	pev->yaw_speed = 8;

	m_iPose = V_max( 0, V_min( m_iPose, (int) ARRAYSIZE( m_szPoses ) - 1 ) );
	pev->sequence = LookupSequence( m_szPoses[m_iPose] );

	if (pev->sequence == -1)
	{
		ALERT( at_console, "Dead \"%s\" with bad pose %d at (X%f Y%f Z%f)\n",
		       STRING( pev->classname ), m_iPose, pev->origin.x, pev->origin.y, pev->origin.z );
		pev->sequence = 0;
		pev->effects = EF_BRIGHTFIELD;
	}

	MonsterInitDead();
}


// m_iAffected values
#define STRIP_AFFECT_ACTIVATOR		0
#define STRIP_AFFECT_ALL			1
#define STRIP_AFFECT_ALL_BUT_ACTIVATOR	2

#define SF_STRIP_REMOVE_SUIT		1
#define SF_STRIP_REMOVE_LONGJUMP	2

class CStripWeapons : public CPointEntity
{
public:
	void	KeyValue( KeyValueData *pkvd );
	void	Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	int		m_iAffected;
	string_t	m_iszWeaponsList;
	int		m_iWeaponsListMode;

private:
	void StripPlayer( CBasePlayer *pPlayer );
	CBasePlayerItem *NextItem( CBasePlayer *pPlayer );
};

LINK_ENTITY_TO_CLASS( player_weaponstrip, CStripWeapons );

CBasePlayerItem *g_pLastStripItem;
int g_iStripItemSlot;

CBasePlayerItem *CStripWeapons::NextItem( CBasePlayer *pPlayer )
{
	for ( ; g_iStripItemSlot < MAX_ITEM_TYPES; ++g_iStripItemSlot )
	{
		CBasePlayerItem *item = pPlayer->m_rgpPlayerItems[g_iStripItemSlot];

		if ( !item )
			continue;

		if ( g_pLastStripItem )
		{
			while ( item && item != g_pLastStripItem )
				item = item->m_pNext;

			if ( item )
				item = item->m_pNext;
		}

		g_pLastStripItem = item;

		if ( item )
			return item;
	}

	g_iStripItemSlot = 0;
	return NULL;
}

void CStripWeapons::StripPlayer( CBasePlayer *pPlayer )
{
	if ( !m_iszWeaponsList )
	{
		pPlayer->RemoveAllItems( ( pev->spawnflags & SF_STRIP_REMOVE_SUIT ) != 0,
		                         ( pev->spawnflags & SF_STRIP_REMOVE_LONGJUMP ) != 0 );
		return;
	}

	char weapons[256][128] = {};
	char *buffer = NULL;
	char *context = NULL;
	const char *list = STRING( m_iszWeaponsList );
	int count = 0;

	while ( char *token = UTIL_StringTokens( list, ";", &buffer, &context ) )
	{
		if ( *token )
			UTIL_CopyString( weapons[count++], token, sizeof( weapons[0] ) );

		if ( count == ARRAYSIZE( weapons ) )
		{
			delete[] buffer;
			break;
		}
	}

	if ( m_iWeaponsListMode == 0 )
	{
		for ( int i = 0; i < count; ++i )
		{
			CBasePlayerItem *item = pPlayer->HasNamedPlayerItem( weapons[i] );

			if ( item )
				pPlayer->RemovePlayerItem( item );
		}
	}
	else if ( m_iWeaponsListMode == 1 )
	{
		while ( CBasePlayerItem *item = NextItem( pPlayer ) )
		{
			int i;
			for ( i = 0; i < count; ++i )
			{
				if ( FStrEq( STRING( item->pev->classname ), weapons[i] ) )
					break;
			}

			if ( i == count )
				pPlayer->RemovePlayerItem( item );
		}
	}
}

void CStripWeapons :: Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	CBasePlayer *pPlayer = NULL;

	if ( pActivator && pActivator->IsPlayer() )
	{
		pPlayer = pActivator->MyPlayerPointer();
	}
	else if ( !g_pGameRules->IsDeathmatch() )
	{
		CBaseEntity *pEntity = CBaseEntity::Instance( INDEXENT( 1 ) );

		if ( pEntity )
			pPlayer = pEntity->MyPlayerPointer();
	}

	if ( m_iAffected == STRIP_AFFECT_ALL || m_iAffected == STRIP_AFFECT_ALL_BUT_ACTIVATOR )
	{
		CBasePlayer *pIgnore = m_iAffected == STRIP_AFFECT_ALL ? NULL : pPlayer;

		for ( int i = 1; i <= gpGlobals->maxClients; i++ )
		{
			CBasePlayer *pOther = (CBasePlayer *) UTIL_PlayerByIndex( i );

			if ( pOther && pOther != pIgnore )
				StripPlayer( pOther );
		}
	}
	else if ( pPlayer )
	{
		StripPlayer( pPlayer );
	}
}

void CStripWeapons::KeyValue( KeyValueData *pkvd )
{
	if ( FStrEq( pkvd->szKeyName, "m_iAffected" ) )
	{
		m_iAffected = atoi( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if ( FStrEq( pkvd->szKeyName, "weapons_list" ) )
	{
		m_iszWeaponsList = AllocStringLocal( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else if ( FStrEq( pkvd->szKeyName, "weapons_list_mode" ) )
	{
		m_iWeaponsListMode = atoi( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else
	{
		CBaseEntity::KeyValue( pkvd );
	}
}


class CRevertSaved : public CPointEntity
{
public:
	void	Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void	EXPORT MessageThink( void );
	void	EXPORT LoadThink( void );
	void	KeyValue( KeyValueData *pkvd );

	virtual int		Save( CSave &save );
	virtual int		Restore( CRestore &restore );
	static	TYPEDESCRIPTION m_SaveData[];

	inline	float	Duration( void ) { return pev->dmg_take; }
	inline	float	HoldTime( void ) { return pev->dmg_save; }
	inline	float	MessageTime( void ) { return m_messageTime; }
	inline	float	LoadTime( void ) { return m_loadTime; }

	inline	void	SetDuration( float duration ) { pev->dmg_take = duration; }
	inline	void	SetHoldTime( float hold ) { pev->dmg_save = hold; }
	inline	void	SetMessageTime( float time ) { m_messageTime = time; }
	inline	void	SetLoadTime( float time ) { m_loadTime = time; }

private:
	float	m_messageTime;
	float	m_loadTime;
};

LINK_ENTITY_TO_CLASS( player_loadsaved, CRevertSaved );

TYPEDESCRIPTION	CRevertSaved::m_SaveData[] = 
{
	DEFINE_FIELD( CRevertSaved, m_messageTime, FIELD_FLOAT ),	// These are not actual times, but durations, so save as floats
	DEFINE_FIELD( CRevertSaved, m_loadTime, FIELD_FLOAT ),
};

IMPLEMENT_SAVERESTORE( CRevertSaved, CPointEntity );

void CRevertSaved :: KeyValue( KeyValueData *pkvd )
{
	if (FStrEq(pkvd->szKeyName, "duration"))
	{
		SetDuration( atof(pkvd->szValue) );
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "holdtime"))
	{
		SetHoldTime( atof(pkvd->szValue) );
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "messagetime"))
	{
		SetMessageTime( atof(pkvd->szValue) );
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "loadtime"))
	{
		SetLoadTime( atof(pkvd->szValue) );
		pkvd->fHandled = TRUE;
	}
	else 
		CPointEntity::KeyValue( pkvd );
}

void CRevertSaved :: Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	UTIL_ScreenFadeAll( pev->rendercolor, Duration(), HoldTime(), pev->renderamt, FFADE_OUT );
	pev->nextthink = gpGlobals->time + MessageTime();
	SetThink( &CRevertSaved::MessageThink );
}


void CRevertSaved :: MessageThink( void )
{
	UTIL_ShowMessageAll( STRING(pev->message) );
	float nextThink = LoadTime() - MessageTime();
	if ( nextThink > 0 ) 
	{
		pev->nextthink = gpGlobals->time + nextThink;
		SetThink( &CRevertSaved::LoadThink );
	}
	else
		LoadThink();
}


void CRevertSaved :: LoadThink( void )
{
	if ( !gpGlobals->deathmatch )
	{
		SERVER_COMMAND("reload\n");
	}
	else
	{
		CHANGE_LEVEL( (char *) STRING( gpGlobals->mapname ), NULL );
	}
}


//=========================================================
// Multiplayer intermission spots.
//=========================================================
class CInfoIntermission:public CPointEntity
{
	void Spawn( void );
	void Think( void );
};

void CInfoIntermission::Spawn( void )
{
	UTIL_SetOrigin( pev, pev->origin );
	pev->solid = SOLID_NOT;
	pev->effects = EF_NODRAW;
	pev->v_angle = g_vecZero;

	pev->nextthink = gpGlobals->time + 2;// let targets spawn!

}

void CInfoIntermission::Think ( void )
{
	edict_t *pTarget;

	// find my target
	pTarget = FIND_ENTITY_BY_TARGETNAME( NULL, STRING(pev->target) );

	if ( pTarget && !pTarget->free && !FNullEnt( pTarget ) )
	{
		pev->v_angle = UTIL_VecToAngles( (pTarget->v.origin - pev->origin).Normalize() );
		pev->v_angle.x = -pev->v_angle.x;
	}
}

LINK_ENTITY_TO_CLASS( info_intermission, CInfoIntermission );

bool CBasePlayer::LogPlayerStats( void )
{
	if ( IsConnected() && CVAR_GET_FLOAT( "sv_log_player_frequency" ) > 0.0f )
	{
		int armor = HasSuit() ? (int) pev->armorvalue : -1;
		int health = IsAlive() ? (int) pev->health : -1;

		UTIL_LogPrintf( "\"%s\" stats: frags=\"%.2f\" deaths=\"%d\" health=\"%d\" armor=\"%d\" \n",
		                PlayerLog( edict() ), pev->frags, m_iDeaths, health, armor );
	}

	return true;
}

float CBasePlayer::PlCountBalanceCalc( void )
{
	int playerCount = 0;

	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CBaseEntity *player = UTIL_PlayerByIndex( i );

		if ( player && *STRING( player->pev->netname ) )
			++playerCount;
	}

	const char *list = CVAR_GET_STRING( "mp_pcbalancing_factorlist" );
	unsigned int length = strlen( list );
	float factor = 1.0f;

	if ( length )
	{
		float factors[33];
		char number[16];
		unsigned int factorIndex = 1;
		unsigned int characters = 0;
		bool custom = false;
		bool requestedFactor = false;

		factors[0] = 1.0f;

		for ( unsigned int i = 0; i < length; ++i )
		{
			char character = list[i];
			bool endNumber = character == ';' || characters >= sizeof( number );

			if ( !endNumber )
			{
				if ( ( character >= '0' && character <= '9' ) || character == '.' )
					number[characters++] = character;
				else if ( character != ' ' )
				{
					ALERT( at_error, "Syntax error in PC Balancing Custom Factor list: Input not a number.\n" );
					custom = false;
					break;
				}
			}

			if ( endNumber || i == length - 1 )
			{
				if ( characters == sizeof( number ) )
				{
					ALERT( at_error, "Syntax error in PC Balancing Custom Factor list: Number-string too long (>= 15 chars).\n" );
					custom = false;
					break;
				}

				number[characters] = 0;
				factors[factorIndex] = atof( number );
				characters = 0;
				custom = true;

				if ( factorIndex == playerCount )
				{
					requestedFactor = true;
					break;
				}

				if ( ++factorIndex == ARRAYSIZE( factors ) )
				{
					custom = false;
					break;
				}
			}
		}

		if ( !requestedFactor )
		{
			for ( unsigned int i = factorIndex; i < ARRAYSIZE( factors ); ++i )
				factors[i] = factors[factorIndex - 1];
		}

		if ( custom )
		{
			factor = factors[playerCount];
			ALERT( at_aiconsole, "PC Balancing Factor now is %.3f (custom configuration).\n", factor );
			return factor;
		}
	}
	else if ( playerCount == 1 )
		playerCount = (int) CVAR_GET_FLOAT( "sv_cheats" );

	switch ( playerCount )
	{
		case 2:
			factor = 1.8f;
			break;
		case 3:
			factor = 1.4f;
			break;
		case 4:
			factor = 1.2f;
			break;
		case 5:
			factor = 1.1f;
			break;
	}

	ALERT( at_aiconsole, "PC Balancing Factor now is %.3f (default configuration).\n", factor );
	return factor;
}
