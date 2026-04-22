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
#include "Bitmap.h"
#include "PicButton.h"
#include "Action.h"
#include "CheckBox.h"
#include "SpinControl.h"
#include "StringArrayModel.h"
#include "keydefs.h"
#include <math.h>

#define ART_BANNER "gfx/shell/head_video"

static const char *g_RenderScaleNames[] =
{
	L( "100% (Native)" ),
	L( "75%" ),
	L( "67%" ),
	L( "50%" ),
};

static const float g_RenderScaleValues[] =
{
	1.0f,
	4.0f / 3.0f,
	1.5f,
	2.0f,
};

static const char *g_MSAANames[] =
{
	L( "Off" ),
	L( "2x" ),
	L( "4x" ),
	L( "8x" ),
};

static const float g_MSAAValues[] =
{
	0.0f,
	2.0f,
	4.0f,
	8.0f,
};

static int FindNearestValueIndex( float value, const float *values, int count )
{
	int best = 0;
	float bestDelta = fabs( value - values[0] );

	for( int i = 1; i < count; ++i )
	{
		float delta = fabs( value - values[i] );
		if( delta < bestDelta )
		{
			best = i;
			bestDelta = delta;
		}
	}

	return best;
}

class CMenuPowerPCOptions : public CMenuFramework
{
public:
	CMenuPowerPCOptions() : CMenuFramework( "CMenuPowerPCOptions" ) { }

	bool KeyDown( int key ) override;

private:
	void _Init() override;
	void Reload() override;
	void SaveAndPopMenu() override;
	void Restore();
	void RestoreAndHide();

	void GetRenderScale();
	void WriteRenderScale();
	void GetMSAA();
	void WriteMSAA();

	CMenuSpinControl renderScale;
	CMenuSpinControl msaa;
	CMenuCheckBox highResolutionAssets;
	CMenuCheckBox framePacing;
	CMenuCheckBox dynamicLights;
	CMenuCheckBox shadows;
};

bool CMenuPowerPCOptions::KeyDown( int key )
{
	if( UI::Key::IsEscape( key ) )
	{
		Restore();
		Hide();
		return true;
	}

	return CMenuFramework::KeyDown( key );
}

void CMenuPowerPCOptions::GetRenderScale()
{
	renderScale.SetOriginalValue( FindNearestValueIndex( EngFuncs::GetCvarFloat( "vid_scale" ), g_RenderScaleValues, V_ARRAYSIZE( g_RenderScaleValues )) );
}

void CMenuPowerPCOptions::WriteRenderScale()
{
	EngFuncs::CvarSetValue( "vid_scale", g_RenderScaleValues[(int)renderScale.GetCurrentValue()] );
}

void CMenuPowerPCOptions::GetMSAA()
{
	msaa.SetOriginalValue( FindNearestValueIndex( EngFuncs::GetCvarFloat( "gl_msaa_samples" ), g_MSAAValues, V_ARRAYSIZE( g_MSAAValues )) );
}

void CMenuPowerPCOptions::WriteMSAA()
{
	const float v = g_MSAAValues[(int)msaa.GetCurrentValue()];

	EngFuncs::CvarSetValue( "gl_msaa_samples", v );
	EngFuncs::CvarSetValue( "gl_msaa", v > 0.0f ? 1.0f : 0.0f );
}

void CMenuPowerPCOptions::Restore()
{
	renderScale.DiscardChanges();
	msaa.DiscardChanges();
	highResolutionAssets.DiscardChanges();
	framePacing.DiscardChanges();
	dynamicLights.DiscardChanges();
	shadows.DiscardChanges();
}

void CMenuPowerPCOptions::RestoreAndHide()
{
	Restore();
	Hide();
}

void CMenuPowerPCOptions::SaveAndPopMenu()
{
	const float oldRenderScale = EngFuncs::GetCvarFloat( "vid_scale" );
	const float oldMSAA = EngFuncs::GetCvarFloat( "gl_msaa_samples" );
	const float oldHDAssets = EngFuncs::GetCvarFloat( "fs_mount_hd" );
	const float newRenderScale = g_RenderScaleValues[(int)renderScale.GetCurrentValue()];
	const float newMSAA = g_MSAAValues[(int)msaa.GetCurrentValue()];
	const bool needVidRestart = oldRenderScale != newRenderScale || oldMSAA != newMSAA;
	const bool needFSRescan = oldHDAssets != highResolutionAssets.CvarValue();

	renderScale.WriteCvar();
	msaa.WriteCvar();
	highResolutionAssets.WriteCvar();
	framePacing.WriteCvar();
	dynamicLights.WriteCvar();
	shadows.WriteCvar();

	if( needFSRescan )
		EngFuncs::ClientCmd( true, "fs_rescan\n" );

	CMenuFramework::SaveAndPopMenu();

	if( needVidRestart )
	{
		const int width = Q_max( 640, (int)EngFuncs::GetCvarFloat( "width" ));
		const int height = Q_max( 480, (int)EngFuncs::GetCvarFloat( "height" ));
		EngFuncs::ClientCmdF( true, "vid_setmode %i %i\n", width, height );
	}
}

void CMenuPowerPCOptions::_Init()
{
	static CStringArrayModel renderScaleModel( g_RenderScaleNames, V_ARRAYSIZE( g_RenderScaleNames ) );
	static CStringArrayModel msaaModel( g_MSAANames, V_ARRAYSIZE( g_MSAANames ) );

	banner.SetPicture( ART_BANNER );

	renderScale.szName = L( "Render scale" );
	renderScale.Setup( &renderScaleModel );
	renderScale.SetRect( 360, 250, 280, 32 );
	renderScale.SetCharSize( QM_SMALLFONT );
	renderScale.iFlags |= QMF_NOTIFY;
	renderScale.szStatusText = L( "Internal rendering resolution; restarts video when changed." );
	renderScale.onCvarGet = VoidCb( &CMenuPowerPCOptions::GetRenderScale );
	renderScale.onCvarWrite = VoidCb( &CMenuPowerPCOptions::WriteRenderScale );

	msaa.szName = L( "Anti-aliasing" );
	msaa.Setup( &msaaModel );
	msaa.SetRect( 360, 310, 280, 32 );
	msaa.SetCharSize( QM_SMALLFONT );
	msaa.iFlags |= QMF_NOTIFY;
	msaa.szStatusText = L( "Multisampling; restarts video when changed." );
	msaa.onCvarGet = VoidCb( &CMenuPowerPCOptions::GetMSAA );
	msaa.onCvarWrite = VoidCb( &CMenuPowerPCOptions::WriteMSAA );

	highResolutionAssets.SetNameAndStatus( L( "Use high-resolution assets" ), L( "Mount the current game's HD pack folder when available" ) );
	highResolutionAssets.SetCoord( 360, 370 );

	framePacing.SetNameAndStatus( L( "Frame pacing (glFinish)" ), L( "Can reduce stutter on some older GPUs, but may lower framerate" ) );
	framePacing.SetCoord( 360, 420 );

	dynamicLights.SetNameAndStatus( L( "Dynamic lights" ), L( "Enable dynamic lighting effects such as explosions and muzzle flashes" ) );
	dynamicLights.SetCoord( 360, 470 );

	shadows.SetNameAndStatus( L( "Simple blob shadows" ), L( "Enable projected character shadows. Cheap, but not especially pretty." ) );
	shadows.SetCoord( 360, 520 );

	AddItem( banner );
	AddButton( L( "Done" ), nullptr, PC_DONE, VoidCb( &CMenuPowerPCOptions::SaveAndPopMenu ) );
	AddButton( L( "GameUI_Cancel" ), nullptr, PC_CANCEL, VoidCb( &CMenuPowerPCOptions::RestoreAndHide ) );
	AddItem( renderScale );
	AddItem( msaa );
	AddItem( highResolutionAssets );
	AddItem( framePacing );
	AddItem( dynamicLights );
	AddItem( shadows );

	renderScale.LinkCvar( "vid_scale", CMenuEditable::CVAR_VALUE );
	msaa.LinkCvar( "gl_msaa_samples", CMenuEditable::CVAR_VALUE );
	highResolutionAssets.LinkCvar( "fs_mount_hd" );
	framePacing.LinkCvar( "gl_finish" );
	dynamicLights.LinkCvar( "r_dynamic" );
	shadows.LinkCvar( "r_shadows" );
}

void CMenuPowerPCOptions::Reload()
{
	CMenuFramework::Reload();

	bool gl_active = !strnicmp( EngFuncs::GetCvarString( "r_refdll_loaded" ), "gl", 2 );

	renderScale.UpdateCvar( true );
	msaa.UpdateCvar( true );
	highResolutionAssets.UpdateCvar( true );
	framePacing.UpdateCvar( true );
	dynamicLights.UpdateCvar( true );
	shadows.UpdateCvar( true );

	msaa.SetGrayed( !gl_active );
	msaa.SetInactive( !gl_active );

	framePacing.SetGrayed( !gl_active );
	framePacing.SetInactive( !gl_active );
}

ADD_MENU( menu_powerpcoptions, CMenuPowerPCOptions, UI_PowerPCOptions_Menu );
