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
// barnacle - stationary ceiling mounted 'fishing' monster
//=========================================================

#include	"extdll.h"
#include	"util.h"
#include	"cbase.h"
#include	"monsters.h"
#include	"schedule.h"
#include "game.h"
#include "CClassicMode.h"

extern cvar_t sk_barnacle_bite;

#define	BARNACLE_BODY_HEIGHT	44 // how 'tall' the barnacle's model is.
#define BARNACLE_PULL_SPEED		8
#define BARNACLE_TONGUE_LENGTH	1024

//=========================================================
// Monster's Anim Events Go Here
//=========================================================
#define	BARNACLE_AE_PUKEGIB	2

extern cvar_t sk_barnacle_health;

#define BARNACLE_MAX_FOOD_HEIGHT	36

class CBarnacle : public CBaseMonster
{
public:
	float GetPointsForDamage( float flDamage )
	{
		//ScoreIncrement = (Damage / MonsterCustomHealth) * (MonstersDefaultScore * (MonstersCustomHealth / MonstersDefaultHealth) )
		return pev->max_health / sk_barnacle_health.value * ( flDamage / pev->max_health );
	}

	void UpdateOnRemove( void )
	{
		CBaseMonster::UpdateOnRemove();

		CBaseMonster *pVictim = m_hEnemy != NULL ? m_hEnemy->MyMonsterPointer() : NULL;

		if ( pVictim )
			pVictim->BarnacleVictimReleased();
	}

	// a shock trooper too tall to lift isn't food
	int IRelationship( CBaseEntity *pTarget, bool fIgnoreNoTarget = false )
	{
		if ( !pTarget || ( ( pTarget->pev->flags & FL_MONSTER ) && pTarget->Classify() == CLASS_XRACE_SHOCK
			&& pTarget->pev->size.z > BARNACLE_MAX_FOOD_HEIGHT ) )
			return R_NO;

		return CBaseEntity::IRelationship( pTarget, fIgnoreNoTarget );
	}

	void Spawn( void );
	void Precache( void );
	CBaseEntity *TongueTouchEnt ( float *pflLength );
	int  Classify ( void );
	void HandleAnimEvent( MonsterEvent_t *pEvent );
	void EXPORT BarnacleThink ( void );
	void EXPORT WaitTillDead ( void );
	void Killed( entvars_t *pevAttacker, int iGib );
	int TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType );
	virtual int		Save( CSave &save );
	virtual int		Restore( CRestore &restore );
	static	TYPEDESCRIPTION m_SaveData[];

	float	m_flAltitude;
	float	m_flVictimStartHealth;
	int		m_cGibs;// barnacle loads up on gibs each time it kills something.
	bool	m_fTongueExtended;
	bool	m_fLiftingPrey;
	float	m_flTongueAdj;
};
LINK_ENTITY_TO_CLASS( monster_barnacle, CBarnacle );

TYPEDESCRIPTION	CBarnacle::m_SaveData[] = 
{
	DEFINE_FIELD( CBarnacle, m_flAltitude, FIELD_FLOAT ),
	DEFINE_FIELD( CBarnacle, m_flVictimStartHealth, FIELD_FLOAT ),
	DEFINE_FIELD( CBarnacle, m_flNextAttack, FIELD_TIME ),
	DEFINE_FIELD( CBarnacle, m_cGibs, FIELD_INTEGER ),// barnacle loads up on gibs each time it kills something.
	DEFINE_FIELD( CBarnacle, m_fTongueExtended, FIELD_CHARACTER ),
	DEFINE_FIELD( CBarnacle, m_fLiftingPrey, FIELD_CHARACTER ),
	DEFINE_FIELD( CBarnacle, m_flTongueAdj, FIELD_FLOAT ),
};

IMPLEMENT_SAVERESTORE( CBarnacle, CBaseMonster );


//=========================================================
// Classify - indicates this monster's place in the 
// relationship table.
//=========================================================
int	CBarnacle :: Classify ( void )
{
	return GetClassification( CLASS_ALIEN_PREDATOR );
}

//=========================================================
// HandleAnimEvent - catches the monster-specific messages
// that occur when tagged animation frames are played.
//
// Returns number of events handled, 0 if none.
//=========================================================
void CBarnacle :: HandleAnimEvent( MonsterEvent_t *pEvent )
{
	switch( pEvent->event )
	{
	case BARNACLE_AE_PUKEGIB:
		CGib::SpawnRandomGibs( pev, 1, 1 );	
		break;
	default:
		CBaseMonster::HandleAnimEvent( pEvent );
		break;
	}
}

//=========================================================
// Spawn
//=========================================================
void CBarnacle :: Spawn()
{
	Precache( );

	if ( !SetupModel() )
	{
		if ( CClassicMode::GetInstance()->IsEnabled() )
			SET_MODEL( ENT(pev), "models/hlclassic/barnacle.mdl" );
		else
			SET_MODEL(ENT(pev), "models/barnacle.mdl");
	}
	UTIL_SetSize( pev, Vector(-16, -16, -32), Vector(16, 16, 0) );

	pev->solid			= SOLID_SLIDEBOX;
	pev->movetype		= MOVETYPE_NONE;
	pev->takedamage		= DAMAGE_AIM;
	m_bloodColor		= BLOOD_COLOR_RED;
	pev->effects		= EF_INVLIGHT; // take light from the ceiling 
	if ( !pev->scale )
		pev->scale = 1;
	if ( !pev->health )
		pev->health			= sk_barnacle_health.value;
	pev->max_health = pev->health;
	pev->view_ofs = Vector( 0, 0, -32 );
	m_flFieldOfView		= 0.5;// indicates the width of this monster's forward view cone ( as a dotproduct result )
	m_MonsterState		= MONSTERSTATE_NONE;
	m_afMoveShootCap = 0;
	m_flVictimStartHealth = 0;
	m_flNextAttack		= 0;
	m_cGibs				= 0;
	m_fLiftingPrey		= FALSE;
	m_flTongueAdj		= -100;

	InitBoneControllers();

	SetActivity ( ACT_IDLE );

	if ( !m_FormattedName )
		m_FormattedName = MAKE_STRING( "Barnacle" );

	SetThink ( &CBarnacle::BarnacleThink );
	pev->nextthink = gpGlobals->time + 0.1;

	UTIL_SetOrigin ( pev, pev->origin );
}

int CBarnacle::TakeDamage( entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType )
{
	if ( m_hEnemy == NULL && RANDOM_LONG( 0, 1 ) )
		SetActivity( ACT_SMALL_FLINCH );

	return CBaseMonster::TakeDamage( pevInflictor, pevAttacker, flDamage, bitsDamageType );
}

//=========================================================
//=========================================================
void CBarnacle :: BarnacleThink ( void )
{
	CBaseEntity *pTouchEnt;
	CBaseMonster *pVictim;
	float flLength;

	if ( m_fShockGlow && gpGlobals->time > m_flShockGlowTime )
		ShockGlowEffect( false );

	pev->nextthink = gpGlobals->time + 0.1;

	if ( m_hEnemy != NULL )
	{
		pVictim = m_hEnemy->MyMonsterPointer();
		pev->flags |= FL_MONSTER;

		Vector origin = m_hEnemy->pev->origin;
		bool outOfReach = origin.x < pev->origin.x - 32 || origin.x > pev->origin.x + 32 ||
		                  origin.y < pev->origin.y - 32 || origin.y > pev->origin.y + 32;

		if ( !m_hEnemy->IsAlive() || outOfReach || m_hEnemy->pev->solid == SOLID_NOT || IRelationship( m_hEnemy ) <= R_NO )
		{
			if ( m_hEnemy->IsAlive() && pVictim )
				pVictim->BarnacleVictimReleased();

			m_fLiftingPrey = FALSE;// indicate that we're not lifting prey.
			m_hEnemy = NULL;
			return;
		}

		if ( m_fLiftingPrey )
		{
			if ( m_hEnemy != NULL && m_hEnemy->pev->deadflag != DEAD_NO )
			{
				// crap, someone killed the prey on the way up.
				m_hEnemy = NULL;
				m_fLiftingPrey = FALSE;
				return;
			}

			Vector vecNewEnemyOrigin = m_hEnemy->pev->origin;
			float neckOffset = m_hEnemy->pev->view_ofs.z - 8;
			float neckHeight = vecNewEnemyOrigin.z + neckOffset;
			float mouthHeight = pev->origin.z - BARNACLE_BODY_HEIGHT + 0.01;

			vecNewEnemyOrigin.x = pev->origin.x - 6 * cos( m_hEnemy->pev->angles.y * M_PI / 180.0 );
			vecNewEnemyOrigin.y = pev->origin.y - 6 * sin( m_hEnemy->pev->angles.y * M_PI / 180.0 );
			vecNewEnemyOrigin.z += BARNACLE_PULL_SPEED;

			m_flAltitude = mouthHeight - neckHeight + 24;

			if ( neckHeight > mouthHeight )
				vecNewEnemyOrigin = Vector( pev->origin.x, pev->origin.y, mouthHeight - neckOffset );

			if ( fabs( pev->origin.z - neckHeight ) < BARNACLE_BODY_HEIGHT )
			{
				m_fLiftingPrey = FALSE;
				m_flAltitude = 0;

				EMIT_SOUND( ENT(pev), CHAN_WEAPON, "barnacle/bcl_bite3.wav", 1, ATTN_NORM );	

				m_flNextAttack = gpGlobals->time + RANDOM_LONG( 1, 1 );

				if ( pVictim )
				{
					m_flVictimStartHealth = pVictim->pev->health + pVictim->pev->armorvalue;

					float damage = V_max( m_flVictimStartHealth / 9.0f, sk_barnacle_bite.value );

					pVictim->BarnacleVictimBitten( pev, damage );
					SetActivity ( ACT_EAT );
				}
			}

			UTIL_SetOrigin ( m_hEnemy->pev, vecNewEnemyOrigin );
		}
		else
		{
			if ( pVictim )
			{
				float damage = V_max( m_flVictimStartHealth / 9.0f, sk_barnacle_bite.value );
				if ( m_hEnemy->pev->health + pVictim->pev->armorvalue - damage < 0 )
				{
					float health = pVictim->pev->health + pVictim->pev->armorvalue;
					pVictim->TakeDamage( pev, pev, health * 100.0f, DMG_SLASH | DMG_ALWAYSGIB );
					m_cGibs = 3;
					return;
				}

				if ( gpGlobals->time >= m_flNextAttack && m_flNextAttack != -1 )
				{
					pVictim->BarnacleVictimBitten( pev, damage );
					m_flNextAttack = gpGlobals->time + RANDOM_LONG( 1, 1 );

					switch ( RANDOM_LONG(0,2) )
					{
					case 0:	EMIT_SOUND( ENT(pev), CHAN_WEAPON, "barnacle/bcl_chew1.wav", 1, ATTN_NORM );	break;
					case 1:	EMIT_SOUND( ENT(pev), CHAN_WEAPON, "barnacle/bcl_chew2.wav", 1, ATTN_NORM );	break;
					case 2:	EMIT_SOUND( ENT(pev), CHAN_WEAPON, "barnacle/bcl_chew3.wav", 1, ATTN_NORM );	break;
					}
				}
			}
		}
	}
	else
	{
		pev->flags &= ~FL_MONSTER;

		edict_t *pClient = FIND_CLIENT_IN_PVS( edict() );
		if ( !pClient || pClient->free || !OFFSET( pClient ) )
			pev->nextthink = gpGlobals->time + RANDOM_FLOAT( 0.2f, 0.4f );

		if ( m_fSequenceFinished )
		{// this is done so barnacle will fidget.
			SetActivity ( ACT_IDLE );
			m_flTongueAdj = -100;
		}

		if ( m_cGibs && RANDOM_LONG(0,99) == 1 )
		{
			TakeHealth( pev->max_health / 5.0f, DMG_MEDKITHEAL );
			CGib::SpawnRandomGibs( pev, 1, 1 );
			m_cGibs--;

			switch ( RANDOM_LONG(0,2) )
			{
			case 0:	EMIT_SOUND( ENT(pev), CHAN_WEAPON, "barnacle/bcl_chew1.wav", 1, ATTN_NORM );	break;
			case 1:	EMIT_SOUND( ENT(pev), CHAN_WEAPON, "barnacle/bcl_chew2.wav", 1, ATTN_NORM );	break;
			case 2:	EMIT_SOUND( ENT(pev), CHAN_WEAPON, "barnacle/bcl_chew3.wav", 1, ATTN_NORM );	break;
			}
		}

		pTouchEnt = TongueTouchEnt( &flLength );

		if ( pTouchEnt != NULL && m_fTongueExtended )
		{
			// tongue is fully extended, and is touching someone.
			if ( pTouchEnt->FBecomeProne( this ) )
			{
				EMIT_SOUND( ENT(pev), CHAN_WEAPON, "barnacle/bcl_alert2.wav", 1, ATTN_NORM );	

				SetSequenceByName ( "attack1" );
				m_flTongueAdj = -20;

				m_hEnemy = pTouchEnt;

				pTouchEnt->pev->movetype = MOVETYPE_FLY;
				pTouchEnt->pev->velocity = g_vecZero;
				pTouchEnt->pev->basevelocity = g_vecZero;
				pTouchEnt->pev->origin.x = pev->origin.x;
				pTouchEnt->pev->origin.y = pev->origin.y;
				pTouchEnt->pev->punchangle.z = -20;
				pTouchEnt->pev->punchangle.x = 20;

				m_fLiftingPrey = TRUE;// indicate that we should be lifting prey.
				m_flNextAttack = -1;// set this to a bogus time while the victim is lifted.
				m_flVictimStartHealth = pTouchEnt->pev->health + pTouchEnt->pev->armorvalue;

				m_flAltitude = (pev->origin.z - pTouchEnt->EyePosition().z);
			}
		}
		else
		{
			// calculate a new length for the tongue to be clear of anything else that moves under it. 
			if ( m_flAltitude < flLength && m_flAltitude <= BARNACLE_TONGUE_LENGTH )
			{
				// if tongue is higher than is should be, lower it kind of slowly.
				m_flAltitude += 12;
				m_fTongueExtended = FALSE;
			}
			else
			{
				m_flAltitude = flLength;
				m_fTongueExtended = TRUE;
			}

		}

	}

	// ALERT( at_console, "tounge %f\n", m_flAltitude + m_flTongueAdj );
	SetBoneController( 0, -(m_flAltitude + m_flTongueAdj) );
	StudioFrameAdvance( 0.1 );
}

//=========================================================
// Killed.
//=========================================================
void CBarnacle :: Killed( entvars_t *pevAttacker, int iGib )
{
	CBaseMonster *pVictim;

	pev->flags &= ~FL_MONSTER;
	pev->deadflag = DEAD_DEAD;
	pev->solid = SOLID_NOT;
	pev->takedamage = DAMAGE_NO;

	if ( m_hEnemy != NULL )
	{
		pVictim = m_hEnemy->MyMonsterPointer();

		if ( pVictim )
		{
			pVictim->BarnacleVictimReleased();
		}
	}

//	CGib::SpawnRandomGibs( pev, 4, 1 );

	switch ( RANDOM_LONG ( 0, 1 ) )
	{
	case 0:	EMIT_SOUND( ENT(pev), CHAN_WEAPON, "barnacle/bcl_die1.wav", 1, ATTN_NORM );	break;
	case 1:	EMIT_SOUND( ENT(pev), CHAN_WEAPON, "barnacle/bcl_die3.wav", 1, ATTN_NORM );	break;
	}
	
	SetActivity ( ACT_DIESIMPLE );
	SetBoneController( 0, 0 );

	StudioFrameAdvance( 0.1 );

	pev->nextthink = gpGlobals->time + 0.1;
	SetThink ( &CBarnacle::WaitTillDead );
}

//=========================================================
//=========================================================
void CBarnacle :: WaitTillDead ( void )
{
	pev->nextthink = gpGlobals->time + 0.1;

	FCheckAITrigger();

	float flInterval = StudioFrameAdvance( 0.1 );
	DispatchAnimEvents ( flInterval );

	if ( m_fSequenceFinished )
	{
		// death anim finished.
		StopAnimation();

		if ( ShouldFadeOnDeath() )
			SUB_StartFadeOut();
	}
}

//=========================================================
// Precache - precaches all resources this monster needs
//=========================================================
void CBarnacle :: Precache()
{
	CBaseEntity::Precache();

	if ( !pev->model )
	{
		if ( CClassicMode::GetInstance()->IsEnabled() )
			UTIL_PrecacheModel( this, "models/hlclassic/barnacle.mdl" );
		else
			UTIL_PrecacheModel( this, "models/barnacle.mdl" );
	}

	PrecacheSound_Intercept( this, "barnacle/bcl_alert2.wav" );
	PrecacheSound_Intercept( this, "barnacle/bcl_bite3.wav" );
	PrecacheSound_Intercept( this, "barnacle/bcl_chew1.wav" );
	PrecacheSound_Intercept( this, "barnacle/bcl_chew2.wav" );
	PrecacheSound_Intercept( this, "barnacle/bcl_chew3.wav" );
	PrecacheSound_Intercept( this, "barnacle/bcl_die1.wav" );
	PrecacheSound_Intercept( this, "barnacle/bcl_die3.wav" );
}	

//=========================================================
// TongueTouchEnt - does a trace along the barnacle's tongue
// to see if any entity is touching it. Also stores the length
// of the trace in the int pointer provided.
//=========================================================
#define BARNACLE_CHECK_SPACING	8
CBaseEntity *CBarnacle :: TongueTouchEnt ( float *pflLength )
{
	TraceResult	tr;
	float		length;

	tr.vecEndPos = g_vecZero;
	tr.vecPlaneNormal = g_vecZero;

	// trace once to hit architecture and see if the tongue needs to change position.
	UTIL_TraceLine ( pev->origin, Vector( pev->origin.x, pev->origin.y, pev->origin.z - BARNACLE_TONGUE_LENGTH ), ignore_monsters, ENT(pev), &tr );
	length = fabs( pev->origin.z - tr.vecEndPos.z );
	if ( pflLength )
	{
		*pflLength = length;
	}

	Vector delta = Vector( BARNACLE_CHECK_SPACING, BARNACLE_CHECK_SPACING, 0 );
	Vector mins = pev->origin - delta;
	Vector maxs = pev->origin + delta;
	maxs.z = pev->origin.z - BARNACLE_MAX_FOOD_HEIGHT;
	mins.z -= length;

	CBaseEntity *pList[10];
	int count = UTIL_EntitiesInBox( pList, 10, mins, maxs, (FL_CLIENT|FL_MONSTER) );
	if ( count )
	{
		for ( int i = 0; i < count; i++ )
		{
			if ( pList[i] != this && IRelationship( pList[i] ) > R_NO &&
			     pList[i]->pev->deadflag == DEAD_NO && pList[i]->pev->solid != SOLID_NOT )
			{
				return pList[i];
			}
		}
	}

	return NULL;
}
