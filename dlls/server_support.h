#ifndef SERVER_SUPPORT_H
#define SERVER_SUPPORT_H

struct RGBA;
class CASBaseClass;
class CHashStringPool;
class CBasePlayer;
struct edict_s;

extern CHashStringPool g_StringPool;

class CASInstanceTracker
{
public:
	CASInstanceTracker();
	~CASInstanceTracker();

	void AddInstance( CASBaseClass *instance );
	void RemoveInstance( CASBaseClass *instance );
	void OutputReport( const char *name ) const;
	void Clear( void );

private:
	struct Instance
	{
		Instance		*next;
		CASBaseClass	*object;
		char			*location;
	};

	Instance	*m_pHead;
};

CASInstanceTracker *GetASInstanceTracker( void );

void CVAR_SetFloatSilent( const char *name, float value );
void CVAR_SetStringSilent( const char *name, const char *value );

bool UTIL_StringToRGBA(RGBA &color, const char *text, char separator = ' ');
void WRITE_RGBA(const RGBA &color);

void UTIL_GetCircularGaussianSpread( float &x, float &y );

char *EntityLogString( const char *name, const char *userID, const char *authID, const char *team );
char *PlayerLogString( const char *name, const char *userID, const char *authID );
char *PlayerLog( edict_s *entity );
bool UTIL_IsPlayerConnected( CBasePlayer *player );
CBasePlayer *UTIL_CBasePlayerByName( const char *name, bool caseSensitive );

int UTIL_FormatString(char *destination, unsigned int size, const char *format, ...);

template <unsigned int SIZE>
int UTIL_FormatString(char (&destination)[SIZE], const char *format, ...)
{
	if (!format)
		return 0;

	unsigned int formatLength = strlen(format);

	if (!SIZE)
		return 0;

	memset(destination, 0, SIZE);

	if (!formatLength)
		return 0;

	va_list arguments;

	va_start(arguments, format);
	int result = vsnprintf(destination, SIZE, format, arguments);
	va_end(arguments);

	destination[SIZE - 1] = 0;
	return result;
}

char *UTIL_FixSlashes(char *path);
char *UTIL_CopyString(char *destination, const char *source, unsigned int size);
char *UTIL_AppendString(char *destination, const char *source, unsigned int size);
unsigned int UTIL_TrimFloatTrailingZeroes(char *text);
char *UTIL_GetMapName(void);
const char *GetIpAddr(void);
void UTIL_HostError(const char *message, int status);
int AllocStringLocal(const char *text);

#endif
