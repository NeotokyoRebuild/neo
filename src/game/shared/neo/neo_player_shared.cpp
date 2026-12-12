#include "cbase.h"
#include "neo_player_shared.h"

#include "in_buttons.h"
#include "decals.h"
#include "neo_gamerules.h"

#include "tier0/valve_minmax_off.h"
#include <tier3/tier3.h>
#include <vgui/ILocalize.h>
#include <steam/steam_api.h>
#include <system_error>
#include <charconv>
#include "tier0/valve_minmax_on.h"

#ifdef CLIENT_DLL
#include "c_neo_player.h"
#include "c_playerresource.h"
#include "ui/neo_hud_context_hint.h"
#include "vprof.h"
#define CNEO_Player C_NEO_Player
#else
#include "neo_player.h"
#endif

#ifdef GAME_DLL
#include "basetypes.h"
#include "nav_mesh.h"
#endif

#include "convar.h"
#include "neo_weapon_loadout.h"
#include "weapon_neobasecombatweapon.h"
#include "igameresources.h"
#ifdef GAME_DLL
#include "ai_basenpc.h"
#else
#include "c_ai_basenpc.h"
#endif // GAME_DLL

#include "effect_dispatch_data.h"
#ifdef GAME_DLL
#include "te_effect_dispatch.h"
#else
#include "c_te_effect_dispatch.h"
#endif // GAME_DLL

#include "bone_setup.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


#ifdef CLIENT_DLL
ConVar cl_autoreload_when_empty("cl_autoreload_when_empty", "1", FCVAR_USERINFO | FCVAR_ARCHIVE,
	"Automatically start reloading when the active weapon becomes empty.",
	true, 0.0f, true, 1.0f);
#endif

ConVar sv_neo_dev_loadout("sv_neo_dev_loadout", "0", FCVAR_CHEAT | FCVAR_REPLICATED | FCVAR_HIDDEN | FCVAR_DONTRECORD, "", true, 0.0f, true, 1.0f);

// This default value is not a typo. The OGNT ghost beacon distance is 1800 Hammer units/inches, which equals a little over 45 meters.
// Since we can represent this value exactly with floating point, it's not really a problem to store it as meters here.
ConVar sv_neo_ghost_view_distance("sv_neo_ghost_view_distance", "45.72", FCVAR_NOTIFY | FCVAR_REPLICATED, "How far can the ghost user see players in meters.");

ConVar sv_neo_ghost_delay_secs("sv_neo_ghost_delay_secs", "3.3", FCVAR_NOTIFY | FCVAR_REPLICATED,
	"The delay in seconds until the ghost shows up after pick up.", true, 0.0, false, 0.0);

ConVar sv_neo_death_animation_time("sv_neo_death_animation_time", "10", FCVAR_NOTIFY | FCVAR_REPLICATED,
	"Seconds after death before the deathcam ends. In game modes with respawns, it is also the respawn delay.", true, 0.01f, true, 60.0f);
ConVar sv_neo_death_blackout_time("sv_neo_death_blackout_time", "2", FCVAR_NOTIFY | FCVAR_REPLICATED,
	"Seconds of full blackout at the end of the deathcam. The screen fades out over the rest of sv_neo_death_animation_time.", true, 0.0f, true, 60.0f);
ConVar sv_neo_death_fadein_time("sv_neo_death_fadein_time", "2", FCVAR_NOTIFY | FCVAR_REPLICATED,
	"Seconds to fade back in from the blackout when the deathcam ends.", true, 0.0f, true, 10.0f);

ConVar sv_neo_serverside_beacons("sv_neo_serverside_beacons", "1", FCVAR_NOTIFY | FCVAR_REPLICATED,
	"Whether ghost beacons should be processed server-side.", true, false, true, true);

ConVar sv_neo_spec_replace_player_bot_enable("sv_neo_spec_replace_player_bot_enable", "1", FCVAR_REPLICATED, "Allow spectators to take over bots.", true, 0, true, 1);
ConVar sv_neo_spec_replace_player_afk_enable("sv_neo_spec_replace_player_afk_enable", "0", FCVAR_REPLICATED, "Allow spectators to take over AFK players.", true, 0, true, 1);
ConVar sv_neo_spec_replace_player_min_exp("sv_neo_spec_replace_player_min_exp",
	"0", FCVAR_REPLICATED,
	"Minimum experience allowed to takeover players ",
	true, -999, true, 999);
#ifdef GAME_DLL
ConVar sv_neo_spec_replace_player_afk_time_sec( "sv_neo_spec_replace_player_afk_time_sec",
	"180", FCVAR_NONE,
	"Seconds of inactivity before a player is considered AFK for spectator takeover.",
	true, -1, true, 999);
#endif // GAME_DLL

ConVar sv_neo_aimpunch_damping("sv_neo_aimpunch_damping", "12", FCVAR_NOTIFY | FCVAR_REPLICATED, "Aim punch damping");
ConVar sv_neo_aimpunch_spring_constant("sv_neo_aimpunch_spring_constant", "65", FCVAR_NOTIFY | FCVAR_REPLICATED, "Aim punch spring constant");
ConVar sv_neo_aimpunch_force("sv_neo_aimpunch_force", "40", FCVAR_NOTIFY | FCVAR_REPLICATED, "Aim punch force");
ConVar sv_neo_aimpunch_max("sv_neo_aimpunch_max", "2", FCVAR_NOTIFY | FCVAR_REPLICATED, "Aim punch max deflection");

bool IsAllowedToZoom(CNEOBaseCombatWeapon *pWep)
{
	if (!pWep || pWep->m_bInReload || !pWep->CanAim())
	{
		return false;
	}

	if (pWep->GetNeoWepBits() & NEO_WEP_SRS && pWep->GetIdealActivity() == ACT_VM_PULLBACK) {
		return false;
	}

	return true;
}

CBaseCombatWeapon* GetNeoWepWithBits(const CNEO_Player* player, const NEO_WEP_BITS_UNDERLYING_TYPE& neoWepBits)
{
	int nonNeoWepFoundAtIndex = -1;
	for (int i = 0; i < MAX_WEAPONS; i++)
	{
		auto pWep = player->GetWeapon(i);
		if (!pWep)
		{
			continue;
		}

		auto pNeoWep = dynamic_cast<CNEOBaseCombatWeapon*>(pWep);
		if (!pNeoWep)
		{
			nonNeoWepFoundAtIndex = i;
			continue;
		}

		if (pNeoWep->GetNeoWepBits() & neoWepBits)
		{
			return pWep;
		}
	}

	// NEO HACK (Rain): If wanted a knife, assume it's the non-CNEOBaseCombatWeapon one we found.
	// Should clean this up once all guns inherit from CNEOBaseCombatWeapon.
	if ((neoWepBits & NEO_WEP_KNIFE) && nonNeoWepFoundAtIndex != -1)
	{
		return player->GetWeapon(nonNeoWepFoundAtIndex);
	}

	return NULL;
}

#ifdef CLIENT_DLL
extern ConVar cl_neo_player_pings;
static ConVar cl_neo_player_pings_print_own("cl_neo_player_pings_print_own", "0", FCVAR_ARCHIVE,
	"Whether to print the place names of your own pings to chat.", true, false, true, true);
#else
static ConVar sv_neo_player_pings_calc_placename("sv_neo_player_pings_calc_placename", "1", 0,
	"Whether the server should calculate place names for player pings from the nav mesh (possibly expensive)", true, false, true, true);
#endif // CLIENT_DLL
void CheckPingButton(CNEO_Player* player)
{
	if (!(player->m_afButtonPressed & IN_ATTACK3) || player->m_flNextPingTime > gpGlobals->curtime)
	{
		return;
	}

	if (!NEORules() || !NEORules()->ArePingsAllowed())
	{
		return;
	}

	if (!player->IsAlive())
	{
		return;
	}

	if (!player->IsBot())
	{ // players with pings disabled can't ping
#ifdef GAME_DLL
		const bool showPlayerPings = atoi(engine->GetClientConVarValue(engine->IndexOfEdict(player->edict()), "cl_neo_player_pings"));
#else
		const bool showPlayerPings = cl_neo_player_pings.GetBool();
#endif // GAME_DLL
		if (!showPlayerPings)
		{
			return;
		}
	}

	IGameEvent* event = gameeventmanager->CreateEvent("player_ping");
	Assert(event);
	if (event)
	{
		trace_t tr;
		Vector forward;
		player->EyeVectors(&forward);
		Vector eyePosition = player->EyePosition();
		UTIL_TraceLine(eyePosition, eyePosition + forward * MAX_COORD_RANGE, MASK_VISIBLE_AND_NPCS, player, COLLISION_GROUP_NONE, &tr);

		if (Q_stristr(tr.surface.name, "SKYBOX"))
		{
			return;
		}

		event->SetInt("userid", player->GetUserID());
		event->SetInt("playerteam", player->GetTeamNumber());
		event->SetInt("pingx", tr.endpos.x);
		event->SetInt("pingy", tr.endpos.y);
		event->SetInt("pingz", tr.endpos.z);
		event->SetBool("ghosterping", player->IsCarryingGhost() || player->m_iNeoClass == NEO_CLASS_VIP);
		event->SetBool("server", player->IsServer());
#ifdef GAME_DLL
		if (sv_neo_player_pings_calc_placename.GetBool() && TheNavMesh)
		{
			constexpr auto fnGetNearbyNavArea =
				[](const Vector& pingPos, const float maxDist, const bool requireAreaBeNamed)->CNavArea* {
					Assert(TheNavMesh);
					constexpr auto ignoreNamelessPlaces = [](const CNavArea* area)->bool {
						return !area || !TheNavMesh->PlaceToName(area->GetPlace());
						};
					return TheNavMesh->GetNearestNavArea(pingPos, true, maxDist, false, false, TEAM_ANY,
						requireAreaBeNamed
						? static_cast<bool(*)(const CNavArea*)>(ignoreNamelessPlaces)
						: nullptr);
				};

			constexpr float maxPingAreaDist = 1024;
			constexpr float maxMissedPingAreaDist = maxPingAreaDist * 4;
			static_assert(maxPingAreaDist < maxMissedPingAreaDist);
			static_assert(IN_BETWEEN_EQ(0, maxPingAreaDist, COORD_EXTENT));
			static_assert(IN_BETWEEN_EQ(0, maxMissedPingAreaDist, COORD_EXTENT));
			const auto actualNavAreaOfPing = fnGetNearbyNavArea(tr.endpos, maxPingAreaDist, false);
			const auto nearestNamedNavAreaOfPing = !actualNavAreaOfPing ? nullptr : fnGetNearbyNavArea(tr.endpos, maxMissedPingAreaDist, true);

			if (actualNavAreaOfPing && nearestNamedNavAreaOfPing)
			{
				const bool pingPlaceNameIsExact = (actualNavAreaOfPing == nearestNamedNavAreaOfPing);
				event->SetBool("place_exact", pingPlaceNameIsExact);

				const char* placeName = TheNavMesh->PlaceToName(nearestNamedNavAreaOfPing->GetPlace());
				event->SetString("place_name", placeName);
			}
		}
		gameeventmanager->FireEvent(event);
#else
		gameeventmanager->FireEventClientSide(event);
#endif // GAME_DLL
		constexpr float NEO_PING_DELAY = 2.f;
		if ((gpGlobals->curtime - player->m_flNextPingTime) < NEO_PING_DELAY)
		{ // NEO TODO (Adam) fix for pings placed during the first NEO_PING_DELAY seconds of the server's life?
			player->m_flNextPingTime = gpGlobals->curtime + NEO_PING_DELAY;
		}
		else
		{
			player->m_flNextPingTime = gpGlobals->curtime;
		}

		UpdatePingCommands(player, tr.endpos);
	}
}

ConVar sv_neo_bot_cmdr_enable("sv_neo_bot_cmdr_enable", "1",
	FCVAR_REPLICATED | FCVAR_ARCHIVE, "Allow bots to follow you after you press use on them", true, 0, true, 1);

#ifdef GAME_DLL
static ConVar sv_neo_bot_cmdr_stop_distance_sq_max("sv_neo_bot_cmdr_stop_distance_sq_max", "50000",
	FCVAR_CHEAT, "Maximum distance bot following gap interval can be set by player pings", true, 5000, true, 500000);
static ConVar sv_neo_bot_cmdr_ping_ignore_delay_min_sec("sv_neo_bot_cmdr_ping_ignore_delay_min_sec", "3",
	FCVAR_CHEAT, "Minimum time bots ignore pings for new waypoint settings", true, 0, true, 1000);
#endif // GAME_DLL

void UpdatePingCommands(CNEO_Player* player, const Vector& pingPos)
{
#ifdef GAME_DLL
	if (sv_neo_bot_cmdr_enable.GetBool())
	{
		player->m_vLastPingByStar.GetForModify(player->GetStar()) = pingPos;
		float distSqrToPing = player->GetAbsOrigin().DistToSqr(pingPos);
		if (distSqrToPing < sv_neo_bot_cmdr_stop_distance_sq_max.GetFloat())
		{
			// If pinging close to self, calibrate follow distance of commanded bots based on distance to ping
			float minFollowDistanceSq = 0.0f;
			sv_neo_bot_cmdr_stop_distance_sq_max.GetMin(minFollowDistanceSq);
			player->m_flBotDynamicFollowDistanceSq = Clamp(distSqrToPing, minFollowDistanceSq, sv_neo_bot_cmdr_stop_distance_sq_max.GetFloat());
		}
		else
		{
			player->m_flBotDynamicFollowDistanceSq = 0.0f;
		}

		player->m_tBotPlayerPingCooldown.Start(sv_neo_bot_cmdr_ping_ignore_delay_min_sec.GetFloat());
	}
#endif
}

void KillerLineStr(char* killByLine, const int killByLineMax,
	CNEO_Player* neoAttacker, const CNEO_Player* neoVictim, const char* killedWith)
{
	const char* dmgerName = neoAttacker->GetNeoPlayerName();
	const char* dmgerClass = GetNeoClassName(neoAttacker->GetClass());
	const int dmgerHP = neoAttacker->GetHealth();
	const float distance = METERS_PER_INCH * neoAttacker->GetAbsOrigin().DistTo(neoVictim->GetAbsOrigin());

	memset(killByLine, 0, killByLineMax);
	Q_snprintf(killByLine, killByLineMax, "Killed by: %s [%s | %d hp] with %s at %.0f m\n",
		dmgerName, dmgerClass, dmgerHP, killedWith, distance);
}

[[nodiscard]] auto StrToInt(std::string_view strView) -> std::optional<int>
{
	int value{};
	if (std::from_chars(strView.data(), strView.data() + strView.size(), value).ec == std::errc{})
	{
		return value;
	}
	return std::nullopt;
}

[[nodiscard]] int NeoAimFOV(const int fovDef, CBaseCombatWeapon *wep)
{
	static constexpr float FOV_AIM_OFFSET_FALLBACK = 30.0f;
	auto *neoWep = dynamic_cast<CNEOBaseCombatWeapon *>(wep);
	return (neoWep) ? neoWep->GetNEOWpnData().iAimFOV : fovDef - FOV_AIM_OFFSET_FALLBACK;
}

#ifdef CLIENT_DLL
void DMClSortedPlayers(PlayerXPInfo (*pPlayersOrder)[MAX_PLAYERS + 1], int *piTotalPlayers)
{
	int iTotalPlayers = 0;

	// First pass: Find all scores of all players
	for (int i = 0; i < (MAX_PLAYERS + 1); i++)
	{
		if (g_PR->IsConnected(i))
		{
			const int playerTeam = g_PR->GetTeam(i);
			if (playerTeam == TEAM_JINRAI || playerTeam == TEAM_NSF)
			{
				(*pPlayersOrder)[iTotalPlayers++] = PlayerXPInfo{
					.idx = i,
					.xp = g_PR->GetXP(i),
					.deaths = g_PR->GetDeaths(i),
				};
			}
		}
	}

	V_qsort_s(*pPlayersOrder, iTotalPlayers, sizeof(PlayerXPInfo),
			  []([[maybe_unused]] void *vpCtx, const void *vpLeft, const void *vpRight) -> int {
		auto *pLeft = static_cast<const PlayerXPInfo *>(vpLeft);
		auto *pRight = static_cast<const PlayerXPInfo *>(vpRight);
		if (pRight->xp == pLeft->xp)
		{
			// More deaths = lower
			return pLeft->deaths - pRight->deaths;
		}
		// More XP = higher
		return pRight->xp - pLeft->xp;
	}, nullptr);

	*piTotalPlayers = iTotalPlayers;
}
#endif

bool GetClNeoDisplayName(wchar_t (&pWszDisplayName)[NEO_MAX_DISPLAYNAME],
						 const wchar_t (&wszNeoName)[MAX_PLAYER_NAME_LENGTH],
						 const wchar_t (&wszNeoClantag)[NEO_MAX_CLANTAG_LENGTH],
						 const EClNeoDisplayNameFlag flags)
{
	const bool bShowSteamNick = (flags & CL_NEODISPLAYNAME_FLAG_ONLYSTEAMNICK) || wszNeoName[0] == '\0';
	wchar_t wszDisplayName[MAX_PLAYER_NAME_LENGTH + 1] = {};
	if (bShowSteamNick)
	{
		g_pVGuiLocalize->ConvertANSIToUnicode(steamapicontext->SteamFriends()->GetPersonaName(),
											  wszDisplayName, sizeof(wszDisplayName));
	}
	else
	{
		V_wcscpy_safe(wszDisplayName, wszNeoName);
	}

	if (wszNeoClantag[0] != L'\0')
	{
		V_swprintf_safe(pWszDisplayName, L"[%ls] %ls", wszNeoClantag, wszDisplayName);
	}
	else
	{
		V_wcscpy_safe(pWszDisplayName, wszDisplayName);
	}

	if (flags & CL_NEODISPLAYNAME_FLAG_CHECK)
	{
		// Double it so we can check for overflow
		char szNeoName[2 * MAX_PLAYER_NAME_LENGTH];
		const int iSzNeoNameSize = g_pVGuiLocalize->ConvertUnicodeToANSI(wszNeoName, szNeoName, sizeof(szNeoName));
		if (iSzNeoNameSize > MAX_PLAYER_NAME_LENGTH)
		{
			return false;
		}

		char szNeoClantag[2 * NEO_MAX_CLANTAG_LENGTH];
		const int iSzNeoClantagSize = g_pVGuiLocalize->ConvertUnicodeToANSI(wszNeoClantag, szNeoClantag, sizeof(szNeoClantag));
		if (iSzNeoClantagSize > NEO_MAX_CLANTAG_LENGTH)
		{
			return false;
		}
	}

	return true;
}

bool GetClNeoDisplayName(wchar_t (&pWszDisplayName)[NEO_MAX_DISPLAYNAME],
						 const char *pSzNeoName,
						 const char *pSzNeoClantag,
						 const EClNeoDisplayNameFlag flags)
{
	wchar_t wszNeoName[MAX_PLAYER_NAME_LENGTH];
	wchar_t wszNeoClantag[NEO_MAX_CLANTAG_LENGTH];
	g_pVGuiLocalize->ConvertANSIToUnicode(pSzNeoName, wszNeoName, sizeof(wszNeoName));
	g_pVGuiLocalize->ConvertANSIToUnicode(pSzNeoClantag, wszNeoClantag, sizeof(wszNeoClantag));
	return GetClNeoDisplayName(pWszDisplayName, wszNeoName, wszNeoClantag, flags);
}

namespace
{
	// Footstep tuning. Fractions are of the player's run speed with the weapon's weight speed modifier applied

	// Crouching, walking and aiming are silent until moving faster than this. Anything above it is a sprint, a slide or a push
	constexpr float FS_SILENT_HEADROOM = 0.10f;
	constexpr float FS_SILENT_SPEED_FRACTION = float(NEO_CROUCH_WALK_MODIFIER) * (1.f + FS_SILENT_HEADROOM); // 0.825
	static_assert(FS_SILENT_SPEED_FRACTION < 1.f, "Running must never be silent");
	static_assert(FS_SILENT_SPEED_FRACTION > NEO_AIM_MODIFIER, "Aiming must be silent");

	// Turning or switching movement keys raises ground speed above the mode's speed for as long as the direction keeps
	// changing, up to about 1.54 times crouching speed at 300 degrees per second. Anything faster is a sprint, a slide or a push
	constexpr float FS_TURN_MAX_SPEED_FRACTION = float(NEO_CROUCH_WALK_MODIFIER) * 1.55f; // 1.1625
	static_assert(FS_TURN_MAX_SPEED_FRACTION > FS_SILENT_SPEED_FRACTION, "The turn cap must sit above the silent limit");
	static_assert(FS_TURN_MAX_SPEED_FRACTION < NEO_MIN_SPRINT_MODIFIER, "A sprint at full speed must never be silent");
}

bool CNEO_Player::IsMakingFootstepSounds(float* pVelRun, float* pSpeed, int* pLadder) const
{
	// UpdateStepSound reads the out parameters even for a silent step, so they are written before any early return
	const Vector& absVel = GetAbsVelocity();
	const float speed = absVel.Length();
	if (pSpeed) *pSpeed = speed;
	const bool isOnLadder = (GetMoveType() == MOVETYPE_LADDER);
	if (pLadder) *pLadder = isOnLadder;

	float velwalk, velrun;
	GetStepSoundVelocities(&velwalk, &velrun);
	if (pVelRun) *pVelRun = velrun;

	// Dead players make no footsteps. Other clients keep the speed a player died with until that player is an observer
	if (m_lifeState != LIFE_ALIVE)
		return false;

	if (GetFlags() & (FL_FROZEN|FL_ATCONTROLS))
		return false;

	if (GetNeoFlags() & NEO_FL_FREEZETIME)
		return false;

	if (GetMoveType() == MOVETYPE_NOCLIP || GetMoveType() == MOVETYPE_OBSERVER)
		return false;

	extern ConVar sv_footsteps;
	if (!sv_footsteps.GetFloat())
		return false;

	const float groundspeed = absVel.AsVector2D().Length();
	bool onground = (GetFlags() & FL_ONGROUND);
	bool movingalongground = (groundspeed > 0.0001f);
	// Below this nothing plays, on a ladder or off. It catches drift that is not movement at all, such as being
	// nudged, and sits just under the 55 u/s floor on max speed so no movement mode is ever filtered here.
	// Whether crouching, walking or aiming is silent is decided below
	constexpr float FS_MIN_STEP_SPEED = 50.f;
	const bool moving_fast_enough = speed >= FS_MIN_STEP_SPEED;

	// To hear step sounds you must be either on a ladder or moving along the ground AND
	// You must be moving fast enough
	if (!moving_fast_enough || !(isOnLadder || (onground && movingalongground)))
		return false;

	// Landing from a jump or a drop makes a footstep whatever the posture, see UpdateFootstepLanding
	if (m_bFootstepLanding)
		return true;

	// A ladder has no ground entity, so crouching takes effect at once, but ground speed is near zero while climbing
	if (IsInSilentMoveMode() && !isOnLadder)
	{
		// Ground speed is the horizontal part of velocity. Full speed would differ by client: other clients rebuild a
		// remote player's velocity from origin changes, and stairs move the origin up a step at a time, so they see a
		// vertical spike the local player never does. Ground speed is the same everywhere, so every client agrees
		const float flNormSpeed = GetNormSpeed_WithActiveWepEncumberment();
		if (groundspeed <= flNormSpeed * FS_SILENT_SPEED_FRACTION)
		{
			return false;
		}
		// Turning or switching movement keys goes over the limit without covering ground any faster, so the average
		// stays under it. Wiggle-walking, slides and pushes do cover ground faster. Sprinting stays audible
		if (!m_fIsSprinting && groundspeed <= flNormSpeed * FS_TURN_MAX_SPEED_FRACTION &&
			m_vecFootstepAvgVelocity.Length2D() <= flNormSpeed * FS_SILENT_SPEED_FRACTION)
		{
			return false;
		}
	}

	return true;
}

// Crouching speed and walking speed are the same, so crouching, walking and aiming share one silent limit.
// Crouch counts once the crouch animation ends
bool CNEO_Player::IsInSilentMoveMode() const
{
	return GetSilentMoveKeys(false) != 0;
}

// The same modes as a key mask. Crouch counts from the key press (FL_ANIMDUCKING, see CGameMovement::Duck) or once the
// crouch animation ends (FL_DUCKING); walking and aiming take effect at once either way
int CNEO_Player::GetSilentMoveKeys(bool bCrouchFromPress) const
{
	return ((GetFlags() & (bCrouchFromPress ? FL_ANIMDUCKING : FL_DUCKING)) ? NEO_FS_SILENT_MOVE_KEY_CROUCH : 0) |
		(IsWalking() ? NEO_FS_SILENT_MOVE_KEY_WALK : 0) |
		(IsInAim() ? NEO_FS_SILENT_MOVE_KEY_AIM : 0);
}

// Starts a timestamp the first time a condition holds and clears it when it stops
static void TrackSince(float &flSince, bool bActive, float flNow)
{
	if (!bActive)
	{
		flSince = -1.f;
	}
	else if (flSince < 0.f)
	{
		flSince = flNow;
	}
}

// The SDK picks the loud step volume by speed, with limits tuned for its slow crouch that every NEO crouch exceeds.
// Pick it by intent instead: only sprinting is loud. The SDK's crouched volume reduction still applies on top
bool CNEO_Player::IsLoudFootstep() const
{
	return m_fIsSprinting;
}

// The SDK's soft or loud step volume for a surface, before crouched steps are scaled by NEO_FS_CROUCH_VOLUME_SCALE
float CNEO_Player::GetSurfaceStepVolume(const surfacedata_t *psurface, bool bLoud) const
{
	switch (psurface->game.material)
	{
	case CHAR_TEX_DIRT:
		return bLoud ? 0.55f : 0.25f;
	case CHAR_TEX_VENT:
		return bLoud ? 0.7f : 0.4f;
	default: // Concrete, metal, grate, tile and slosh
		return bLoud ? 0.5f : 0.2f;
	}
}

// Marks a landing after a jump or a drop. The mark lasts until the next step decision: after a jump the step timer
// has run out in the air, so that is the landing tick; after a short drop it is the first step due
void CNEO_Player::UpdateFootstepLanding()
{
	// Shorter than this is a stair edge or a bump, not a drop
	constexpr float FS_LANDING_MIN_AIR_TIME = 0.1f;

	const float flNow = gpGlobals->curtime;
	const bool bInAir = !IsOnFootstepGround();
	if (!bInAir && m_flFootstepAirTime >= 0.f && flNow - m_flFootstepAirTime >= FS_LANDING_MIN_AIR_TIME)
	{
		m_bFootstepLanding = true;
	}
	TrackSince(m_flFootstepAirTime, bInAir, flNow);
}

void CNEO_Player::OnFootstepDecided()
{
	m_bFootstepLanding = false;
}

// Acceleration builds toward a new direction faster than friction removes the old one, so turning or switching
// movement keys raises ground speed. The velocity keeps rotating meanwhile, so its average stays under the mode's speed
void CNEO_Player::UpdateFootstepAverageVelocity()
{
	// About one step interval. Shorter lets the bump at the start of a fast turn through, longer lets a wiggle
	// hide behind a gentle bend
	constexpr float FS_AVG_VELOCITY_TIME = 0.4f;
	static_assert(FS_AVG_VELOCITY_TIME > 0.f, "The average divides by its time");

	// Ground velocity, for the same reason IsMakingFootstepSounds compares ground speed. frametime is the tick for
	// the local player and the server, and the frame for other players
	Vector vecGroundVelocity = GetAbsVelocity();
	vecGroundVelocity.z = 0.f;
	const float flBlend = Min(gpGlobals->frametime / FS_AVG_VELOCITY_TIME, 1.f);
	m_vecFootstepAvgVelocity += (vecGroundVelocity - m_vecFootstepAvgVelocity) * flBlend;
}

// On the ground and not climbing. A ladder has no ground entity, and its steps are always audible
bool CNEO_Player::IsOnFootstepGround() const
{
	return (GetFlags() & FL_ONGROUND) && GetMoveType() != MOVETYPE_LADDER;
}

// A step is armed or already held back
bool CNEO_Player::IsHeldStepPending() const
{
	return m_iHeldStep == NEO_FS_HELD_ARMED || m_iHeldStep == NEO_FS_HELD_HELD;
}

// Crouch only counts once the crouch animation ends, so without this one running step plays after pressing crouch.
// Releasing early gives the step back, so tapping crouch, walk or aim can delay a step but never skip one.
void CNEO_Player::UpdateHeldStep(bool bLoud, surfacedata_t *psurface, const Vector &vecOrigin)
{
	// Time to slow down under the silent limit after crouching, walking or aiming takes effect
	constexpr float FS_HELD_STEP_SETTLE_TIME = 0.1f;

	// Each key arms from its own press, as pressing crouch while still aiming keeps run speed through the crouch animation
	const int nKeysDown = GetSilentMoveKeys(true);
	const int nPressed = nKeysDown & ~m_nHeldStepKeysDown;
	m_nHeldStepKeysDown = nKeysDown;

	// The held step only settles or plays on the ground. A jump lands with its own sound and restarts the step cadence,
	// and a ladder has every step audible, so a step held across either would swallow the steps that follow
	if (!IsAlive() || !IsOnFootstepGround())
	{
		m_iHeldStep = NEO_FS_HELD_NONE;
		m_nHeldStepArmedKeys = 0;
		return;
	}

	const float flNow = gpGlobals->curtime;
	// Letting go of a key that armed the step is the release. A step that is still held plays now: holding it back
	// delayed it, releasing early means the player never settled, so it was never earned. A step that was already
	// dropped plays only if the release came soon enough and no other silent mode is still held, so going from
	// crouch to walk is not a tap
	if (m_iHeldStep != NEO_FS_HELD_NONE && (m_nHeldStepArmedKeys & ~nKeysDown))
	{
		const bool bStillQuiet = (GetSilentMoveKeys(false) & nKeysDown) != 0;
		if (m_iHeldStep == NEO_FS_HELD_HELD ||
			(m_iHeldStep == NEO_FS_HELD_DROPPED && !bStillQuiet && flNow - m_flHeldStepDropTime <= m_flHeldStepWindow))
		{
			PlayHeldStep(psurface, vecOrigin);
		}
		m_iHeldStep = NEO_FS_HELD_NONE;
		m_nHeldStepArmedKeys = 0;
	}

	// Already crouched: walking or aiming does not raise the threshold, so there is no step to hold
	if (nPressed && !(GetFlags() & FL_DUCKING))
	{
		if (IsHeldStepPending())
		{
			m_nHeldStepArmedKeys |= nPressed;
		}
		else
		{
			m_iHeldStep = NEO_FS_HELD_ARMED;
			m_nHeldStepArmedKeys = nPressed;
			m_flHeldStepQuietTime = -1.f;
		}
	}

	if (IsHeldStepPending())
	{
		// Has a mode the player pressed taken effect yet. It must be one that armed the step, not any silent mode the
		// player was already in: pressing crouch while aiming, the aim is already silent but the crouch only counts
		// once its animation ends. Until then the player is still at run speed, and the step that would play is the
		// accidental running step this hold exists to stop
		const bool bArmedModeActive = (m_nHeldStepArmedKeys & GetSilentMoveKeys(false)) != 0;
		TrackSince(m_flHeldStepQuietTime, bArmedModeActive, flNow);

		if (bArmedModeActive)
		{
			if (!bLoud)
			{
				// Settled into a silent crouch, walk or aim
				if (m_iHeldStep == NEO_FS_HELD_HELD)
				{
					m_iHeldStep = NEO_FS_HELD_DROPPED;
					m_flHeldStepDropTime = flNow;
				}
				else
				{
					m_iHeldStep = NEO_FS_HELD_NONE;
				}
			}
			else if (flNow - m_flHeldStepQuietTime >= FS_HELD_STEP_SETTLE_TIME)
			{
				// Still loud after crouching, walking or aiming took effect, such as a slide, a push or a crouch sprint
				if (m_iHeldStep == NEO_FS_HELD_HELD)
				{
					PlayHeldStep(psurface, vecOrigin);
				}
				m_iHeldStep = NEO_FS_HELD_NONE;
			}
		}
	}
	else if (m_iHeldStep == NEO_FS_HELD_DROPPED && flNow - m_flHeldStepDropTime > m_flHeldStepWindow)
	{
		m_iHeldStep = NEO_FS_HELD_NONE;
	}
}

// Returns true if this audible step is held back instead of played
bool CNEO_Player::HoldStep(surfacedata_t *psurface, const Vector &vecOrigin)
{
	if (!IsHeldStepPending())
	{
		return false;
	}

	if (m_iHeldStep == NEO_FS_HELD_HELD)
	{
		// Crouching or walking took effect and speed is still dropping, so keep waiting on the same step
		if (m_flHeldStepQuietTime >= 0.f)
		{
			return true;
		}

		// Another step before crouching takes effect: the earlier one plays and this one waits, so no step is skipped
		PlayHeldStep(psurface, vecOrigin);
	}

	m_iHeldStep = NEO_FS_HELD_HELD;
	// Releasing within one step interval of dropping the step still plays it
	m_flHeldStepWindow = m_flStepSoundTime * 0.001f;
	return true;
}

void CNEO_Player::PlayHeldStep(surfacedata_t *psurface, const Vector &vecOrigin)
{
	// Only reached on the ground, where the surface was just traced; without one there is no step to play
	if (!psurface)
	{
		return;
	}
	// The volume for how the player moves now, not when the step was held: crouching, sprinting or releasing aim since
	// then changes it, and the listener hears the step with the player as they are
	float flVolume = GetSurfaceStepVolume(psurface, IsLoudFootstep());
	if (GetFlags() & FL_DUCKING)
	{
		flVolume *= NEO_FS_CROUCH_VOLUME_SCALE;
	}
	Vector vecFeet = vecOrigin;
	PlayStepSound(vecFeet, psurface, flVolume, false);

	// Keep the next step off the top of this one without restarting the step cadence,
	// as a full interval here lets tapping crouch push every step back and skip half of them
	constexpr float FS_HELD_STEP_MIN_GAP_MS = 100.f;
	m_flStepSoundTime = Max(m_flStepSoundTime, FS_HELD_STEP_MIN_GAP_MS);
}

int GetRank(const int xp)
{
	int iRank = NEO_RANK_RANKLESS_DOG;
	if (xp < XP_PRIVATE)
	{
		iRank = NEO_RANK_RANKLESS_DOG;
	}
	else if (xp < XP_CORPORAL)
	{
		iRank = NEO_RANK_PRIVATE;
	}
	else if (xp < XP_SERGEANT)
	{
		iRank = NEO_RANK_CORPORAL;
	}
	else if (xp < XP_LIEUTENANT)
	{
		iRank = NEO_RANK_SERGEANT;
	}
	else
	{
		iRank = NEO_RANK_LIEUTENANT;
	}
	return iRank + 1;
}

static constexpr const SZWSZTexts RANK_NAME_LONG[] = {
	SZWSZ_INIT("Rankless Dog"),
	SZWSZ_INIT("Private"),
	SZWSZ_INIT("Corporal"),
	SZWSZ_INIT("Sergeant"),
	SZWSZ_INIT("Lieutenant"),
};
static constexpr const SZWSZTexts RANK_NAME_SHORT[] = {
	SZWSZ_INIT("Dog"),
	SZWSZ_INIT("Pvt"),
	SZWSZ_INIT("Cpl"),
	SZWSZ_INIT("Sgt"),
	SZWSZ_INIT("Lt"),
};
static_assert(ARRAYSIZE(RANK_NAME_LONG) == ARRAYSIZE(RANK_NAME_SHORT));

static const SZWSZTexts &GetRankNameBase(const int xp, const bool shortened)
{
	static const SZWSZTexts EMPTY{"", L""};
	const int iRank = GetRank(xp);
	if (IN_BETWEEN_AR(0, iRank, ARRAYSIZE(RANK_NAME_LONG)))
	{
		return (shortened ? RANK_NAME_SHORT : RANK_NAME_LONG)[iRank];
	}
	return EMPTY;
}

const char *GetRankName(const int xp, const bool shortened)
{
	return GetRankNameBase(xp, shortened).szStr;
}

const wchar_t *GetRankNameW(const int xp, const bool shortened)
{
	return GetRankNameBase(xp, shortened).wszStr;
}

void CNEO_Player::CheckAimButtons()
{
	if (auto *pNeoWep = static_cast<CNEOBaseCombatWeapon *>(GetActiveWeapon()))
	{
		if (IsSprinting() || !IsAllowedToZoom(pNeoWep))
		{
			Weapon_SetZoom(false);
		}
		else if (m_nButtons & IN_ZOOM)
		{
			Weapon_SetZoom(true);
		}
		else if (m_afButtonReleased & IN_ZOOM)
		{
			Weapon_SetZoom(false);
		}
		else if (m_afButtonPressed & IN_AIM)
		{
			Weapon_SetZoom(!IsInAim());
		}
	}
	else
	{
	    Weapon_SetZoom(false);
	}
}

void CNEO_Player::Splash()
{
	CEffectData data;
	data.m_fFlags = 0;
	data.m_vOrigin = GetAbsOrigin();
	data.m_vNormal = Vector(0,0,1);
	data.m_vAngles = QAngle( 0, 0, 0 );
	
	if ( GetWaterType() & CONTENTS_SLIME )
	{
		data.m_fFlags |= FX_WATER_IN_SLIME;
	}
	
#ifdef GAME_DLL
	CPASFilter filter( data.m_vOrigin );
#else
	CLocalPlayerFilter filter;
#endif // GAME_DLL

	float flSpeedSqr = GetAbsVelocity().LengthSqr();
	constexpr int SPLASH_SPEED_THRESHOLD = 300;
	if ( flSpeedSqr < SPLASH_SPEED_THRESHOLD * SPLASH_SPEED_THRESHOLD )
	{
		data.m_flScale = random->RandomFloat( 10, 12 );
		DispatchEffect( "waterripple", data, filter );
	}
	else
	{
		data.m_flScale = random->RandomFloat( 6, 8 );
		DispatchEffect( "playersplash", data, filter );
	}
}

bool CNEO_Player::IsAFK() const
{
#ifdef GAME_DLL
	const int iAfkTime = sv_neo_spec_replace_player_afk_time_sec.GetInt();
	return iAfkTime >= 0 && gpGlobals->curtime - m_flLastInputTime > iAfkTime;
#else
	return GameResources()->IsAfk(entindex());
#endif // GAME_DLL
}

bool CNEO_Player::IsFakePlayer() const
{
#ifdef GAME_DLL
	return IsBot();
#else
	return GameResources()->IsFakePlayer(entindex());
#endif // GAME_DLL
}

bool CNEO_Player::ValidTakeoverTargetFor(CNEO_Player *pPlayerTakingOver)
{
	return pPlayerTakingOver && pPlayerTakingOver->IsObserver() && !pPlayerTakingOver->IsAlive()
		&& NEORules()->GetRoundStatus() != PostRound
		&& pPlayerTakingOver->m_iXP >= sv_neo_spec_replace_player_min_exp.GetInt()
		&& IsAlive()
		&& InSameTeam(pPlayerTakingOver) && NEORules()->IsTeamplay()
		&& ((sv_neo_spec_replace_player_bot_enable.GetBool() && IsFakePlayer()) ||
			(sv_neo_spec_replace_player_afk_enable.GetBool() && IsAFK()));
}

#ifdef CLIENT_DLL
ConVar cl_neo_hud_context_hint_show_adjacent_interactable_objects("cl_neo_hud_context_hint_show_adjacent_interactable_objects", "1", FCVAR_ARCHIVE, "Show adjacent interactable objects", true, 0.f, true, 1.f);
#endif // CLIENT_DLL
extern ConVar sv_debug_player_use;

Vector GetUseTargetPos(CBaseEntity *pEntity)
{
	if (!pEntity->IsBaseCombatWeapon())
	{
		return pEntity->CollisionProp()->WorldSpaceCenter();
	}

	// Position by mass center
	const vcollide_t *pCollide = modelinfo->GetVCollide(pEntity->GetModelIndex());
	if (!pCollide || pCollide->solidCount < 1)
	{
		return pEntity->CollisionProp()->WorldSpaceCenter();
	}

	Vector massCenterLocal;
	physcollision->CollideGetMassCenter(pCollide->solids[0], &massCenterLocal);

	Vector massCenterWorld;
	VectorTransform(massCenterLocal, pEntity->EntityToWorldTransform(), massCenterWorld);
	return massCenterWorld;
}

CBaseEntity *CNEO_Player::FindUseEntity()
{
	Vector forward;
	EyeVectors( &forward, nullptr, nullptr );

	trace_t tr;
	// Search for objects in a sphere (tests for entities that are not solid, yet still useable)
	Vector searchCenter = EyePosition();

	// NOTE: Some debris objects are useable too, so hit those as well
	// A button, etc. can be made out of clip brushes, make sure it's +useable via a traceline, too.
	int useableContents = MASK_SOLID | CONTENTS_DEBRIS | CONTENTS_PLAYERCLIP;

#ifndef CLIENT_DLL
	CBaseEntity *pFoundByTrace = nullptr;
#endif

	// UNDONE: Might be faster to just fold this range into the sphere query
	CBaseEntity *pObject = nullptr;

	float nearestDot = -1;

	// try the hit entity if there is one, or the ground entity if there isn't.
	CBaseEntity *pNearest = nullptr;

#ifdef CLIENT_DLL
	bool addUseItemsToUseItemsList = cl_neo_hud_context_hint_show_adjacent_interactable_objects.GetBool();
#endif // CLIENT_DLL
	{
		UTIL_TraceLine( searchCenter, searchCenter + forward * 1024, useableContents, this, COLLISION_GROUP_NONE, &tr );
		pObject = tr.m_pEnt;

#ifndef CLIENT_DLL
		pFoundByTrace = pObject;
#endif
		bool bUsable = IsUseableEntity(pObject, 0);
		while ( pObject && !bUsable && pObject->GetMoveParent() )
		{
			pObject = pObject->GetMoveParent();
			bUsable = IsUseableEntity(pObject, 0);
		}

		if ( bUsable && pObject && !pObject->IsBaseCombatWeapon() )
		{
			Vector delta = tr.endpos - tr.startpos;
			float centerZ = CollisionProp()->WorldSpaceCenter().z;
			delta.z = IntervalDistance( tr.endpos.z, centerZ + CollisionProp()->OBBMins().z, centerZ + CollisionProp()->OBBMaxs().z );
			float dist = delta.LengthSqr();
			if ( dist < (PLAYER_USE_RADIUS * PLAYER_USE_RADIUS) )
			{
#ifndef CLIENT_DLL
				if ( sv_debug_player_use.GetBool() )
				{
					NDebugOverlay::Line( searchCenter, tr.endpos, 0, 255, 0, true, 30 );
					NDebugOverlay::Cross3D( tr.endpos, 16, 0, 255, 0, true, 30 );
				}

				if ( pObject->MyNPCPointer() && pObject->MyNPCPointer()->IsPlayerAlly( this ) )
				{
					// If about to select an NPC, do a more thorough check to ensure
					// that we're selecting the right one from a group.
					pObject = DoubleCheckUseNPC( pObject, searchCenter, forward );
				}
#endif
				if ( sv_debug_player_use.GetBool() )
				{
					Msg( "Trace using: %s\n", pObject ? pObject->GetDebugName() : "no usable entity found" );
				}

				pNearest = pObject;
				
				// if there is an entity directly under the cursor just return it now
				if (pObject)
				{
#ifdef CLIENT_DLL
					// Client side do the sphere query anyway to show adjacent items
					if (addUseItemsToUseItemsList)
						nearestDot = 0.f;
					else
#endif // CLIENT_DLL
					return pObject;
				}
			}
		}
	}

	// check ground entity first
	// if you've got a useable ground entity, then shrink the cone of this search to 45 degrees
	// otherwise, search out in a 90 degree cone (hemisphere)
	if ( GetGroundEntity() && IsUseableEntity(GetGroundEntity(), FCAP_USE_ONGROUND) )
	{
		pNearest = GetGroundEntity();
	}
	if ( pNearest )
	{
		// estimate nearest object by distance from the view vector
		nearestDot = DotProduct((GetUseTargetPos(pNearest) - searchCenter).Normalized(), forward);
		if ( sv_debug_player_use.GetBool() )
		{
			Vector point;
			pNearest->CollisionProp()->CalcNearestPoint( searchCenter, &point );
			Msg("Trace found %s, dist %.2f\n", pNearest->GetClassname(), CalcDistanceToLine( point, searchCenter, forward ) );
		}
	}

#ifdef CLIENT_DLL
	int useEntityListIndex = 0;
	ClearUseEntityListEntry();
#endif // CLIENT_DLL
	for ( CEntitySphereQuery sphere( searchCenter, PLAYER_USE_RADIUS ); ( pObject = sphere.GetCurrentEntity() ) != nullptr; sphere.NextEntity() )
	{
		if ( !pObject )
			continue;

		// Weapons have very inflated trigger bounds which, if any part of is in the search sphere, get added to the query. This prevents weapons from being picked up from very far away
		if (pObject->IsBaseCombatWeapon() && pObject->CollisionProp()->CalcDistanceFromPoint(searchCenter) > PLAYER_USE_RADIUS)
			continue;

#ifdef CLIENT_DLL
		Vector point;
		pObject->CollisionProp()->CalcNearestPoint( searchCenter, &point );
		float dot = -1;
		dot = DotProduct((GetUseTargetPos(pObject) - searchCenter).Normalized(), forward);

		if (addUseItemsToUseItemsList && IsUseableEntity(pObject, 0) && dot >= 0.8)
		{
			pObject->CollisionProp()->CalcNearestPoint( searchCenter, &point );
			trace_t trCheckOccluded;
			const int useableOccluder = MASK_SOLID | CONTENTS_PLAYERCLIP;
			UTIL_TraceLine( searchCenter, point, useableOccluder, this, COLLISION_GROUP_PLAYER, &trCheckOccluded );

			if (trCheckOccluded.fraction == 1.0 || trCheckOccluded.m_pEnt == pObject)
			{
				SetUseEntityListEntry(useEntityListIndex, pObject);
				useEntityListIndex ++;
			}
		}
#endif // CLIENT_DLL

		if ( !IsUseableEntity( pObject, FCAP_USE_IN_RADIUS ) )
			continue;

#ifdef GAME_DLL
		float dot = -1;
		dot = DotProduct((GetUseTargetPos(pObject) - searchCenter).Normalized(), forward);
#endif // GAME_DLL

		// Need to be looking at the object more or less
		if ( dot < 0.8 )
			continue;

#ifdef GAME_DLL
		Vector point;
		pObject->CollisionProp()->CalcNearestPoint( searchCenter, &point );
#endif // GAME_DLL
		
		if ( sv_debug_player_use.GetBool() )
		{
			Msg("Radius found %s, dist %.2f\n", pObject->GetClassname(), CalcDistanceToLine( point, searchCenter, forward ) );
		}

		if ( dot > nearestDot )
		{
			// Since this has purely been a radius search to this point, we now
			// make sure the object isn't behind glass or a grate.
			trace_t trCheckOccluded;
			const int useableOccluder = MASK_SOLID | CONTENTS_PLAYERCLIP;
			UTIL_TraceLine( searchCenter, point, useableOccluder, this, COLLISION_GROUP_PLAYER, &trCheckOccluded );

			if ( trCheckOccluded.fraction == 1.0 || trCheckOccluded.m_pEnt == pObject )
			{
				pNearest = pObject;
				nearestDot = dot;
			}
		}
	}

#ifndef CLIENT_DLL
	if ( !pNearest )
	{
		// Haven't found anything near the player to use, nor any NPC's at distance.
		// Check to see if the player is trying to select an NPC through a rail, fence, or other 'see-though' volume.
		trace_t trAllies;
		UTIL_TraceLine( searchCenter, searchCenter + forward * PLAYER_USE_RADIUS, MASK_OPAQUE_AND_NPCS, this, COLLISION_GROUP_NONE, &trAllies );

		if ( trAllies.m_pEnt && IsUseableEntity( trAllies.m_pEnt, 0 ) && trAllies.m_pEnt->MyNPCPointer() && trAllies.m_pEnt->MyNPCPointer()->IsPlayerAlly( this ) )
		{
			// This is an NPC, take it!
			pNearest = trAllies.m_pEnt;
		}
	}

	if ( pNearest && pNearest->MyNPCPointer() && pNearest->MyNPCPointer()->IsPlayerAlly( this ) )
	{
		pNearest = DoubleCheckUseNPC( pNearest, searchCenter, forward );
	}

	if ( sv_debug_player_use.GetBool() )
	{
		if ( !pNearest )
		{
			NDebugOverlay::Line( searchCenter, tr.endpos, 255, 0, 0, true, 30 );
			NDebugOverlay::Cross3D( tr.endpos, 16, 255, 0, 0, true, 30 );
		}
		else if ( pNearest == pFoundByTrace )
		{
			NDebugOverlay::Line( searchCenter, tr.endpos, 0, 255, 0, true, 30 );
			NDebugOverlay::Cross3D( tr.endpos, 16, 0, 255, 0, true, 30 );
		}
		else
		{
			NDebugOverlay::Box( pNearest->WorldSpaceCenter(), Vector(-8, -8, -8), Vector(8, 8, 8), 0, 255, 0, true, 30 );
		}
	}
#endif

	if ( sv_debug_player_use.GetBool() )
	{
		Msg( "Radial using: %s\n", pNearest ? pNearest->GetDebugName() : "no usable entity found" );
	}

	return pNearest;
}

void CNEO_Player::CheckVisionButtons()
{
	if (m_iNeoClass == NEO_CLASS_VIP)
	{
		return;
	}
	
	constexpr float MIN_INTERVAL_BETWEEN_VISION_TOGGLE = 0.1f;
	if (gpGlobals->curtime - m_flVisionLastTime < MIN_INTERVAL_BETWEEN_VISION_TOGGLE)
	{
		return;
	}

	if (!(m_afButtonPressed & IN_VISION))
	{
		return;
	}

	if (!IsAlive())
	{
		return;
	}

	m_flVisionLastTime = gpGlobals->curtime;
	m_bInVision = !m_bInVision;

#ifdef CLIENT_DLL
	CLocalPlayerFilter filter;
	filter.MakeReliable();
	filter.UsePredictionRules();
#else
	CRecipientFilter filter;

	// NEO TODO/FIXME (Rain): optimise this loop to once per cycle instead of repeating for each client
	for (int i = 1; i <= gpGlobals->maxClients; ++i)
	{
		if (edict()->m_EdictIndex == i)
		{
			continue;
		}

		auto player = UTIL_PlayerByIndex(i);
		if (!player || !player->IsDead() || player->GetObserverMode() != OBS_MODE_IN_EYE)
		{
			continue;
		}

		if (player->GetObserverTarget() == this)
		{
			filter.AddRecipient(player);
		}
	}

	if (filter.GetRecipientCount() == 0)
	{
		return;
	}
#endif // CLIENT_DLL

	EmitSound_t params;
	params.m_bEmitCloseCaption = false;
	params.m_pOrigin = &GetAbsOrigin();
	static int VISION_ON = CBaseEntity::PrecacheScriptSound("NeoPlayer.VisionOn");
	static int VISION_OFF = CBaseEntity::PrecacheScriptSound("NeoPlayer.VisionOff");
	params.m_hSoundScriptHandle = m_bInVision ? VISION_ON : VISION_OFF;

	EmitSound(filter, entindex(), params);
}

ConVar sv_neo_hitboxgroup_pen("sv_neo_hitboxgroup_pen", "0", FCVAR_REPLICATED, "When hitting outer limbs, do a second trace against head, chest and stomach", true, 0.f, true, 1.f); // NEO TODO (Adam) remove this and pick one
bool CNEO_Player::TestHitboxes(const Ray_t& ray, unsigned int fContentsMask, trace_t& tr)
{
#ifdef CLIENT_DLL
	VPROF( "C_BaseAnimating::TestHitboxes" );

	MDLCACHE_CRITICAL_SECTION();
#endif // CLIENT_DLL

	CStudioHdr *pStudioHdr = GetModelPtr();
	if (!pStudioHdr)
		return false;

	mstudiohitboxset_t *set = pStudioHdr->pHitboxSet( m_nHitboxSet );
	if ( !set || !set->numhitboxes )
		return false;

	// Use vcollide for box traces.
	if ( !ray.m_IsRay )
		return false;

	// This *has* to be true for the existing code to function correctly.
	Assert( ray.m_StartOffset == vec3_origin );

#ifdef GAME_DLL
	CBoneCache *pCache = GetBoneCache( );
#else
	CBoneCache *pCache = GetBoneCache( pStudioHdr );
#endif // GAME_DLL
	matrix3x4_t *hitboxbones[MAXSTUDIOBONES];
	pCache->ReadCachedBonePointers( hitboxbones, pStudioHdr->numbones() );

#ifdef GAME_DLL
	if ( TraceToStudio( physprops, ray, pStudioHdr, set, hitboxbones, fContentsMask, GetAbsOrigin(), GetModelScale(), tr ) )
#else
	if ( TraceToStudio( physprops, ray, pStudioHdr, set, hitboxbones, fContentsMask, GetRenderOrigin(), GetModelScale(), tr ) )
#endif // GAME_DLL
	{
		mstudiobbox_t *pbox = set->pHitbox( tr.hitbox );
		mstudiobone_t *pBone = pStudioHdr->pBone(pbox->bone);
		tr.surface.name = "**studio**";
		tr.surface.flags = SURF_HITBOX;
		tr.surface.surfaceProps = physprops->GetSurfaceIndex( pBone->pszSurfaceProp() );
		
		if (fContentsMask & CONTENTS_HITBOX && sv_neo_hitboxgroup_pen.GetBool())
		{
			switch (tr.hitgroup)
			{
				case HITGROUP_LEFTARM:
				case HITGROUP_RIGHTARM:
				case HITGROUP_LEFTLEG:
				case HITGROUP_RIGHTLEG:
					trace_t secondTrace;
					unsigned int fHitboxGroupMask = UINT_MAX & ~((1 << HITGROUP_LEFTARM) | 
																(1 << HITGROUP_RIGHTARM) | 
																(1 << HITGROUP_LEFTLEG) | 
																(1 << HITGROUP_RIGHTLEG));
	#ifdef GAME_DLL
					if (TraceToStudio(physprops, ray, pStudioHdr, set, hitboxbones, fContentsMask, GetAbsOrigin(), GetModelScale(), secondTrace, fHitboxGroupMask))
	#else
					if (TraceToStudio(physprops, ray, pStudioHdr, set, hitboxbones, fContentsMask, GetRenderOrigin(), GetModelScale(), secondTrace, fHitboxGroupMask))
	#endif // GAME_DLL
					{
						tr.hitgroup = secondTrace.hitgroup;
					}
			}
		}

#ifdef CLIENT_DLL
		if ( IsRagdoll() )
		{
			IPhysicsObject *pReplace = m_pRagdoll->GetElement( tr.physicsbone );
			if ( pReplace )
			{
				VPhysicsSetObject( NULL );
				VPhysicsSetObject( pReplace );
			}
		}
#endif // CLIENT_DLL
	}

	return true;
}

bool CNEO_Player::IsAllowedToSuperJump()
{
	if (IsCarryingGhost())
		return false;

	if (GetMoveParent())
		return false;

	// Only superjump if we have a reasonable jump direction in mind
	// NEO TODO (Rain): should we support sideways superjumping?
	if ((m_nButtons & (IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT)) == 0)
	{
		return false;
	}

	if (SuitPower_GetCurrentPercentage() < SUPER_JMP_COST)
		return false;

	return true;
}

// BaseClass::Spawn sets FL_ONGROUND for us, which is convenient but not guaranteed correct,
// for example if spawning in/above a body of water. This matters especially for the recon
// superjump validity check. So let's check if we've actually got a ground or not.
// Another case that goes out of whack without this fixup is being able to superjump mid-air
// when spawning into a warmup/non-freezetime'd match, before hitting the floor for the first time.
void CNEO_Player::FixupOnGroundFlag()
{
	// Assert that the client side baseclass doesn't do this (and therefore we need do nothing for it)
	Assert((GetFlags() & FL_ONGROUND) == IsServer());
#ifdef GAME_DLL
	if (GetTeamNumber() < FIRST_GAME_TEAM) // if it's not a player, don't bother
		return;
	const Vector& start = GetAbsOrigin();
	constexpr float offset = -2; // same value as CGameMovement::CategorizePosition flOffset
	Vector end(start.x, start.y, start.z + offset);
	Ray_t ray;
	ray.Init(start, end, GetPlayerMins(), GetPlayerMaxs());
	trace_t	trace;
	UTIL_TraceRay(ray, MASK_PLAYERSOLID, this, COLLISION_GROUP_PLAYER_MOVEMENT, &trace);
	const bool foundGround = trace.DidHit();
	if (!foundGround)
		RemoveFlag(FL_ONGROUND); // not actually on ground, remove it!
#endif
}
