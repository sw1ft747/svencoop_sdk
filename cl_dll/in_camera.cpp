//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================

#include "hud.h"
#include "cl_util.h"
#include "camera.h"
#include "kbutton.h"
#include "cvardef.h"
#include "usercmd.h"
#include "const.h"
#include "camera.h"
#include "in_defs.h"
#include "Exports.h"
#include "cl_entity.h"
#include "event_api.h"
#include "pm_defs.h"
#include "pmtrace.h"
#include "triangleapi.h"
#include "keydefs.h"
#include "client_sound.h"

#include "SDL2/SDL_mouse.h"
#include "port.h"

float CL_KeyState (kbutton_t *key);

extern kbutton_t in_use;
extern int g_iVisibleMouse;

extern cl_enginefunc_t gEngfuncs;

//-------------------------------------------------- Constants

#define CAM_DIST_DELTA 1.0
#define CAM_ANGLE_DELTA 2.5
#define CAM_ANGLE_SPEED 2.5
#define CAM_MIN_DIST 30.0
#define CAM_ANGLE_MOVE .5
#define CAM_DIST_WHEEL_STEP 16
#define CAM_MAX_WHEEL_DIST 512
#define CAM_DIST_APPROACH_SPEED 200.0f
#define CAM_ANGLE_RESET_SPEED 400.0f
#define CAM_ANGLE_UNSET 9999999.0f
#define CAM_DIST_UNSET -1
#define CAM_SAVE_DELAY 1.0f
#define MAX_ANGLE_DIFF 10.0
#define PITCH_MAX 90.0
#define PITCH_MIN 0
#define YAW_MAX  135.0
#define YAW_MIN	 -135.0

enum ECAM_Command
{
	CAM_COMMAND_NONE = 0,
	CAM_COMMAND_TOTHIRDPERSON = 1,
	CAM_COMMAND_TOFIRSTPERSON = 2
};

//-------------------------------------------------- Global Variables

cvar_t	*cam_command;
cvar_t	*cam_snapto;
cvar_t	*cam_idealyaw;
cvar_t	*cam_idealpitch;
cvar_t	*cam_idealdist;
cvar_t	*cam_followaim;
cvar_t	*cam_reset_time;

cvar_t	*c_maxpitch;
cvar_t	*c_minpitch;
cvar_t	*c_maxyaw;
cvar_t	*c_minyaw;
cvar_t	*c_maxdistance;
cvar_t	*c_mindistance;

// pitch, yaw, dist
vec3_t cam_ofs;
vec3_t gAimVector;


// In third person
int cam_thirdperson;
bool cam_thirdperson_clipped;
int cam_mousemove; //true if we are moving the cam with the mouse, False if not
int iMouseInUse=0;
int cam_distancemove;
extern int mouse_x, mouse_y;  //used to determine what the current x and y values are
int cam_old_mouse_x, cam_old_mouse_y; //holds the last ticks mouse movement
POINT		cam_mouse;
//-------------------------------------------------- Local Variables

static kbutton_t cam_pitchup, cam_pitchdown, cam_yawleft, cam_yawright;
static kbutton_t cam_in, cam_out, cam_move;

// Camera offsets used between saves to the ideal cvars
static float s_flCamPitch = CAM_ANGLE_UNSET;
static float s_flCamYaw = CAM_ANGLE_UNSET;
static int s_iCamTargetDist = CAM_DIST_UNSET;
static bool s_bCamAltHeld = false;
static float s_flNextCamSave;
static float s_flCamResetTime;

//-------------------------------------------------- Prototypes

void CAM_ToThirdPerson(void);
void CAM_ToFirstPerson(void);
void CAM_StartDistance(void);
void CAM_EndDistance(void);

void SDL_GetCursorPos( POINT *p )
{
	gEngfuncs.GetMousePosition( (int *)&p->x, (int *)&p->y );
//	SDL_GetMouseState( (int *)&p->x, (int *)&p->y );
}

void SDL_SetCursorPos( const int x, const int y )
{
}

//-------------------------------------------------- Local Functions

float MoveToward( float cur, float goal, float maxspeed )
{
	float delta = goal - cur;

	if (delta > 180.0f)
		delta -= 360.0f;
	else if (delta < -180.0f)
		delta += 360.0f;

	if (maxspeed > 0.0f)
	{
		if(delta > maxspeed)
			delta = maxspeed;
		else if (delta < -maxspeed)
			delta = -maxspeed;
	}

	cur += delta;

	if( cur > 360.0f)
				cur -= 360.0;
	else if( cur < 0.0f)
		cur += 360.0f;

	return cur;
}

void CAM_CalcAngles(float *camAngles, float *viewangles)
{
	VectorCopy(cam_ofs, camAngles);
	gEngfuncs.GetViewAngles(viewangles);

	if (cam_snapto->value > 0.0f)
	{
		camAngles[YAW] = s_flCamYaw + viewangles[YAW];
		camAngles[PITCH] = s_flCamPitch + viewangles[PITCH];
	}
	else
	{
		if (camAngles[YAW] - viewangles[YAW] != s_flCamYaw)
			camAngles[YAW] = MoveToward(camAngles[YAW], s_flCamYaw + viewangles[YAW], 0);

		if (camAngles[PITCH] - viewangles[PITCH] != s_flCamPitch)
			camAngles[PITCH] = MoveToward(camAngles[PITCH], s_flCamPitch + viewangles[PITCH], 0);
	}

	camAngles[ROLL] = 0;
}

//-------------------------------------------------- Gobal Functions

typedef struct
{
	vec3_t		boxmins, boxmaxs;// enclose the test object along entire move
	float		*mins, *maxs;	// size of the moving object
	vec3_t		mins2, maxs2;	// size when clipping against mosnters
	float		*start, *end;
	trace_t		trace;
	int			type;
	edict_t		*passedict;
	qboolean	monsterclip;
} moveclip_t;

extern trace_t SV_ClipMoveToEntity (edict_t *ent, vec3_t start, vec3_t mins, vec3_t maxs, vec3_t end);

void DLLEXPORT CAM_Think( void )
{
//	RecClCamThink();

	vec3_t camForward, camRight, camUp;
	float dist;
	vec3_t camAngles;
	vec3_t viewangles;
	float look[2];

	switch( (int) cam_command->value )
	{
		case CAM_COMMAND_TOTHIRDPERSON:
			CAM_ToThirdPerson();
			break;

		case CAM_COMMAND_TOFIRSTPERSON:
			CAM_ToFirstPerson();
			break;

		case CAM_COMMAND_NONE:
		default:
			break;
	}

	if( !CL_IsThirdPerson())
	{
		cam_mousemove = 0;
		s_bCamAltHeld = false;
		return;
	}

	if (!gEngfuncs.GetEntityByIndex(0))
		return;

	cl_entity_t *player = gEngfuncs.GetLocalPlayer();

	if (!player)
		return;

	if ( s_flCamPitch == CAM_ANGLE_UNSET )
		look[PITCH] = cam_idealpitch->value;
	else
		look[PITCH] = s_flCamPitch;

	if ( s_flCamYaw == CAM_ANGLE_UNSET )
		look[YAW] = cam_idealyaw->value;
	else
		look[YAW] = s_flCamYaw;

	dist = cam_idealdist->value;

	// Holding alt looks around with the mouse instead of turning the player
	if ( s_bCamAltHeld && !g_iVisibleMouse )
	{
		cam_mousemove = 1;
		IN_CameraMouseLook( look );
		s_flCamResetTime = gEngfuncs.GetClientTime() + cam_reset_time->value;
	}
	else
	{
		cam_mousemove = 0;
	}

	if( CL_KeyState( &cam_pitchup ) )
		look[ PITCH ] += CAM_ANGLE_DELTA;
	else if( CL_KeyState( &cam_pitchdown ) )
		look[ PITCH ] -= CAM_ANGLE_DELTA;

	if( CL_KeyState( &cam_yawleft ) )
		look[ YAW ] -= CAM_ANGLE_DELTA;
	else if( CL_KeyState( &cam_yawright ) )
		look[ YAW ] += CAM_ANGLE_DELTA;

	if( CL_KeyState( &cam_in ) )
	{
		dist -= CAM_DIST_DELTA;

		if( dist < CAM_MIN_DIST )
			dist = CAM_MIN_DIST;
	}
	else if( CL_KeyState( &cam_out ) )
	{
		dist += CAM_DIST_DELTA;
	}

	static float s_flLastThinkTime = gEngfuncs.GetClientTime();
	float curTime = gEngfuncs.GetClientTime();
	float frameTime = curTime - s_flLastThinkTime;

	s_flLastThinkTime = curTime;

	if ( s_iCamTargetDist > CAM_DIST_UNSET )
	{
		float step = frameTime * CAM_DIST_APPROACH_SPEED;
		float remaining = (float)s_iCamTargetDist - dist;

		if ( remaining > step )
			dist += step;
		else if ( remaining < -step )
			dist -= step;
		else
			dist = (float)s_iCamTargetDist;
	}

	cam_idealdist->value = dist;

	if ( dist == (float)s_iCamTargetDist )
	{
		gEngfuncs.Cvar_SetValue( "cam_idealdist", dist );
		s_iCamTargetDist = CAM_DIST_UNSET;
	}

	s_flCamPitch = look[PITCH];
	s_flCamYaw = look[YAW];

	if ( s_bCamAltHeld )
	{
		// Alt + use keeps the current offset as the new ideal
		if ( CL_KeyState( &in_use ) && ( s_flCamYaw != cam_idealyaw->value || s_flCamPitch != cam_idealpitch->value ) )
		{
			if ( gEngfuncs.GetClientTime() >= s_flNextCamSave )
			{
				cam_idealpitch->value = s_flCamPitch;
				cam_idealyaw->value = s_flCamYaw;

				gEngfuncs.Cvar_SetValue( "cam_idealpitch", cam_idealpitch->value );
				gEngfuncs.Cvar_SetValue( "cam_idealyaw", cam_idealyaw->value );

				CClient_SoundEngine::GetSoundEngine()->Play2DSound( (char *)"common/launch_glow1.wav", 1.0f );
				gEngfuncs.Con_DPrintf( "Camera angles saved.\n" );

				s_flNextCamSave = gEngfuncs.GetClientTime() + CAM_SAVE_DELAY;
			}
		}
	}
	else if ( !CL_KeyState( &cam_pitchup ) && !CL_KeyState( &cam_pitchdown ) &&
		!CL_KeyState( &cam_yawright ) && !CL_KeyState( &cam_yawleft ) &&
		gEngfuncs.GetClientTime() >= s_flCamResetTime )
	{
		if ( s_flCamPitch != cam_idealpitch->value )
			s_flCamPitch = MoveToward( s_flCamPitch, cam_idealpitch->value, frameTime * CAM_ANGLE_RESET_SPEED );

		if ( s_flCamYaw != cam_idealyaw->value )
			s_flCamYaw = MoveToward( s_flCamYaw, cam_idealyaw->value, frameTime * CAM_ANGLE_RESET_SPEED );
	}

	CAM_CalcAngles(camAngles, viewangles );

	vec3_t viewheight, start, end, screen;
	pmtrace_t trace;

	gEngfuncs.pEventAPI->EV_LocalPlayerViewheight(viewheight);
	AngleVectors(viewangles, camForward, camRight, camUp);

	VectorAdd(player->origin, viewheight, start);
	VectorAdd(player->curstate.origin, viewheight, end);
	VectorMA(end, 4096.0f, camForward, end);
	memset(&trace, 0, sizeof(trace));
	gEngfuncs.pEventAPI->EV_SetTraceHull(2);
	gEngfuncs.pEventAPI->EV_PlayerTrace(start, end, PM_NORMAL, -1, &trace);
	VectorCopy(trace.endpos, gAimVector);
	gEngfuncs.pTriAPI->WorldToScreen(trace.endpos, screen);
	gHUD.m_Crosshair.SetPosition(screen[0], screen[1]);

	cam_ofs[PITCH] = camAngles[PITCH];
	cam_ofs[YAW] = camAngles[YAW];
}

extern void KeyDown (kbutton_t *b);	// HACK
extern void KeyUp (kbutton_t *b);	// HACK

void CAM_PitchUpDown(void) { KeyDown( &cam_pitchup ); }
void CAM_PitchUpUp(void) { KeyUp( &cam_pitchup ); }
void CAM_PitchDownDown(void) { KeyDown( &cam_pitchdown ); }
void CAM_PitchDownUp(void) { KeyUp( &cam_pitchdown ); }
void CAM_YawLeftDown(void) { KeyDown( &cam_yawleft ); }
void CAM_YawLeftUp(void) { KeyUp( &cam_yawleft ); }
void CAM_YawRightDown(void) { KeyDown( &cam_yawright ); }
void CAM_YawRightUp(void) { KeyUp( &cam_yawright ); }
void CAM_InDown(void) { KeyDown( &cam_in ); }
void CAM_InUp(void) { KeyUp( &cam_in ); }
void CAM_OutDown(void) { KeyDown( &cam_out ); }
void CAM_OutUp(void) { KeyUp( &cam_out ); }

void CAM_ToThirdPerson(void)
{
	vec3_t viewangles;

	if (g_iUser1)
		return;

	gEngfuncs.GetViewAngles(viewangles );

	if((!cam_thirdperson || cam_thirdperson_clipped)
		&& (!g_iUser1 || g_iUser2 != gEngfuncs.GetLocalPlayer()->index))
	{
		cam_thirdperson = 1;

		cam_ofs[ YAW ] = viewangles[ YAW ];
		cam_ofs[ PITCH ] = viewangles[ PITCH ];
		cam_ofs[ 2 ] = CAM_MIN_DIST;
	}

	gEngfuncs.Cvar_SetValue( "cam_command", 0 );
}

void CAM_ToFirstPerson(void)
{
	cam_thirdperson = 0;
	cam_mousemove = 0;
	cam_thirdperson_clipped = false;

	gEngfuncs.Cvar_SetValue( "cam_command", 0 );
}

void CAM_ToggleSnapto( void )
{ 
	cam_snapto->value = !cam_snapto->value;
}

void CAM_FollowAim(void)
{
	cam_followaim->value = !cam_followaim->value;
}

void CAM_Init( void )
{
	gEngfuncs.pfnAddCommand( "+campitchup", CAM_PitchUpDown );
	gEngfuncs.pfnAddCommand( "-campitchup", CAM_PitchUpUp );
	gEngfuncs.pfnAddCommand( "+campitchdown", CAM_PitchDownDown );
	gEngfuncs.pfnAddCommand( "-campitchdown", CAM_PitchDownUp );
	gEngfuncs.pfnAddCommand( "+camyawleft", CAM_YawLeftDown );
	gEngfuncs.pfnAddCommand( "-camyawleft", CAM_YawLeftUp );
	gEngfuncs.pfnAddCommand( "+camyawright", CAM_YawRightDown );
	gEngfuncs.pfnAddCommand( "-camyawright", CAM_YawRightUp );
	gEngfuncs.pfnAddCommand( "+camin", CAM_InDown );
	gEngfuncs.pfnAddCommand( "-camin", CAM_InUp );
	gEngfuncs.pfnAddCommand( "+camout", CAM_OutDown );
	gEngfuncs.pfnAddCommand( "-camout", CAM_OutUp );
	gEngfuncs.pfnAddCommand( "thirdperson", CAM_ToThirdPerson );
	gEngfuncs.pfnAddCommand( "firstperson", CAM_ToFirstPerson );
	gEngfuncs.pfnAddCommand( "+camdistance", CAM_StartDistance );
	gEngfuncs.pfnAddCommand( "-camdistance", CAM_EndDistance );
	gEngfuncs.pfnAddCommand( "snapto", CAM_ToggleSnapto );
	gEngfuncs.pfnAddCommand("cam_toggle_followaim", CAM_FollowAim);

	cam_command				= gEngfuncs.pfnRegisterVariable ( "cam_command", "0", 0 );	 // tells camera to go to thirdperson
	cam_snapto				= gEngfuncs.pfnRegisterVariable ( "cam_snapto", "0", 0 );	 // snap to thirdperson view
	cam_idealyaw			= gEngfuncs.pfnRegisterVariable ( "cam_idealyaw", "90", 0 );	 // thirdperson yaw
	cam_idealpitch			= gEngfuncs.pfnRegisterVariable ( "cam_idealpitch", "0", 0 );	 // thirperson pitch
	cam_idealdist			= gEngfuncs.pfnRegisterVariable ( "cam_idealdist", "64", 0 );	 // thirdperson distance
	cam_followaim			= gEngfuncs.pfnRegisterVariable("cam_followaim", "0", 0 );	 // thirdperson distance
	cam_reset_time			= gEngfuncs.pfnRegisterVariable ( "cam_reset_time", "2.0", 0 );

	c_maxpitch				= gEngfuncs.pfnRegisterVariable ( "c_maxpitch", "90.0", 0 );
	c_minpitch				= gEngfuncs.pfnRegisterVariable ( "c_minpitch", "0.0", 0 );
	c_maxyaw				= gEngfuncs.pfnRegisterVariable ( "c_maxyaw",   "135.0", 0 );
	c_minyaw				= gEngfuncs.pfnRegisterVariable ( "c_minyaw",   "-135.0", 0 );
	c_maxdistance			= gEngfuncs.pfnRegisterVariable ( "c_maxdistance",   "200.0", 0 );
	c_mindistance			= gEngfuncs.pfnRegisterVariable ( "c_mindistance",   "30.0", 0 );

	s_flNextCamSave = gEngfuncs.GetClientTime();
	s_flCamResetTime = gEngfuncs.GetClientTime();
}

void CAM_ClearStates( void )
{
	vec3_t viewangles;

	gEngfuncs.GetViewAngles( (float *)viewangles );

	cam_pitchup.state = 0;
	cam_pitchdown.state = 0;
	cam_yawleft.state = 0;
	cam_yawright.state = 0;
	cam_in.state = 0;
	cam_out.state = 0;

	cam_thirdperson = 0;
	cam_command->value = 0;

	cam_snapto->value = 0;
	cam_distancemove = 0;

	cam_ofs[ 0 ] = 0.0;
	cam_ofs[ 1 ] = 0.0;
	cam_ofs[ 2 ] = CAM_MIN_DIST;

	cam_idealpitch->value = viewangles[ PITCH ];
	cam_idealyaw->value = viewangles[ YAW ];
	cam_idealdist->value = CAM_MIN_DIST;
}

//----------------------------------------------------------
//routines to start the process of moving the cam in or out
//using the mouse
//----------------------------------------------------------
void CAM_StartDistance(void)
{
	//only move the cam with mouse if we are in third person.
	if (CL_IsThirdPerson())
	{
	  //set appropriate flags and initialize the old mouse position
	  //variables for mouse camera movement
	  if (!cam_distancemove)
	  {
		  cam_distancemove=1;
		  iMouseInUse=1;
		  SDL_GetCursorPos (&cam_mouse);
		  cam_old_mouse_x=cam_mouse.x*gHUD.GetSensitivity();
		  cam_old_mouse_y=cam_mouse.y*gHUD.GetSensitivity();
	  }
	}
	//we are not in 3rd person view..therefore do not allow camera movement
	else
	{
		cam_distancemove=0;
		iMouseInUse=0;
	}
}

//the key has been released for camera movement
//tell the engine that mouse camera movement is off
void CAM_EndDistance(void)
{
   cam_distancemove=0;
   iMouseInUse=0;
}

// Alt + mouse wheel changes the third person distance
// Returns 0 when the key was used here and the engine should ignore it
int CAM_KeyEvent( int down, int keynum )
{
	if ( keynum == K_ALT && !down )
		s_bCamAltHeld = false;

	if ( !CL_IsThirdPerson() )
		return 1;

	if ( keynum == K_ALT )
	{
		s_bCamAltHeld = down != 0;
		return 0;
	}

	if ( !s_bCamAltHeld || ( keynum != K_MWHEELDOWN && keynum != K_MWHEELUP ) || !down )
		return 1;

	if ( s_iCamTargetDist < 0 )
		s_iCamTargetDist = (int)cam_idealdist->value;

	if ( keynum == K_MWHEELDOWN )
		s_iCamTargetDist += CAM_DIST_WHEEL_STEP;
	else
		s_iCamTargetDist -= CAM_DIST_WHEEL_STEP;

	if ( s_iCamTargetDist < CAM_MIN_DIST )
		s_iCamTargetDist = (int)CAM_MIN_DIST;

	if ( s_iCamTargetDist > CAM_MAX_WHEEL_DIST )
		s_iCamTargetDist = CAM_MAX_WHEEL_DIST;

	return 0;
}

int DLLEXPORT CL_IsThirdPerson( void )
{
//	RecClCL_IsThirdPerson();

	return (cam_thirdperson && !cam_thirdperson_clipped) || (g_iUser1 && g_iUser2 == gEngfuncs.GetLocalPlayer()->index);
}

bool IsThirdPerson( void )
{
	return CL_IsThirdPerson() != 0;
}

void DLLEXPORT CL_CameraOffset( float *ofs )
{
//	RecClCL_GetCameraOffsets(ofs);

	VectorCopy( cam_ofs, ofs );
}
