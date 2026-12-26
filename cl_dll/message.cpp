/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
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
//
// Message.cpp
//
// implementation of CHudMessage class
//

#include "hud.h"
#include "cl_util.h"
#include <string.h>
#include <stdio.h>
#include "parsemsg.h"
#include "IClient.h"

DECLARE_MESSAGE( m_Message, HudText )
DECLARE_MESSAGE( m_Message, GameTitle )

// 1 Global client_textmessage_t for custom messages that aren't in the titles.txt
client_textmessage_t	g_pCustomMessage;
const char *g_pCustomName = "Custom";
char g_pCustomText[1024];

int CHudMessage::Init(void)
{
	HOOK_MESSAGE( HudText );
	HOOK_MESSAGE( GameTitle );

	gHUD.AddHudElem(this);

	Reset();

	return 1;
};

int CHudMessage::VidInit( void )
{
	m_HUD_title_half = gHUD.GetSpriteIndex( "title_half" );
	m_HUD_title_life = gHUD.GetSpriteIndex( "title_life" );

	return 1;
};


void CHudMessage::Reset( void )
{
 	memset( m_pMessages, 0, sizeof( m_pMessages[0] ) * maxHUDMessages );
	memset( m_startTime, 0, sizeof( m_startTime[0] ) * maxHUDMessages );
	
	m_gameTitleTime = 0;
	m_pGameTitle = NULL;
}


float CHudMessage::FadeBlend( float fadein, float fadeout, float hold, float localTime )
{
	float fadeTime = fadein + hold;
	float fadeBlend;

	if ( localTime < 0 )
		return 0;

	if ( localTime < fadein )
	{
		fadeBlend = 1 - ((fadein - localTime) / fadein);
	}
	else if ( localTime > fadeTime )
	{
		if ( fadeout > 0 )
			fadeBlend = 1 - ((localTime - fadeTime) / fadeout);
		else
			fadeBlend = 0;
	}
	else
		fadeBlend = 1;

	return fadeBlend;
}


void CHudMessage::MessageScanNextChar( void )
{
	int srcRed, srcGreen, srcBlue, destRed, destGreen, destBlue;
	int blend;
	int destAlpha = 0;

	srcRed = m_parms.pMessage->r1;
	srcGreen = m_parms.pMessage->g1;
	srcBlue = m_parms.pMessage->b1;
	blend = 0;	// Pure source
	destRed = destGreen = destBlue = 0;

	switch( m_parms.pMessage->effect )
	{
	// Fade-in / Fade-out
	case 0:
	case 1:
		blend = m_parms.fadeBlend;
		break;

	case 2:
		m_parms.charTime += m_parms.pMessage->fadein;
		if ( m_parms.charTime > m_parms.time )
		{
			srcRed = srcGreen = srcBlue = 0;
			blend = 0;	// pure source
		}
		else
		{
			float deltaTime = m_parms.time - m_parms.charTime;

			if ( m_parms.time > m_parms.fadeTime )
			{
				blend = m_parms.fadeBlend;
			}
			else if ( deltaTime > m_parms.pMessage->fxtime )
				blend = 0;	// pure dest
			else
			{
				float flFxTime = V_max( 0.01f, V_min( m_parms.pMessage->fxtime, 60.0f ) );

				destRed = m_parms.pMessage->r2;
				destGreen = m_parms.pMessage->g2;
				destBlue = m_parms.pMessage->b2;
				destAlpha = m_parms.pMessage->a2;
				blend = 255 - ( deltaTime * ( 1.0 / flFxTime ) * 255.0 + 0.5 );
			}
		}
		break;
	}
	if ( blend > 255 )
		blend = 255;
	else if ( blend < 0 )
		blend = 0;

	m_parms.r = ((srcRed * (255-blend)) + (destRed * blend)) >> 8;
	m_parms.g = ((srcGreen * (255-blend)) + (destGreen * blend)) >> 8;
	m_parms.b = ((srcBlue * (255-blend)) + (destBlue * blend)) >> 8;
	m_parms.a = m_parms.pMessage->a1 != 0 || destAlpha != 0;

	if ( m_parms.pMessage->effect == 1 && m_parms.charTime != 0 )
	{
		if ( m_parms.x >= 0 && m_parms.y >= 0 && (m_parms.x + gHUD.m_scrinfo.charWidths[ m_parms.text ]) <= ScreenWidth )
			g_pEngineClient->DrawCharacterOpq( m_parms.x, m_parms.y, m_parms.text, m_parms.pMessage->r2, m_parms.pMessage->g2, m_parms.pMessage->b2, m_parms.pMessage->a2 );
	}
}


void CHudMessage::MessageScanStart( void )
{
	switch( m_parms.pMessage->effect )
	{
	// Fade-in / out with flicker
	case 1:
	case 0:
		m_parms.fadeTime = m_parms.pMessage->fadein + m_parms.pMessage->holdtime;
		

		if ( m_parms.time < m_parms.pMessage->fadein )
		{
			m_parms.fadeBlend = ((m_parms.pMessage->fadein - m_parms.time) * (1.0/m_parms.pMessage->fadein) * 255);
		}
		else if ( m_parms.time > m_parms.fadeTime )
		{
			if ( m_parms.pMessage->fadeout > 0 )
				m_parms.fadeBlend = (((m_parms.time - m_parms.fadeTime) / m_parms.pMessage->fadeout) * 255);
			else
				m_parms.fadeBlend = 255; // Pure dest (off)
		}
		else
			m_parms.fadeBlend = 0;	// Pure source (on)
		m_parms.charTime = 0;

		if ( m_parms.pMessage->effect == 1 && (rand()%100) < 10 )
			m_parms.charTime = 1;
		break;

	case 2:
		m_parms.fadeTime = (m_parms.pMessage->fadein * m_parms.length) + m_parms.pMessage->holdtime;
		
		if ( m_parms.time > m_parms.fadeTime && m_parms.pMessage->fadeout > 0 )
			m_parms.fadeBlend = (((m_parms.time - m_parms.fadeTime) / m_parms.pMessage->fadeout) * 255);
		else
			m_parms.fadeBlend = 0;
		break;
	}
}


void CHudMessage::MessageDrawScan( client_textmessage_t *pMessage, float time )
{
	int i, j, length, width;
	const char *pText;
	unsigned char line[256];

	pText = pMessage->pMessage;
	// Count lines
	m_parms.lines = 1;
	m_parms.time = time;
	m_parms.pMessage = pMessage;
	length = 0;
	width = 0;
	m_parms.totalWidth = 0;
	while ( *pText )
	{
		if ( *pText == '\n' )
		{
			m_parms.lines++;
			if ( width > m_parms.totalWidth )
				m_parms.totalWidth = width;
			width = 0;
		}
		else
			width += gHUD.m_scrinfo.charWidths[*pText];
		pText++;
		length++;
	}
	m_parms.length = length;
	m_parms.totalHeight = (m_parms.lines * gHUD.m_scrinfo.iCharHeight);


	m_parms.y = gHUD.CalcYPositionLegacy( pMessage->y, m_parms.totalHeight );
	pText = pMessage->pMessage;

	m_parms.charTime = 0;

	MessageScanStart();

	for ( i = 0; i < m_parms.lines; i++ )
	{
		m_parms.lineLength = 0;
		m_parms.width = 0;
		while ( *pText && *pText != '\n' )
		{
			unsigned char c = *pText;
			line[m_parms.lineLength] = c;
			m_parms.width += gHUD.m_scrinfo.charWidths[c];
			m_parms.lineLength++;
			pText++;
		}
		pText++;		// Skip LF
		line[m_parms.lineLength] = 0;

		m_parms.x = gHUD.CalcXPositionLegacy( pMessage->x, m_parms.width );
		DRAW_DEBUG_RECT( m_parms.x, m_parms.y, m_parms.width, gHUD.m_scrinfo.iCharHeight );

		for ( j = 0; j < m_parms.lineLength; j++ )
		{
			m_parms.text = line[j];
			int next = m_parms.x + gHUD.m_scrinfo.charWidths[ m_parms.text ];
			MessageScanNextChar();
			
			if ( m_parms.x >= 0 && m_parms.y >= 0 && next <= ScreenWidth )
				g_pEngineClient->DrawCharacterOpq( m_parms.x, m_parms.y, m_parms.text, m_parms.r, m_parms.g, m_parms.b, m_parms.a );
			m_parms.x = next;
		}

		m_parms.y += gHUD.m_scrinfo.iCharHeight;
	}
}


bool CHudMessage::DrawGameTitle( float fTime )
{
	if ( m_gameTitleTime <= 0 )
		return false;

	// Maybe timer isn't set yet
	if ( m_gameTitleTime > gHUD.m_flTime )
		m_gameTitleTime = gHUD.m_flTime;

	float localTime = gHUD.m_flTime - m_gameTitleTime;

	if ( localTime > (m_pGameTitle->fadein + m_pGameTitle->holdtime + m_pGameTitle->fadeout) )
	{
		m_gameTitleTime = 0;
		return false;
	}

	float brightness = FadeBlend( m_pGameTitle->fadein, m_pGameTitle->fadeout, m_pGameTitle->holdtime, localTime );

	int halfWidth = gHUD.GetSpriteRect(m_HUD_title_half).right - gHUD.GetSpriteRect(m_HUD_title_half).left;
	int fullWidth = halfWidth + gHUD.GetSpriteRect(m_HUD_title_life).right - gHUD.GetSpriteRect(m_HUD_title_life).left;
	int fullHeight = gHUD.GetSpriteRect(m_HUD_title_half).bottom - gHUD.GetSpriteRect(m_HUD_title_half).top;

	int x = gHUD.CalcXPositionLegacy( m_pGameTitle->x, fullWidth );
	int y = gHUD.CalcYPositionLegacy( m_pGameTitle->y, fullHeight );
	int r = (int)(brightness * m_pGameTitle->r1);
	int g = (int)(brightness * m_pGameTitle->g1);
	int b = (int)(brightness * m_pGameTitle->b1);

	gHUD.DrawSprite( x, y, gHUD.GetSprite(m_HUD_title_half), &gHUD.GetSpriteRect(m_HUD_title_half), r, g, b );
	gHUD.DrawSprite( x + halfWidth, y, gHUD.GetSprite(m_HUD_title_life), &gHUD.GetSpriteRect(m_HUD_title_life), r, g, b );

	return true;
}


bool CHudMessage::DrawHudMessages( float fTime )
{
	int i;
	bool drawn = false;
	client_textmessage_t *pMessage;
	float endTime;

	// Fixup level transitions
	for ( i = 0; i < maxHUDMessages; i++ )
	{
		// Assume m_parms.time contains last time
		if ( m_pMessages[i] && m_startTime[i] > gHUD.m_flTime )
			m_startTime[i] = gHUD.m_flTime + m_parms.time - m_startTime[i] + 0.2;	// Server takes 0.2 seconds to spawn, adjust for this
	}

	for ( i = 0; i < maxHUDMessages; i++ )
	{
		pMessage = m_pMessages[i];

		if ( !pMessage )
			continue;

		// This is when the message is over
		// Fade in is per character in scanning messages
		if ( pMessage->effect == 2 )
			endTime = m_startTime[i] + (pMessage->fadein * strlen( pMessage->pMessage )) + pMessage->fadeout + pMessage->holdtime;
		else
			endTime = m_startTime[i] + pMessage->fadein + pMessage->fadeout + pMessage->holdtime;

		if ( fTime <= endTime )
		{
			float messageTime = fTime - m_startTime[i];

			// Draw the message
			// effect 0 is fade in/fade out
			// effect 1 is flickery credits
			// effect 2 is write out (training room)
			MessageDrawScan( pMessage, messageTime );
			drawn = true;
		}
		else
		{
			// The message is over
			m_pMessages[i] = NULL;
		}
	}

	// Remember the time -- to fix up level transitions
	m_parms.time = gHUD.m_flTime;

	return drawn;
}


int CHudMessage::Draw( float fTime )
{
	bool drawnTitle = DrawGameTitle( fTime );
	// Don't call until we get another message
	if ( !DrawHudMessages( fTime ) && !drawnTitle )
		m_iFlags &= ~HUD_ACTIVE;

	return 1;
}


void CHudMessage::MessageAdd( const char *pName, float time )
{
	client_textmessage_t *tempMessage;

	// Trim off a leading # if it's there
	if ( pName[0] == '#' )
		tempMessage = TextMessageGet( pName + 1 );
	else
		tempMessage = TextMessageGet( pName );

	// If we couldnt find it in the titles.txt, just create it
	if ( !tempMessage )
	{
		g_pCustomMessage.effect = 2;
		g_pCustomMessage.r1 = g_pCustomMessage.g1 = g_pCustomMessage.b1 = g_pCustomMessage.a1 = 100;
		g_pCustomMessage.r2 = 240;
		g_pCustomMessage.g2 = 110;
		g_pCustomMessage.b2 = 0;
		g_pCustomMessage.a2 = 0;
		g_pCustomMessage.x = -1;		// Centered
		g_pCustomMessage.y = 0.7;
		g_pCustomMessage.fadein = 0.01;
		g_pCustomMessage.fadeout = 1.5;
		g_pCustomMessage.fxtime = 0.25;
		g_pCustomMessage.holdtime = 5;
		g_pCustomMessage.pName = g_pCustomName;
		safe_strcpy( g_pCustomText, pName, sizeof( g_pCustomText ) );
		g_pCustomMessage.pMessage = g_pCustomText;

		tempMessage = &g_pCustomMessage;
	}

	for ( int i = 0; i < maxHUDMessages; i++ )
	{
		if ( m_pMessages[i] == tempMessage )
		{
			m_pMessages[i] = NULL;
			break;
		}
	}

	int i;

	for ( i = 0; i < maxHUDMessages; i++ )
	{
		if ( !m_pMessages[i] )
			break;
	}

	if ( i == maxHUDMessages )
		return;

	for ( int j = 0; j < maxHUDMessages; j++ )
	{
		client_textmessage_t *pMessage = m_pMessages[j];

		if ( j != i && pMessage
			&& strcmp( tempMessage->pMessage, pMessage->pMessage )
			&& fabs( tempMessage->y - pMessage->y ) < 0.0001
			&& fabs( tempMessage->x - pMessage->x ) < 0.0001 )
		{
			m_pMessages[j] = NULL;
		}
	}

	m_pMessages[i] = tempMessage;
	m_startTime[i] = time;
}


int CHudMessage::MsgFunc_HudText( const char *pszName,  int iSize, void *pbuf )
{
	BEGIN_READ( pbuf, iSize );

	char *pString = READ_STRING();

	MessageAdd( pString, gHUD.m_flTime );
	// Remember the time -- to fix up level transitions
	m_parms.time = gHUD.m_flTime;

	// Turn on drawing
	if ( !(m_iFlags & HUD_ACTIVE) )
		m_iFlags |= HUD_ACTIVE;

	return 1;
}


int CHudMessage::MsgFunc_GameTitle( const char *pszName,  int iSize, void *pbuf )
{
	m_pGameTitle = TextMessageGet( "GAMETITLE" );
	if ( m_pGameTitle != NULL )
	{
		m_gameTitleTime = gHUD.m_flTime;

		// Turn on drawing
		if ( !(m_iFlags & HUD_ACTIVE) )
			m_iFlags |= HUD_ACTIVE;
	}

	return 1;
}

void CHudMessage::MessageAdd(client_textmessage_t * newMessage )
{
	m_parms.time = gHUD.m_flTime;

	// Turn on drawing
	if ( !(m_iFlags & HUD_ACTIVE) )
		m_iFlags |= HUD_ACTIVE;
	
	for ( int i = 0; i < maxHUDMessages; i++ )
	{
		if ( !m_pMessages[i] )
		{
			m_pMessages[i] = newMessage;
			m_startTime[i] = gHUD.m_flTime;
			return;
		}
	}

}
