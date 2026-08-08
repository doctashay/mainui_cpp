/*
Copyright (C) 1997-2001 Id Software, Inc.

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  

See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

*/

#include "Framework.h"
#include "keydefs.h"
#include "Bitmap.h"
#include "Field.h"
#include "CheckBox.h"
#include "PicButton.h"
#include "SpinControl.h"
#include "StringArrayModel.h"
#include "Table.h"
#include "Action.h"
#include "YesNoMessageBox.h"
#include "Table.h"

#include <stdarg.h>

#define ART_BANNER		"gfx/shell/head_creategame"

struct map_t
{
	char name[CS_SIZE];
	char desc[CS_SIZE];
};

enum CsBotBackend
{
	CS_BOT_BACKEND_DISABLED = 0,
	CS_BOT_BACKEND_YAPB,
	CS_BOT_BACKEND_REGAMEDLL,
};

enum CsRuleset
{
	CS_RULESET_MAP_OBJECTIVE = 0,
	CS_RULESET_TEAM_DEATHMATCH,
	CS_RULESET_FREE_FOR_ALL,
};

#define CS_DEFAULT_BOT_COUNT 10
#define HL_RESERVED_HUMAN_SLOTS 4

static void AppendCommand( char *dst, size_t size, const char *fmt, ... )
{
	char buffer[256];
	va_list args;
	size_t len = V_strlen( dst );

	if( len >= size - 1 )
		return;

	va_start( args, fmt );
	vsnprintf( buffer, sizeof( buffer ), fmt, args );
	va_end( args );

	Q_strncpy( dst + len, buffer, size - len );
}

class CMenuCreateGame;
class CMenuMapListModel : public CMenuBaseModel, public CUtlVector<map_t>
{
public:
	CMenuMapListModel( CMenuCreateGame *parent ) : parent( parent ) { }

	void Update() override;
	int GetColumns() const override { return 2; }
	int GetRows() const override { return Count(); }
	const char *GetCellText( int line, int column ) override
	{
		switch( column )
		{
		case 0: return Element( line ).name;
		case 1: return Element( line ).desc;
		}

		return NULL;
	}

	CMenuCreateGame *parent;
};

class CMenuCreateGame : public CMenuFramework
{
public:
	CMenuCreateGame() : CMenuFramework("CMenuCreateGame"), mapsListModel( this ) { }
	static void Begin( CMenuBaseItem *pSelf, void *pExtra );

	void Show() override;
	void Reload( void ) override;
	void SaveCvars( void );
	bool IsCounterStrikeGame() const;
	bool IsHalfLifeGame() const;
	bool IsTeamFortressClassicGame() const;
	bool IsOfflineBotGame() const;
	void LoadCounterStrikeOptions();
	void LoadHalfLifeOptions();
	void LoadTeamFortressClassicOptions();
	void AppendCounterStrikeOptions( char *cmd, size_t size );
	void AppendHalfLifeOptions( char *cmd, size_t size );
	void AppendTeamFortressClassicOptions( char *cmd, size_t size );
	int GetHalfLifeBotCount();
	int GetTFCBotCount();

	CMenuField	maxClients;
	CMenuField	hostName;
	CMenuField	password;
	CMenuCheckBox   nat;
	CMenuSpinControl botBackend;
	CMenuSpinControl botCount;
	CMenuSpinControl botAutoFill;
	CMenuSpinControl botTeam;
	CMenuSpinControl botClass;
	CMenuSpinControl botSkill;
	CMenuSpinControl ruleset;

	// newgame prompt dialog
	CMenuYesNoMessageBox msgBox;

	CMenuTable        mapsList;
	CMenuMapListModel mapsListModel;

	CMenuPicButton *done;
private:
	void _Init() override;
	void _VidInit() override;
};

bool CMenuCreateGame::IsCounterStrikeGame() const
{
	return !stricmp( gMenu.m_gameinfo.gamefolder, "cstrike" ) || !stricmp( gMenu.m_gameinfo.gamefolder, "czero" );
}

bool CMenuCreateGame::IsHalfLifeGame() const
{
	return !stricmp( gMenu.m_gameinfo.gamefolder, "valve" );
}

bool CMenuCreateGame::IsTeamFortressClassicGame() const
{
	return !stricmp( gMenu.m_gameinfo.gamefolder, "tfc" );
}

bool CMenuCreateGame::IsOfflineBotGame() const
{
	return IsHalfLifeGame() || IsTeamFortressClassicGame();
}

int CMenuCreateGame::GetHalfLifeBotCount()
{
	int maxplayers = atoi( maxClients.GetBuffer() );
	int requested = (int)botCount.GetCurrentValue();

	if( maxplayers < 2 )
		maxplayers = 2;

	if( maxplayers > HL_RESERVED_HUMAN_SLOTS + 1 && requested > maxplayers - HL_RESERVED_HUMAN_SLOTS )
		requested = maxplayers - HL_RESERVED_HUMAN_SLOTS;
	else if( requested > maxplayers - 1 )
		requested = maxplayers - 1;

	return bound( 0, requested, 31 );
}

int CMenuCreateGame::GetTFCBotCount()
{
	if((int)botAutoFill.GetCurrentValue() == 0 )
		return 0;

	int maxplayers = atoi( maxClients.GetBuffer() );
	int requested = (int)botCount.GetCurrentValue();

	if( maxplayers < 2 )
		maxplayers = 2;

	if( requested > maxplayers - 1 )
		requested = maxplayers - 1;

	return bound( 0, requested, 31 );
}

void CMenuCreateGame::LoadCounterStrikeOptions()
{
	if( !IsCounterStrikeGame() )
		return;

	const float regamedllQuota = EngFuncs::GetCvarFloat( "bot_quota" );
	const float yapbQuota = EngFuncs::GetCvarFloat( "yb_quota" );

	if( regamedllQuota > 0.0f )
	{
		botBackend.SetCurrentValue( (float)CS_BOT_BACKEND_REGAMEDLL );
		botCount.SetCurrentValue( regamedllQuota );
	}
	else if( yapbQuota > 0.0f )
	{
		botBackend.SetCurrentValue( (float)CS_BOT_BACKEND_YAPB );
		botCount.SetCurrentValue( yapbQuota );
	}
	else
	{
		botBackend.SetCurrentValue( (float)CS_BOT_BACKEND_YAPB );
		botCount.SetCurrentValue( (float)CS_DEFAULT_BOT_COUNT );
	}

	if( EngFuncs::GetCvarFloat( "mp_freeforall" ) != 0.0f )
		ruleset.SetCurrentValue( (float)CS_RULESET_FREE_FOR_ALL );
	else if( EngFuncs::GetCvarFloat( "mp_round_infinite" ) != 0.0f || EngFuncs::GetCvarFloat( "mp_forcerespawn" ) != 0.0f )
		ruleset.SetCurrentValue( (float)CS_RULESET_TEAM_DEATHMATCH );
	else
		ruleset.SetCurrentValue( (float)CS_RULESET_MAP_OBJECTIVE );
}

void CMenuCreateGame::LoadHalfLifeOptions()
{
	if( !IsHalfLifeGame() )
		return;

	const float sandbotQuota = EngFuncs::GetCvarFloat( "bot_count" );
	if( sandbotQuota > 0.0f )
	{
		botCount.SetCurrentValue( sandbotQuota );
		return;
	}

	int maxplayers = atoi( maxClients.GetBuffer() );
	int defaultBots = maxplayers - HL_RESERVED_HUMAN_SLOTS;
	if( defaultBots <= 0 )
		defaultBots = maxplayers - 1;

	botCount.SetCurrentValue( (float)bound( 0, defaultBots, 31 ) );
}

void CMenuCreateGame::LoadTeamFortressClassicOptions()
{
	if( !IsTeamFortressClassicGame() )
		return;

	const char *savedAutoFill = UI_GetScriptCvar( "tfc_autofill_bots" );
	const char *savedBotCount = UI_GetScriptCvar( "tfc_bot_count" );
	const char *savedBotTeam = UI_GetScriptCvar( "tfc_bot_team" );
	const char *savedBotClass = UI_GetScriptCvar( "tfc_bot_class" );
	const char *savedBotSkill = UI_GetScriptCvar( "tfc_bot_skill" );

	int maxplayers = atoi( maxClients.GetBuffer() );
	int defaultBots = maxplayers - 2;
	if( defaultBots <= 0 )
		defaultBots = maxplayers - 1;

	botAutoFill.SetCurrentValue(( savedAutoFill && savedAutoFill[0] ) ? (float)atoi( savedAutoFill ) : 1.0f );
	botCount.SetCurrentValue(( savedBotCount && savedBotCount[0] ) ? (float)atoi( savedBotCount ) : (float)bound( 0, defaultBots, 31 ) );
	botTeam.SetCurrentValue(( savedBotTeam && savedBotTeam[0] ) ? (float)atoi( savedBotTeam ) : 1.0f );
	botClass.SetCurrentValue(( savedBotClass && savedBotClass[0] ) ? (float)atoi( savedBotClass ) : 3.0f );
	botSkill.SetCurrentValue(( savedBotSkill && savedBotSkill[0] ) ? (float)atoi( savedBotSkill ) : 3.0f );
}

void CMenuCreateGame::AppendCounterStrikeOptions( char *cmd, size_t size )
{
	if( !IsCounterStrikeGame() )
		return;

	// Start from a neutral state so repeated launches don't inherit the previous mode.
	AppendCommand( cmd, size, "bot_quota_mode normal;bot_quota 0;bot_join_after_player 0;" );
	AppendCommand( cmd, size, "yb_quota_mode normal;yb_quota 0;" );
	AppendCommand( cmd, size, "mp_freeforall 0;mp_round_infinite 0;mp_forcerespawn 0;mp_respawn_immunitytime 0;mp_autoteambalance 1;mp_limitteams 2;" );

	switch( (int)botBackend.GetCurrentValue() )
	{
	case CS_BOT_BACKEND_YAPB:
		AppendCommand( cmd, size, "yb_quota %d;", (int)botCount.GetCurrentValue() );
		break;
	case CS_BOT_BACKEND_REGAMEDLL:
		AppendCommand( cmd, size, "bot_quota %d;", (int)botCount.GetCurrentValue() );
		break;
	default:
		AppendCommand( cmd, size, "yb kickall instant;" );
		break;
	}

	switch( (int)ruleset.GetCurrentValue() )
	{
	case CS_RULESET_TEAM_DEATHMATCH:
		AppendCommand( cmd, size, "mp_round_infinite 1;mp_forcerespawn 1;mp_respawn_immunitytime 0;mp_autoteambalance 0;mp_limitteams 0;" );
		break;
	case CS_RULESET_FREE_FOR_ALL:
		AppendCommand( cmd, size, "mp_freeforall 1;mp_round_infinite 1;mp_forcerespawn 1;mp_respawn_immunitytime 0;mp_autoteambalance 0;mp_limitteams 0;" );
		break;
	default:
		break;
	}
}

void CMenuCreateGame::AppendHalfLifeOptions( char *cmd, size_t size )
{
	if( !IsHalfLifeGame() )
		return;

	AppendCommand( cmd, size, "wait;wait;bot_count %d;bot_skill 3;", GetHalfLifeBotCount() );
}

void CMenuCreateGame::AppendTeamFortressClassicOptions( char *cmd, size_t size )
{
	if( !IsTeamFortressClassicGame() )
		return;

	const int botCount = GetTFCBotCount();
	const int botTeamValue = (int)botTeam.GetCurrentValue();
	const int botClassValue = (int)botClass.GetCurrentValue();
	const int botSkillValue = (int)botSkill.GetCurrentValue();

	AppendCommand( cmd, size, "wait;wait;wait;skill %d;", bound( 1, botSkillValue, 3 ) );
	AppendCommand( cmd, size, "wait;tfcbot_kickall;" );
	if( botCount > 0 )
		AppendCommand( cmd, size, "wait;wait;tfcbot_fill %d %d %d;", botCount, botTeamValue, botClassValue );
}

/*
=================
CMenuCreateGame::Begin
=================
*/
void CMenuCreateGame::Begin( CMenuBaseItem *pSelf, void *pExtra )
{
	CMenuCreateGame *menu = (CMenuCreateGame*)pSelf->Parent();
	int item = menu->mapsList.GetCurrentIndex();
	if( !menu->mapsListModel.IsValidIndex( item ))
		return;

	if( item == 0 )
		item = EngFuncs::RandomLong( 1, menu->mapsListModel.GetRows() - 1 );

	const char *mapName = menu->mapsListModel[item].name;

	if( !EngFuncs::IsMapValid( mapName ))
		return;	// bad map

	if( EngFuncs::GetCvarFloat( "host_serverstate" ))
	{
		if( EngFuncs::GetCvarFloat( "maxplayers" ) == 1.0f )
			EngFuncs::HostEndGame( "end of the game" );
		else
			EngFuncs::HostEndGame( "starting new server" );
	}

	EngFuncs::CvarSetValue( "deathmatch", 1.0f );	// start deathmatch as default
	menu->SaveCvars();
	UI_SaveScriptConfig();
	UI_ApplyServerSettings();

	EngFuncs::PlayBackgroundTrack( NULL, NULL );

	// all done, start server
	const char *listenservercfg = EngFuncs::GetCvarString( "lservercfgfile" );

	char cmd[1024];
	snprintf( cmd, sizeof( cmd ), "exec %s\n", listenservercfg );
	EngFuncs::ClientCmd( true, cmd );

	// dirty listenserver config form old xash may rewrite maxplayers
	menu->maxClients.WriteCvar();

	// hack: wait three frames allowing server to completely shutdown, reapply maxplayers and start new map
	char cmd2[256];
	Com_EscapeCommand( cmd2, mapName, sizeof( cmd2 ));
	snprintf( cmd, sizeof( cmd ), "disconnect;menu_connectionprogress localserver;wait;wait;wait;maxplayers %i;latch;", atoi( menu->maxClients.GetBuffer() ) );
	menu->AppendCounterStrikeOptions( cmd, sizeof( cmd ));
	AppendCommand( cmd, sizeof( cmd ), "map %s\n", cmd2 );
	menu->AppendHalfLifeOptions( cmd, sizeof( cmd ));
	menu->AppendTeamFortressClassicOptions( cmd, sizeof( cmd ));
	EngFuncs::ClientCmd( false, cmd );
}

/*
=================
CMenuMapListModel::Update
=================
*/
void CMenuMapListModel::Update( void )
{
	char *afile;
	char **filenames = nullptr;
	int numFiles = 0;

	if( !uiStatic.needMapListUpdate )
		return;

	RemoveAll();

	if( !EngFuncs::CreateMapsList( true ) || (afile = (char *)EngFuncs::COM_LoadFile( "maps.lst", NULL )) == NULL )
	{
		Con_Printf( "Cmd_GetMapsList: can't open maps.lst, using direct maps/*.bsp scan\n" );

		filenames = EngFuncs::GetFilesList( "maps/*.bsp", &numFiles, false );
		if( !filenames || numFiles <= 0 )
		{
			parent->done->SetGrayed( true );
			return;
		}

		{
			map_t map;
			Q_strncpy( map.name, L( "GameUI_RandomMap" ), sizeof( map.name ));
			Q_strncpy( map.desc, "", sizeof( map.desc ));
			AddToTail( map );
		}

		for( int i = 0; i < numFiles; ++i )
		{
			map_t map;

			COM_FileBase( filenames[i], map.name, sizeof( map.name ));
			Q_strncpy( map.desc, map.name, sizeof( map.desc ));
			AddToTail( map );
		}

		if( Count() <= 1 )
			parent->done->SetGrayed( true );

		uiStatic.needMapListUpdate = false;
		return;
	}

	{
		map_t map;
		Q_strncpy( map.name, L( "GameUI_RandomMap" ), sizeof( map.name ));
		Q_strncpy( map.desc, "", sizeof( map.desc ));
		AddToTail( map );
	}

	char *pfile = afile;
	char token[1024];

	while(( pfile = EngFuncs::COM_ParseFile( pfile, token, sizeof( token ))) != NULL )
	{
		map_t map;

		Q_strncpy( map.name, token, sizeof( map.name ));
		if(( pfile = EngFuncs::COM_ParseFile( pfile, token, sizeof( token ))) == NULL )
		{
			Q_strncpy( map.desc, map.name, sizeof( map.desc ));
			AddToTail( map );
			break; // unexpected end of file
		}
		Q_strncpy( map.desc, token, sizeof( map.desc ));
		AddToTail( map );
	}

	if( Count( ) <= 1 )
		parent->done->SetGrayed( true );

	EngFuncs::COM_FreeFile( afile );
	uiStatic.needMapListUpdate = false;
}

/*
=================
CMenuCreateGame::Init
=================
*/
void CMenuCreateGame::_Init( void )
{
	uiStatic.needMapListUpdate = true;
	banner.SetPicture( ART_BANNER );

	nat.szName = L( "Use NAT Bypass instead of direct mode" );
	nat.bChecked = true;
	nat.LinkCvar( "sv_nat" );

	// add them here, so "done" button can be used by mapsListModel::Update
	AddItem( banner );
	CMenuPicButton *advOpt = AddButton( L( "Adv. Options" ), nullptr, PC_ADV_OPT, UI_AdvServerOptions_Menu );
	advOpt->SetGrayed( !UI_AdvServerOptions_IsAvailable() );

	done = AddButton( L( "GameUI_OK" ), nullptr, PC_OK, Begin );
	done->onReleasedClActive = msgBox.MakeOpenEvent();

	mapsList.SetCharSize( QM_SMALLFONT );
	mapsList.SetupColumn( 0, L( "GameUI_Map" ), 0.5f );
	mapsList.SetupColumn( 1, L( "Title" ), 0.5f );
	mapsList.SetModel( &mapsListModel );

	hostName.szName = L( "GameUI_ServerName" );
	hostName.iMaxLength = 28;
	SET_EVENT_MULTI( hostName.onCvarGet,
	{
		CMenuField *self = (CMenuField*)pSelf;
		self->SetBuffer( UI_GetScriptCvar( self->CvarName() ) );
	});
	hostName.LinkCvar( "hostname" );

	maxClients.iMaxLength = 3;
	maxClients.bNumbersOnly = true;
	maxClients.szName = L( "GameUI_MaxPlayers" );
	SET_EVENT_MULTI( maxClients.onChanged,
	{
		CMenuField *self = (CMenuField*)pSelf;
		const char *buf = self->GetBuffer();
		if( buf[0] == 0 ) return;

		int players = atoi( buf );
		if( players <= 1 )
			self->SetBuffer( "2" );
		else if( players > 32 )
			self->SetBuffer( "32" );
	});
	SET_EVENT_MULTI( maxClients.onCvarGet,
	{
		CMenuField *self = (CMenuField*)pSelf;
		const char *val = UI_GetScriptCvar( self->CvarName() );
		self->SetBuffer( val );

		const char *buf = self->GetBuffer();

		int players = atoi( buf );
		if( players <= 1 )
			self->SetBuffer( "16" );
		else if( players > 32 )
			self->SetBuffer( "32" );
	});
	maxClients.LinkCvar( "maxplayers" );

	password.szName = L( "GameUI_Password" );
	password.iMaxLength = 16;
	password.eTextAlignment = QM_CENTER;
	password.bHideInput = true;
	SET_EVENT_MULTI( password.onCvarGet,
	{
		CMenuField *self = (CMenuField*)pSelf;
		self->SetBuffer( UI_GetScriptCvar( self->CvarName() ) );
	});
	password.LinkCvar( "sv_password" );

	static const char *botBackendItems[] =
	{
		"Disabled",
		"YaPB",
		"ReGameDLL CSBot",
	};
	static CStringArrayModel botBackendModel( botBackendItems, V_ARRAYSIZE( botBackendItems ));
	botBackend.SetNameAndStatus( L( "Bot backend" ), L( "Choose which bot system is used for offline play" ) );
	botBackend.Setup( &botBackendModel );

	botCount.SetNameAndStatus( L( "Bot count" ), L( "How many bots to spawn when the map starts" ) );
	botCount.Setup( 0, 31, 1 );

	static const char *rulesetItems[] =
	{
		"Map objective",
		"Team deathmatch",
		"Free for all",
	};
	static CStringArrayModel rulesetModel( rulesetItems, V_ARRAYSIZE( rulesetItems ));
	ruleset.SetNameAndStatus( L( "Ruleset" ), L( "Keep the map objective, or override it with deathmatch rules" ) );
	ruleset.Setup( &rulesetModel );

	static const char *autoFillItems[] =
	{
		"Disabled",
		"Enabled",
	};
	static CStringArrayModel autoFillModel( autoFillItems, V_ARRAYSIZE( autoFillItems ));
	botAutoFill.SetNameAndStatus( L( "Auto-fill bots" ), L( "Automatically populate the server with TFC bots when the map starts" ) );
	botAutoFill.Setup( &autoFillModel );

	static const char *tfcTeamItems[] =
	{
		"Blue",
		"Red",
		"Yellow",
		"Green",
	};
	static CStringArrayModel tfcTeamModel( tfcTeamItems, V_ARRAYSIZE( tfcTeamItems ));
	botTeam.SetNameAndStatus( L( "Bot team" ), L( "Default team assignment for offline TFC bots" ) );
	botTeam.Setup( &tfcTeamModel );

	static const char *tfcClassItems[] =
	{
		"Scout",
		"Sniper",
		"Soldier",
		"Demoman",
		"Medic",
		"HWGuy",
		"Pyro",
		"Spy",
		"Engineer",
		"Civilian",
	};
	static CStringArrayModel tfcClassModel( tfcClassItems, V_ARRAYSIZE( tfcClassItems ));
	botClass.SetNameAndStatus( L( "Bot class" ), L( "Default player class for newly spawned offline TFC bots" ) );
	botClass.Setup( &tfcClassModel );

	static const char *tfcSkillItems[] =
	{
		"Easy",
		"Medium",
		"Hard",
	};
	static CStringArrayModel tfcSkillModel( tfcSkillItems, V_ARRAYSIZE( tfcSkillItems ));
	botSkill.SetNameAndStatus( L( "Bot skill" ), L( "Set the offline bot skill preset used when starting a TFC map" ) );
	botSkill.Setup( &tfcSkillModel );

	msgBox.onPositive = Begin;
	msgBox.SetMessage( L( "Starting a new game will exit any current game, OK to exit?" ) );
	msgBox.Link( this );

	AddButton( L( "GameUI_Cancel" ), nullptr, PC_CANCEL, VoidCb( &CMenuCreateGame::Hide ) );
	AddItem( hostName );
	AddItem( maxClients );
	AddItem( password );
	AddItem( nat );
	if( IsCounterStrikeGame() )
	{
		AddItem( botBackend );
		AddItem( botCount );
		AddItem( ruleset );
	}
	else if( IsHalfLifeGame() )
	{
		AddItem( botCount );
	}
	else if( IsTeamFortressClassicGame() )
	{
		AddItem( botAutoFill );
		AddItem( botCount );
		AddItem( botTeam );
		AddItem( botClass );
		AddItem( botSkill );
	}
	AddItem( mapsList );
}

void CMenuCreateGame::_VidInit()
{
	nat.SetCoord( 72, 685 );
	if( !EngFuncs::GetCvarFloat("public") )
		nat.Hide();
	else nat.Show();

	mapsList.SetRect( 590, 230, -20, 465 );

	hostName.SetRect( 350, 260, 205, 32 );
	maxClients.SetRect( 350, 330, 205, 32 );
	password.SetRect( 350, 400, 205, 32 );
	botBackend.SetRect( 350, 470, 205, 32 );
	botCount.SetRect( 350, 540, 205, 32 );
	ruleset.SetRect( 350, 610, 205, 32 );
	botAutoFill.SetRect( 350, 470, 205, 32 );
	botTeam.SetRect( 350, 610, 205, 32 );
	botClass.SetRect( 350, 680, 205, 32 );
	botSkill.SetRect( 350, 750, 205, 32 );
}

void CMenuCreateGame::Show()
{
	UI_LoadScriptConfig();

	hostName.UpdateCvar( true );
	maxClients.UpdateCvar( true );
	password.UpdateCvar( true );
	nat.UpdateCvar( true );
	LoadCounterStrikeOptions();
	LoadHalfLifeOptions();
	LoadTeamFortressClassicOptions();

	CMenuBaseWindow::Show();
}

void CMenuCreateGame::SaveCvars()
{
	hostName.WriteCvar();
	maxClients.WriteCvar();
	password.WriteCvar();

	// update script variables so they are saved to settings.scr
	UI_SetScriptCvar( "hostname", hostName.GetBuffer() );
	UI_SetScriptCvar( "maxplayers", maxClients.GetBuffer() );
	UI_SetScriptCvar( "sv_password", password.GetBuffer() );
	if( IsTeamFortressClassicGame() )
	{
		char value[16];
		snprintf( value, sizeof( value ), "%d", (int)botAutoFill.GetCurrentValue() );
		UI_SetScriptCvar( "tfc_autofill_bots", value );
		snprintf( value, sizeof( value ), "%d", (int)botCount.GetCurrentValue() );
		UI_SetScriptCvar( "tfc_bot_count", value );
		snprintf( value, sizeof( value ), "%d", (int)botTeam.GetCurrentValue() + 1 );
		UI_SetScriptCvar( "tfc_bot_team", value );
		snprintf( value, sizeof( value ), "%d", (int)botClass.GetCurrentValue() + 1 );
		UI_SetScriptCvar( "tfc_bot_class", value );
		snprintf( value, sizeof( value ), "%d", (int)botSkill.GetCurrentValue() + 1 );
		UI_SetScriptCvar( "tfc_bot_skill", value );
	}

	EngFuncs::CvarSetValue( "sv_nat", EngFuncs::GetCvarFloat( "public" ) ? nat.bChecked : 0 );
}

void CMenuCreateGame::Reload( void )
{
	mapsListModel.Update();
}

ADD_MENU( menu_creategame, CMenuCreateGame, UI_CreateGame_Menu );
