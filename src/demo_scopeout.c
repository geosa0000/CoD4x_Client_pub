/*
 * demo_scopeout.c - demo playback only.
 *
 * While the viewed player's weapon is in the "rechamber" state (bolt cycle
 * after a shot), force the ADS fraction towards 0 so the weapon scopes out,
 * then let it scope back in once the rechamber is over (if the demo player
 * is still holding aim).  The .dm_1 file is not modified, this is applied to
 * every snapshot right after it is parsed.
 *
 * Dvars:
 *   demo_scopeOutOnRechamber  1/0   enable (default 1)
 *   demo_scopeOutTime         ms    time for a full scope out/in (default 120)
 *   demo_rechamberWeapState   int   weaponstate value that means rechambering
 *                                   (default 6 = WEAPON_RECHAMBERING)
 */
#include "q_shared.h"
#include "qcommon.h"
#include "client.h"


static cvar_t *demo_scopeOutOnRechamber;
static cvar_t *demo_scopeOutTime;
static cvar_t *demo_rechamberWeapState;

static float shownFrac   = 0.0f;
static int   lastServerTime = -1;

void CL_DemoScopeOut_Register(void)
{
	demo_scopeOutOnRechamber = Cvar_RegisterBool("demo_scopeOutOnRechamber", qtrue, 0,
		"In demos, scope out of ADS while the weapon is rechambering");
	demo_scopeOutTime = Cvar_RegisterInt("demo_scopeOutTime", 120, 1, 2000, 0,
		"Milliseconds for a full scope out / scope in during rechamber");
	demo_rechamberWeapState = Cvar_RegisterInt("demo_rechamberWeapState", 6, 0, 64, 0,
		"weaponstate value that is treated as rechambering (6 = WEAPON_RECHAMBERING)");
}

/* call right after CL_ParseSnapshot() */
void CL_DemoScopeOut_Apply(void)
{
	playerState_t *ps = &cl.snap.ps;
	float real, target, step;
	int dt;

	if (!clc.demoplaying || !demo_scopeOutOnRechamber || !demo_scopeOutOnRechamber->boolean)
		return;
	if (!cl.snap.valid)
		return;

	real = ps->fWeaponPosFrac;
	dt = cl.snap.serverTime - lastServerTime;

	/* new demo, seek backwards, or first snapshot: restart from the real value */
	if (lastServerTime < 0 || dt <= 0 || dt > 1000) {
		shownFrac = real;
		lastServerTime = cl.snap.serverTime;
		return;
	}
	lastServerTime = cl.snap.serverTime;

	if (ps->weaponstate == demo_rechamberWeapState->integer)
		target = 0.0f;
	else
		target = real;

	step = (float)dt / (float)demo_scopeOutTime->integer;
	if (shownFrac < target)
		shownFrac = min(shownFrac + step, target);
	else
		shownFrac = max(shownFrac - step, target);

	/* never show more aim than the demo actually had */
	if (shownFrac > real)
		shownFrac = real;
	if (shownFrac < 0.0f)
		shownFrac = 0.0f;

	ps->fWeaponPosFrac = shownFrac;
	cl.snapshots[cl.snap.messageNum & 31].ps.fWeaponPosFrac = shownFrac;
}
