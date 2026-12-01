/*
 * demo_scopeout.c - demo playback only.
 *
 * While the viewed player's weapon is in the "rechamber" state (bolt cycle
 * after a shot), force the ADS fraction towards 0 so the weapon scopes out.
 * Once the rechamber is over the demo's own aim value is used again, so the
 * normal aim-in time is not modified.  The .dm_1 file is not modified, this is applied to
 * every snapshot right after it is parsed.
 *
 * Dvars:
 *   demo_scopeOutOnRechamber  1/0   enable (default 1)
 *   demo_scopeOutTime         ms    time for the scope out (default 120)
 *   demo_rechamberWeapState   int   weaponstate value that means rechambering
 *                                   (default 6 = WEAPON_RECHAMBERING)
 */
#include "q_shared.h"
#include "qcommon.h"
#include "client.h"


static cvar_t *demo_scopeOutOnRechamber;
static cvar_t *demo_scopeOutTime;
static cvar_t *demo_rechamberWeapState;
static cvar_t *demo_scopeOutDebug;
static int lastWeapState = -1;

static float shownFrac   = 0.0f;
static int   lastServerTime = -1;

/*
 * Snapshots are delta coded against an older snapshot in cl.snapshots[].  A
 * field that did not change is NOT resent, it is inherited from that base.
 * So if we overwrite fWeaponPosFrac in the stored snapshot, the fake value is
 * inherited by following snapshots and the scope never comes back.
 * We therefore remember the demo's real value for each snapshot and undo the
 * inheritance when a snapshot is parsed.
 */
static float realFrac[32];
static int   wasModified[32];

void CL_DemoScopeOut_Register(void)
{
	demo_scopeOutDebug = Cvar_RegisterBool("demo_scopeOutDebug", qfalse, 0,
		"Print weaponstate changes and aim fraction while playing a demo");
	demo_scopeOutOnRechamber = Cvar_RegisterBool("demo_scopeOutOnRechamber", qtrue, 0,
		"In demos, scope out of ADS while the weapon is rechambering");
	demo_scopeOutTime = Cvar_RegisterInt("demo_scopeOutTime", 120, 1, 2000, 0,
		"Milliseconds for the scope out during rechamber");
	demo_rechamberWeapState = Cvar_RegisterInt("demo_rechamberWeapState", 6, 0, 64, 0,
		"weaponstate value that is treated as rechambering (6 = WEAPON_RECHAMBERING)");
}

/* call right after CL_ParseSnapshot() */
void CL_DemoScopeOut_Apply(void)
{
	playerState_t *ps = &cl.snap.ps;
	float real, step;
	int dt, idx, baseIdx;

	if (!clc.demoplaying || !demo_scopeOutOnRechamber || !demo_scopeOutOnRechamber->boolean)
		return;
	if (!cl.snap.valid)
		return;

	idx = cl.snap.messageNum & 31;
	real = ps->fWeaponPosFrac;

	/* field inherited unchanged from a base we modified -> use the base's real value */
	if (cl.snap.deltaNum >= 0) {
		baseIdx = cl.snap.deltaNum & 31;
		if (wasModified[baseIdx] &&
		    cl.snapshots[baseIdx].messageNum == cl.snap.deltaNum &&
		    real == cl.snapshots[baseIdx].ps.fWeaponPosFrac)
			real = realFrac[baseIdx];
	}

	realFrac[idx] = real;
	wasModified[idx] = 0;
	ps->fWeaponPosFrac = real;
	cl.snapshots[idx].ps.fWeaponPosFrac = real;

	dt = cl.snap.serverTime - lastServerTime;

	/* new demo, seek backwards, or first snapshot: restart from the real value */
	if (lastServerTime < 0 || dt <= 0 || dt > 1000) {
		shownFrac = real;
		lastServerTime = cl.snap.serverTime;
		return;
	}
	lastServerTime = cl.snap.serverTime;

	if (demo_scopeOutDebug && demo_scopeOutDebug->boolean && ps->weaponstate != lastWeapState) {
		Com_Printf(CON_CHANNEL_CLIENT, "scopeout: weaponstate %d -> %d  aim %.2f\n", lastWeapState, ps->weaponstate, real);
	}
	lastWeapState = ps->weaponstate;

	/* outside a rechamber, leave the demo's own aim (and aim-in time) untouched */
	if (ps->weaponstate != demo_rechamberWeapState->integer) {
		shownFrac = real;
		return;
	}

	/* during a rechamber, ease the aim down to 0 (scope out) */
	step = (float)dt / (float)demo_scopeOutTime->integer;
	shownFrac = max(shownFrac - step, 0.0f);
	if (shownFrac > real)
		shownFrac = real;

	if (shownFrac != real) {
		wasModified[idx] = 1;
		ps->fWeaponPosFrac = shownFrac;
		cl.snapshots[idx].ps.fWeaponPosFrac = shownFrac;
	}
}
