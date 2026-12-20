#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"

#define HGRUNT_SHOTGUN	( 1 << 3 )
#define HGRUNT_SAW		( 1 << 4 )

//=========================================================
// DEAD OPPOSING FORCE GRUNT PROP
//=========================================================
class CDeadOp4HGrunt : public CBaseMonster
{
public:
	void Spawn( void );
	void KeyValue( KeyValueData *pkvd );
	int Classify( void ) { return GetClassification( CLASS_PLAYER_ALLY ); }

	int m_iPose = 0;// which sequence to display
	int m_iHead;
	static const char *m_szPoses[6];
};

const char *CDeadOp4HGrunt::m_szPoses[] =
{
	"deadstomach", "deadside", "deadsitting", "dead_on_back", "hgrunt_dead_stomach", "dead_headcrabed"
};

class CDeadOp4HGruntMedic : public CBaseMonster
{
public:
	void Spawn( void );
	void KeyValue( KeyValueData *pkvd );
	int Classify( void ) { return GetClassification( CLASS_HUMAN_MILITARY ); }

	int m_iPose = 0;// which sequence to display
	static const char *m_szPoses[3];
};

const char *CDeadOp4HGruntMedic::m_szPoses[] = { "deadstomach", "deadside", "deadsitting" };

class CDeadOp4HGruntTorch : public CBaseMonster
{
public:
	void Spawn( void );
	void KeyValue( KeyValueData *pkvd );
	int Classify( void ) { return GetClassification( CLASS_HUMAN_MILITARY ); }

	int m_iPose = 0;// which sequence to display
	static const char *m_szPoses[3];
};

const char *CDeadOp4HGruntTorch::m_szPoses[] = { "deadstomach", "deadside", "deadsitting" };

class CDeadRobotGrunt : public CBaseMonster
{
public:
	void Spawn( void );
	void KeyValue( KeyValueData *pkvd );
	int Classify( void ) { return GetClassification( CLASS_MACHINE ); }

	int m_iPose = 0;// which sequence to display
	static const char *m_szPoses[3];
};

const char *CDeadRobotGrunt::m_szPoses[] = { "deadstomach", "deadside", "deadsitting" };

LINK_ENTITY_TO_CLASS( monster_grunt_ally_dead, CDeadOp4HGrunt );
LINK_ENTITY_TO_CLASS( monster_human_grunt_ally_dead, CDeadOp4HGrunt );
LINK_ENTITY_TO_CLASS( monster_grunt_ally_medic_dead, CDeadOp4HGruntMedic );
LINK_ENTITY_TO_CLASS( monster_human_medic_ally_dead, CDeadOp4HGruntMedic );
LINK_ENTITY_TO_CLASS( monster_grunt_ally_torch_dead, CDeadOp4HGruntTorch );
LINK_ENTITY_TO_CLASS( monster_human_torch_ally_dead, CDeadOp4HGruntTorch );
LINK_ENTITY_TO_CLASS( monster_robogrunt_dead, CDeadRobotGrunt );

void CDeadOp4HGrunt::KeyValue( KeyValueData *pkvd )
{
	if ( FStrEq( pkvd->szKeyName, "pose" ) )
	{
		m_iPose = atoi( pkvd->szValue );

		if ( m_iPose > 5 )
			m_iPose = 5;

		if ( m_iPose < 0 )
			m_iPose = 0;

		pkvd->fHandled = TRUE;
	}
	else if ( FStrEq( pkvd->szKeyName, "head" ) )
	{
		m_iHead = atoi( pkvd->szValue );
		pkvd->fHandled = TRUE;
	}
	else
		CBaseMonster::KeyValue( pkvd );
}

void CDeadOp4HGruntMedic::KeyValue( KeyValueData *pkvd )
{
	if ( FStrEq( pkvd->szKeyName, "pose" ) )
	{
		m_iPose = atoi( pkvd->szValue );

		if ( m_iPose > 2 )
			m_iPose = 2;

		if ( m_iPose < 0 )
			m_iPose = 0;

		pkvd->fHandled = TRUE;
	}
	else
		CBaseMonster::KeyValue( pkvd );
}

void CDeadOp4HGruntTorch::KeyValue( KeyValueData *pkvd )
{
	if ( FStrEq( pkvd->szKeyName, "pose" ) )
	{
		m_iPose = atoi( pkvd->szValue );

		if ( m_iPose > 2 )
			m_iPose = 2;

		if ( m_iPose < 0 )
			m_iPose = 0;

		pkvd->fHandled = TRUE;
	}
	else
		CBaseMonster::KeyValue( pkvd );
}

void CDeadRobotGrunt::KeyValue( KeyValueData *pkvd )
{
	if ( FStrEq( pkvd->szKeyName, "pose" ) )
	{
		m_iPose = atoi( pkvd->szValue );

		if ( m_iPose > 2 )
			m_iPose = 2;

		if ( m_iPose < 0 )
			m_iPose = 0;

		pkvd->fHandled = TRUE;
	}
	else
		CBaseMonster::KeyValue( pkvd );
}

void CDeadOp4HGrunt::Spawn( void )
{
	const char *model = FStringNull( pev->model ) ? "models/hgrunt_opforf.mdl" : STRING( pev->model );

	PrecacheModel_Intercept( this, model );
	SetModel_Intercept( ENT( pev ), model );

	m_bloodColor = BLOOD_COLOR_RED;
	pev->health = 8;
	pev->skin = 0;
	pev->effects = 0;
	pev->yaw_speed = 8;

	if ( m_iPose > 5 )
		m_iPose = 5;

	if ( m_iPose < 0 )
		m_iPose = 0;

	pev->sequence = LookupSequence( m_szPoses[m_iPose] );

	if ( pev->sequence == -1 )
	{
		ALERT( at_console, "Dead \"%s\" with bad pose %d at (X%f Y%f Z%f)\n",
		       STRING( pev->classname ), m_iPose,
		       pev->origin.x, pev->origin.y, pev->origin.z );
		UTIL_Remove( this );
		return;
	}

	if ( pev->body >= 0 && pev->body <= 3 )
	{
		int body = pev->body;

		pev->body = 0;
		pev->skin = 0;
		SetBodygroup( 1, body & 1 );
		SetBodygroup( 3, body < 2 ? 4 : 3 );
	}

	if ( m_iHead >= 0 && m_iHead <= 5 )
		SetBodygroup( 1, m_iHead );

	if ( !pev->weapons )
	{
		SetBodygroup( 2, 0 );
		SetBodygroup( 3, 3 );
	}

	if ( pev->weapons & HGRUNT_SHOTGUN )
	{
		SetBodygroup( 2, 3 );
		SetBodygroup( 3, 1 );
	}
	else if ( pev->weapons & HGRUNT_SAW )
	{
		SetBodygroup( 2, 1 );
		SetBodygroup( 3, 2 );
	}

	MonsterInitDead();
}

void CDeadOp4HGruntMedic::Spawn( void )
{
	const char *model = FStringNull( pev->model ) ? "models/hgrunt_medic.mdl" : STRING( pev->model );

	PrecacheModel_Intercept( this, model );
	SetModel_Intercept( ENT( pev ), model );

	m_bloodColor = BLOOD_COLOR_RED;
	pev->health = 8;
	pev->skin = 0;
	pev->effects = 0;
	pev->yaw_speed = 8;

	if ( m_iPose > 2 )
		m_iPose = 2;

	if ( m_iPose < 0 )
		m_iPose = 0;

	pev->sequence = LookupSequence( m_szPoses[m_iPose] );

	if ( pev->sequence == -1 )
	{
		ALERT( at_console, "Dead \"%s\" with bad pose %d at (X%f Y%f Z%f)\n",
		       STRING( pev->classname ), m_iPose,
		       pev->origin.x, pev->origin.y, pev->origin.z );
		UTIL_Remove( this );
		return;
	}

	MonsterInitDead();
}

void CDeadOp4HGruntTorch::Spawn( void )
{
	const char *model = FStringNull( pev->model ) ? "models/hgrunt_torch.mdl" : STRING( pev->model );

	PrecacheModel_Intercept( this, model );
	SetModel_Intercept( ENT( pev ), model );

	m_bloodColor = BLOOD_COLOR_RED;
	pev->health = 8;
	pev->skin = 0;
	pev->effects = 0;
	pev->yaw_speed = 8;

	if ( m_iPose > 2 )
		m_iPose = 2;

	if ( m_iPose < 0 )
		m_iPose = 0;

	pev->sequence = LookupSequence( m_szPoses[m_iPose] );

	if ( pev->sequence == -1 )
	{
		ALERT( at_console, "Dead \"%s\" with bad pose %d at (X%f Y%f Z%f)\n",
		       STRING( pev->classname ), m_iPose,
		       pev->origin.x, pev->origin.y, pev->origin.z );
		UTIL_Remove( this );
		return;
	}

	if ( pev->body >= 0 && pev->body <= 3 )
	{
		int body = pev->body;

		pev->body = 0;
		pev->skin = 0;
		SetBodygroup( 1, body & 1 );
		SetBodygroup( 2, body < 2 ? 0 : 2 );
	}

	MonsterInitDead();
}

void CDeadRobotGrunt::Spawn( void )
{
	const char *model = FStringNull( pev->model ) ? "models/rgrunt.mdl" : STRING( pev->model );

	PrecacheModel_Intercept( this, model );
	SetModel_Intercept( ENT( pev ), model );

	m_bloodColor = DONT_BLEED;
	pev->health = 8;
	pev->skin = 0;
	pev->effects = 0;
	pev->yaw_speed = 8;

	if ( m_iPose > 2 )
		m_iPose = 2;

	if ( m_iPose < 0 )
		m_iPose = 0;

	pev->sequence = LookupSequence( m_szPoses[m_iPose] );

	if ( pev->sequence == -1 )
	{
		ALERT( at_console, "Dead \"%s\" with bad pose %d at (X%f Y%f Z%f)\n",
		       STRING( pev->classname ), m_iPose,
		       pev->origin.x, pev->origin.y, pev->origin.z );
		UTIL_Remove( this );
		return;
	}

	if ( pev->body >= 0 && pev->body <= 3 )
	{
		int body = pev->body;

		pev->body = 0;
		pev->skin = 0;
		SetBodygroup( 1, body & 1 );
		SetBodygroup( 2, body < 2 ? 4 : 2 );
	}

	MonsterInitDead();
}
