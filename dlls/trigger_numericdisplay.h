#ifndef TRIGGER_NUMERICDISPLAY_H
#define TRIGGER_NUMERICDISPLAY_H

struct CBaseEntityList
{
	EHANDLE			 entity;
	CBaseEntityList	*next;
};

class CTriggerNumericDisplay : public CBaseEntity
{
public:
	~CTriggerNumericDisplay() override {}

	void Spawn( void ) override;
	void Activate( void ) override;
	void OnDestroy( void ) override;
	void Use( CBaseEntity *activator, CBaseEntity *caller, USE_TYPE useType, float value ) override;

private:
	struct Digit_t
	{
		Digit_t				*next;
		CBaseEntityList		*entities;
		int					 position;
	};

	void SetState( bool enabled );
	void Clear( void );
	int GetUpdatedValue( void );
	void RemoveDigit( Digit_t *previous, Digit_t *digit );
	void RemoveEntityFromDigit( Digit_t *digit, CBaseEntityList *previous, CBaseEntityList *entity );
	void Update( int value );
	void EXPORT UpdateThink( void );
	void FindDigits( void );

	Digit_t	*m_pDigits;
	bool	 m_bEnabled;
};

#endif
