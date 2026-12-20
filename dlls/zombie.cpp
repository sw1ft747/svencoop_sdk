/***
*
*	Copyright (c) 1996-2001, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   This source code contains proprietary and confidential information of
*   Valve LLC and its suppliers.  Access to this code is restricted to
*   persons who have executed a written SDK license with Valve.  Any access,
*   use or distribution of this code by or to any unlicensed person is illegal.
*
****/
//=========================================================
// Zombie
//=========================================================

// UNDONE: Don't flinch every time you get hit

#include	"extdll.h"
#include	"util.h"
#include	"cbase.h"
#include	"monsters.h"
#include "game.h"
#include	"schedule.h"
#include "CClassicMode.h"

extern cvar_t sk_zombie_dmg_both_slash;
extern cvar_t sk_zombie_dmg_one_slash;
extern cvar_t sk_zombie_health;


//=========================================================
// Monster's Anim Events Go Here
//=========================================================
#define	ZOMBIE_AE_ATTACK_RIGHT		0x01
#define	ZOMBIE_AE_ATTACK_LEFT		0x02
#define	ZOMBIE_AE_ATTACK_BOTH		0x03

#define ZOMBIE_FLINCH_DELAY			2		// at most one flinch every n secs

class CZombie : public CBaseMonster
{
public:
	// the sequence decides the box, standing on the entity's origin
	void SetObjectCollisionBox( void )
	{
		if ( ( pev->spawnflags & SF_MONSTER_NO_MODEL_BOX ) || !m_fCustomModel )
		{
			CBaseEntity::SetObjectCollisionBox();
			return;
		}

		Vector mins = g_vecZero;
		Vector maxs = g_vecZero;

		ExtractBbox( 1, mins, maxs );
		mins.z = 0;
		pev->absmin = pev->origin + mins;
		pev->absmax = pev->origin + maxs;
	}

	float GetPointsForDamage( float flDamage );
	int ObjectCaps( void );
	void UseSound( void );
	void UnUseSound( void );

	void Spawn( void );
	void Precache( void );
	void SetYawSpeed( void );
	int  Classify ( void );
	void HandleAnimEvent( MonsterEvent_t *pEvent );
	int IgnoreConditions ( void );

	float m_flNextFlinch;
	float m_flDamageBudget;

	void PainSound( void );
	void AlertSound( void );
	void IdleSound( void );
	void AttackSound( void );

	static const char *pAttackSounds[];
	static const char *pIdleSounds[];
	static const char *pAlertSounds[];
	static const char *pPainSounds[];
	static const char *pAttackHitSounds[];
	static const char *pAttackMissSounds[];

	// No range attacks
	BOOL CheckRangeAttack1 ( float flDot, float flDist ) { return FALSE; }
	BOOL CheckRangeAttack2 ( float flDot, float flDist ) { return FALSE; }
	int TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType );
	void TraceAttack( entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType );
};

LINK_ENTITY_TO_CLASS( monster_zombie, CZombie );

const char *CZombie::pAttackHitSounds[] = 
{
	"zombie/claw_strike1.wav",
	"zombie/claw_strike2.wav",
	"zombie/claw_strike3.wav",
};

const char *CZombie::pAttackMissSounds[] = 
{
	"zombie/claw_miss1.wav",
	"zombie/claw_miss2.wav",
};

const char *CZombie::pAttackSounds[] = 
{
	"zombie/zo_attack1.wav",
	"zombie/zo_attack2.wav",
};

const char *CZombie::pIdleSounds[] = 
{
	"zombie/zo_idle1.wav",
	"zombie/zo_idle2.wav",
	"zombie/zo_idle3.wav",
	"zombie/zo_idle4.wav",
};

const char *CZombie::pAlertSounds[] = 
{
	"zombie/zo_alert10.wav",
	"zombie/zo_alert20.wav",
	"zombie/zo_alert30.wav",
};

const char *CZombie::pPainSounds[] = 
{
	"zombie/zo_pain1.wav",
	"zombie/zo_pain2.wav",
};

//=========================================================
// Classify - indicates this monster's place in the 
// relationship table.
//=========================================================
int	CZombie :: Classify ( void )
{
	return GetClassification( CLASS_ALIEN_MONSTER );
}

//=========================================================
// SetYawSpeed - allows each sequence to have a different
// turn rate associated with it.
//=========================================================
void CZombie :: SetYawSpeed ( void )
{
	int ys;

	ys = 120;

#if 0
	switch ( m_Activity )
	{
	}
#endif

	pev->yaw_speed = ys;
}

int CZombie :: TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType )
{
	int damage = CBaseMonster::TakeDamage( pevInflictor, pevAttacker, flDamage, bitsDamageType );

	m_flDamageBudget -= damage;
	return damage;
}

void CZombie::TraceAttack( entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType )
{
	if ( ptr->iHitgroup != HITGROUP_HEAD && ( bitsDamageType & DMG_BULLET ) )
		flDamage *= 0.3;

	CBaseMonster::TraceAttack( pevAttacker, flDamage, vecDir, ptr, bitsDamageType );
}

void CZombie :: PainSound( void )
{
	int pitch = 95 + RANDOM_LONG(0,9);

	if (RANDOM_LONG(0,5) < 2)
		EMIT_SOUND_DYN ( ENT(pev), CHAN_VOICE, pPainSounds[ RANDOM_LONG(0,ARRAYSIZE(pPainSounds)-1) ], 1.0, ATTN_NORM, 0, pitch );
}

void CZombie :: AlertSound( void )
{
	int pitch = 95 + RANDOM_LONG(0,9);

	EMIT_SOUND_DYN ( ENT(pev), CHAN_VOICE, pAlertSounds[ RANDOM_LONG(0,ARRAYSIZE(pAlertSounds)-1) ], 1.0, ATTN_NORM, 0, pitch );
}

void CZombie :: IdleSound( void )
{
	int pitch = 100 + RANDOM_LONG(-5,5);

	// Play a random idle sound
	EMIT_SOUND_DYN ( ENT(pev), CHAN_VOICE, pIdleSounds[ RANDOM_LONG(0,ARRAYSIZE(pIdleSounds)-1) ], 1.0, ATTN_NORM, 0, pitch );
}

void CZombie :: AttackSound( void )
{
	int pitch = 100 + RANDOM_LONG(-5,5);

	// Play a random attack sound
	EMIT_SOUND_DYN ( ENT(pev), CHAN_VOICE, pAttackSounds[ RANDOM_LONG(0,ARRAYSIZE(pAttackSounds)-1) ], 1.0, ATTN_NORM, 0, pitch );
}


//=========================================================
// HandleAnimEvent - catches the monster-specific messages
// that occur when tagged animation frames are played.
//=========================================================
void CZombie :: HandleAnimEvent( MonsterEvent_t *pEvent )
{
	int event = pEvent->event;

	if ( event < ZOMBIE_AE_ATTACK_RIGHT || event > ZOMBIE_AE_ATTACK_BOTH )
	{
		CBaseMonster::HandleAnimEvent( pEvent );
		return;
	}

	int damage = (int) ( event == ZOMBIE_AE_ATTACK_BOTH ? sk_zombie_dmg_both_slash.value : sk_zombie_dmg_one_slash.value );
	CBaseEntity *pHurt = CheckTraceHullAttack( 70.0f * pev->scale, damage, DMG_SLASH );

	if ( pHurt && ( ( pHurt->pev->flags & FL_CLIENT )
		|| ( ( pHurt->pev->flags & FL_MONSTER ) && pHurt->pev->movetype != MOVETYPE_FLY ) ) )
	{
		pHurt->pev->punchangle.x = 5;

		if ( event == ZOMBIE_AE_ATTACK_RIGHT )
		{
			pHurt->pev->punchangle.z = -18;
			pHurt->pev->velocity = pHurt->pev->velocity - gpGlobals->v_right * 100;
		}
		else if ( event == ZOMBIE_AE_ATTACK_LEFT )
		{
			pHurt->pev->punchangle.z = 18;
			pHurt->pev->velocity = pHurt->pev->velocity + gpGlobals->v_right * 100;
		}
		else
			pHurt->pev->velocity = pHurt->pev->velocity + gpGlobals->v_forward * -100;
	}

	int pitch = 100 + RANDOM_LONG( -5, 5 );
	const char *sound = pHurt
		? pAttackHitSounds[RANDOM_LONG( 0, ARRAYSIZE( pAttackHitSounds ) - 1 )]
		: pAttackMissSounds[RANDOM_LONG( 0, ARRAYSIZE( pAttackMissSounds ) - 1 )];

	EMIT_SOUND_DYN( ENT( pev ), CHAN_WEAPON, sound, 1.0, ATTN_NORM, 0, pitch );

	if ( RANDOM_LONG( 0, 1 ) )
		AttackSound();
}

//=========================================================
// Spawn
//=========================================================
void CZombie :: Spawn()
{
	Precache( );

	if ( !SetupModel() )
	{
		if ( CClassicMode::GetInstance()->IsEnabled() )
			SET_MODEL( ENT(pev), "models/hlclassic/zombie.mdl" );
		else
			SET_MODEL(ENT(pev), "models/zombie.mdl");
	}
	UTIL_SetSize( pev, VEC_HUMAN_HULL_MIN, VEC_HUMAN_HULL_MAX );

	pev->solid			= SOLID_SLIDEBOX;
	pev->movetype		= MOVETYPE_STEP;
	m_bloodColor		= BLOOD_COLOR_GREEN;
	if ( pev->health == 0.0f )
		pev->health			= sk_zombie_health.value;

	m_flDamageBudget = sk_zombie_health.value * 10.0f;
	pev->view_ofs		= VEC_VIEW;// position of the eyes relative to monster's origin.
	m_flFieldOfView		= 0.5;// indicates the width of this monster's forward view cone ( as a dotproduct result )
	m_MonsterState		= MONSTERSTATE_NONE;
	m_afCapability		= bits_CAP_DOORS_GROUP;
	m_afMoveShootCap	= 0;

	if ( !m_FormattedName )
		m_FormattedName = MAKE_STRING( "Zombie" );

	MonsterInit();

	if ( m_fPlayerAlly && !( pev->spawnflags & SF_MONSTER_PREDISASTER ) )
	{
		SetUse( &CBaseMonster::FollowerPlayerUse );
		m_fCanPlayerFollow = true;
	}
}

//=========================================================
// Precache - precaches all resources this monster needs
//=========================================================
void CZombie :: Precache()
{
	CBaseEntity::Precache();

	int i;

	if ( !pev->model )
	{
		if ( CClassicMode::GetInstance()->IsEnabled() )
			PrecacheModel_Intercept( this, "models/hlclassic/zombie.mdl" );
		else
			PrecacheModel_Intercept( this, "models/zombie.mdl" );
	}

	for ( i = 0; i < ARRAYSIZE( pAttackHitSounds ); i++ )
		PrecacheSound_Intercept( this, pAttackHitSounds[i] );

	for ( i = 0; i < ARRAYSIZE( pAttackMissSounds ); i++ )
		PrecacheSound_Intercept( this, pAttackMissSounds[i] );

	for ( i = 0; i < ARRAYSIZE( pAttackSounds ); i++ )
		PrecacheSound_Intercept( this, pAttackSounds[i] );

	for ( i = 0; i < ARRAYSIZE( pIdleSounds ); i++ )
		PrecacheSound_Intercept( this, pIdleSounds[i] );

	for ( i = 0; i < ARRAYSIZE( pAlertSounds ); i++ )
		PrecacheSound_Intercept( this, pAlertSounds[i] );

	for ( i = 0; i < ARRAYSIZE( pPainSounds ); i++ )
		PrecacheSound_Intercept( this, pPainSounds[i] );
}	

//=========================================================
// AI Schedules Specific to this monster
//=========================================================



int CZombie::IgnoreConditions ( void )
{
	int iIgnore = CBaseMonster::IgnoreConditions();

	if ((m_Activity == ACT_MELEE_ATTACK1) || (m_Activity == ACT_MELEE_ATTACK2))
	{
#if 0
		if (pev->health < 20)
			iIgnore |= (bits_COND_LIGHT_DAMAGE|bits_COND_HEAVY_DAMAGE);
		else
#endif			
		if (m_flNextFlinch >= gpGlobals->time)
			iIgnore |= (bits_COND_LIGHT_DAMAGE|bits_COND_HEAVY_DAMAGE);
	}

	if ((m_Activity == ACT_SMALL_FLINCH) || (m_Activity == ACT_BIG_FLINCH))
	{
		if (m_flNextFlinch < gpGlobals->time)
			m_flNextFlinch = gpGlobals->time + ZOMBIE_FLINCH_DELAY;
	}

	return iIgnore;
	
}

int CZombie::ObjectCaps( void )
{
	return IsPlayerAlly() ? FCAP_IMPULSE_USE : FCAP_ACROSS_TRANSITION;
}

float CZombie::GetPointsForDamage( float flDamage )
{
	//ScoreIncrement = (Damage / MonsterCustomHealth) * (MonstersDefaultScore * (MonstersCustomHealth / MonstersDefaultHealth) )
	float points = pev->max_health / sk_zombie_health.value;

	points *= 2.0f;

	return points * ( flDamage / pev->max_health );
}

void CZombie::UseSound( void )
{
	AlertSound();
}

void CZombie::UnUseSound( void )
{
	PainSound();
}
