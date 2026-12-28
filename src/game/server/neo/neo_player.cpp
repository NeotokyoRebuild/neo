#include "cbase.h"
#include "neo_player.h"

#include "neo_predicted_viewmodel.h"
#include "neo_predicted_viewmodel_muzzleflash.h"
#include "in_buttons.h"
#include "neo_gamerules.h"
#include "team.h"

#include "engine/IEngineSound.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"

#include "ilagcompensationmanager.h"
#include "datacache/imdlcache.h"

#include "neo_model_manager.h"
#include "gib.h"
#include "world.h"

#include "weapon_ghost.h"
#include "weapon_supa7.h"
#include "weapon_knife.h"
#include "weapon_grenade.h"
#include "weapon_smokegrenade.h"
#include "weapon_tachi.h"

#include "shareddefs.h"
#include "inetchannelinfo.h"
#include "eiface.h"

#include "sequence_Transitioner.h"

#include "neo_te_tocflash.h"

#include "viewport_panel_names.h"
#include "neo_weapon_loadout.h"

#include "player_resource.h"
#include "neo_player_shared.h"
#include "bot/neo_bot.h"
#include "nav_mesh.h"
#include "neo_spawn_manager.h"
#include "recipientfilter.h"
#include "nav_mesh.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

LINK_ENTITY_TO_CLASS(player, CNEO_Player);

IMPLEMENT_SERVERCLASS_ST(CNEO_Player, DT_NEO_Player)
SendPropInt(SENDINFO(m_iNeoClass)),
SendPropInt(SENDINFO(m_iNeoSkin), NumBitsForCount(NEO_SKIN_ENUM_COUNT), SPROP_UNSIGNED),
SendPropInt(SENDINFO(m_iNeoStar), NumBitsForCount(STAR__TOTAL), SPROP_UNSIGNED),
SendPropInt(SENDINFO(m_iClassBeforeTakeover)),
SendPropInt(SENDINFO(m_iXP)),
SendPropInt(SENDINFO(m_iLoadoutWepChoice), NumBitsForCount(MAX_WEAPON_LOADOUTS), SPROP_UNSIGNED),
SendPropInt(SENDINFO(m_iNextSpawnClassChoice)),
SendPropInt(SENDINFO(m_bInLean), NumBitsForCount(NEO_LEAN_ENUM_COUNT), SPROP_UNSIGNED),
SendPropEHandle(SENDINFO(m_hServerRagdoll)),
SendPropEHandle(SENDINFO(m_hCommandingPlayer)),

SendPropBool(SENDINFO(m_bInThermOpticCamo)),
SendPropBool(SENDINFO(m_bLastTickInThermOpticCamo)),
SendPropBool(SENDINFO(m_bInVision)),
SendPropBool(SENDINFO(m_bShowTestMessage)),
SendPropBool(SENDINFO(m_bInAim)),
SendPropTime(SENDINFO(m_flScopeUpTime)),
SendPropBool(SENDINFO(m_bInScope)),
SendPropBool(SENDINFO(m_bIneligibleForLoadoutPick)),
SendPropBool(SENDINFO(m_bCarryingGhost)),

SendPropTime(SENDINFO(m_flCamoAuxLastTime)),
SendPropTime(SENDINFO(m_flVisionLastTime)),
SendPropTime(SENDINFO(m_flJumpLastTime)),

SendPropTime(SENDINFO(m_flNextPingTime)),

SendPropString(SENDINFO(m_pszTestMessage)),
SendPropArray(SendPropVector(SENDINFO_ARRAY(m_vLastPingByStar), -1, SPROP_COORD), m_vLastPingByStar),

SendPropInt(SENDINFO(m_NeoFlags), 4, SPROP_UNSIGNED),
SendPropString(SENDINFO(m_szNeoName)),
SendPropString(SENDINFO(m_szNeoClantag)),
SendPropInt(SENDINFO(m_szNameDupePos)),
SendPropBool(SENDINFO(m_bClientWantNeoName)),

SendPropTime(SENDINFO(m_flDeathTime)),

SendPropEHandle(SENDINFO(m_hSpectatorTakeoverPlayerTarget)),
SendPropEHandle(SENDINFO(m_hSpectatorTakeoverPlayerImpersonatingMe)),
END_SEND_TABLE()

BEGIN_DATADESC(CNEO_Player)
DEFINE_FIELD(m_iNeoClass, FIELD_INTEGER),
DEFINE_FIELD(m_iNeoSkin, FIELD_INTEGER),
DEFINE_FIELD(m_iNeoStar, FIELD_INTEGER),
DEFINE_FIELD(m_iClassBeforeTakeover, FIELD_INTEGER),
DEFINE_FIELD(m_iXP, FIELD_INTEGER),
DEFINE_FIELD(m_iLoadoutWepChoice, FIELD_INTEGER),
DEFINE_FIELD(m_bIneligibleForLoadoutPick, FIELD_BOOLEAN),
DEFINE_FIELD(m_iNextSpawnClassChoice, FIELD_INTEGER),
DEFINE_FIELD(m_bInLean, FIELD_INTEGER),

DEFINE_FIELD(m_bInThermOpticCamo, FIELD_BOOLEAN),
DEFINE_FIELD(m_bLastTickInThermOpticCamo, FIELD_BOOLEAN),
DEFINE_FIELD(m_bInVision, FIELD_BOOLEAN),
DEFINE_FIELD(m_bShowTestMessage, FIELD_BOOLEAN),
DEFINE_FIELD(m_bInAim, FIELD_BOOLEAN),
DEFINE_FIELD(m_flScopeUpTime, FIELD_TIME),
DEFINE_FIELD(m_bInScope, FIELD_BOOLEAN),

DEFINE_FIELD(m_flCamoAuxLastTime, FIELD_TIME),
DEFINE_FIELD(m_flVisionLastTime, FIELD_TIME),
DEFINE_FIELD(m_flJumpLastTime, FIELD_TIME),
DEFINE_FIELD(m_flNextPingTime, FIELD_TIME),

DEFINE_FIELD(m_pszTestMessage, FIELD_STRING),

DEFINE_FIELD(m_NeoFlags, FIELD_CHARACTER),

DEFINE_FIELD(m_szNeoName, FIELD_STRING),
DEFINE_FIELD(m_szNeoClantag, FIELD_STRING),
DEFINE_FIELD(m_szNameDupePos, FIELD_INTEGER),
DEFINE_FIELD(m_bClientWantNeoName, FIELD_BOOLEAN),

// Inputs
DEFINE_INPUTFUNC(FIELD_STRING, "SetPlayerModel", InputSetPlayerModel),
DEFINE_INPUTFUNC(FIELD_VOID, "RefillAmmo", InputRefillAmmo),
DEFINE_INPUTFUNC(FIELD_INTEGER, "SetTeam", InputSetTeam),

END_DATADESC()

BEGIN_ENT_SCRIPTDESC(CNEO_Player, CHL2MP_Player, "NEO Player")
END_SCRIPTDESC();

static constexpr int SHOWMENU_STRLIMIT = 512;

const Vector CNEO_Player::VECTOR_INVALID_WAYPOINT = vec3_invalid;

CBaseEntity *g_pLastJinraiSpawn, *g_pLastNSFSpawn;
CNEOGameRulesProxy* neoGameRules;
extern CBaseEntity *g_pLastSpawn;

extern ConVar sv_neo_bot_cmdr_enable;
extern ConVar sv_neo_clantag_allow;
extern ConVar sv_neo_detpack_xp_limit;
extern ConVar sv_neo_dev_test_clantag;
extern ConVar sv_stickysprint;
extern ConVar sv_neo_dev_loadout;
extern ConVar neo_bot_difficulty;
extern ConVar sv_neo_ctg_ghost_beacons_when_inactive;

ConVar sv_neo_can_change_classes_anytime("sv_neo_can_change_classes_anytime", "0", FCVAR_CHEAT | FCVAR_REPLICATED, "Can players change classes at any moment, even mid-round?",
	true, 0.0f, true, 1.0f);
ConVar sv_neo_change_suicide_player("sv_neo_change_suicide_player", "0", FCVAR_REPLICATED, "Kill the player if they change the team and they're alive.", true, 0.0f, true, 1.0f);
ConVar sv_neo_change_threshold_interval("sv_neo_change_threshold_interval", "0.25", FCVAR_REPLICATED, "The interval threshold limit in seconds before the player is allowed to change team.", true, 0.0f, true, 1000.0f);
ConVar sv_neo_dm_max_class_dur("sv_neo_dm_max_class_dur", "10", FCVAR_REPLICATED, "The time in seconds when the player can change class on respawn during deathmatch.", true, 0.0f, true, 60.0f);
ConVar sv_neo_warmup_godmode("sv_neo_warmup_godmode", "0", FCVAR_REPLICATED, "If enabled, everyone is invincible on idle and warmup.", true, 0.0f, true, 1.0f);

ConVar bot_class("bot_class", "-1", 0, "Force all bots to spawn with the specified class number, or -1 to disable.", true, NEO_CLASS_RANDOM, true, NEO_CLASS_LOADOUTABLE_COUNT-1);
static void BotChangeClassFn(const CCommand& args);
ConCommand bot_changeclass("bot_changeclass", BotChangeClassFn, "Force all bots to switch to the specified class number.");

// Bot notice of cloaked and dark players
// A bot notices a hidden target at a rate per second while the target is in view. Each cue the target gives away adds
// its own rate: standing tall, light on it, motion, closeness and visible blood. A target that gives away none of
// them is noticed only at a slow quiet rate. A cloak dampens the cues it hides. The sum is scaled by the bot's skill,
// how directly it looks, and range. See CNEO_Player::GetCloakNoticeRate for the rate and
// CNEO_Player::IsHiddenFromSight for how it accrues.
ConVar sv_neo_bot_cloak_debug_perceive_always_on("sv_neo_bot_cloak_debug_perceive_always_on", "0", FCVAR_CHEAT,
	"Debug: Force bots to perceive all players as having cloaking on all the time", true, 0, true, 1);

ConVar sv_neo_bot_notice_rate("sv_neo_bot_notice_rate", "1", FCVAR_NONE, "Overall gain on the bot notice hazard for hidden targets", true, 0.0f, true, 100.0f);
ConVar sv_neo_bot_notice_quiet_rate("sv_neo_bot_notice_quiet_rate", "0.0015", FCVAR_NONE, "Notice hazard per second for a hidden target that gives away no cue", true, 0.0f, true, 100.0f);
ConVar sv_neo_bot_notice_rate_max("sv_neo_bot_notice_rate_max", "8", FCVAR_NONE, "Maximum notice hazard per second for a hidden target", true, 0.0f, true, 100.0f);
ConVar sv_neo_bot_cloak_assault("sv_neo_bot_cloak_assault", "1", FCVAR_NONE, "Added Assault motion vision multiplier against a moving target", true, 0.0f, true, 10.0f);
// Support struggles to pick out cloak, thermal vision on or off
ConVar sv_neo_bot_cloak_support("sv_neo_bot_cloak_support", "0.7", FCVAR_NONE, "Support cloak hazard multiplier", true, 0.0f, true, 1.0f);
ConVar sv_neo_bot_cloak_grace("sv_neo_bot_cloak_grace", "0.5", FCVAR_NONE, "Seconds out of view before a noticed target must be noticed again", true, 0.0f, true, 5.0f);
// Bot detection skill per difficulty: the upper bound of the fog roll for plainly visible targets, and the
// base of the notice hazard multiplier for cloaked and dark targets (see GetBotNoticeSkillRatio)
// e.g. 0 implies the bot is oblivious to anything, while 1.0 implies a bot that can roll very high on detection checks
ConVar sv_neo_bot_cloak_detection_threshold_ratio_easy("sv_neo_bot_cloak_detection_threshold_ratio_easy", "0.35", FCVAR_NONE, "Bot cloak detection threshold for easy difficulty observers", true, 0.0f, true, 1.0f);
ConVar sv_neo_bot_cloak_detection_threshold_ratio_normal("sv_neo_bot_cloak_detection_threshold_ratio_normal", "0.40", FCVAR_NONE, "Bot cloak detection threshold for normal difficulty observers", true, 0.0f, true, 1.0f);
ConVar sv_neo_bot_cloak_detection_threshold_ratio_hard("sv_neo_bot_cloak_detection_threshold_ratio_hard", "0.45", FCVAR_NONE, "Bot cloak detection threshold for hard difficulty observers", true, 0.0f, true, 1.0f);
ConVar sv_neo_bot_cloak_detection_threshold_ratio_expert("sv_neo_bot_cloak_detection_threshold_ratio_expert", "0.50", FCVAR_NONE, "Bot cloak detection threshold for expert difficulty observers", true, 0.0f, true, 1.0f);

// Nav light bands: at or below the dark level a target gives away no light cue, at or above the lit level the cue is
// full and an uncloaked target is plainly visible.
ConVar sv_neo_bot_light_dark("sv_neo_bot_light_dark", "0.1", FCVAR_NONE, "Nav light at or below which a target is fully in the dark", true, 0.0f, true, 1.0f);
ConVar sv_neo_bot_light_lit("sv_neo_bot_light_lit", "0.35", FCVAR_NONE, "Nav light at or above which a target is fully lit", true, 0.0f, true, 1.0f);
ConVar sv_neo_bot_night_floor("sv_neo_bot_night_floor", "0.3", FCVAR_NONE, "Nav light an observer with night vision on sees at least", true, 0.0f, true, 1.0f);
ConVar sv_neo_bot_cloak_reveal_degrees("sv_neo_bot_cloak_reveal_degrees", "3", FCVAR_NONE, "Bot cloak reveal half-angle in degrees", true, 0.1f, true, 10.0f);

ConVar sv_neo_infinite_cloak("sv_neo_infinite_cloak", "0", FCVAR_CHEAT | FCVAR_REPLICATED, "Don't drain cloak", true, 0, true, 1);


void CNEO_Player::RequestSetClass(int newClass)
{
	if (newClass < 0 || newClass >= NEO_CLASS_ENUM_COUNT)
	{
		Assert(false);
		return;
	}

	if (newClass == m_iNeoClass) {
		return;
	}

	// Enforce class limits for Recon/Assault/Support
	if (CTeam *team = GetTeam())
	{
		newClass = team->GetAppropriateClass(newClass);
		if (newClass == -1)
			return;
	}

	const bool bIsTypeDM = (NEORules()->GetGameType() == NEO_GAME_TYPE_TDM || NEORules()->GetGameType() == NEO_GAME_TYPE_DM);
	const NeoRoundStatus status = NEORules()->GetRoundStatus();
	if (IsDead() || sv_neo_can_change_classes_anytime.GetBool() ||
		(!m_bIneligibleForLoadoutPick && NEORules()->GetRemainingPreRoundFreezeTime(false) > 0) ||
		(bIsTypeDM && !m_bIneligibleForLoadoutPick && GetAliveDuration() < sv_neo_dm_max_class_dur.GetFloat()) ||
		(status == NeoRoundStatus::Idle || status == NeoRoundStatus::Warmup || status == NeoRoundStatus::Countdown))
	{
		SetClass(newClass);
		m_iNextSpawnClassChoice = NEO_CLASS_RANDOM;

		SetPlayerTeamModel();
		SetViewOffset(VEC_VIEW_NEOSCALE(this));
		InitSprinting();
		RemoveAllItems(false);
		if (NEORules()->GetGameType() != NEO_GAME_TYPE_TUT)
		{
			GiveDefaultItems();
			RequestSetLoadout(0);
		}
		m_HL2Local.m_cloakPower = CloakPower_Cap();
		SetMaxHealth(MAX_HEALTH_FOR_CLASS[newClass]);
		SetHealth(GetMaxHealth());
	}
	else
	{
		m_iNextSpawnClassChoice = newClass;

		const char* classes[] = { "recon", "assault", "support", "VIP" };
		const char* msg = "You will spawn as %s class next round.\n";
		Msg(msg, classes[newClass]);
		ConMsg(msg, classes[newClass]);
	}
}

void CNEO_Player::RequestSetSkin(int newSkin)
{
	const NeoRoundStatus roundStatus = NEORules()->GetRoundStatus();
	bool canChangeImmediately = ((roundStatus != NeoRoundStatus::RoundLive) && (roundStatus != NeoRoundStatus::Overtime) && (roundStatus != NeoRoundStatus::PostRound)) || !IsAlive();

	if (canChangeImmediately)
	{
		m_iNeoSkin = newSkin;

		SetPlayerTeamModel();
	}
	//else NEOTODO Set for next spawn
}

static bool IsNeoPrimary(CNEOBaseCombatWeapon *pNeoWep)
{
	if (!pNeoWep)
	{
		return false;
	}

	const auto bits = pNeoWep->GetNeoWepBits();
	Assert(bits > NEO_WEP_INVALID);
	const auto primaryBits = NEO_WEP_AA13 | NEO_WEP_GHOST | NEO_WEP_JITTE | NEO_WEP_JITTE_S |
		NEO_WEP_M41 | NEO_WEP_M41_L | NEO_WEP_M41_S | NEO_WEP_MPN | NEO_WEP_MPN_S |
		NEO_WEP_MX | NEO_WEP_MX_S | NEO_WEP_PZ | NEO_WEP_SMAC | NEO_WEP_SRM |
		NEO_WEP_SRM_S | NEO_WEP_SRS | NEO_WEP_SUPA7 | NEO_WEP_ZR68_C | NEO_WEP_ZR68_L |
		NEO_WEP_ZR68_S | NEO_WEP_BALC
#ifdef INCLUDE_WEP_PBK
		| NEO_WEP_PBK56S
#endif
		;

	return (primaryBits & bits) ? true : false;
}

void CNEO_Player::RequestSetStar(int newStar)
{
	const int team = GetTeamNumber();
	if (team != TEAM_JINRAI && team != TEAM_NSF)
	{
		return;
	}
	if (newStar < STAR_ALPHA || newStar > STAR_NONE)
	{
		return;
	}
	if (newStar == m_iNeoStar)
	{
		return;
	}

	m_iNeoStar.GetForModify() = newStar;
}

bool CNEO_Player::RequestSetLoadout(int loadoutNumber)
{
	int classChosen = m_iNextSpawnClassChoice.Get() != NEO_CLASS_RANDOM ? m_iNextSpawnClassChoice.Get() : m_iNeoClass.Get();
	const int iLoadoutClass = sv_neo_dev_loadout.GetBool() ? NEO_LOADOUT_DEV : classChosen;

	const char *pszWepName = (IN_BETWEEN_AR(0, iLoadoutClass, NEO_LOADOUT__COUNT) && IN_BETWEEN_AR(0, loadoutNumber, MAX_WEAPON_LOADOUTS)) ?
		CNEOWeaponLoadout::s_LoadoutWeapons[iLoadoutClass][loadoutNumber].info.m_szWeaponEntityName :
		"";

	if (FStrEq(pszWepName, ""))
	{
		Assert(false);
		Warning("CNEO_Player::RequestSetLoadout: Loadout request failed\n");
		return false;
	}

	// XP eligibility first, so ineligible requests fall back to the default
	// slot without paying for the validation entity below
	if (loadoutNumber+1 > CNEOWeaponLoadout::GetNumberOfLoadoutWeapons(CNEOWeaponLoadout::GetEffectiveXP(m_iXP), iLoadoutClass))
	{
		DevMsg("Insufficient XP for %s\n", pszWepName);
		// Slot 0 is the floor; if even it is ineligible there is nothing to fall back to
		if (loadoutNumber == 0)
		{
			return false;
		}
		// Grant the default slot now, but keep the requested pick so Spawn()
		// re-requests it once the player has the XP (matches prior behavior)
		if (!RequestSetLoadout(0))
		{
			return false;
		}
		m_iLoadoutWepChoice = loadoutNumber;
		return true;
	}

	EHANDLE pEnt;
	pEnt = CreateEntityByName(pszWepName);

	if (!pEnt)
	{
		Assert(false);
		Warning("NULL Ent in RequestSetLoadout!\n");
		return false;
	}

	pEnt->SetLocalOrigin(GetLocalOrigin());
	pEnt->AddSpawnFlags(SF_NORESPAWN);

	auto *pNeoWeapon = assert_cast<CNEOBaseCombatWeapon*>((CBaseEntity*)pEnt);
	if (!pNeoWeapon)
	{
		if (pEnt != NULL && !(pEnt->IsMarkedForDeletion()))
		{
			UTIL_Remove((CBaseEntity*)pEnt);
			Assert(false);
			Warning("CNEO_Player::RequestSetLoadout: Not a Neo base weapon: %s\n", pszWepName);
			return false;
		}
	}

	bool result = true;

	if (!IsNeoPrimary(pNeoWeapon))
	{
		Assert(false);
		Warning("CNEO_Player::RequestSetLoadout: Not a Neo primary weapon: %s\n", pszWepName);
		result = false;
	}

	if (result)
	{
		m_iLoadoutWepChoice = loadoutNumber;
		GiveLoadoutWeapon();
	}
	
	if (pEnt != NULL && !(pEnt->IsMarkedForDeletion()))
	{
		UTIL_Remove((CBaseEntity*)pEnt);
	}

	return result;
}

void SetClass(const CCommand &command)
{
	auto player = static_cast<CNEO_Player*>(UTIL_GetCommandClient());
	if (!player)
	{
		return;
	}

	if (player->IsAlive() && NEORules()->GetGameType() == NEO_GAME_TYPE_TUT)
	{
		return;
	}

	if (command.ArgC() == 2)
	{
		// Class number from the .res button click action.
		// Our NeoClass enum is zero indexed, so we subtract one.
		int nextClass = atoi(command.ArgV()[1]) - 1;

		auto playerIsVip = NEORules()->GetGameType() == NEO_GAME_TYPE_VIP && player->m_iNeoClass == NEO_CLASS_VIP;
		auto playerIsSameClass = player->m_iNeoClass == nextClass;

		if (playerIsVip || playerIsSameClass)
		{
			return;
		}

		nextClass = clamp(nextClass, NEO_CLASS_RECON, NEO_CLASS_SUPPORT);
		
		// Enforce class limits for Recon/Assault/Support
		if (CTeam *team = player->GetTeam())
		{
			nextClass = team->GetAppropriateClass(nextClass);
		}

		if (nextClass != -1)
		{
			player->RequestSetClass(nextClass);
		}
	}
}

extern void respawn(CBaseEntity* pEdict, bool fCopyCorpse);
void SetSkin(const CCommand &command)
{
	auto player = static_cast<CNEO_Player*>(UTIL_GetCommandClient());
	if (!player)
	{
		return;
	}

	if (player->IsAlive() && NEORules()->GetGameType() == NEO_GAME_TYPE_TUT)
	{
		return;
	}

	if (command.ArgC() == 2)
	{
		// Skin number from the .res button click action.
		// These are actually zero indexed by the .res already,
		// so we don't need to subtract from the value.
		int nextSkin = atoi(command.ArgV()[1]);

		clamp(nextSkin, NEO_SKIN_FIRST, NEO_SKIN_THIRD);

		player->RequestSetSkin(nextSkin);
	}

	if (NEORules()->GetGameType() == NEO_GAME_TYPE_TUT && NEORules()->GetForcedWeapon() >= 0)
	{
		respawn(player, false);
	}
}

void SetLoadout(const CCommand &command)
{
	auto player = static_cast<CNEO_Player*>(UTIL_GetCommandClient());
	if (!player)
	{
		return;
	}

	if (player->IsAlive() && NEORules()->GetGameType() == NEO_GAME_TYPE_TUT)
	{
		return;
	}

	if (command.ArgC() == 2)
	{
		int loadoutNumber = atoi(command.ArgV()[1]);
		player->RequestSetLoadout(loadoutNumber);
	}

	if (NEORules()->GetGameType() == NEO_GAME_TYPE_TUT)
	{
		respawn(player, false);
	}
}

ConCommand setclass("setclass", SetClass, "Set class", FCVAR_USERINFO);
ConCommand setskin("SetVariant", SetSkin, "Set skin", FCVAR_USERINFO);
ConCommand loadout("loadout", SetLoadout, "Set loadout", FCVAR_USERINFO);

CON_COMMAND_F(joinstar, "Join star", FCVAR_USERINFO)
{
	auto player = static_cast<CNEO_Player*>(UTIL_GetCommandClient());
	if (player && args.ArgC() == 2)
	{
		const int star = atoi(args.ArgV()[1]);
		player->RequestSetStar(star);
	}
}

CON_COMMAND_F(useplayer, "+use on a player", FCVAR_USERINFO)
{
	if (args.ArgC() < 2)
		return;

	auto pPlayer = static_cast<CNEO_Player*>(UTIL_GetCommandClient());
	if (!pPlayer)
		return;
	
	if (CNEO_Player* pTargetPlayer = ToNEOPlayer(UTIL_PlayerByIndex(atoi(args[1])));
		pTargetPlayer && pTargetPlayer->IsBot())
	{
		if (sv_neo_bot_cmdr_enable.GetBool())
		{
			pTargetPlayer->ToggleBotFollowCommander( pPlayer );
			// TODO: Do we want to allow using players for some kind of communication?
		}
		else if (NEORules()->IsTeamplay() && pTargetPlayer->GetTeamNumber() == pPlayer->GetTeamNumber())
		{
			// Alt: Triggers throwing primary weapon to user
			// see neo_bot_scenario_monitor for behavior transition
			pTargetPlayer->m_hCommandingPlayer = pPlayer;
		}
	}
}

static int GetNumOtherPlayersConnected(CNEO_Player *asker)
{
	if (!asker)
	{
		Assert(false);
		return 0;
	}

	int numConnected = 0;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CNEO_Player *player = static_cast<CNEO_Player*>(UTIL_PlayerByIndex(i));

		if (player && player != asker && player->IsConnected())
		{
			numConnected++;
		}
	}

	return numConnected;
}

CNEO_Player::CNEO_Player()
{
	SetClass(NEORules()->GetForcedClass() >= 0 ? NEORules()->GetForcedClass() : NEO_CLASS_ASSAULT);
	m_iNeoSkin = NEORules()->GetForcedSkin() >= 0 ? NEORules()->GetForcedSkin() : NEO_SKIN_FIRST;
	m_iNeoStar = NEO_DEFAULT_STAR;
	m_iXP.GetForModify() = 0;
	V_memset(m_szNeoName.GetForModify(), 0, sizeof(m_szNeoName));
	m_bNeoNameHasSet = false;
	V_memset(m_szNeoClantag.GetForModify(), 0, sizeof(m_szNeoClantag));

	m_bInThermOpticCamo = m_bInVision = false;
	m_bInAim = false;
	m_flScopeUpTime = 0.0f;
	m_bInScope = false;
	m_bCarryingGhost = false;
	m_bInLean = NEO_LEAN_NONE;

	m_iLoadoutWepChoice = NEORules()->GetForcedWeapon() >= 0 ? NEORules()->GetForcedWeapon() : 0;
	m_iNextSpawnClassChoice = NEO_CLASS_RANDOM;

	m_bShowTestMessage = false;
	V_memset(m_pszTestMessage.GetForModify(), 0, sizeof(m_pszTestMessage));

	m_flCamoAuxLastTime = 0;
	m_flVisionLastTime = 0;
	m_botThermOpticCamoDisruptedTimer.Invalidate();

	m_bFirstDeathTick = true;
	m_bCorpseSet = false;
	m_bPreviouslyReloading = false;
	m_bLastTickInThermOpticCamo = false;
	m_bIsPendingSpawnForThisRound = false;
	m_bAllowGibbing = true;

	m_flNextTeamChangeTime = gpGlobals->curtime + 0.5f;

	m_NeoFlags = 0;

	memset(m_szNeoNameWDupeIdx, 0, sizeof(m_szNeoNameWDupeIdx));
	m_szNeoNameWDupeIdxNeedUpdate = true;
	m_szNameDupePos = 0;
	
	m_flNextPingTime = 0;
	ResetBotCommandState();

	// set default values for convars only present on the client and read by the server
	edict_t* pEdict = edict();
	if (pEdict)
	{
		{
			char szCrhSerial[NEO_XHAIR_SEQMAX] = {};
			DefaultCrosshairSerial(szCrhSerial);
			engine->SetFakeClientConVarValue(pEdict, "cl_neo_crosshair", szCrhSerial);
		}

		constexpr struct {
			const char* name, *value;
		} convars[] = {
			{ "cl_neo_pvs_cull_roaming_observer", "0" },
			{ "cl_neo_streamermode", "0" },
			{ "cl_neo_tachi_prefer_auto", "1" },
			{ "cl_neo_taking_damage_sounds", "0" },
			{ "cl_onlysteamnick", "0" },
			{ "hap_HasDevice", "0" },
			{ "neo_clantag", "" },
			{ "neo_fov", "90" },
			{ "neo_name", "" },
		};

		for (const auto& convar : convars)
		{
			engine->SetFakeClientConVarValue(pEdict, convar.name, convar.value);
		}
	}
}

CNEO_Player::~CNEO_Player( void )
{
}

void CNEO_Player::Precache( void )
{
	BaseClass::Precache();
}

void CNEO_Player::Spawn(void)
{
	int teamNumber = GetTeamNumber();
	ShowViewPortPanel(PANEL_SPECGUI, teamNumber == TEAM_SPECTATOR);

	if (teamNumber == TEAM_JINRAI || teamNumber == TEAM_NSF)
	{
		if (NEORules()->GetRoundStatus() == NeoRoundStatus::PreRoundFreeze)
		{
			AddFlag(FL_GODMODE);
			AddNeoFlag(NEO_FL_FREEZETIME);
		}

		if (NEORules()->IsRoundOn())
		{ // NEO TODO (Adam) should people who were spectating at the start of the match and potentially have unfair information about the enemy team be allowed to join the game?
			m_bSpawnedThisRound = true;
		}

		State_Transition(STATE_ACTIVE);
	}

	if (IsBot())
	{
		const int forcedBotClass = bot_class.GetInt();

		if (forcedBotClass == NEO_CLASS_RANDOM)
		{
			if (auto* thisBot = ToNEOBot(this))
			{
				m_iNextSpawnClassChoice = thisBot->ChooseRandomClass();
				m_iNeoClass = m_iNextSpawnClassChoice;
				m_iLoadoutWepChoice = thisBot->ChooseRandomWeaponIndex();
			}
			else
			{
				AssertMsg(false, "this IsBot() but can't convert to NEO bot!?");
			}
		}
		else
		{
			m_iNextSpawnClassChoice = forcedBotClass;
		}
	}
	
	// Should do this class update first, because most of the stuff below depends on which player class we are.
	if ((m_iNextSpawnClassChoice != NEO_CLASS_RANDOM) && (m_iNeoClass != m_iNextSpawnClassChoice))
	{
		int desiredClass = m_iNextSpawnClassChoice;

		// Enforce class limits for Recon/Assault/Support
		if (CTeam *team = GetTeam())
		{
			if (team->GetTeamNumber() == TEAM_JINRAI || team->GetTeamNumber() == TEAM_NSF)
			{
				desiredClass = team->GetAppropriateClass(desiredClass);
			}
		}

		SetClass(desiredClass);
	}

	BaseClass::Spawn();
	FixupOnGroundFlag();

	SetMaxHealth(MAX_HEALTH_FOR_CLASS[m_iNeoClass]);
	SetHealth(GetMaxHealth());

	m_HL2Local.m_cloakPower = CloakPower_Cap();

	m_bIsPendingSpawnForThisRound = false;

	m_bLastTickInThermOpticCamo = m_bInThermOpticCamo = false;
	m_flCamoAuxLastTime = 0;

	m_bInVision = false;
	m_flVisionLastTime = 0;
	m_bInLean = NEO_LEAN_NONE;
	m_bCorpseSet = false;
	m_bAllowGibbing = true;
	m_bIneligibleForLoadoutPick = false;

	static_assert(_ARRAYSIZE(m_riAttackersScores) == MAX_PLAYERS_ARRAY_SAFE);
	static_assert(_ARRAYSIZE(m_rflAttackersAccumlator) == MAX_PLAYERS_ARRAY_SAFE);
	static_assert(_ARRAYSIZE(m_riAttackersHits) == MAX_PLAYERS_ARRAY_SAFE);
	V_memset(m_riAttackersScores, 0, sizeof(m_riAttackersScores));
	V_memset(m_rflAttackersAccumlator, 0, sizeof(m_rflAttackersAccumlator));
	V_memset(m_riAttackersHits, 0, sizeof(m_riAttackersHits));

	// Also set zero on other player's held stats of this player's index, needed
	// for gamemodes where player respawn within a round
	const int thisIdx = entindex();
	for (int pIdx = 1; pIdx <= gpGlobals->maxClients; ++pIdx)
	{
		if (pIdx == thisIdx)
		{
			continue;
		}

		auto *pNeoOther = static_cast<CNEO_Player *>(UTIL_PlayerByIndex(pIdx));
		if (!pNeoOther || pNeoOther->IsHLTV())
		{
			continue;
		}

		pNeoOther->m_riAttackersScores[thisIdx] = 0;
		pNeoOther->m_rflAttackersAccumlator[thisIdx] = 0.0f;
		pNeoOther->m_riAttackersHits[thisIdx] = 0;
	}

	m_flRanOutSprintTime = 0.0f;
	m_flNextPingTime = 0.0f;

	Weapon_SetZoom(false);
	ShowCrosshair(false);

	SetTransmitState(FL_EDICT_PVSCHECK);

	StopWaterDeathSounds();

	SetPlayerTeamModel();
	if (teamNumber == TEAM_JINRAI || teamNumber == TEAM_NSF)
	{
		RequestSetLoadout(m_iLoadoutWepChoice);
		SetViewOffset(VEC_VIEW_NEOSCALE(this));
	}

	if (teamNumber == TEAM_UNASSIGNED && gpGlobals->eLoadType != MapLoad_Background)
	{
		int forcedTeam = NEORules()->GetForcedTeam();
		if (NEORules()->GetForcedTeam() < 1) // don't let this loop infinitely if forcedTeam set to TEAM_UNASSIGNED
		{
			engine->ClientCommand(this->edict(), "teammenu");
			return;
		}
		ChangeTeam(forcedTeam);
		
		if (NEORules()->GetForcedClass() < 0)
		{
			engine->ClientCommand(this->edict(), "classmenu");
			return;
		}
		SetClass(NEORules()->GetForcedClass());

		if (NEORules()->GetForcedWeapon() < 0)
		{
			engine->ClientCommand(this->edict(), "loadoutmenu");
			return;
		}
		m_iLoadoutWepChoice = NEORules()->GetForcedWeapon();
		respawn(this, false);
	}

	ResetBotCommandState();
	m_iBotDetectableBleedingInjuryEvents = 0;
}

extern ConVar neo_lean_angle;

ConVar neo_lean_thirdperson_roll_lerp_scale("neo_lean_thirdperson_roll_lerp_scale", "5",
	FCVAR_REPLICATED | FCVAR_CHEAT, "Multiplier for 3rd person lean roll lerping.", true, 0.0, false, 0);

//just need to calculate lean angle in here
void CNEO_Player::Lean(void)
{
	auto vm = static_cast<CNEOPredictedViewModel*>(GetViewModel());
	if (vm)
	{
		Assert(GetBaseAnimating());
		GetBaseAnimating()->SetBoneController(0, vm->lean(this));
	}
}

void CNEO_Player::CheckLeanButtons()
{
	if (!IsAlive() || GetFlags() & FL_FROZEN)
	{
		return;
	}
	
	m_bInLean = NEO_LEAN_NONE;
	if ((m_nButtons & IN_LEAN_LEFT) && !(m_nButtons & IN_LEAN_RIGHT || IsSprinting()))
	{
		m_bInLean = NEO_LEAN_LEFT;
	}
	else if ((m_nButtons & IN_LEAN_RIGHT) && !(m_nButtons & IN_LEAN_LEFT || IsSprinting()))
	{
		m_bInLean = NEO_LEAN_RIGHT;
	}
}

void CNEO_Player::CalculateSpeed(void)
{
	float speed = GetNormSpeed();

	if (auto pNeoWep = static_cast<CNEOBaseCombatWeapon*>(GetActiveWeapon()))
	{
		speed *= pNeoWep->GetSpeedScale();
	}

	if (GetFlags() & FL_DUCKING)
	{
		speed *= NEO_CROUCH_WALK_MODIFIER;
	}

	if (m_nButtons & IN_WALK)
	{
		speed *= NEO_CROUCH_WALK_MODIFIER; // They stack
	}

	if (IsSprinting())
	{
		switch (m_iNeoClass) {
			case NEO_CLASS_RECON:
				speed *= NEO_RECON_SPRINT_MODIFIER;
				break;
			case NEO_CLASS_ASSAULT:
			case NEO_CLASS_VIP:
			case NEO_CLASS_JUGGERNAUT:
				speed *= NEO_ASSAULT_SPRINT_MODIFIER;
				break;
			case NEO_CLASS_SUPPORT:
				speed *= NEO_SUPPORT_SPRINT_MODIFIER; // Should never happen
				break;
			default:
				break;
		}
	}

	if (IsInAim())
	{
		speed *= NEO_AIM_MODIFIER;
	}

	speed = MAX(speed, 55);

	// Slowdown after jumping
	if (m_iNeoClass != NEO_CLASS_RECON)
	{
		const float timeSinceJumping = gpGlobals->curtime - m_flJumpLastTime;
		constexpr float SLOWDOWN_TIME = 1.15f;
		if (timeSinceJumping < SLOWDOWN_TIME)
		{
			speed = MAX(75, speed * (1 - ((SLOWDOWN_TIME - timeSinceJumping) * 1.75)));
		}
	}
	SetMaxSpeed(speed);
}

void CNEO_Player::HandleSpeedChangesLegacy()
{
	int buttonsChanged = m_afButtonPressed | m_afButtonReleased;

	bool bCanSprint = CanSprint();
	bool bIsSprinting = IsSprinting();
#ifdef NEO
	constexpr float MOVING_SPEED_MINIMUM = 0.5f; // NEOTODO (Adam) This is the same value as defined in cbaseanimating, should we be using the same value? Should we import it here?
	bool bWantSprint = (bCanSprint && IsSuitEquipped() && (m_nButtons & IN_SPEED) && GetLocalVelocity().IsLengthGreaterThan(MOVING_SPEED_MINIMUM));
#else
	bool bWantSprint = ( bCanSprint && IsSuitEquipped() && (m_nButtons & IN_SPEED) && (m_nButtons & (IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT)));
#endif
#ifdef NEO
	if ( bIsSprinting != bWantSprint && ((m_nButtons & IN_SPEED) || buttonsChanged & IN_SPEED))
#else
	if ( bIsSprinting != bWantSprint && (buttonsChanged & IN_SPEED)  )
#endif
	{
		// If someone wants to sprint, make sure they've pressed the button to do so. We want to prevent the
		// case where a player can hold down the sprint key and burn tiny bursts of sprint as the suit recharges
		// We want a full debounce of the key to resume sprinting after the suit is completely drained
		if ( bWantSprint )
		{
			if ( sv_stickysprint.GetBool() )
			{
				StartAutoSprint();
			}
			else
			{
				StartSprinting();
			}
		}
		else
		{
			if ( !sv_stickysprint.GetBool() )
			{
				StopSprinting();
			}
			// Reset key, so it will be activated post whatever is suppressing it.
			m_nButtons &= ~IN_SPEED;
		}
	}

#ifdef NEO
	if (bIsSprinting && GetLocalVelocity().IsLengthLessThan(MOVING_SPEED_MINIMUM))
#else
	if (bIsSprinting && !(m_nButtons & (IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT)))
#endif
	{
		StopSprinting();
	}

	bool bIsWalking = IsWalking();
	// have suit, pressing button, not sprinting
	bool bWantWalking;

	if( IsSuitEquipped() )
	{
		bWantWalking = (m_nButtons & IN_WALK) && !IsSprinting();
	}
	else
	{
		bWantWalking = true;
	}

	if( bIsWalking != bWantWalking )
	{
		if ( bWantWalking )
		{
			StartWalking();
		}
		else
		{
			StopWalking();
		}
	}
}

#if 0
void CNEO_Player::HandleSpeedChanges( CMoveData *mv )
{
	int nChangedButtons = mv->m_nButtons ^ mv->m_nOldButtons;

	bool bJustPressedSpeed = !!( nChangedButtons & IN_SPEED );

#ifdef NEO
	constexpr float MOVING_SPEED_MINIMUM = 0.5f; // NEOTODO (Adam) This is the same value as defined in cbaseanimating, should we be using the same value? Should we import it here?
	const bool bWantSprint = ( CanSprint() && IsSuitEquipped() && ( mv->m_nButtons & IN_SPEED ) && GetLocalVelocity().IsLengthGreaterThan(MOVING_SPEED_MINIMUM));
#else
	const bool bWantSprint = ( CanSprint() && IsSuitEquipped() && ( mv->m_nButtons & IN_SPEED ) );
#endif

#ifdef NEO
	const bool bWantsToChangeSprinting = ( IsSprinting() != bWantSprint ) && ((mv->m_nButtons & IN_SPEED) || (( nChangedButtons & IN_SPEED ) != 0));
#else
	const bool bWantsToChangeSprinting = ( m_HL2Local.m_bNewSprinting != bWantSprint ) && ( nChangedButtons & IN_SPEED ) != 0;
#endif

	bool bSprinting = IsSprinting();
	if ( bWantsToChangeSprinting )
	{
		if ( bWantSprint )
		{
#ifdef NEO
			if ( m_HL2Local.m_flSuitPower < SPRINT_START_MIN )
#else
			if ( m_HL2Local.m_flSuitPower < 10.0f )
#endif
			{
#ifndef NEO
				if ( bJustPressedSpeed )
				{
					CPASAttenuationFilter filter( this );
					filter.UsePredictionRules();
					EmitSound( filter, entindex(), "HL2Player.SprintNoPower" );
				}
#endif
			}
			else
			{
				bSprinting = true;
			}
		}
		else
		{
			bSprinting = false;
		}
	}

	if ( m_HL2Local.m_flSuitPower < 0.01 )
	{
		bSprinting = false;
	}

	bool bWantWalking;

	if ( IsSuitEquipped() )
	{
		bWantWalking = ( mv->m_nButtons & IN_WALK ) && !bSprinting && !( mv->m_nButtons & IN_DUCK );
	}
	else
	{
		bWantWalking = true;
	}

	if ( bWantWalking )
	{
		bSprinting = false;
	}

	m_HL2Local.m_bNewSprinting = bSprinting;

	if ( bSprinting )
	{
#ifndef NEO
		if ( bJustPressedSpeed )
		{
			CPASAttenuationFilter filter( this );
			filter.UsePredictionRules();
			EmitSound( filter, entindex(), "HL2Player.SprintStart" );
		}
#endif
		mv->m_flClientMaxSpeed = GetSprintSpeed_WithActiveWepEncumberment();
	}
	else if ( bWantWalking )
	{
		mv->m_flClientMaxSpeed = GetCrouchSpeed_WithActiveWepEncumberment();
	}
	else
	{
		mv->m_flClientMaxSpeed = GetNormSpeed_WithActiveWepEncumberment();
	}

	mv->m_flMaxSpeed = MaxSpeed();
}
#endif

void CNEO_Player::PreThink(void)
{
	SpectatorTakeoverPlayerPreThink();
	LatchScopeState();

	BaseClass::PreThink();

	if (m_HL2Local.m_flSuitPower <= 0.0f && IsSprinting())
	{
		m_flRanOutSprintTime = gpGlobals->curtime;
		StopSprinting();
	}

	if (!m_bInThermOpticCamo)
	{
		CloakPower_Update();
	}

	CalculateSpeed();

	CheckThermOpticButtons();
	CheckVisionButtons();
	CheckPingButton(this);

	if (m_bInThermOpticCamo)
	{
		if (m_flCamoAuxLastTime == 0)
		{
			if (m_HL2Local.m_cloakPower >= MIN_CLOAK_AUX)
			{
				m_flCamoAuxLastTime = gpGlobals->curtime;
			}
		}
		else
		{
			const float deltaTime = gpGlobals->curtime - m_flCamoAuxLastTime;
			if (deltaTime >= 1)
			{
				// Need to have at least this much spare camo to enable.
				// This prevents camo spam abuse where player has a sliver of camo
				// each frame to never really run out.
				CloakPower_Drain(deltaTime * CLOAK_AUX_COST);

				if (m_HL2Local.m_cloakPower <= 0.1f)
				{
					SetCloakState(false);
					m_flCamoAuxLastTime = 0;
					PlayCloakSound(false);
				}
				else
				{
					m_flCamoAuxLastTime = gpGlobals->curtime;
				}
			}
		}
	}
	else
	{
		m_flCamoAuxLastTime = 0;
	}

	if ((IsAlive() && !(GetFlags() & FL_FROZEN)) || m_vecLean != vec3_origin)
	{
		Lean();
	}

	if (TheNavMesh)
	{
		// NEO TODO (Adam) do this in OnNavAreaChanged instead
		const CNavArea* pArea = GetLastKnownArea();
		const char* placeName = pArea ? TheNavMesh->PlaceToName(pArea->GetPlace()) : NULL;
		if (!placeName || !placeName[0])
		{
			placeName = "";
		}
		if (Q_strcmp(m_szLastPlaceName.Get(), placeName))
		{
			Q_strncpy(m_szLastPlaceName.GetForModify(), placeName, sizeof(m_szLastPlaceName));
		}
	}
}

void CNEO_Player::PlayCloakSound(bool removeLocalPlayer)
{
	CRecipientFilter filter;
	filter.AddRecipientsByPAS(GetAbsOrigin());
	filter.MakeReliable();
	// NEO TODO/FIXME (Rain): optimise this loop to once per cycle instead of repeating for each client
	for (int i = 1; i <= gpGlobals->maxClients; ++i)
	{
		if (edict()->m_EdictIndex == i)
		{
			continue;
		}

		auto player = UTIL_PlayerByIndex(i);
		if (!player || (player->IsDead() && player->GetObserverMode() == OBS_MODE_NONE))
		{
			continue;
		}

		static constexpr float MAX_CLOAK_DISTANCE = 50.0f;
		const auto dir = EyePosition() - player->GetAbsOrigin();
		const float distance = dir.Length();
		if (distance < MAX_CLOAK_DISTANCE)
		{
			filter.AddRecipient(player);
		}
	}
	if (removeLocalPlayer)
	{
		filter.RemoveRecipient(this); // We play clientside for ourselves
	}

	if (filter.GetRecipientCount() > 0)
	{
		static int tocOn = CBaseEntity::PrecacheScriptSound("NeoPlayer.ThermOpticOn");
		static int tocOff = CBaseEntity::PrecacheScriptSound("NeoPlayer.ThermOpticOff");

		EmitSound_t params;
		params.m_bEmitCloseCaption = false;
		params.m_hSoundScriptHandle = (m_bInThermOpticCamo ? tocOn : tocOff);
		params.m_pOrigin = &GetAbsOrigin();
		params.m_nChannel = CHAN_VOICE; // NEO TODO (Adam) This doesn't change the channel this sound is played on, set correct channel in sound script

		EmitSound(filter, edict()->m_EdictIndex, params);
	}

	// The cloak-on flash is visible whether or not anyone hears the sound; turning cloak off does not flash
	if (m_bInThermOpticCamo)
	{
		m_botThermOpticCamoDisruptedTimer.Start(0.2f);
	}
}

void CNEO_Player::SetCloakState(bool state)
{
	m_bInThermOpticCamo = state;

	void (CBaseCombatWeapon:: * setShadowState)(int) = m_bInThermOpticCamo ? &CBaseCombatWeapon::AddEffects 
																		   : &CBaseCombatWeapon::RemoveEffects;

	for (int i = 0; i < MAX_WEAPONS; i++)
	{
		if (CBaseCombatWeapon* weapon = GetWeapon(i))
		{
			(weapon->*setShadowState)(EF_NOSHADOW);
		}
	}
}

void CNEO_Player::CloakFlash(float time)
{
	CRecipientFilter filter;
	filter.AddRecipientsByPVS(GetAbsOrigin());

	g_NEO_TE_TocFlash.r = 64;
	g_NEO_TE_TocFlash.g = 64;
	g_NEO_TE_TocFlash.b = 255;
	g_NEO_TE_TocFlash.m_vecOrigin = GetAbsOrigin();
	g_NEO_TE_TocFlash.exponent = 10;
	g_NEO_TE_TocFlash.m_fRadius = 96;
	g_NEO_TE_TocFlash.m_fTime = time ? time : 0.5;
	g_NEO_TE_TocFlash.m_fDecay = 192;

	g_NEO_TE_TocFlash.Create(filter);
}

void CNEO_Player::CheckThermOpticButtons()
{
	m_bLastTickInThermOpticCamo = m_bInThermOpticCamo;

	if ((m_afButtonPressed & IN_THERMOPTIC) && IsAlive())
	{
		if (GetClass() == NEO_CLASS_SUPPORT || GetClass() == NEO_CLASS_VIP)
		{
			return;
		}

		if (!m_bInThermOpticCamo && m_HL2Local.m_cloakPower >= MIN_CLOAK_AUX)
		{
			SetCloakState( true );
			CloakFlash();
		}
		else
		{
			SetCloakState( false );
		}
	}

	if (m_bInThermOpticCamo != m_bLastTickInThermOpticCamo)
	{
		PlayCloakSound();
	}
}

//-----------------------------------------------------------------------------
// Purpose: return true if given target can't be seen
// This has been repurposed for cloaking/fog of war logic
// to fit in with existing bot APIs
//-----------------------------------------------------------------------------
// Players this close touch, so the observer notices the target by bumping into it
constexpr float BUMP_REVEAL_RANGE = 16.0f;

// Skill ratio at which the notice hazard multiplier reaches zero, and the Hard ratio it is scaled to
constexpr float NOTICE_SKILL_RATIO_FLOOR = 0.27f;
constexpr float NOTICE_SKILL_RATIO_HARD = 0.45f;

static float GetBotNoticeSkillRatio()
{
	switch (neo_bot_difficulty.GetInt())
	{
	case CNEOBot::EASY:
		return sv_neo_bot_cloak_detection_threshold_ratio_easy.GetFloat();
	case CNEOBot::NORMAL:
		return sv_neo_bot_cloak_detection_threshold_ratio_normal.GetFloat();
	case CNEOBot::HARD:
		return sv_neo_bot_cloak_detection_threshold_ratio_hard.GetFloat();
	default:
		return sv_neo_bot_cloak_detection_threshold_ratio_expert.GetFloat();
	}
}

// One skill setting drives both the fog roll and the notice hazard, so difficulty is tuned in one place.
static float GetBotNoticeHazardScale()
{
	return Max(0.0f, (GetBotNoticeSkillRatio() - NOTICE_SKILL_RATIO_FLOOR) / (NOTICE_SKILL_RATIO_HARD - NOTICE_SKILL_RATIO_FLOOR));
}

// Answers from the latest sight check, which bots make through IsHiddenFromSight.
bool CNEO_Player::IsHiddenByFog(CBaseEntity* target) const
{
	auto targetPlayer = ToNEOPlayer(target);
	if (!targetPlayer || !IsIndexIntoPlayerArrayValid(targetPlayer->entindex()))
	{
		return false;
	}

	return m_playerFogCache[targetPlayer->entindex()].m_bIsHidden;
}

// Notice budgets use their own random stream, so they stay independent of any reseeding of the shared one.
class CNoticeRandomStream : public CUniformRandomStream
{
public:
	CNoticeRandomStream()
	{
		// seed from the clock so each server process draws a different sequence
		SetSeed(static_cast<int>(Plat_MSTime() & 0x7fffffff));
	}
};

// Returns null for a target the observer never has to notice.
CNEO_Player_FogCacheEntry* CNEO_Player::GetSightCacheEntry(CNEO_Player* targetPlayer) const
{
	if (!targetPlayer)
	{
		return nullptr;
	}

	if (NEORules()->IsTeamplay() && GetTeamNumber() == targetPlayer->GetTeamNumber())
	{
		// Teammates are always labeled with IFF, unless in DM
		return nullptr;
	}

	int playerIndex = targetPlayer->entindex();
	if (!IsIndexIntoPlayerArrayValid(playerIndex))
	{
		return nullptr;
	}

	// What a bot noticed about one life of a player says nothing about the next one, or about whoever takes the slot.
	CNEO_Player_FogCacheEntry& cacheEntry = m_playerFogCache[playerIndex];
	const int targetSerial = targetPlayer->GetRefEHandle().GetSerialNumber();
	if (cacheEntry.m_iTargetSerial != targetSerial || cacheEntry.m_iTargetTeam != targetPlayer->GetTeamNumber()
		|| cacheEntry.m_flTargetDeathTime != targetPlayer->GetDeathTime())
	{
		cacheEntry = CNEO_Player_FogCacheEntry();
		cacheEntry.m_iTargetSerial = targetSerial;
		cacheEntry.m_iTargetTeam = targetPlayer->GetTeamNumber();
		cacheEntry.m_flTargetDeathTime = targetPlayer->GetDeathTime();
	}

	return &cacheEntry;
}

// Bumping into someone gives them away, however well hidden.
bool CNEO_Player::NoticeByBump(CNEO_Player* targetPlayer, CNEO_Player_FogCacheEntry& cacheEntry) const
{
	if (GetAbsOrigin().DistToSqr(targetPlayer->GetAbsOrigin()) >= Square(BUMP_REVEAL_RANGE))
	{
		return false;
	}

	const float now = gpGlobals->curtime;
	cacheEntry.m_flUpdateTime = now;
	cacheEntry.m_flLastInView = now;
	cacheEntry.m_bNoticed = true;
	cacheEntry.m_flRollTime = now;
	cacheEntry.m_bRollHidden = false;
	cacheEntry.m_bIsHidden = false;
	return true;
}

void CNEO_Player::NoteOutOfSight(CNEO_Player* targetPlayer) const
{
	CNEO_Player_FogCacheEntry* cacheEntry = GetSightCacheEntry(targetPlayer);
	if (!cacheEntry || NoticeByBump(targetPlayer, *cacheEntry))
	{
		return;
	}

	cacheEntry->m_flLastOutOfSight = gpGlobals->curtime;
}

bool CNEO_Player::IsHiddenFromSight(CNEO_Player* targetPlayer, bool inView) const
{
	CNEO_Player_FogCacheEntry* pCacheEntry = GetSightCacheEntry(targetPlayer);
	if (!pCacheEntry)
	{
		return false;
	}

	CNEO_Player_FogCacheEntry& cacheEntry = *pCacheEntry;
	const float now = gpGlobals->curtime;
	if (cacheEntry.m_flUpdateTime == now)
	{
		return cacheEntry.m_bIsHidden;
	}

	if (NoticeByBump(targetPlayer, cacheEntry))
	{
		return false;
	}

	const float grace = sv_neo_bot_cloak_grace.GetFloat();
	bool seenAtOnce = false;
	const float noticeRate = GetCloakNoticeRate(targetPlayer, seenAtOnce);
	const float cloakRatio = seenAtOnce ? 0.0f : expf(-noticeRate);
	cacheEntry.m_flObscuredRatio = cloakRatio; // for debugging

	// A cloaked target, or an uncloaked one in the dark, must be noticed; any other target is plainly visible.
	const bool cloaked = targetPlayer->GetInThermOpticCamo() && !targetPlayer->IsCarryingGhost();
	const bool plain = !cloaked && seenAtOnce;

	// Notice accrues only over time the target stays in view; a gap longer than the grace starts a new exposure.
	if (inView)
	{
		// A sight check long after the last one cannot vouch for the time between them.
		constexpr float MAX_SIGHT_CHECK_GAP = 0.5f;
		const bool keptInView = cacheEntry.m_flLastInView >= 0.0f && cacheEntry.m_flLastInView == cacheEntry.m_flUpdateTime
			&& cacheEntry.m_flLastOutOfSight < cacheEntry.m_flLastInView && now - cacheEntry.m_flLastInView <= MAX_SIGHT_CHECK_GAP;
		if (!keptInView && (cacheEntry.m_flLastInView < 0.0f || now - cacheEntry.m_flLastInView > grace))
		{
			// Draw once per exposure, so query frequency cannot create extra chances.
			const float minUniform = 0.000001f;
			static CNoticeRandomStream s_noticeRandom;
			cacheEntry.m_flHazard = -logf(s_noticeRandom.RandomFloat(minUniform, 1.0f));
			cacheEntry.m_bNoticed = false;
		}
		const float dt = keptInView ? now - cacheEntry.m_flLastInView : 0.0f;
		cacheEntry.m_flLastInView = now;

		if (!cacheEntry.m_bNoticed)
		{
			// Fog is rolled apart below.
			cacheEntry.m_flHazard -= noticeRate * dt;
			cacheEntry.m_bNoticed = seenAtOnce || cacheEntry.m_flHazard <= 0.0f;
		}
	}
	cacheEntry.m_flUpdateTime = now;

	// Fog hides any target, noticed or not, re-rolled at human reaction time.
	if (now - cacheEntry.m_flRollTime >= 0.2f)
	{
		// Bot difficulty perception roll range
		// This value acts as the upper bound for the bot's detection "roll" as a proxy for skill.
		// Higher range = higher potential rolls = higher likelihood of exceeding the obscuredRatio (detect the target).
		const float fBotDifficultyRange = IsBot() ? GetBotNoticeSkillRatio() : 1.0f;

		// CBasePlayer's non-const EyePosition hides the const overload; the base one still calls it virtually.
		const float fogRatio = GetFogObscuredRatio(CBaseCombatCharacter::EyePosition().DistTo(targetPlayer->WorldSpaceCenter()));
		cacheEntry.m_bRollHidden = RandomFloat(0.0f, fBotDifficultyRange) < fogRatio;
		cacheEntry.m_flRollTime = now;
	}

	const bool unnoticed = !plain && !(cacheEntry.m_bNoticed && now - cacheEntry.m_flLastInView <= grace);
	cacheEntry.m_bIsHidden = cacheEntry.m_bRollHidden || unnoticed;
	return cacheEntry.m_bIsHidden;
}

//-----------------------------------------------------------------------------
// Purpose: return 0-1 ratio where zero is not obscured, and 1 is completely obscured
// Including cloak for players
//-----------------------------------------------------------------------------
float CNEO_Player::GetFogObscuredRatio( CBaseEntity *target ) const
{
	if ( !target )
		return 0.0f;

	const float range = CBaseCombatCharacter::EyePosition().DistTo( target->WorldSpaceCenter() );
	const float flFogRatio = GetFogObscuredRatio( range );

	auto targetPlayer = ToNEOPlayer( target );
	if ( targetPlayer )
	{
		bool seenAtOnce = false;
		const float noticeRate = GetCloakNoticeRate(targetPlayer, seenAtOnce);
		const float flCloakRatio = seenAtOnce ? 0.0f : expf(-noticeRate);
		return 1.0f - ( 1.0f - flFogRatio ) * ( 1.0f - flCloakRatio );
	}

	return flFogRatio;
}

//-----------------------------------------------------------------------------
// Purpose: return 0-1 ratio where zero is not obscured, and 1 is completely obscured
//-----------------------------------------------------------------------------
float CNEO_Player::GetFogObscuredRatio( float range ) const
{
	auto controller = m_Local.m_PlayerFog.m_hCtrl.Get();

	if ( controller )
	{
		const fogparams_t &fog = controller->m_fog;

		if ( !fog.enable )
			return 0.0f;

		float ratio = RemapValClamped( range, fog.start, fog.end, 0.0f, 1.0f );
		ratio = MIN( ratio, fog.maxdensity );
		return ratio;
	}

	return 0.0f;
}

// Notice cue rates per second, before skill, gaze and range
constexpr float NOTICE_STAND_RATE = 0.114f;
constexpr float NOTICE_LIGHT_RATE = 0.599198f;
constexpr float NOTICE_MOTION_RATE = 10.0f;
constexpr float NOTICE_NEAR_RATE = 1.2f;
constexpr float NOTICE_BLOOD_RATE = 0.2f;
// Blood on a moving target reads as splatter floating across the room, so it multiplies the motion cue
constexpr float NOTICE_BLOOD_MOTION = 4.0f;
// Past a few hits, more splatter adds little to what an observer sees
constexpr int NOTICE_BLOOD_FULL_INJURIES = 3;
// Speed at which the motion cue is half strength
constexpr float NOTICE_MOTION_SPEED = 200.0f;
// Nearness starts to count inside this range and is full well inside it
constexpr float NOTICE_NEAR_RANGE = 600.0f;
// Range term falls to half at the falloff range; the scale makes it one at a typical engagement range
constexpr float NOTICE_FALLOFF_RANGE = 2000.0f;
constexpr float NOTICE_RANGE_SCALE = 1.09f;
// Share of a cue that still shows through a cloak
constexpr float CLOAK_LIGHT_SHOWS = 0.6f;
constexpr float CLOAK_MOTION_SHOWS = 0.2f;
constexpr float CLOAK_NEAR_SHOWS = 0.5f;

//-----------------------------------------------------------------------------
// Purpose: return the notice rate per second for a hidden target; seenAtOnce is set when the target is noticed at once
// NEO JANK: If this function is too expensive,
// players may report that the game gets laggy when in line of sight bots.
//-----------------------------------------------------------------------------
float CNEO_Player::GetCloakNoticeRate(CNEO_Player* target, bool& seenAtOnce) const
{
	VPROF_BUDGET(__FUNCTION__, "NextBotExpensive");
	seenAtOnce = false;

	if (!target)
	{
		seenAtOnce = true;
		return 0.0f;
	}

	if ( NEORules()->IsTeamplay()
		&& (GetTeamNumber() == target->GetTeamNumber()) )
	{
		// Teammates are always labeled with IFF markers, unless in free-for-all game modes
		seenAtOnce = true;
		return 0.0f;
	}

	if (target->IsCarryingGhost())
	{
		seenAtOnce = true;
		return 0.0f;
	}

	// Cloaking on and unsuppressed fire flash the target into full view.
	if (target->GetBotCloakStateDisrupted())
	{
		seenAtOnce = true;
		return 0.0f;
	}

	float flLight = 0.5f; // not yet on the mesh: assume middling light
	const CNavArea *area = target->GetLastKnownArea();
	if (area)
	{
		flLight = Clamp(area->GetLightIntensity(target->GetAbsOrigin()), 0.0f, 1.0f);
	}

	// Night vision lifts dark areas for the observer, short of full light.
	if (m_bInVision && HasNightVision())
	{
		flLight = Max(flLight, sv_neo_bot_night_floor.GetFloat());
	}

	// Lit-ness runs from 0 in the dark band to 1 in the lit band.
	const float darkLight = sv_neo_bot_light_dark.GetFloat();
	const float litLight = Max(sv_neo_bot_light_lit.GetFloat(), darkLight + 0.01f);
	const float lit = Clamp((flLight - darkLight) / (litLight - darkLight), 0.0f, 1.0f);

	// An uncloaked target is obscured only below the lit band.
	const bool cloaked = target->GetInThermOpticCamo() || sv_neo_bot_cloak_debug_perceive_always_on.GetBool();
	if (!cloaked && lit >= 1.0f)
	{
		seenAtOnce = true;
		return 0.0f; // Not obscured
	}

	const float difficulty = GetBotNoticeHazardScale();
	const float revealDegrees = sv_neo_bot_cloak_reveal_degrees.GetFloat();

	// Compute how closely player is looking at the target
	Vector vEyeForward;
	AngleVectors(pl.v_angle, &vEyeForward);
	Vector vToTarget = target->WorldSpaceCenter() - (GetAbsOrigin() + GetViewOffset());
	const float flRange = vToTarget.NormalizeInPlace();
	const float flDot = vEyeForward.Dot(vToTarget);

	// If the aim is close on target, consider the target spotted
	if (flDot > cosf(DEG2RAD(revealDegrees)))
	{
		seenAtOnce = true;
		return 0.0f;
	}

	const float speedSqr = target->GetAbsVelocity().LengthSqr();
	const float motion = speedSqr / (Square(NOTICE_MOTION_SPEED) + speedSqr);
	// Peripheral vision still catches motion.
	const float gaze = motion + (1.0f - motion) * Square(Max(0.0f, flDot));
	// Range dims every cue gently; only up close does nearness become a cue of its own.
	const float range = NOTICE_RANGE_SCALE / (1.0f + Square(flRange / NOTICE_FALLOFF_RANGE));
	const float minRange = 1.0f;
	const float nearness = Clamp(Square(NOTICE_NEAR_RANGE / Max(flRange, minRange)) - 1.0f, 0.0f, 1.0f);
	const float standing = (target->GetFlags() & FL_DUCKING) ? 0.0f : 1.0f;
	// Blood decals cover the cloak material, but they are small and only show where there is light to see them.
	const float blood = lit * Min(target->GetBotDetectableBleedingInjuryEvents(), NOTICE_BLOOD_FULL_INJURIES)
		/ static_cast<float>(NOTICE_BLOOD_FULL_INJURIES);

	// Each cue the target gives away adds its own rate; a target that gives away none keeps only the quiet rate.
	const float quietRate = sv_neo_bot_notice_quiet_rate.GetFloat();
	const float scale = sv_neo_bot_notice_rate.GetFloat() * difficulty * gaze * range;
	const float bloodyMotion = motion * (1.0f + NOTICE_BLOOD_MOTION * blood);
	float rate = scale * (quietRate + NOTICE_STAND_RATE * standing + NOTICE_LIGHT_RATE * lit
		+ NOTICE_MOTION_RATE * bloodyMotion + NOTICE_NEAR_RATE * nearness + NOTICE_BLOOD_RATE * blood);

	if (cloaked)
	{
		float vision = 1.0f;
		if (GetClass() == NEO_CLASS_ASSAULT)
		{
			// motion vision picks out a moving cloak; bots are taken to use it whenever the target moves
			vision += sv_neo_bot_cloak_assault.GetFloat() * motion;
		}
		else if (GetClass() == NEO_CLASS_SUPPORT)
		{
			vision = sv_neo_bot_cloak_support.GetFloat();
		}

		// The cloak hides part of the light, motion and nearness cues.
		const float cloakRate = scale * vision * (quietRate + NOTICE_STAND_RATE * standing
			+ CLOAK_LIGHT_SHOWS * NOTICE_LIGHT_RATE * lit + CLOAK_MOTION_SHOWS * NOTICE_MOTION_RATE * bloodyMotion
			+ CLOAK_NEAR_SHOWS * NOTICE_NEAR_RATE * nearness + NOTICE_BLOOD_RATE * blood);

		// A cloak never makes a target easier to notice than it would be uncloaked.
		rate = (lit >= 1.0f) ? cloakRate : Min(cloakRate, rate);
	}

	return Min(sv_neo_bot_notice_rate_max.GetFloat(), rate);
}

void CNEO_Player::PostThink(void)
{
	BaseClass::PostThink();

	if (!IsAlive())
	{
		// Undo aim zoom if just died
		if (m_bFirstDeathTick)
		{
			m_bFirstDeathTick = false;

			Weapon_SetZoom(false);
			m_bInVision = m_bInThermOpticCamo =false;
			m_bInLean = NEO_LEAN_NONE;
		}

		auto observerMode = GetObserverMode();
		if ((observerMode == OBS_MODE_DEATHCAM || observerMode == OBS_MODE_NONE) && gpGlobals->curtime >= (GetDeathTime() + sv_neo_death_animation_time.GetFloat()))
		{ 
			SetObserverMode(OBS_MODE_IN_EYE);
		}

		if (observerMode == OBS_MODE_CHASE || observerMode == OBS_MODE_IN_EYE)
		{
			auto target = GetObserverTarget();
			if (!IsValidObserverTarget(target))
			{
				auto nextTarget = FindNextObserverTarget(false);
				if (nextTarget && nextTarget != target)
				{
					SetObserverTarget(nextTarget);
				}
			}
		}

		return;
	}
	else
	{
		m_bFirstDeathTick = true;
	}

	CheckLeanButtons();

	CheckAimButtons();

	if (auto *pNeoWep = static_cast<CNEOBaseCombatWeapon *>(GetActiveWeapon()))
	{
		if (m_afButtonPressed & IN_DROP)
		{
			Vector eyeForward;
			EyeVectors(&eyeForward);
			const float forwardOffset = 250.0f;
			eyeForward *= forwardOffset;
			Weapon_Drop(pNeoWep, NULL, &eyeForward);
		}
	}
}

void CNEO_Player::PlayerDeathThink()
{
	if (NEORules()->GetGameType() == NEO_GAME_TYPE_TUT)
	{	// no respawning in TUT gamemode if team class and weapon enforced, NEO TODO (Adam) look at this later
		return;
	}
	if (m_nButtons & ~IN_SCORE)
	{
		m_bEnterObserver = true;
	}
	BaseClass::PlayerDeathThink();
}

void CNEO_Player::Weapon_AimToggle(CNEOBaseCombatWeapon *pNeoWep, const NeoWeponAimToggleE toggleType)
{
	if (IsAllowedToZoom(pNeoWep))
	{
		if (toggleType != NEO_TOGGLE_FORCE_UN_AIM)
		{
			Weapon_SetZoom(!IsInAim());
		}
		else if (toggleType != NEO_TOGGLE_FORCE_AIM)
		{
			Weapon_SetZoom(false);
		}
	}
}

void CNEO_Player::SetNameDupePos(const int dupePos)
{
	m_szNameDupePos = dupePos;
	m_szNeoNameWDupeIdxNeedUpdate = true;
}

int CNEO_Player::NameDupePos() const
{
	return m_szNameDupePos;
}

const char *CNEO_Player::GetNeoClantag() const
{
	if (!sv_neo_clantag_allow.GetBool())
	{
		return "";
	}
#ifdef DEBUG
	const char *overrideClantag = sv_neo_dev_test_clantag.GetString();
	if (overrideClantag && overrideClantag[0])
	{
		return overrideClantag;
	}
#endif
	return m_szNeoClantag.Get();
}

const char *CNEO_Player::InternalGetNeoPlayerName(const CNEO_Player *viewFrom) const
{
	const bool nameFetchWantNeoName = (viewFrom) ? viewFrom->m_bClientWantNeoName : m_bClientWantNeoName;

	const int dupePos = m_szNameDupePos;
	if (nameFetchWantNeoName && m_szNeoName.Get()[0] != '\0')
	{
		const char *neoName = m_szNeoName.Get();
		if (dupePos > 0)
		{
			if (m_szNeoNameWDupeIdxNeedUpdate)
			{
				m_szNeoNameWDupeIdxNeedUpdate = false;
				V_snprintf(m_szNeoNameWDupeIdx, sizeof(m_szNeoNameWDupeIdx), "%s (%d)", neoName, dupePos);
			}
			return m_szNeoNameWDupeIdx;
		}
		return neoName;
	}

	const char *stndName = const_cast<CNEO_Player *>(this)->GetPlayerName();
	if (nameFetchWantNeoName && dupePos > 0)
	{
		if (m_szNeoNameWDupeIdxNeedUpdate)
		{
			m_szNeoNameWDupeIdxNeedUpdate = false;
			V_snprintf(m_szNeoNameWDupeIdx, sizeof(m_szNeoNameWDupeIdx), "%s (%d)", stndName, dupePos);
		}
		return m_szNeoNameWDupeIdx;
	}
	return stndName;
}

const char *CNEO_Player::GetNeoPlayerName(const CNEO_Player *viewFrom) const
{
	if (viewFrom && viewFrom->m_bClientStreamermode && viewFrom->entindex() != entindex())
	{
		[[maybe_unused]] uchar32 u32Out;
		bool bError = false;
		const char *pSzName = InternalGetNeoPlayerName(viewFrom);
		const int iSize = Q_UTF8ToUChar32(pSzName, u32Out, bError);
		if (!bError) V_memcpy(gStreamerModeNames[entindex()], pSzName, iSize);
		return gStreamerModeNames[entindex()];
	}
	return InternalGetNeoPlayerName(viewFrom);
}

const char *CNEO_Player::GetNeoPlayerNameDirect() const
{
	return m_bNeoNameHasSet ? m_szNeoName.Get() : NULL;
}

bool CNEO_Player::SetNeoPlayerName(const char *newNeoName)
{
	// NEO NOTE (nullsystem): Generally it's never NULL but just incase
	if (newNeoName)
	{
		if (FStrEq(newNeoName, "#empty"))
		{
			m_szNeoName.GetForModify()[0] = '\0';
			m_bNeoNameHasSet = false;
		}
		else
		{
			V_memcpy(m_szNeoName.GetForModify(), newNeoName, sizeof(m_szNeoName)-1);
			m_bNeoNameHasSet = (m_szNeoName.Get()[0] != 0);
		}
		return m_bNeoNameHasSet;
	}
	return false;
}

void CNEO_Player::SetClientWantNeoName(const bool b)
{
	m_bClientWantNeoName = b;
}

void CNEO_Player::SetClass(int neoClass)
{
	if (neoClass <= NEO_CLASS_RANDOM || neoClass >= NEO_CLASS__ENUM_COUNT)
		return;

	m_iNeoClass.Set(neoClass);
	if (CTeam* team = GetTeam())
	{
		team->UpdateClassCounts();
	}
}

void CNEO_Player::Weapon_SetZoom(const bool bZoomIn)
{
	if (bZoomIn == m_bInAim)
	{
		return;
	}

	ShowCrosshair(bZoomIn);

	if (SetScopedZoom(bZoomIn))
	{
		return;
	}

	const int fov = GetDefaultFOV();
	SetFOV(static_cast<CBaseEntity *>(this), bZoomIn ? NeoAimFOV(fov, GetActiveWeapon()) : fov, NEO_ZOOM_SPEED);
	m_bInAim = bZoomIn;
}

// Purpose: Suicide, but cancel the point loss.
void CNEO_Player::SoftSuicide(void)
{
	if (IsDead())
	{
		Assert(false); // This should never get called on a dead client
		return;
	}

	m_fNextSuicideTime = gpGlobals->curtime;

	CommitSuicide();

	// HL2DM code will decrement, so we cancel it here
	IncrementFragCount(1);

	// Gamerules event will decrement, so we cancel it here
	if (NEORules()->GetRoundStatus() != NeoRoundStatus::Pause)
	{
		m_iXP.GetForModify() += 1;
	}
}

bool CNEO_Player::HandleCommand_JoinTeam( int team )
{
	const bool isAllowedToJoin = ProcessTeamSwitchRequest(team);

	if (isAllowedToJoin)
	{
		SetPlayerTeamModel();

		CRecipientFilter filterNonStreamers;
		CRecipientFilter filterStreamers;
		filterNonStreamers.MakeReliable();
		filterStreamers.MakeReliable();
		for (int i = 1; i <= gpGlobals->maxClients; ++i)
		{
			auto neoPlayer = static_cast<CNEO_Player *>(UTIL_PlayerByIndex(i));
			if (neoPlayer)
			{
				if (neoPlayer->m_bClientStreamermode)
				{
					filterStreamers.AddRecipient(neoPlayer);
				}
				else
				{
					filterNonStreamers.AddRecipient(neoPlayer);
				}
			}
		}
		UTIL_ClientPrintFilter(filterNonStreamers, HUD_PRINTTALK,
							   "%s1 joined team %s2\n", GetNeoPlayerName(), GetTeam()->GetName());
		UTIL_ClientPrintFilter(filterStreamers, HUD_PRINTTALK, "Player joined team %s1\n", GetTeam()->GetName());
	}

	if (isAllowedToJoin && NEORules()->GetForcedClass() >= 0 && NEORules()->GetForcedWeapon() >= 0)
	{
		respawn(this, false);
	}

	return isAllowedToJoin;
}

bool CNEO_Player::ClientCommand( const CCommand &args )
{
	if (FStrEq(args[0], "playerstate_reverse"))
	{
		if (ShouldRunRateLimitedCommand(args))
		{
			// Player is reversing their HUD team join choice,
			// so allow instantly switching teams again.
			m_flNextTeamChangeTime = 0;
		}
		return true;
	}
	else if (FStrEq(args[0], "menuselect"))
	{
		if (args.ArgC() < 2)
		{
			return true;
		}
		const int slot = atoi(args[1]);

		switch (m_eMenuSelectType)
		{
		case MENU_SELECT_TYPE_PAUSE:
			m_eMenuSelectType = MENU_SELECT_TYPE_NONE;
			if (slot == PAUSE_MENU_SELECT_SHORT || slot == PAUSE_MENU_SELECT_LONG)
			{
				// When a pause requested, this will activate either:
				// - If during freezetime, immediate pausing
				// - If during live-round, after round finishes pausing
				NEORules()->m_iPausingTeam = GetTeamNumber();
				NEORules()->m_iPausingRound = NEORules()->roundNumber() + 1;
				NEORules()->m_flPauseDur = (slot == PAUSE_MENU_SELECT_SHORT) ? 60.0f : 180.0f;

				char szPauseMsg[128];
				V_sprintf_safe(szPauseMsg, "Pause requested by %s. Pausing the match %s for %s.",
							   (GetTeamNumber() == TEAM_JINRAI) ? "Jinrai" : "NSF",
							   (NEORules()->GetRoundStatus() == NeoRoundStatus::PreRoundFreeze) ?
								   "immediately" : "when the round ends",
							   (slot == PAUSE_MENU_SELECT_SHORT) ? "1 minute" : "3 minutes");
				UTIL_ClientPrintAll(HUD_PRINTTALK, szPauseMsg);
			}
			break;
		default:
			break;
		}

		return true;
	}
	else if (FStrEq(args[0], "spectatortakeoverplayer"))
	{
		if (args.ArgC() < 2)
		{
			return false;
		}

		int targetIndex = V_atoi(args[1]);
		CBaseEntity* pTarget = UTIL_PlayerByUserId(targetIndex);
		CNEO_Player* pPlayerToTakeover = ToNEOPlayer(pTarget);

		if (pPlayerToTakeover)
		{
			SpectatorTryReplacePlayer(pPlayerToTakeover);
		}
		else
		{
			return false;
		}

		return true;
	}
	else if (FStrEq(args[0], "spec_player_entity_number"))
	{
		int observerMode = GetObserverMode();
		if (observerMode > OBS_MODE_FIXED && args.ArgC() == 2)
		{
			int targetEntIndex = atoi( args[1] );
			CBasePlayer* target = UTIL_PlayerByIndex(targetEntIndex);

			if (SetObserverTarget( target )) {
				m_bForcedObserverMode = false;
				if (observerMode != OBS_MODE_IN_EYE && observerMode != OBS_MODE_CHASE)
				{
					SetObserverMode(OBS_MODE_IN_EYE);
				}
			}
		}
		return true;
	}
	else if ( FStrEq(args[0], "spectate_fastest_player" ))
	{
		int observerMode = GetObserverMode();
		if ( observerMode > OBS_MODE_FIXED )
		{
			float fastestSpeedSquared = 0;
			CBaseEntity* pFastestEntity = nullptr;
			for (int i = 1; i <= gpGlobals->maxClients; i++)
			{
				CBaseEntity* pPlayer = UTIL_EntityByIndex(i);
				if (pPlayer && pPlayer->GetAbsVelocity().LengthSqr() > fastestSpeedSquared)
				{
					fastestSpeedSquared = pPlayer->GetAbsVelocity().LengthSqr();
					pFastestEntity = pPlayer;
				}
			}
			
			if (SetObserverTarget( pFastestEntity )) {
				m_bForcedObserverMode = false;
				if (observerMode != OBS_MODE_IN_EYE && observerMode != OBS_MODE_CHASE)
				{
					SetObserverMode(OBS_MODE_IN_EYE);
				}
			}
		}

		return true;
	}
	else if ( FStrEq(args[0], "spectate_last_hurt" ))
	{
		int observerMode = GetObserverMode();
		if ( observerMode > OBS_MODE_FIXED )
		{
			CBaseEntity* pPlayer = UTIL_EntityByIndex(NEORules()->GetLastHurt());
			if (SetObserverTarget( pPlayer )) {
				m_bForcedObserverMode = false;
				if (observerMode != OBS_MODE_IN_EYE && observerMode != OBS_MODE_CHASE)
				{
					SetObserverMode(OBS_MODE_IN_EYE);
				}
			}
		}

		return true;
	}
	else if ( FStrEq(args[0], "spectate_last_shooter" ))
	{
		int observerMode = GetObserverMode();
		if ( observerMode > OBS_MODE_FIXED )
		{
			CBaseEntity* pPlayer = UTIL_EntityByIndex(NEORules()->GetLastShooter());
			if (SetObserverTarget( pPlayer )) {
				m_bForcedObserverMode = false;
				if (observerMode != OBS_MODE_IN_EYE && observerMode != OBS_MODE_CHASE)
				{
					SetObserverMode(OBS_MODE_IN_EYE);
				}
			}
		}

		return true;
	}
	else if ( FStrEq(args[0], "spectate_last_event" ))
	{
		int observerMode = GetObserverMode();
		if ( observerMode > OBS_MODE_FIXED )
		{
			CBaseEntity* pPlayer = UTIL_EntityByIndex(NEORules()->GetLastEvent());
			if (SetObserverTarget( pPlayer )) {
				m_bForcedObserverMode = false;
				if (observerMode != OBS_MODE_IN_EYE && observerMode != OBS_MODE_CHASE)
				{
					SetObserverMode(OBS_MODE_IN_EYE);
				}
			}
		}

		return true;
	}
	else if ( FStrEq(args[0], "spectate_last_attacker" ))
	{
		int observerMode = GetObserverMode();
		if ( observerMode > OBS_MODE_FIXED )
		{
			CBaseEntity* pPlayer = UTIL_EntityByIndex(NEORules()->GetLastAttacker());
			if (SetObserverTarget( pPlayer )) {
				m_bForcedObserverMode = false;
				if (observerMode != OBS_MODE_IN_EYE && observerMode != OBS_MODE_CHASE)
				{
					SetObserverMode(OBS_MODE_IN_EYE);
				}
			}
		}

		return true;
	}
	else if ( FStrEq(args[0], "spectate_last_killer" ))
	{
		int observerMode = GetObserverMode();
		if ( observerMode > OBS_MODE_FIXED )
		{
			CBaseEntity* pPlayer = UTIL_EntityByIndex(NEORules()->GetLastKiller());
			if (SetObserverTarget( pPlayer )) {
				m_bForcedObserverMode = false;
				if (observerMode != OBS_MODE_IN_EYE && observerMode != OBS_MODE_CHASE)
				{
					SetObserverMode(OBS_MODE_IN_EYE);
				}
			}
		}

		return true;
	}
	else if ( FStrEq(args[0], "spectate_last_ghoster" ))
	{
		int observerMode = GetObserverMode();
		if ( observerMode > OBS_MODE_FIXED )
		{
			CBaseEntity* pPlayer = UTIL_EntityByIndex(NEORules()->GetLastGhoster());
			if (SetObserverTarget( pPlayer )) {
				m_bForcedObserverMode = false;
				if (observerMode != OBS_MODE_IN_EYE && observerMode != OBS_MODE_CHASE)
				{
					SetObserverMode(OBS_MODE_IN_EYE);
				}
			}
		}

		return true;
	}

	return BaseClass::ClientCommand(args);
}

void CNEO_Player::CreateViewModel( int index )
{
	Assert( index >= 0 && index < MAX_VIEWMODELS );
	Assert(MUZZLE_FLASH_VIEW_MODEL_INDEX != index && MUZZLE_FLASH_VIEW_MODEL_INDEX < MAX_VIEWMODELS);

	if ( !GetViewModel( index ) )
	{
		CNEOPredictedViewModel* vm = (CNEOPredictedViewModel*)CreateEntityByName("neo_predicted_viewmodel");
		if (vm)
		{
			vm->SetAbsOrigin(GetAbsOrigin());
			vm->SetOwner(this);
			vm->SetIndex(index);
			DispatchSpawn(vm);
			vm->FollowEntity(this, false);
			m_hViewModel.Set(index, vm);
			vm->AddEffects(EF_NODRAW);
		}
	}

	if ( !GetViewModel(MUZZLE_FLASH_VIEW_MODEL_INDEX))
	{
		auto* vmm = (CNEOPredictedViewModelMuzzleFlash*)CreateEntityByName("neo_predicted_viewmodel_muzzleflash");
		if (!vmm)
		{
			Assert(false);
			return;
		}
		
		CBaseViewModel* vm = GetViewModel();
		if (!vm)
		{
			Assert(false);
			return;
		}

		vmm->SetAbsOrigin(vm->GetAbsOrigin());
		vmm->SetOwner(this);
		vmm->SetParent(vm);
		DispatchSpawn(vmm);
		m_hViewModel.Set(MUZZLE_FLASH_VIEW_MODEL_INDEX, vmm);
	}
}

bool CNEO_Player::BecomeRagdollOnClient( const Vector &force )
{
	if (GetClass() != NEO_CLASS_JUGGERNAUT)
	{
		return BaseClass::BecomeRagdollOnClient(force);
	}
	else
	{
		return false;
	}
}

void CNEO_Player::StartShowDmgStats(const CTakeDamageInfo *info)
{
	// Notify the client to both print out in console and show UI stats
	CSingleUserRecipientFilter filter(this);
	filter.MakeReliable();

	UserMessageBegin(filter, "KillerDamageInfo");
	{
		short attackerIdx = 0;
		auto *neoAttacker = info ? ToNEOPlayer(info->GetAttacker()) : nullptr;
		auto *killedWithInflictor = info ? info->GetInflictor() : nullptr;
		const char *killedWithName = "";
		if (neoAttacker)
		{
			attackerIdx = static_cast<short>(neoAttacker->entindex());

			if (killedWithInflictor)
			{
				const bool inflictorIsPlayer = (ToNEOPlayer(killedWithInflictor) != nullptr);
				if (inflictorIsPlayer)
				{
					const auto *neoActiveWep = static_cast<CNEOBaseCombatWeapon *>(neoAttacker->GetActiveWeapon());
					if (neoAttacker->entindex() == entindex())
					{
						// NEO NOTE (nullsystem): This is a suicide kill, only explosive weapons makes sense
						// Otherwise this could either be "kill" command or by map but still registers as player (EX: leech in ntre_rogue_ctg)
						// For now we cannot tell EX: leech from kill comamnd so just leave it blank for that here
						killedWithName = (neoActiveWep && (neoActiveWep->GetNeoWepBits() & NEO_WEP_EXPLOSIVE)) ? neoActiveWep->GetPrintName() : "";
					}
					else
					{
						killedWithName = (neoActiveWep) ? neoActiveWep->GetPrintName() : "";
					}
				}
				else
				{
					killedWithName = killedWithInflictor->GetClassname();
				}
			}
			if (!Q_strcmp(killedWithName, "neo_grenade_frag")) { killedWithName = "Frag Grenade"; }
			if (!Q_strcmp(killedWithName, "neo_deployed_detpack")) { killedWithName = "Remote Detpack"; }
		}
		else if (killedWithInflictor)
		{
			// Set it to NEO_ENVIRON_KILLED to indicate the map killed the player
			attackerIdx = NEO_ENVIRON_KILLED;
			killedWithName = killedWithInflictor->GetClassname();
		}
		WRITE_SHORT(attackerIdx);
		WRITE_STRING(killedWithName);

		AttackersTotals atkTotals[MAX_PLAYERS_ARRAY_SAFE] = {};
		int iAtkSize = 0;
		int iMaxDmgs = 0;
		int iMaxHits = 0;

		// Send server's per-player damage stats. This is the proper damage and
		// hit count on player's death.
		const int thisIdx = entindex();
		for (int pIdx = 1; pIdx <= gpGlobals->maxClients; ++pIdx)
		{
			if (pIdx == thisIdx)
			{
				continue;
			}

			auto *pNeoOther = static_cast<CNEO_Player *>(UTIL_PlayerByIndex(pIdx));
			if (!pNeoOther || pNeoOther->IsHLTV())
			{
				continue;
			}

			const int iDealtDmgs = pNeoOther->m_riAttackersScores[thisIdx];
			const int iDealtHits = pNeoOther->m_riAttackersHits[thisIdx];
			const int iTakenDmgs = m_riAttackersScores[pIdx];
			const int iTakenHits = m_riAttackersHits[pIdx];

			if ((iDealtDmgs > 0 && iDealtHits > 0) || (iTakenDmgs > 0 && iTakenHits > 0))
			{
				AttackersTotals *atk = &atkTotals[iAtkSize++];
				atk->iUserID = pNeoOther->GetUserID();
				atk->iDealtDmgs = iDealtDmgs;
				atk->iDealtHits = iDealtHits;
				atk->iTakenDmgs = iTakenDmgs;
				atk->iTakenHits = iTakenHits;

				iMaxDmgs = Max(iMaxDmgs, Max(iTakenDmgs, iDealtDmgs));
				iMaxHits = Max(iMaxHits, Max(iTakenHits, iDealtHits));
			}
		}

		// CTG will never hit more than 255 per person, and improbable for hits per person
		// But for juggernaut or respawns in a round, this can happen
		ENEOCompactMsgFlag flags = 0;
		if (iMaxDmgs <= UCHAR_MAX) flags |= NEO_COMPACT_MSG_FLAG_DMGS;
		if (iMaxHits <= UCHAR_MAX) flags |= NEO_COMPACT_MSG_FLAG_HITS;

		const int iWriteSize = 2 + (V_strlen(killedWithName) + 1) + 1 + 1;

		int iDmgInfoWriteSize = 4;
		iDmgInfoWriteSize += (flags & NEO_COMPACT_MSG_FLAG_DMGS) ? 2 : 4;
		iDmgInfoWriteSize += (flags & NEO_COMPACT_MSG_FLAG_HITS) ? 2 : 4;

		// Improbable it'll happen but just in-case
		int iAtkFirstSize = iAtkSize;
		if ((iWriteSize + (iAtkSize * iDmgInfoWriteSize)) > MAX_USER_MSG_DATA)
		{
			const int iFreeSpace = MAX_USER_MSG_DATA - iWriteSize;
			iAtkFirstSize = iFreeSpace / iDmgInfoWriteSize;
			flags |= NEO_COMPACT_MSG_FLAG_EXTRA;
		}

		// MAX_PLAYERS fits in a byte
		WRITE_BYTE(static_cast<char>(iAtkFirstSize));
		WRITE_BYTE(flags);

		for (int i = 0; i < iAtkSize; ++i)
		{
			if (i == iAtkFirstSize)
			{
				MessageEnd();
				UserMessageBegin(filter, "KillerDamageInfoExtra");
				WRITE_BYTE(static_cast<char>(iAtkSize - iAtkFirstSize));
				WRITE_BYTE(flags);
			}

			const AttackersTotals *atk = &atkTotals[i];
			WRITE_LONG(atk->iUserID);
			if (flags & NEO_COMPACT_MSG_FLAG_DMGS)
			{
				WRITE_BYTE(static_cast<unsigned char>(atk->iDealtDmgs));
				WRITE_BYTE(static_cast<unsigned char>(atk->iTakenDmgs));
			}
			else
			{
				WRITE_SHORT(static_cast<short>(atk->iDealtDmgs));
				WRITE_SHORT(static_cast<short>(atk->iTakenDmgs));
			}

			if (flags & NEO_COMPACT_MSG_FLAG_HITS)
			{
				WRITE_BYTE(static_cast<unsigned char>(atk->iDealtHits));
				WRITE_BYTE(static_cast<unsigned char>(atk->iTakenHits));
			}
			else
			{
				WRITE_SHORT(static_cast<short>(atk->iDealtHits));
				WRITE_SHORT(static_cast<short>(atk->iTakenHits));
			}
		}
	}
	MessageEnd();
}

void CNEO_Player::AddPoints(int score, bool bAllowNegativeScore, bool bIgnorePlayerTakeover)
{
	if (!bIgnorePlayerTakeover && m_hSpectatorTakeoverPlayerTarget.Get())
	{
		if (score >= 0)
		{
			// Reward possessed/bot for takeover player's actions
			m_hSpectatorTakeoverPlayerTarget->AddPoints(score, false);
			return;
		}
		// If a player made a mistake while taking over another player, continue to penalize them
	}

	// Positive score always adds
	if (score < 0)
	{
		if (!bAllowNegativeScore)
		{
			if (m_iXP < 0)		// Can't go more negative
				return;

			if (-score > m_iXP)	// Will this go negative?
			{
				score = -m_iXP;		// Sum will be 0
			}
		}
	}

	int oldRank = GetRank(m_iXP);
	m_iXP += score;
	//pl.frags = m_iFrags; NEO TODO (Adam) Is this actually used anywhere? should we include a xp field in CPlayerState ?
	int newRank = GetRank(m_iXP);
	if (oldRank == newRank)
	{
		return;
	}

	IGameEvent* event = gameeventmanager->CreateEvent("player_rankchange");
	if (event)
	{
		event->SetInt("userid", GetUserID());
		event->SetInt("oldrank", oldRank);
		event->SetInt("newrank", newRank);

		gameeventmanager->FireEvent(event);
	}
}

ConVar cl_neo_spec_auto_observe_killer_if_observing_victim("cl_neo_spec_auto_observe_killer_if_observing_victim", "1", FCVAR_CLIENTDLL | FCVAR_ARCHIVE | FCVAR_USERINFO, "If the current observer target is killed when in eye or following, switch observer target to the killer", true, 0, true, 1);
void CNEO_Player::Event_Killed( const CTakeDamageInfo &info )
{
	CBaseEntity* pAttacker = info.GetAttacker();
	if (pAttacker && pAttacker->IsPlayer()) // we can only have players as a spectate target atm
	{
		NEORules()->SetLastKiller(pAttacker->entindex());
		for (int i = 1; i <= gpGlobals->maxClients; i++)
		{
			CBasePlayer* pObserver = dynamic_cast<CBasePlayer*>(UTIL_EntityByIndex(i));
			if (pObserver && pObserver->IsObserver() && pObserver->GetObserverTarget() == this && (pObserver->GetObserverMode() == OBS_MODE_IN_EYE || pObserver->GetObserverMode() == OBS_MODE_CHASE))
			{
				const char* changeTarget = engine->GetClientConVarValue(pObserver->entindex(), "cl_neo_spec_auto_observe_killer_if_observing_victim");
				if (changeTarget && *changeTarget && (V_atoi(changeTarget) != 0))
				{
					pObserver->SetObserverTarget(pAttacker);
				}
			}
		}
	}

	if (!m_bForceServerRagdoll && GetClass() != NEO_CLASS_JUGGERNAUT)
	{
		CreateRagdollEntity();
	}

	StopWaterDeathSounds();

	Weapon_DropAllOnDeath(info);

	if (GetClass() == NEO_CLASS_JUGGERNAUT)
	{
		SpawnJuggernautPostDeath();
	}

	if (!IsBot() && !IsHLTV())
	{
		StartShowDmgStats(&info);
	}

	if (NEORules()->GetGameType() == NEO_GAME_TYPE_TDM)
	{
		GetGlobalTeam(NEORules()->GetOpposingTeam(this))->AddScore(1);
	}

	BaseClass::Event_Killed(info);

	// Handle Corpse and Gibs
	if (!m_bCorpseSet) // Event_Killed can be called multiple times, only set the dead model and spawn gibs once
	{
		SetDeadModel(info);
	}

	if (sv_neo_bot_cmdr_enable.GetBool())
	{
		// If teamkilled by commander, other subordinates stop following commander
		CNEO_Player *pAttacker = ToNEOPlayer(info.GetAttacker());
		if (pAttacker && m_hCommandingPlayer.Get() == pAttacker)
		{
			for (int i = 1; i <= gpGlobals->maxClients; i++)
			{
				CNEO_Player *pPlayer = ToNEOPlayer(UTIL_PlayerByIndex(i));
				if (pPlayer && pPlayer->m_hCommandingPlayer.Get() == pAttacker)
				{
					pPlayer->m_hCommandingPlayer.Set(NULL);
				}
			}
		}
	}
	ResetBotCommandState();

	SpectatorTakeoverPlayerRevert(false); // soft reset: may still have live impostor
}

void CNEO_Player::Weapon_DropAllOnDeath( const CTakeDamageInfo &info )
{
	// Drop all weapons except the active weapon
	const Vector damageForce = CalcDamageForceVector(info);
	int iExplosivesDropped = 0;
	constexpr int MAX_EXPLOSIVES_DROPPED = 1;
	CNEOBaseCombatWeapon* pActiveWeapon = static_cast<CNEOBaseCombatWeapon*>(GetActiveWeapon());
	for (int i = 0; i < MAX_WEAPONS; ++i)
	{
		auto pNeoWeapon = static_cast<CNEOBaseCombatWeapon*>(m_hMyWeapons[i].Get());
		if (!pNeoWeapon)
		{
			continue;
		}

		if (pNeoWeapon == pActiveWeapon)
		{
			continue;
		}

		if (pNeoWeapon->IsExplosive() && ++iExplosivesDropped > MAX_EXPLOSIVES_DROPPED)
		{
			UTIL_Remove(pNeoWeapon);
			continue;
		}

		if (pNeoWeapon->GetSlot() == NEO_THROWABLES_WEAPON_SLOT)
		{ // drop individual throwables with ammo counts of 1
			int numThrowablesCreated = 0;
			for (int i = 1; i < pNeoWeapon->m_iPrimaryAmmoCount; i++)
			{
				CBaseEntity* pEnt = CreateEntityByName(pNeoWeapon->GetClassname());
				if (!pEnt)
				{
					Assert(false);
					break; // Assuming this will not work for all subsequent tries
				}

				auto pNeoEnt = assert_cast<CNEOBaseCombatWeapon*>(pEnt);

				pNeoEnt->SetLocalOrigin( GetLocalOrigin() );
				pNeoEnt->AddSpawnFlags(SF_NORESPAWN);
				DispatchSpawn( pNeoEnt );
				pNeoEnt->Equip(this);
				pNeoEnt->m_iPrimaryAmmoCount = 1;
				numThrowablesCreated++;
				Weapon_DropOnDeath(pNeoEnt, damageForce);
			}
			pNeoWeapon->m_iPrimaryAmmoCount.Set(pNeoWeapon->m_iPrimaryAmmoCount - numThrowablesCreated);
		}

		// Nowhere in particular; just drop it.
		Weapon_DropOnDeath(pNeoWeapon, damageForce);
	}

	// Same as above but for the active weapon
	if (pActiveWeapon)
	{
		if (pActiveWeapon->IsExplosive() && ++iExplosivesDropped > MAX_EXPLOSIVES_DROPPED)
		{
			UTIL_Remove(pActiveWeapon);
		}
		else
		{
			Weapon_DropOnDeath(pActiveWeapon, damageForce);
		}
	}
}

void CNEO_Player::Weapon_DropOnDeath(CNEOBaseCombatWeapon* pNeoWeapon, Vector damageForce)
{
	if (!pNeoWeapon->GetNEOWpnData().m_bDropOnDeath)
	{ // Can't drop this weapon on death, remove it
		UTIL_Remove(pNeoWeapon);
		return;
	}
	
	if (pNeoWeapon->IsEffectActive( EF_BONEMERGE ))
	{
		//int iBIndex = LookupBone("valveBiped.Bip01_R_Hand"); NEOTODO (Adam) Should mimic the behaviour in basecombatcharacter that places the weapon such that the bones used in the bonemerge overlap
		Vector vFacingDir = BodyDirection2D();
		pNeoWeapon->SetAbsOrigin(Weapon_ShootPosition() + vFacingDir);
	}
	else
	{
		pNeoWeapon->AddEffects(EF_BONEMERGE);
	}

	Vector playerVelocity = vec3_origin;
	GetVelocity(&playerVelocity, nullptr);
	pNeoWeapon->Drop(playerVelocity);
	Weapon_Detach(pNeoWeapon);

	if (pNeoWeapon->VPhysicsGetObject())
	{
		constexpr float DAMAGE_FORCE_SCALE = 0.1f;
		Vector worldForcePosition = vec3_origin;
		pNeoWeapon->VPhysicsGetObject()->LocalToWorld(&worldForcePosition, pNeoWeapon->VPhysicsGetObject()->GetMassCenterLocalSpace());
		Vector forceVelocity = vec3_origin, forceAngularVelocity = vec3_origin;
		pNeoWeapon->VPhysicsGetObject()->CalculateVelocityOffset(damageForce * DAMAGE_FORCE_SCALE, worldForcePosition, &forceVelocity, &forceAngularVelocity);
		pNeoWeapon->VPhysicsGetObject()->AddVelocity(&forceVelocity, &forceAngularVelocity);
		pNeoWeapon->AddInitialVelocity(forceVelocity);
	}
}

void CNEO_Player::SetDeadModel(const CTakeDamageInfo& info)
{
	m_bCorpseSet = true;

	int deadModelType = -1;

	if (!m_bAllowGibbing || m_bForceServerRagdoll) // Prevent gibbing if a custom player model has been set via I/O or the ragdoll is serverside
	{
		return;
	}

	if (info.GetDamageType() & DMG_BLAST)
	{
		deadModelType = 0;
	}
	else
	{ // Set model based on last hitgroup
		switch (LastHitGroup())
		{
		case 1: // Head
			deadModelType = 1;
			break;
		case 4: // Left Arm
			deadModelType = 2;
			break;
		case 5: // Right Arm
			deadModelType = 4;
			break;
		case 6: // Left Leg
			deadModelType = 3;
			break;
		case 7: // Right Leg
			deadModelType = 5;
			break;
		}
	}

	if (deadModelType == -1)
		return;

	CNEOModelManager* modelManager = CNEOModelManager::Instance();
	if (!modelManager)
	{
		Assert(false);
		Warning("Failed to get Neo model manager\n");
		return;
	}

	if (deadModelType == 0)
	{
		for (int i = 0; i < NEO_GIB_LIMB__ENUM_COUNT; i++)
		{
			SpawnSpecificGibs(10, 1000, modelManager->GetGibModel((NeoSkin)GetSkin(), (NeoClass)GetClass(), GetTeamNumber(), NeoGibLimb(i)));
		}
		UTIL_BloodSpray(info.GetDamagePosition(), info.GetDamageForce(), BLOOD_COLOR_RED, 10, FX_BLOODSPRAY_ALL);
	}
	else
	{
		SpawnSpecificGibs(10, 1000, modelManager->GetGibModel((NeoSkin)GetSkin(), (NeoClass)GetClass(), GetTeamNumber(), NeoGibLimb(deadModelType - 1)));
		UTIL_BloodSpray(info.GetDamagePosition(), info.GetDamageForce(), BLOOD_COLOR_RED, 10, FX_BLOODSPRAY_GORE | FX_BLOODSPRAY_DROPS);
	}
	SetPlayerCorpseModel(deadModelType);
}

void CNEO_Player::SetPlayerCorpseModel(int type)
{
	CNEOModelManager* modelManager = CNEOModelManager::Instance();
	if (!modelManager)
	{
		Assert(false);
		Warning("Failed to get Neo model manager\n");
		return;
	}
	const char* model = modelManager->GetCorpseModel((NeoSkin)GetSkin(), (NeoClass)GetClass(), GetTeamNumber(), NeoGib(type));

	if (!*model)
	{
		Assert(false);
		Warning("Failed to find model string for Neo player corpse\n");
		return;
	}

	if (m_hRagdoll)
	{
		m_hRagdoll->SetModel(model);
	}
}

void CNEO_Player::SpawnSpecificGibs(float vMinVelocity, float vMaxVelocity, const char* cModelName)
{
	CGib* pGib = CREATE_ENTITY(CGib, "gib");

	if (NEORules()->CanRespawnAnyTime())
	{
		constexpr float GIB_LIFETIME = 30.f;
		pGib->Spawn(cModelName, GIB_LIFETIME);
	}
	else
	{
		pGib->Spawn(cModelName);
	}

	pGib->m_nBody = 0;
	pGib->InitGib(this, vMinVelocity, vMaxVelocity);
	pGib->SetOwnerEntity(this);
}

float CNEO_Player::GetReceivedDamageScale(CBaseEntity* pAttacker)
{
	if ((NEORules()->GetGameType() == NEO_GAME_TYPE_TDM || NEORules()->GetGameType() == NEO_GAME_TYPE_DM)
			&& m_aliveTimer.IsLessThen(5.f) && !m_bIneligibleForLoadoutPick)
	{ // 5 seconds of invincibility in TDM
		return 0.f;
	}

	return BaseClass::GetReceivedDamageScale(pAttacker);
}

bool CNEO_Player::WantsLagCompensationOnEntity( const CBasePlayer *pPlayer,
	const CUserCmd *pCmd,
	const CBitVec<MAX_EDICTS> *pEntityTransmitBits ) const
{
	return BaseClass::WantsLagCompensationOnEntity(pPlayer, pCmd,
		pEntityTransmitBits);
}

void CNEO_Player::FireBullets ( const FireBulletsInfo_t &info )
{
	m_flLastInputTime = gpGlobals->curtime;

	BaseClass::FireBullets(info);

	if (!((static_cast<CNEOBaseCombatWeapon*>(GetActiveWeapon()))->GetNeoWepBits() & NEO_WEP_SUPPRESSED))
	{
		// cloak disruption from unsuppressed weapons
		// bots that can see the shooter notice it at once while this timer runs
		m_botThermOpticCamoDisruptedTimer.Start(0.2f);
	}

	NEORules()->SetLastShooter(entindex());
}

void CNEO_Player::Weapon_Equip(CBaseCombatWeapon* pWeapon)
{
 	for (int i=0;i<MAX_WEAPONS;i++) 
	{
		if (!m_hMyWeapons[i]) 
		{
			m_hMyWeapons.Set( i, pWeapon );
			break;
		}
	}
	
	pWeapon->ChangeTeam( GetTeamNumber() );
	pWeapon->Equip( this );

	// Pass the lighting origin over to the weapon if we have one
	pWeapon->SetLightingOriginRelative( GetLightingOriginRelative() );
}	

bool CNEO_Player::Weapon_Switch( CBaseCombatWeapon *pWeapon,
                                 int viewmodelindex )
{
	const auto activeWeapon = GetActiveWeapon();
	if (activeWeapon == pWeapon)
	{
		return false;
	}

	if (activeWeapon)
	{
		activeWeapon->StopWeaponSound(RELOAD_NPC);
	}

	return BaseClass::Weapon_Switch(pWeapon, viewmodelindex);
}

//-----------------------------------------------------------------------------
// Purpose: Returns whether or not we can switch to the given weapon. Override 
//          from the base HL2MP player to let us swap to weapons with no ammo.
// Input  : pWeapon -
//-----------------------------------------------------------------------------
bool CNEO_Player::Weapon_CanSwitchTo(CBaseCombatWeapon *pWeapon)
{
    CBasePlayer *pPlayer = (CBasePlayer *)this;
#if !defined(CLIENT_DLL)
    IServerVehicle *pVehicle = pPlayer->GetVehicle();
#else
    IClientVehicle *pVehicle = pPlayer->GetVehicle();
#endif
    if (pVehicle && !pPlayer->UsingStandardWeaponsInVehicle())
        return false;

    // NEO: Needs to be commented out to let us swap to empty weapons
    // if ( !pWeapon->HasAnyAmmo() && !GetAmmoCount( pWeapon->m_iPrimaryAmmoType ) )
    // 	return false;

    if (!pWeapon->CanDeploy())
		return false;

	const auto activeWeapon = GetActiveWeapon();
	if (activeWeapon)
    {
		if (!activeWeapon->CanHolster())
			return false;
    }

    return true;
}

bool CNEO_Player::BumpWeapon( CBaseCombatWeapon *pWeapon )
{
	auto weaponSlot = pWeapon->GetSlot();
	if (weaponSlot == NEO_THROWABLES_WEAPON_SLOT)
	{
		if (CNEOBaseCombatWeapon* pNeoWeaponInSlot = Weapon_GetPosition(weaponSlot, pWeapon->GetPosition());
			pNeoWeaponInSlot)
		{
			if (pNeoWeaponInSlot->GetPrimaryAmmoCount() < pNeoWeaponInSlot->GetDefaultClip1())
			{
				const int ammoToAdd = clamp(pNeoWeaponInSlot->GetDefaultClip1() - pNeoWeaponInSlot->GetPrimaryAmmoCount(), 0, pWeapon->GetPrimaryAmmoCount());
				pNeoWeaponInSlot->m_iPrimaryAmmoCount += ammoToAdd;
				pWeapon->m_iPrimaryAmmoCount -= ammoToAdd;
				if (pWeapon->GetPrimaryAmmoCount() <= 0)
				{
					UTIL_Remove(pWeapon);
				}
				if (ammoToAdd > 0)
				{
					CRecipientFilter filter;
					filter.AddRecipient(this);

					EmitSound_t params;
					params.m_pSoundName = "Player.PickupWeapon";
					params.m_nFlags |= SND_DO_NOT_OVERWRITE_EXISTING_ON_CHANNEL; // NEO TODO (Adam) This is silencing weapon pickup noise when picking up with the use key

					EmitSound(filter,entindex(), params);
				}
			}
			return false;
		}
	}

	// We already have a weapon in this slot
	if (weaponSlot != NEO_THROWABLES_WEAPON_SLOT && Weapon_GetSlot(weaponSlot))
	{
		return false;
	}
	
	auto neoWeapon = assert_cast<CNEOBaseCombatWeapon*>(pWeapon);
	if(neoWeapon)
	{
		if(!neoWeapon->CanBePickedUpByClass(GetClass()))
		{
			return false;	
		}
	}

	// We had some cases of dead players chilling around with visible guns.
	// While that will be addressed in ShouldDraw, here's a preventive measure
	// to avoid that situation from occurring altogether.
	if (IsDead())
		return false;

	return BaseClass::BumpWeapon(pWeapon);
}

CNEOBaseCombatWeapon* CNEO_Player::Weapon_GetPosition(int slot, int position)
{
	// Check for that slot being occupied already
	for (int i = 0; i < MAX_WEAPONS; i++)
	{
		if (m_hMyWeapons[i].Get() != NULL)
		{
			// If the slots match, it's already occupied
			if (m_hMyWeapons[i]->GetSlot() == slot && m_hMyWeapons[i]->GetPosition() == position)
				return static_cast<CNEOBaseCombatWeapon*>(m_hMyWeapons[i].Get());
		}
	}

	return NULL;
}

void CNEO_Player::ChangeTeam( int iTeam )
{
	const bool isAllowedToChange = ProcessTeamSwitchRequest(iTeam);

	if (isAllowedToChange)
	{
		SetPlayerTeamModel();
	}
}

void CNEO_Player::SetPlayerTeamModel( void )
{
	CNEOModelManager *modelManager = CNEOModelManager::Instance();
	if (!modelManager)
	{
		Assert(false);
		Warning("Failed to get Neo model manager\n");
		return;
	}

	const char *model = modelManager->GetPlayerModel(
		static_cast<NeoSkin>(GetSkin()),
		static_cast<NeoClass>(GetClass()),
		GetTeamNumber());

	if (!*model)
	{
		Assert(false);
		Warning("Failed to find model string for Neo player\n");
		return;
	}

	if (NEORules()->IsCyberspace())
	{
		m_bAllowGibbing = false;
	}

	SetModel(model);
	SetPlaybackRate(1.0f);
	//ResetAnimation();

	//SetupPlayerSoundsByModel(model); // TODO

#if(0)
	const int modelIndex = modelinfo->GetModelIndex(model);
	const model_t *modelType = modelinfo->GetModel(modelIndex);
	MDLHandle_t modelCache = modelinfo->GetCacheHandle(modelType);
#endif
}

// Input to set the player's model (not skin)
void CNEO_Player::InputSetPlayerModel( inputdata_t &inputdata )
{
	const char* modelpath = inputdata.value.String();

	if (modelpath && *modelpath)
	{
		PrecacheModel(modelpath);

		SetModel(modelpath);

		m_bAllowGibbing = false; // Disallow gibs or else the corpse will turn into whatever the player picked as their skin
	}
}

void CNEO_Player::InputRefillAmmo( inputdata_t &inputdata)
{
	CBaseCombatWeapon* pWeapon = GetActiveWeapon();

	if (pWeapon)
	{
		pWeapon->SetPrimaryAmmoCount(pWeapon->GetDefaultClip1());
		if (pWeapon->UsesSecondaryAmmo())
		{
			pWeapon->SetSecondaryAmmoCount(pWeapon->GetDefaultClip2());
		}
	}
}

void CNEO_Player::InputSetTeam( inputdata_t &inputdata )
{
	CBasePlayer::ChangeTeam( inputdata.value.Int() );
}

void CNEO_Player::PickupObject( CBaseEntity *pObject,
	bool bLimitMassAndSize )
{
	BaseClass::PickupObject(pObject, bLimitMassAndSize);
}

void CNEO_Player::PlayStepSound( Vector &vecOrigin,
	surfacedata_t *psurface, float fvol, bool force )
{
	BaseClass::PlayStepSound(vecOrigin, psurface, fvol, force);
}

bool CNEO_Player::IsCarryingGhost(void) const
{
	return GetNeoWepWithBits(this, NEO_WEP_GHOST) != NULL;
}

// Return the ghost if it is beaconing for this player, by the same rule as the carrier's beacon HUD:
// the ghost is the active weapon (or carried, with sv_neo_ctg_ghost_beacons_when_inactive) and booted
CWeaponGhost *CNEO_Player::GetBeaconingGhost(void) const
{
	if ( !IsCarryingGhost() )
	{
		return nullptr;
	}

	CBaseCombatWeapon *pCandidate = sv_neo_ctg_ghost_beacons_when_inactive.GetBool()
		? Weapon_GetSlot( 0 )
		: GetActiveWeapon();

	CNEOBaseCombatWeapon *pNeoWeapon = assert_cast<CNEOBaseCombatWeapon *>( pCandidate );
	if ( !pNeoWeapon || !pNeoWeapon->IsGhost() )
	{
		return nullptr;
	}

	CWeaponGhost *pGhost = assert_cast<CWeaponGhost *>( pNeoWeapon );
	return pGhost->IsBootupCompleted() ? pGhost : nullptr;
}

bool CNEO_Player::IsObjective(void) const
{
	return IsCarryingGhost() || GetClass() == NEO_CLASS_VIP || GetClass() == NEO_CLASS_JUGGERNAUT;
}

void CNEO_Player::Weapon_Drop( CBaseCombatWeapon *pWeapon,
	const Vector *pvecTarget, const Vector *pVelocity )
{
	m_bIneligibleForLoadoutPick = true;

	if (!pWeapon)
	{
		BaseClass::Weapon_Drop(pWeapon, pvecTarget, pVelocity);
		return;
	}

	auto neoWeapon = assert_cast<CNEOBaseCombatWeapon*>(pWeapon);
	if (IsDead() && neoWeapon->CanDrop())
	{
		if (auto* activeWep = static_cast<CNEOBaseCombatWeapon*>(GetActiveWeapon()))
		{
			// If player has held down an attack key since the previous frame
			if (((m_nButtons & IN_ATTACK) && (!(m_afButtonPressed & IN_ATTACK))) ||
				((m_nButtons & IN_ATTACK2) && (!(m_afButtonPressed & IN_ATTACK2))))
			{
				// Drop a grenade if it's primed.
				if (activeWep->GetNeoWepBits() & NEO_WEP_FRAG_GRENADE)
				{
					auto grenade = assert_cast<CWeaponGrenade*>(activeWep);
					grenade->ThrowGrenade(this);
					grenade->DecrementAmmo(this);
					return;
				}
				// Drop a smoke if it's primed.
				else if (activeWep->GetNeoWepBits() & NEO_WEP_SMOKE_GRENADE)
				{
					auto grenade = assert_cast<CWeaponSmokeGrenade*>(activeWep);
					grenade->ThrowGrenade(this);
					grenade->DecrementAmmo(this);
					return;
				}
			}
		}
	}
	else if (!neoWeapon->CanDrop())
	{
		return; // Return early to not drop weapon
	}

	pWeapon->m_bInReload = false;
	pWeapon->StopWeaponSound(RELOAD_NPC);


	Vector vecVel = BodyDirection3D();
	vecVel.z = vecVel.z + 0.7;
	vecVel = vecVel.Normalized() * 300;

	BaseClass::Weapon_Drop(pWeapon, pvecTarget, &vecVel);
}

void CNEO_Player::UpdateOnRemove( void )
{
	BaseClass::UpdateOnRemove();
}

void CNEO_Player::DeathSound( const CTakeDamageInfo &info )
{
	BaseClass::DeathSound(info);
}

// NEO TODO (Rain): this is mostly copied from hl2mp code,
// should rewrite to get rid of the gotos, and deal with any
// cases of multiple spawn overlaps at the same time.
#define TELEFRAG_ON_OVERLAPPING_SPAWN 0
CBaseEntity* CNEO_Player::EntSelectSpawnPoint( void )
{
#if TELEFRAG_ON_OVERLAPPING_SPAWN
	edict_t		*player = edict();
#endif

	CBaseEntity *pSpot = NULL;
	CBaseEntity *pLastSpawnPoint = g_pLastSpawn;
	const char *pSpawnpointName = "info_player_start";
	const auto alternate = NEORules()->roundNumberIsEven();

	// NEO TODO (nullsystem): Teamplay vs non-teamplay
	// info_player_deathmatch is from HL2MP, but maps can utilize HL2MP and this entity anyway
	const bool bIsTeamplay = NEORules()->IsTeamplay();
	if (!bIsTeamplay)
	{
		if (GetTeamNumber() > LAST_SHARED_TEAM)
		{
			pSpawnpointName = "info_player_deathmatch";
			pLastSpawnPoint = g_pLastSpawn;
		}
	}
	else
	{
		if (GetTeamNumber() == TEAM_JINRAI)
		{
			pSpawnpointName = alternate ? "info_player_attacker" : "info_player_defender";
			pLastSpawnPoint = g_pLastJinraiSpawn;
		}
		else if (GetTeamNumber() == TEAM_NSF)
		{
			pSpawnpointName = alternate ? "info_player_defender" : "info_player_attacker";
			pLastSpawnPoint = g_pLastNSFSpawn;
		}

		if (gEntList.FindEntityByClassname(NULL, pSpawnpointName) == NULL)
		{
			pSpawnpointName = "info_player_start";
			pLastSpawnPoint = g_pLastSpawn;
		}
	}

	pSpot = NeoSpawnManager::RequestSpawn(GetTeamNumber(), this);

	// we haven't found a place to spawn yet, so kill any guy at the first spawn point and spawn there
	if (pSpot)
	{
#if TELEFRAG_ON_OVERLAPPING_SPAWN
		CBaseEntity *ent = NULL;
		for (CEntitySphereQuery sphere(pSpot->GetAbsOrigin(), 128); (ent = sphere.GetCurrentEntity()) != NULL; sphere.NextEntity())
		{
			// if ent is a client, kill em (unless they are ourselves)
			if (ent->IsPlayer() && !(ent->edict() == player))
				ent->TakeDamage(CTakeDamageInfo(GetContainingEntity(INDEXENT(0)), GetContainingEntity(INDEXENT(0)), 300, DMG_GENERIC));
		}
#endif
		goto ReturnSpot;
	}

	if (!pSpot)
	{
		pSpot = gEntList.FindEntityByClassname(pSpot, "info_player_start");

		if (pSpot)
			goto ReturnSpot;
	}

ReturnSpot:

	if (NEORules()->IsTeamplay())
	{
		if (GetTeamNumber() == TEAM_JINRAI)
		{
			g_pLastJinraiSpawn = pSpot;
		}
		else if (GetTeamNumber() == TEAM_NSF)
		{
			g_pLastNSFSpawn = pSpot;
		}
	}

	g_pLastSpawn = pSpot;

	m_flSlamProtectTime = gpGlobals->curtime + 0.5;

	return pSpot;
}

bool CNEO_Player::StartObserverMode(int mode)
{
	return BaseClass::StartObserverMode(mode);
}

void CNEO_Player::StopObserverMode()
{
	BaseClass::StopObserverMode();
}

bool CNEO_Player::ModeWantsSpectatorGUI(int iMode)
{ 
	return iMode != OBS_MODE_FIXED;
}

bool CNEO_Player::CanHearAndReadChatFrom( CBasePlayer *pPlayer )
{
	return BaseClass::CanHearAndReadChatFrom(pPlayer);
}

void CNEO_Player::PickDefaultSpawnTeam(void)
{
	if (!GetTeamNumber())
	{
		ProcessTeamSwitchRequest(TEAM_UNASSIGNED);
		if (!GetModelPtr())
		{
			SetPlayerTeamModel();
		}
	}
}

extern bool RespawnWithRet(CBaseEntity* pEdict, bool fCopyCorpse);
bool CNEO_Player::ProcessTeamSwitchRequest(int iTeam)
{
	if (!GetGlobalTeam(iTeam))
	{
		Warning("HandleCommand_JoinTeam( %d ) - invalid team index.\n", iTeam);
		return false;
	}

	const bool justJoined = (GetTeamNumber() == TEAM_UNASSIGNED);

	// Limit team join spam, unless this is a newly joined player
	if (!justJoined && m_flNextTeamChangeTime > gpGlobals->curtime)
	{
		// Except for spectators, who are allowed to join a team as soon as they wish
		if (GetTeamNumber() != TEAM_SPECTATOR)
		{
			char szWaitTime[5];
			V_sprintf_safe(szWaitTime, "%i", MAX(1, RoundFloatToInt(m_flNextTeamChangeTime - gpGlobals->curtime)));
			ClientPrint(this, HUD_PRINTTALK, "Please wait %s1 seconds before switching teams again.", szWaitTime);
			return false;
		}
	}

	const bool suicidePlayerIfAlive = sv_neo_change_suicide_player.GetBool();
	bool changedTeams = false;
	bool spawnImmediately = false;
	if (iTeam == TEAM_SPECTATOR)
	{
		if (!mp_allowspectators.GetInt())
		{
			if (justJoined)
			{
				AssertMsg(false, "Client just joined, but was denied default team join!");
				return ProcessTeamSwitchRequest(RandomInt(TEAM_JINRAI, TEAM_NSF));
			}

			ClientPrint(this, HUD_PRINTTALK, "#Cannot Be Spectator");

			return false;
		}

		if (suicidePlayerIfAlive)
		{
			// Unassigned implies we just joined.
			if (!justJoined && !IsDead())
			{
				SoftSuicide();
			}
		}

		// StartObserverMode and State_Transition will check whether we are on the Spectator team to decide whether to enforce certain camera modes, easier if we switch teams beforehand
		CHL2_Player::ChangeTeam(iTeam, false, justJoined);
		changedTeams = true;

		State_Transition(STATE_OBSERVER_MODE);
		// Default to free fly camera if there's nobody to spectate
		if (justJoined || GetNumOtherPlayersConnected(this) == 0)
		{
			StartObserverMode(OBS_MODE_ROAMING);
		}
		else
		{
			StartObserverMode(OBS_MODE_IN_EYE);
		}
	}
	else if (iTeam == TEAM_UNASSIGNED)
	{
		SetObserverMode(OBS_MODE_FIXED);
		State_Transition(STATE_OBSERVER_MODE);
	}
	else if (iTeam == TEAM_JINRAI || iTeam == TEAM_NSF)
	{
		if (!justJoined && GetTeamNumber() != TEAM_SPECTATOR && !IsDead())
		{
			if (suicidePlayerIfAlive || NEORules()->CanChangeTeamClassLoadoutWhenAlive())
			{
				SoftSuicide();
			}
			else if (!suicidePlayerIfAlive)
			{
				ClientPrint(this, HUD_PRINTCENTER, "You can't switch teams while you are alive.");
				return false;
			}
		}

		CHL2_Player::ChangeTeam(iTeam, false, justJoined);
		changedTeams = true;
		
		// Spawn the player immediately if its a single life game mode
		spawnImmediately = !NEORules()->CanRespawnAnyTime() && NEORules()->FPlayerCanRespawn(this);
		if (!spawnImmediately)
		{
			if (NEORules()->CanRespawnAnyTime() || IsFakeClient())
			{ // Stop observer mode so we spawn in anyway after a short delay, bots crash when transitioning to observer mode
				StopObserverMode();
			}
			else
			{ // If we're not allowed to be in the current observer mode (because of mp_forcecamera for example), this will give us a new observer mode.
				SetObserverMode(GetObserverMode());
				State_Transition(STATE_OBSERVER_MODE);
			}
		}
	}
	else
	{
		// Client should not be able to reach this
		Assert(false);

#define SWITCH_FAIL_MSG "Team switch failed; unrecognized Neotokyo team specified."
		ClientPrint(this, HUD_PRINTTALK, SWITCH_FAIL_MSG);
		Warning(SWITCH_FAIL_MSG);

		return false;
	}

	m_flNextTeamChangeTime = gpGlobals->curtime + sv_neo_change_threshold_interval.GetFloat();
	
	// A living player can switch to spectator, and RemoveAllItems would delete the ghost with them
	if (auto pGhost = GetNeoWepWithBits(this, NEO_WEP_GHOST))
	{
		pGhost->Drop(vec3_origin);
		Weapon_Detach(pGhost);
	}

	RemoveAllItems(true);
	ShowCrosshair(false);

	if (iTeam == TEAM_JINRAI || iTeam == TEAM_NSF)
	{
		SetPlayerTeamModel();
		if (CTeam *team = GetTeam())
		{
			SetClass(team->GetAppropriateClass(GetClass()));
		}
	}

	if (!changedTeams)
	{
		// We're skipping over HL2MP player because we don't care about
		// deathmatch rules or Combine/Rebels model stuff.
		CHL2_Player::ChangeTeam(iTeam, false, justJoined);
	}

	if (spawnImmediately)
	{ // Spawn after all the items are removed
		bool success = RespawnWithRet(this, false);
		if (!success)
		{ // shouldn't fail if NEORules()->FPlayerCanRespawn(this) returns true
			Assert(false);
			SetObserverMode(GetObserverMode());
			State_Transition(STATE_OBSERVER_MODE);
		}
	}

	NEORules()->m_bThinkCheckClantags = true;

	SpectatorTakeoverPlayerRevert(); // hard reset: no longer on the same team

	return true;
}

int	CNEO_Player::OnTakeDamage_Alive(const CTakeDamageInfo& info)
{
	NEORules()->SetLastHurt(entindex());
	if (m_takedamage != DAMAGE_EVENTS_ONLY)
	{
		if (sv_neo_warmup_godmode.GetBool())
		{
			switch (NEORules()->GetRoundStatus())
			{
			case NeoRoundStatus::Idle:
			case NeoRoundStatus::Warmup:
			case NeoRoundStatus::Countdown:
			case NeoRoundStatus::Pause:
				return 0;
			default:
				break;
			}
		}

		// Checking because attacker might be prop or world
		if (auto *attacker = ToNEOPlayer(info.GetAttacker()))
		{
			CNEO_Player* pImpersonated = attacker->GetSpectatorTakeoverPlayerTarget();
			const int attackerRecIdx = attacker->entindex(); // Record goes to the impersonator's original index
			const int attackerIdx = pImpersonated ? pImpersonated->entindex() : attacker->entindex();
			NEORules()->SetLastAttacker(entindex()); // NEO TODO (Adam) Once we can spectate non-players, let last attacker be non-neoplayer (Jeff)

			// Separate the fractional amount of damage from the whole
			const float flFractionalDamage = info.GetDamage() - floor(info.GetDamage());
			int iDamage = static_cast<int>(info.GetDamage() - flFractionalDamage);

			float flDmgAccumlator = m_rflAttackersAccumlator[attackerRecIdx];
			flDmgAccumlator += flFractionalDamage;
			if (flDmgAccumlator >= 1.0f)
			{
				++iDamage;
				flDmgAccumlator -= 1.0f;
			}

			// Mirror team-damage (unless in DM)
			const bool bIsTeamDmg = (NEORules()->IsTeamplay() && attackerIdx != entindex() && attacker->GetTeamNumber() == GetTeamNumber());
			if (bIsTeamDmg)
			{
				const float flMirrorMult = NEORules()->MirrorDamageMultiplier();
				if (flMirrorMult > 0.0f)
				{
					// Attacker own-team-inflicting - Mirror the damage
					// NEO NOTE (nullsystem): DO NOT call OnTakeDamage directly as that'll crash the game, instead
					// let the gamerule handle this situation by causing the attacker to suicide when health gets
					// depliciated
					const float flInflict = iDamage * flMirrorMult;
					attacker->OnTakeDamage_Alive(CTakeDamageInfo(GetWorldEntity(), GetWorldEntity(),
																 flInflict, DMG_SLASH));
					if (attacker->m_iHealth <= 0)
					{
						attacker->m_bKilledInflicted = true;
					}

					if (sv_neo_mirror_teamdamage_immunity.GetBool())
					{
						// Give immunity to the victim and don't go through the OnTakeDamage_Alive
						return 0;
					}
				}
			}

			// Apply damages/hits numbers
			if (iDamage > 0)
			{
				m_riAttackersScores[attackerRecIdx] += Min(iDamage, GetHealth());
				m_rflAttackersAccumlator[attackerRecIdx] = flDmgAccumlator;
				m_riAttackersHits[attackerRecIdx] += info.GetNumDamageEvents();

				if (bIsTeamDmg && sv_neo_teamdamage_kick.GetBool() && NEORules()->IsRoundLive())
				{
					attacker->m_iTeamDamageInflicted += iDamage;
				}

				constexpr const int botDamageTypes = DMG_SLASH | DMG_BULLET | DMG_BUCKSHOT;
				if (info.GetDamageType() & botDamageTypes)
				{
					++m_iBotDetectableBleedingInjuryEvents;
				}

				if (bIsTeamDmg && attacker->IsBot() && (info.GetDamageType() & botDamageTypes))
				{
					attacker->m_botPauseFiringTimer.Start(1.0f);
				}
			}
		}
	}
	return BaseClass::OnTakeDamage_Alive(info);
}

CBaseEntity* CNEO_Player::GiveNamedItem(const char* szName, int iSubType)
{
	auto* item = BaseClass::GiveNamedItem(szName, iSubType);

	if (item)
	{
		item->RemoveEffects( EF_BONEMERGE );

		if (szName && FStrEq(szName, "weapon_tachi"))
		{
			const char* tachiPref = engine->GetClientConVarValue(entindex(), "cl_neo_tachi_prefer_auto");
			if (tachiPref && *tachiPref && (V_atoi(tachiPref) != 0))
			{
				assert_cast<CWeaponTachi*>(item)->ForceSetFireMode(Tachi::Firemode::Auto);
			}
		}
	}

	return item;
}

void GiveDet(CNEO_Player* pPlayer)
{
	// Cost of -1 XP means no XP cost. Checked before creating the weapon
	// entity so ineligible players don't pay a create/destroy cycle.
	const int detXpCost = sv_neo_detpack_xp_limit.GetInt();
	const bool canHaveDet = (detXpCost < 0 || CNEOWeaponLoadout::GetEffectiveXP(pPlayer->m_iXP) >= detXpCost);
	if (!canHaveDet)
	{
		return;
	}

	constexpr const char* detpackClassname = "weapon_remotedet";
	if (!pPlayer->Weapon_OwnsThisType(detpackClassname))
	{
		EHANDLE pent = CreateEntityByName(detpackClassname);
		if (pent == NULL)
		{
			Assert(false);
			Warning("Failed to spawn %s at loadout!\n", detpackClassname);
		}
		else
		{
			pent->SetLocalOrigin(pPlayer->GetLocalOrigin());
			pent->AddSpawnFlags(SF_NORESPAWN);

			auto pWeapon = assert_cast<CNEOBaseCombatWeapon*>((CBaseEntity*)pent);
			if (pWeapon)
			{
				pWeapon->SetSubType(0);
				DispatchSpawn(pent);

				if (pent != NULL && !(pent->IsMarkedForDeletion()))
				{
					pent->Touch(pPlayer);
				}
			}
		}
	}
}

void CNEO_Player::GiveDefaultItems(void)
{
	switch (GetClass())
	{
	case NEO_CLASS_RECON:
		GiveNamedItem("weapon_knife");
		GiveNamedItem("weapon_milso");
		GiveDet(this);
		Weapon_Switch(Weapon_OwnsThisType("weapon_milso"));
		break;
	case NEO_CLASS_ASSAULT:
		GiveNamedItem("weapon_knife");
		GiveNamedItem("weapon_tachi");
		GiveNamedItem("weapon_grenade");
		Weapon_Switch(Weapon_OwnsThisType("weapon_tachi"));
		break;
	case NEO_CLASS_SUPPORT:
		GiveNamedItem("weapon_knife");
		GiveNamedItem("weapon_kyla");
		GiveNamedItem("weapon_smokegrenade");
		Weapon_Switch(Weapon_OwnsThisType("weapon_kyla"));
		break;
	case NEO_CLASS_VIP:
		GiveNamedItem("weapon_milso");
		Weapon_Switch(Weapon_OwnsThisType("weapon_milso"));
		break;
	case NEO_CLASS_JUGGERNAUT:
		GiveNamedItem("weapon_balc");
		Weapon_Switch(Weapon_OwnsThisType("weapon_balc"));
		break;
	default:
		GiveNamedItem("weapon_knife");
		Weapon_Switch(Weapon_OwnsThisType("weapon_knife"));
		break;
	}
}

ConVar sv_neo_time_alive_until_cant_change_loadout("sv_neo_time_alive_until_cant_change_loadout", "25.0", FCVAR_CHEAT | FCVAR_REPLICATED, "How long after spawning changing loadouts is disabled ",
	true, 0.0f, false, 1.0f);

void CNEO_Player::GiveLoadoutWeapon(void)
{
	const NeoRoundStatus status = NEORules()->GetRoundStatus();
	if (!(status == NeoRoundStatus::Idle || status == NeoRoundStatus::Warmup || status == NeoRoundStatus::Countdown) &&
		(IsObserver() || IsDead() || m_bIneligibleForLoadoutPick
		 || m_aliveTimer.IsGreaterThen(sv_neo_time_alive_until_cant_change_loadout.GetFloat())))
	{
		return;
	}

	const int iLoadoutClass = sv_neo_dev_loadout.GetBool() ? NEO_LOADOUT_DEV : m_iNeoClass.Get();
	const char *szWep = (IN_BETWEEN_AR(0, iLoadoutClass, NEO_LOADOUT__COUNT) && IN_BETWEEN_AR(0, m_iLoadoutWepChoice, MAX_WEAPON_LOADOUTS)) ?
			CNEOWeaponLoadout::s_LoadoutWeapons[iLoadoutClass][m_iLoadoutWepChoice].info.m_szWeaponEntityName :
			"";
#if DEBUG
	//DevMsg("Loadout slot: %i (\"%s\") for %s\n", m_iLoadoutWepChoice.Get(), szWep, GetPlayerName());
#endif

	// XP eligibility first, so ineligible picks don't pay a weapon entity create/destroy cycle
	if (m_iLoadoutWepChoice+1 > CNEOWeaponLoadout::GetNumberOfLoadoutWeapons(CNEOWeaponLoadout::GetEffectiveXP(m_iXP), iLoadoutClass))
	{
		return;
	}

	// If I already own this type don't create one
	const int wepSubType = 0;
	if (Weapon_OwnsThisType(szWep, wepSubType))
	{
		return;
	}

	EHANDLE pEnt;
	pEnt = CreateEntityByName(szWep);

	if (!pEnt)
	{
		Assert(false);
		Warning("NULL Ent in GiveLoadoutWeapon!\n");
		return;
	}

	pEnt->SetLocalOrigin(GetLocalOrigin());
	pEnt->AddSpawnFlags(SF_NORESPAWN);

	CNEOBaseCombatWeapon *pNeoWeapon = assert_cast<CNEOBaseCombatWeapon*>((CBaseEntity*)pEnt);
	if (pNeoWeapon)
	{
		pNeoWeapon->SetSubType(wepSubType);

		DispatchSpawn(pEnt);

		if (pEnt != NULL && !(pEnt->IsMarkedForDeletion()))
		{
			RemoveAllItems(false);
			GiveDefaultItems();
			if (!BumpWeapon(pNeoWeapon))
			{
				UTIL_Remove( pNeoWeapon );
			}
			else
			{
				pEnt->Touch( this );
				Weapon_Switch(Weapon_OwnsThisType(szWep));
			}
		}
	}
}

// NEO TODO
void CNEO_Player::GiveAllItems(void)
{
	// NEO TODO (Rain): our own ammo types
	CBasePlayer::GiveAmmo(45, "SMG1");
	CBasePlayer::GiveAmmo(1, "grenade");
	CBasePlayer::GiveAmmo(6, "Buckshot");
	CBasePlayer::GiveAmmo(6, "357");
	CBasePlayer::GiveAmmo(150, "AR2");

	CBasePlayer::GiveAmmo(255, "Pistol");
	CBasePlayer::GiveAmmo(30, "AMMO_10G_SHELL");
	CBasePlayer::GiveAmmo(150, "AMMO_PRI");
	CBasePlayer::GiveAmmo(150, "AMMO_SMAC");
	CBasePlayer::GiveAmmo(1, "AMMO_DETPACK");

	GiveNamedItem("weapon_tachi");
	GiveNamedItem("weapon_zr68s");
	Weapon_Switch(Weapon_OwnsThisType("weapon_zr68s"));
}

// Purpose: For Neotokyo, we could use this engine method
// to setup class specific armor, abilities, etc.
void CNEO_Player::EquipSuit(bool bPlayEffects)
{
	//MDLCACHE_CRITICAL_SECTION();

	BaseClass::EquipSuit();
}

void CNEO_Player::RemoveSuit(void)
{
	BaseClass::RemoveSuit();
}

void CNEO_Player::SendTestMessage(const char *message)
{
	V_memcpy(m_pszTestMessage.GetForModify(), message, sizeof(m_pszTestMessage));

	m_bShowTestMessage = true;
}

void CNEO_Player::SetTestMessageVisible(bool visible)
{
	m_bShowTestMessage = visible;
}

void CNEO_Player::ResetBotCommandState()
{
	m_hLeadingPlayer = nullptr;
	m_hCommandingPlayer = nullptr;
	m_tBotPlayerPingCooldown.Invalidate();
	m_flBotDynamicFollowDistanceSq = 0.0f;
	for (int i = 0; i < STAR__TOTAL; ++i)
	{
		m_vLastPingByStar.GetForModify(i) = VECTOR_INVALID_WAYPOINT;
	}
}

void CNEO_Player::SendMessageToCommander( const char *message )
{
	SendMessageToPlayer( m_hCommandingPlayer.Get(), message );
}

void CNEO_Player::SendMessageToPlayer( CNEO_Player *pPlayer, const char *message )
{
	if ( pPlayer && pPlayer->IsNetClient() )
	{
		CSingleUserRecipientFilter user( pPlayer );
		user.MakeReliable();

		char szText[256];
		V_snprintf( szText, sizeof( szText ), "%s: %s\n", GetNeoPlayerName(), message );
		UTIL_SayTextFilter( user, szText, this, true );
	}
}

const char *CNEO_Player::GetStarName( int iStar ) const
{
	switch ( iStar )
	{
	case STAR_ALPHA:	return "alpha";
	case STAR_BRAVO:	return "bravo";
	case STAR_CHARLIE:	return "charlie";
	case STAR_DELTA:	return "delta";
	case STAR_ECHO:		return "echo";
	case STAR_FOXTROT:	return "foxtrot";
	default:			return "unknown";
	}
}

void CNEO_Player::ToggleBotFollowCommander(CNEO_Player* pCommander)
{
	if (!sv_neo_bot_cmdr_enable.GetBool())
	{
		return;
	}

	if (!pCommander)
	{
		DevWarning("ToggleBotFollowCommander called without valid player handle!\n");
		return;
	}

	if (!NEORules()->IsTeamplay())
	{
		// Do not allow bot commanding in free for all game modes
		return;
	}

	if (pCommander->GetTeamNumber() != GetTeamNumber())
	{
		// Commander is not on the same team, do not allow toggling follow state.
		return;
	}

	if (m_hLeadingPlayer.Get() == pCommander)
	{
		// If already following, check if only star needs updating
		if (!pCommander->IsBot() && pCommander->GetStar() != GetStar())
		{
			// Commander is a player and stars are different, just update bot's star
			RequestSetStar(pCommander->GetStar());
			SendMessageToCommander( UTIL_VarArgs( "Joining %s squad", GetStarName( GetStar() ) ) );

			// Behavior without resetting pings/commander/leader:
			// If this is a new squad star with no waypoint this round, bots will leave waypoint to come follow.
			// If this is an existing squad star with an active waypoint, bots will return to that position.
			// Might allow for complicated strategems or might be confusing.
			// e.g. set a fallback position for a squad star and remote use bots to send them there.
		}
		else
		{
			// Bot is already following this player in same star, so toggle off.
			// Bot will return to following general uncommanded bot behavior.
			SendMessageToCommander( "Leaving your squad" );
			m_hLeadingPlayer = nullptr;
			m_hCommandingPlayer = nullptr;
		}
	}
	// Without other checks, players can steal others' bots.
	else
	{
		// Bot starts following this player.
		if ( m_hCommandingPlayer.Get() && m_hCommandingPlayer.Get() != pCommander )
		{
			SendMessageToCommander( UTIL_VarArgs( "Joining %s's squad", pCommander->GetNeoPlayerName() ) );
		}

		m_hLeadingPlayer = pCommander;
		if (!pCommander->IsBot())
		{
			m_hCommandingPlayer = pCommander;

			// If commander is a player and stars are different, update bot's star
			if (pCommander->GetStar() != GetStar())
			{
				RequestSetStar(pCommander->GetStar());
			}
		}
	}
}

void CNEO_Player::StartAutoSprint(void)
{
	BaseClass::StartAutoSprint();
}

void CNEO_Player::StartSprinting(void)
{
	if (IsCarryingGhost())
	{
		return;
	}

	m_flRanOutSprintTime = 0.0f;
	BaseClass::StartSprinting();
}

void CNEO_Player::StopSprinting(void)
{
	BaseClass::StopSprinting();
}

void CNEO_Player::InitSprinting(void)
{
	BaseClass::InitSprinting();
}

bool CNEO_Player::CanSprint(void)
{
	if (m_iNeoClass == NEO_CLASS_SUPPORT)
	{
		return false;
	}

	return BaseClass::CanSprint();
}

void CNEO_Player::EnableSprint(bool bEnable)
{
	BaseClass::EnableSprint(bEnable);
}

void CNEO_Player::StartWalking(void)
{
	m_fIsWalking = true;
}

void CNEO_Player::StopWalking(void)
{
	m_fIsWalking = false;
}

float CNEO_Player::CloakPower_Get(void) const
{
	return m_HL2Local.m_cloakPower;
}

void CNEO_Player::CloakPower_Update(void)
{
	if (m_HL2Local.m_cloakPower < CloakPower_Cap())
	{
		float chargeRate = 0.0f;
		switch (GetClass())
		{
		case NEO_CLASS_RECON:
			chargeRate = 0.55f;
			break;
		case NEO_CLASS_ASSAULT:
			chargeRate = 0.25f;
			break;
		default:
			break;
		}
		CloakPower_Charge(chargeRate * gpGlobals->frametime);
	}
}

bool CNEO_Player::CloakPower_Drain(float flPower)
{
	// NEO TODO (Adam) predict client side
	if (sv_neo_infinite_cloak.GetBool())
	{
		return true;
	}

	m_HL2Local.m_cloakPower -= flPower;

	if (m_HL2Local.m_cloakPower < 0.0)
	{
		// Camo is depleted: clamp and fail
		m_HL2Local.m_cloakPower = 0.0;
		return false;
	}

	return true;
}

void CNEO_Player::CloakPower_Charge(float flPower)
{
	m_HL2Local.m_cloakPower += flPower;

	const float cloakCap = CloakPower_Cap();
	if (m_HL2Local.m_cloakPower > cloakCap)
	{
		// Full charge, clamp.
		m_HL2Local.m_cloakPower = cloakCap;
	}
}

float CNEO_Player::CloakPower_Cap() const
{
	switch (GetClass())
	{
	case NEO_CLASS_RECON:
		return 13.0f;
	case NEO_CLASS_ASSAULT:
		return 8.0f;
	default:
		break;
	}
	return 0.0f;
}

float CNEO_Player::GetCrouchSpeed_WithActiveWepEncumberment(void) const
{
	return GetCrouchSpeed() * GetActiveWeaponSpeedScale();
}

float CNEO_Player::GetNormSpeed_WithActiveWepEncumberment(void) const
{
	return GetNormSpeed() * GetActiveWeaponSpeedScale();
}

float CNEO_Player::GetSprintSpeed_WithActiveWepEncumberment(void) const
{
	return GetSprintSpeed() * GetActiveWeaponSpeedScale();
}

float CNEO_Player::GetCrouchSpeed_WithWepEncumberment(CNEOBaseCombatWeapon* pNeoWep) const
{
	Assert(pNeoWep);
	return GetCrouchSpeed() * pNeoWep->GetSpeedScale();
}

float CNEO_Player::GetNormSpeed_WithWepEncumberment(CNEOBaseCombatWeapon* pNeoWep) const
{
	Assert(pNeoWep);
	return GetNormSpeed() * pNeoWep->GetSpeedScale();
}

float CNEO_Player::GetSprintSpeed_WithWepEncumberment(CNEOBaseCombatWeapon* pNeoWep) const
{
	Assert(pNeoWep);
	return GetSprintSpeed() * pNeoWep->GetSpeedScale();
}

float CNEO_Player::GetCrouchSpeed(void) const
{
	switch (m_iNeoClass)
	{
	case NEO_CLASS_RECON:
		return NEO_RECON_CROUCH_SPEED;
	case NEO_CLASS_ASSAULT:
		return NEO_ASSAULT_CROUCH_SPEED;
	case NEO_CLASS_SUPPORT:
		return NEO_SUPPORT_CROUCH_SPEED;
	case NEO_CLASS_VIP:
		return NEO_VIP_CROUCH_SPEED;
	case NEO_CLASS_JUGGERNAUT:
		return NEO_JUGGERNAUT_CROUCH_SPEED;
	default:
		return (NEO_BASE_SPEED * NEO_CROUCH_WALK_MODIFIER);
	}
}

float CNEO_Player::GetNormSpeed(void) const
{
	switch (m_iNeoClass)
	{
	case NEO_CLASS_RECON:
		return NEO_RECON_BASE_SPEED;
	case NEO_CLASS_ASSAULT:
		return NEO_ASSAULT_BASE_SPEED;
	case NEO_CLASS_SUPPORT:
		return NEO_SUPPORT_BASE_SPEED;
	case NEO_CLASS_VIP:
		return NEO_VIP_BASE_SPEED;
	case NEO_CLASS_JUGGERNAUT:
		return NEO_JUGGERNAUT_BASE_SPEED;
	default:
		return NEO_BASE_SPEED;
	}
}

float CNEO_Player::GetSprintSpeed(void) const
{
	switch (m_iNeoClass)
	{
	case NEO_CLASS_RECON:
		return NEO_RECON_SPRINT_SPEED;
	case NEO_CLASS_ASSAULT:
		return NEO_ASSAULT_SPRINT_SPEED;
	case NEO_CLASS_SUPPORT:
		return NEO_SUPPORT_SPRINT_SPEED;
	case NEO_CLASS_VIP:
		return NEO_VIP_SPRINT_SPEED;
	case NEO_CLASS_JUGGERNAUT:
		return NEO_JUGGERNAUT_SPRINT_SPEED;
	default:
		return NEO_BASE_SPEED; // No generic sprint modifier; default speed.
	}
}

int CNEO_Player::ShouldTransmit(const CCheckTransmitInfo* pInfo)
{
	if (!pInfo)
		return BaseClass::ShouldTransmit(pInfo);

	// This player is the ghoster, so their location should be networked always, even to enemies,
	// because we need to be able to draw the warning beacon for them even outside PVS.
	if (IsCarryingGhost())
		return FL_EDICT_ALWAYS;

	// The Juggernaut position is always displayed on the compass
	// Don't just check the player class here. We need THE juggernaut
	// or else we could end up networking JGR players when we dont need to
	if (NEORules()->GetJuggernautPlayer() == entindex())
		return FL_EDICT_ALWAYS;

	const auto* otherNeoPlayer = assert_cast<CNEO_Player*>(Instance(pInfo->m_pClientEnt));

	if (otherNeoPlayer->GetTeamNumber() == TEAM_SPECTATOR ||
#ifdef GLOWS_ENABLE
		otherNeoPlayer->IsDead() ||
#endif
		(GetTeamNumber() == otherNeoPlayer->GetTeamNumber() && NEORules()->IsTeamplay()))
	{
		return FL_EDICT_ALWAYS;
	}

	const CWeaponGhost* ghost = nullptr;

	extern ConVar sv_neo_ctg_ghost_beacons_when_inactive;
	if (sv_neo_ctg_ghost_beacons_when_inactive.GetBool())
	{
		if (NEORules()->GetGhosterPlayer() == otherNeoPlayer->entindex())
		{
			ghost = assert_cast<const CWeaponGhost*>(GetNeoWepWithBits(otherNeoPlayer, NEO_WEP_GHOST));
			AssertMsg(ghost, "player was marked as ghoster but they didn't have the ghost");
		}
	}
	if (!ghost)
	{
		if (const auto* otherWep = static_cast<CNEOBaseCombatWeapon*>(otherNeoPlayer->GetActiveWeapon()))
			if (otherWep->IsGhost())
				ghost = assert_cast<const CWeaponGhost*>(otherWep);
	}

	if (!ghost)
		return BaseClass::ShouldTransmit(pInfo);

	// If handling ghost client-side, ghoster must know about nearby off-PVS enemies even before the ghost bootup,
	// because else we couldn't play the ghost beacon sound beeps for the ghoster at the correct interval.
	if (!sv_neo_serverside_beacons.GetBool())
		return FL_EDICT_ALWAYS;

	// Actually we just need the server->client latency instead of roundtrip, but this gives us a good safety buffer.
	// It's also faster to grab from the g_pPlayerResource instead of calculating here.
	const float avgLatency = g_pPlayerResource->GetPing(NEORules()->GetGhosterPlayer()) / 1000.f;
	// Don't send beacon data outside the PVS until the client needs it, to make cheating harder.
	if (!ghost->IsBootupCompleted(avgLatency))
		return BaseClass::ShouldTransmit(pInfo);

	const auto myDistanceToGhost = GetAbsOrigin().DistTo(ghost->GetAbsOrigin());
	if (myDistanceToGhost <= CWeaponGhost::GetGhostRangeInHammerUnits())
		return FL_EDICT_ALWAYS;
	
	return BaseClass::ShouldTransmit(pInfo);
}

float CNEO_Player::GetActiveWeaponSpeedScale() const
{
	auto pWep = static_cast<CNEOBaseCombatWeapon*>(GetActiveWeapon());
	return (pWep ? pWep->GetSpeedScale() : 1.0f);
}

// NEO TODO (Adam) move to neo_player_shared
const Vector CNEO_Player::GetPlayerMins(void) const
{
	if (IsObserver())
	{
		return VEC_OBS_HULL_MIN_SCALED(this);
	}
	if (GetFlags() & FL_DUCKING)
	{
		return VEC_DUCK_HULL_MIN_SCALED(this);
	}
	return VEC_HULL_MIN_SCALED(this);
}

//NEO TODO (Adam) move to neo_player_shared
const Vector CNEO_Player::GetPlayerMaxs(void) const
{
	if (IsObserver())
	{
		return VEC_OBS_HULL_MAX_SCALED(this);
	}
	if (GetFlags() & FL_DUCKING)
	{
		return VEC_DUCK_HULL_MAX_SCALED(this);
	}
	return VEC_HULL_MAX_SCALED(this);
}

extern ConVar sv_turbophysics;

void CNEO_Player::InitVCollision(const Vector& vecAbsOrigin, const Vector& vecAbsVelocity)
{
	// Cleanup any old vphysics stuff.
	VPhysicsDestroyObject();

	// in turbo physics players dont have a physics shadow
	if (sv_turbophysics.GetBool())
		return;

	CPhysCollide* pModel = PhysCreateBbox(VEC_HULL_MIN_SCALED(this), VEC_HULL_MAX_SCALED(this));
	CPhysCollide* pCrouchModel = PhysCreateBbox(VEC_DUCK_HULL_MIN_SCALED(this), VEC_DUCK_HULL_MAX_SCALED(this));

	SetupVPhysicsShadow(vecAbsOrigin, vecAbsVelocity, pModel, "player_stand", pCrouchModel, "player_crouch");
}

extern ConVar sv_neo_wep_dmg_modifier;

void CNEO_Player::ModifyFireBulletsDamage(CTakeDamageInfo* dmgInfo)
{
	dmgInfo->SetDamage(dmgInfo->GetDamage() * sv_neo_wep_dmg_modifier.GetFloat());
}

void CNEO_Player::BecomeJuggernaut()
{
	NEORules()->JuggernautActivated(this);
	if (m_iNextSpawnClassChoice == NEO_CLASS_RANDOM)
	{
		m_iNextSpawnClassChoice = GetClass(); // Don't let the player respawn as the juggernaut
		Assert(m_iNextSpawnClassChoice != NEO_CLASS_JUGGERNAUT);
	}
	RemoveFlag(FL_DUCKING);
	m_Local.m_bDucked = false;
	m_Local.m_bDucking = false;
	m_Local.m_flDucktime = 0.0f;
	m_Local.m_flDuckJumpTime = 0.0f;
	m_Local.m_flJumpTime = 0.0f;
	if (GetToggledDuckState())
	{
		ToggleDuck();
	}

#define COLOR_JGR_FADE color32{170, 170, 170, 255}
	UTIL_ScreenFade(this, COLOR_JGR_FADE, 1.0f, 0.0f, FFADE_IN);

	RemoveAllItems(false);
	SetClass(NEO_CLASS_JUGGERNAUT);
	GiveDefaultItems();
	// Set model after weapon change to avoid studio asserts
	SetPlayerTeamModel();

	SetViewOffset(VEC_VIEW_NEOSCALE(this));
	InitSprinting();
	SetMaxHealth(MAX_HEALTH_FOR_CLASS[NEO_CLASS_JUGGERNAUT]);
	SetHealth(GetMaxHealth());
	SuitPower_SetCharge(100);
	SetBloodColor(DONT_BLEED);
	m_HL2Local.m_cloakPower = CloakPower_Cap();
	m_bAllowGibbing = false;
	m_bInVision = false;
}

void CNEO_Player::SpawnJuggernautPostDeath()
{
	CNEO_Juggernaut* pJuggernautItem = (CNEO_Juggernaut*)CreateEntityByName("neo_juggernaut");
	pJuggernautItem->SetAbsOrigin(GetAbsOrigin());
	pJuggernautItem->SetAbsAngles(GetAbsAngles());
	pJuggernautItem->SetAbsVelocity(GetAbsVelocity());
	pJuggernautItem->m_bPostDeath = true;
	if (NEORules()->GetGameType() == NEO_GAME_TYPE_JGR)
	{
		if (NEORules()->GetRoundStatus() == NeoRoundStatus::RoundLive)
		{
			EmitSound_t soundParams;
			soundParams.m_pSoundName = "HUD.GhostPickUp";
			soundParams.m_bWarnOnDirectWaveReference = false;
			soundParams.m_bEmitCloseCaption = false;
			soundParams.m_SoundLevel = ATTN_TO_SNDLVL(ATTN_NONE);

			CRecipientFilter soundFilter;
			soundFilter.AddAllPlayers();
			soundFilter.MakeReliable();
			EmitSound(soundFilter, this->entindex(), soundParams);
		}
	}
	NEORules()->JuggernautDeactivated(pJuggernautItem);

	m_hServerRagdoll = pJuggernautItem;
	DispatchSpawn(pJuggernautItem);
}

const char *CNEO_Player::GetOverrideStepSound(const char *pBaseStepSound)
{
	if (GetClass() == NEO_CLASS_JUGGERNAUT)
	{
		if (!IsSprinting())
		{
			if (m_Local.m_nStepside)
			{
				return "JGR56.FootstepLeft";
			}
			else
			{
				return "JGR56.FootstepRight";
			}
		}
		else
		{
			if (m_Local.m_nStepside)
			{
				return "JGR56.RunFootstepLeft";
			}
			else
			{
				return "JGR56.RunFootstepRight";
			}
		}
	}

	return BaseClass::GetOverrideStepSound(pBaseStepSound);
}

// Start spectator takeover of player related code:
ConVar sv_neo_spec_replace_player_loadout_enable("sv_neo_spec_replace_player_loadout_enable", "0", FCVAR_NONE, "Allow loadout change after spectator takeover.", true, 0, true, 1);


void CNEO_Player::SpectatorTryReplacePlayer(CNEO_Player* pNeoPlayerToReplace)
{
	if (!pNeoPlayerToReplace->ValidTakeoverTargetFor(this))
	{
		CSingleUserRecipientFilter filter(this);
		UTIL_ClientPrintFilter(filter, HUD_PRINTCONSOLE, "Shell takeover failed");
		return;
	}

	m_bSpectatorTakeoverPlayerPending = true;
	m_iClassBeforeTakeover = GetClass();
	m_hSpectatorTakeoverPlayerTarget = pNeoPlayerToReplace;
	ForceRespawn();

	// Send client confirmation to smooth out transition
	CBroadcastRecipientFilter updatefilter;
	updatefilter.MakeReliable();
	UserMessageBegin(updatefilter, "CSpectatorTakeoverPlayer");
		WRITE_LONG(this->GetUserID());
		WRITE_LONG(pNeoPlayerToReplace->GetUserID());
	MessageEnd();
}

void CNEO_Player::SpectatorTakeoverPlayerPreThink()
{
	if (m_bSpectatorTakeoverPlayerPending)
	{
		if (!IsAlive() || IsObserver())
		{
			// Something is wrong, abort the takeover.
			DevWarning("Shell takeover failed: Player state was invalid after ForceRespawn().\n");
			m_bSpectatorTakeoverPlayerPending = false;
			m_hSpectatorTakeoverPlayerTarget = nullptr;
			return;
		}

		CNEO_Player* pPlayerTakeoverTarget = m_hSpectatorTakeoverPlayerTarget.Get();

		// The target can die, leave, or be taken by another spectator between the request and this swap.
		if (!pPlayerTakeoverTarget || !pPlayerTakeoverTarget->IsAlive()
			|| pPlayerTakeoverTarget->m_hSpectatorTakeoverPlayerImpersonatingMe.Get()
			|| !InSameTeam(pPlayerTakeoverTarget))
		{
			m_bSpectatorTakeoverPlayerPending = false;
			m_hSpectatorTakeoverPlayerTarget = nullptr;

			// Undo the respawn from the request, so the spectator does not get a life of their own.
			RemoveAllItems(true);
			State_Transition(STATE_OBSERVER_MODE);

			CSingleUserRecipientFilter filter(this);
			UTIL_ClientPrintFilter(filter, HUD_PRINTCONSOLE, "Shell takeover failed");
			return;
		}

		if (pPlayerTakeoverTarget)
		{
			SetClass(pPlayerTakeoverTarget->m_iNeoClass);
			m_iNeoSkin = pPlayerTakeoverTarget->m_iNeoSkin;
			SetMaxHealth(pPlayerTakeoverTarget->GetMaxHealth());
			SetHealth(pPlayerTakeoverTarget->GetHealth());
			SetArmorValue(pPlayerTakeoverTarget->ArmorValue());
			m_HL2Local.m_cloakPower = pPlayerTakeoverTarget->m_HL2Local.m_cloakPower;
			m_HL2Local.m_flSuitPower = pPlayerTakeoverTarget->m_HL2Local.m_flSuitPower;

			m_bInThermOpticCamo = pPlayerTakeoverTarget->m_bInThermOpticCamo;
			m_bInAim = pPlayerTakeoverTarget->m_bInAim;
			m_flScopeUpTime = pPlayerTakeoverTarget->m_flScopeUpTime;
			m_bInScope = pPlayerTakeoverTarget->m_bInScope;
			Weapon_SetZoom(pPlayerTakeoverTarget->m_bInAim);
			m_bCarryingGhost = pPlayerTakeoverTarget->m_bCarryingGhost;
			m_bInLean = pPlayerTakeoverTarget->m_bInLean;
			m_flCamoAuxLastTime = pPlayerTakeoverTarget->m_flCamoAuxLastTime;
			m_botThermOpticCamoDisruptedTimer.Invalidate(); // taken over by player
			m_bFirstDeathTick = pPlayerTakeoverTarget->m_bFirstDeathTick;
			m_bCorpseSet = pPlayerTakeoverTarget->m_bCorpseSet;
			m_bPreviouslyReloading = pPlayerTakeoverTarget->m_bPreviouslyReloading;
			m_bLastTickInThermOpticCamo = pPlayerTakeoverTarget->m_bLastTickInThermOpticCamo;
			m_bIsPendingSpawnForThisRound = pPlayerTakeoverTarget->m_bIsPendingSpawnForThisRound;
			m_bAllowGibbing = pPlayerTakeoverTarget->m_bAllowGibbing;
			m_iBotDetectableBleedingInjuryEvents = pPlayerTakeoverTarget->m_iBotDetectableBleedingInjuryEvents;

			m_bInVision = pPlayerTakeoverTarget->m_bInVision;
			m_flVisionLastTime = pPlayerTakeoverTarget->m_flVisionLastTime;

			// Just clear this so the attackers scores/hits are based on only when it's
			// impersonated not including the bot controlled part
			const int thisIdx = entindex();
			V_memset(m_riAttackersScores, 0, sizeof(m_riAttackersScores));
			V_memset(m_rflAttackersAccumlator, 0, sizeof(m_rflAttackersAccumlator));
			V_memset(m_riAttackersHits, 0, sizeof(m_riAttackersHits));
			for (int pIdx = 1; pIdx <= gpGlobals->maxClients; ++pIdx)
			{
				if (pIdx == thisIdx)
				{
					continue;
				}

				auto *pNeoOther = static_cast<CNEO_Player *>(UTIL_PlayerByIndex(pIdx));
				if (!pNeoOther || pNeoOther->IsHLTV())
				{
					continue;
				}

				pNeoOther->m_riAttackersScores[thisIdx] = 0;
				pNeoOther->m_rflAttackersAccumlator[thisIdx] = 0.0f;
				pNeoOther->m_riAttackersHits[thisIdx] = 0;
			}

			// Transfer weapons from the takeover target.
			RemoveAllItems(false);
			CBaseCombatWeapon* pTakeoverTargetActiveWeapon = pPlayerTakeoverTarget->GetActiveWeapon();
			for (int i = 0; i < MAX_WEAPONS; ++i)
			{
				CBaseCombatWeapon* pTakeoverTargetWeapon = pPlayerTakeoverTarget->GetWeapon(i);
				if (pTakeoverTargetWeapon)
				{
					pPlayerTakeoverTarget->Weapon_Detach(pTakeoverTargetWeapon);
					Weapon_Equip(pTakeoverTargetWeapon);
				}
			}

			// After giving weapons, ensure the correct active weapon is set.
			if (pTakeoverTargetActiveWeapon)
			{
				CBaseCombatWeapon* pPlayerActiveWeapon = Weapon_OwnsThisType(pTakeoverTargetActiveWeapon->GetClassname());
				if (pPlayerActiveWeapon)
				{
					Weapon_Switch(pPlayerActiveWeapon);
				}
			}

			// TODO: Limit loadout options based on takeover target's XP rank.
			// Currently, loadout options are based on former spectator's XP rank.
			// To evaluate loadout options on takeover target's XP rank, need to send networked takeover state to client.
			// In an active game, bots will likely already be ineligible for loadout pick, by the time an average takeover happens.
			m_bIneligibleForLoadoutPick = sv_neo_spec_replace_player_loadout_enable.GetBool() ?
				pPlayerTakeoverTarget->m_bIneligibleForLoadoutPick
				: true;

			// Teleport the takeover target's location and velocity.
			SetAbsOrigin(pPlayerTakeoverTarget->GetAbsOrigin());
			SetAbsAngles(pPlayerTakeoverTarget->GetAbsAngles());
			SetAbsVelocity(pPlayerTakeoverTarget->GetAbsVelocity());
			SetLocalAngles(pPlayerTakeoverTarget->GetLocalAngles());
			SetViewOffset(VEC_VIEW_NEOSCALE(this));
			SnapEyeAngles( pPlayerTakeoverTarget->EyeAngles() ); 
			SetPlayerTeamModel();
			InitSprinting();

			TakeOverNoticeOf(pPlayerTakeoverTarget);

			// Put the takeover target in stasis.
			pPlayerTakeoverTarget->SpectatorTakeoverPlayerInitiate(this);
		}

		m_bSpectatorTakeoverPlayerPending = false;
	}
}

// The body stays where it was and looks the same, so what other players had noticed about it carries over.
void CNEO_Player::TakeOverNoticeOf(const CNEO_Player* pBody)
{
	const int bodyIdx = pBody->entindex();
	const int thisIdx = entindex();
	if (!IsIndexIntoPlayerArrayValid(bodyIdx) || !IsIndexIntoPlayerArrayValid(thisIdx))
	{
		return;
	}

	for (int pIdx = 1; pIdx <= gpGlobals->maxClients; ++pIdx)
	{
		auto *pObserver = static_cast<CNEO_Player *>(UTIL_PlayerByIndex(pIdx));
		if (!pObserver || pObserver == this || pObserver == pBody)
		{
			continue;
		}

		CNEO_Player_FogCacheEntry &entry = pObserver->m_playerFogCache[thisIdx];
		entry = pObserver->m_playerFogCache[bodyIdx];
		entry.m_flUpdateTime = -1.0f;
		entry.m_iTargetSerial = GetRefEHandle().GetSerialNumber();
		entry.m_iTargetTeam = GetTeamNumber();
		entry.m_flTargetDeathTime = m_flDeathTime;
	}
}

void CNEO_Player::SpectatorTakeoverPlayerInitiate(CNEO_Player* pPlayer)
{
    m_hSpectatorTakeoverPlayerImpersonatingMe = pPlayer;
    pPlayer->m_hSpectatorTakeoverPlayerTarget = this;

    // Strip all weapons and items so replaced player is truly disarmed.
    RemoveAllItems(true);

    // Silently remove player from the game.
    SetSolid(SOLID_NONE);
    AddEffects(EF_NODRAW);
    m_takedamage = DAMAGE_NO;
    m_lifeState = LIFE_DEAD;
    AddFlag(FL_NOTARGET);
}

void CNEO_Player::SpectatorTakeoverPlayerRevert(bool bHardReset)
{
	// This player was taken off the field, so revert takeover status
	CNEO_Player* pPlayerTakenOver = m_hSpectatorTakeoverPlayerTarget.Get();
	if (pPlayerTakenOver)
	{
		pPlayerTakenOver->m_hSpectatorTakeoverPlayerImpersonatingMe = nullptr;

		// Determine if we should kick taken over player to spectator team
		if ( pPlayerTakenOver && !pPlayerTakenOver->IsBot()  // player is human
			&& !pPlayerTakenOver->IsAlive() // player has not respawned by takeover
			&& pPlayerTakenOver->IsAFK() ) // player is still AFK
		{
			pPlayerTakenOver->ChangeTeam(TEAM_SPECTATOR);
		}

		// Reset spectator's class to their original selection
		switch (m_iClassBeforeTakeover)
		{
		case NEO_CLASS_RECON:
		case NEO_CLASS_ASSAULT:
		case NEO_CLASS_SUPPORT:
			SetClass(m_iClassBeforeTakeover);
			break;
		default:
			// Don't reset class if spectator was a special class (VIP, Juggernaut)
			// Let the round reset logic resolve special cases
			break;
		}
	}
	m_hSpectatorTakeoverPlayerTarget = nullptr;

	// Hard Reset Criteria: Does it make sense to route points to this player anymore?
	if (bHardReset)
	{
		// Examples for when to hard reset:
		// For new round reset where all players will be reset
		// For a player that disconnects, so they can no longer receive points
		// When a possessEE changes teams, it doesn't make sense to penalize possessOR for doing well

		// Example for when not to enter here:
		// Player A is AFK, while on same team as Player B and Bot C
		// Player B is a spectator that takes over Player A
		// Player A returns to keyboard during round and takes over Bot C
		// Player A dies: should reset target Bot C, but not impersonator Player B
		// because Player B is still scoring points for Player A, despite Player A being dead again
		if (m_hSpectatorTakeoverPlayerImpersonatingMe.Get())
		{
			m_hSpectatorTakeoverPlayerImpersonatingMe->m_hSpectatorTakeoverPlayerTarget = nullptr;
		}
		m_hSpectatorTakeoverPlayerImpersonatingMe = nullptr;
	}
}

static void BotChangeClassFn(const CCommand& args)
{
	constexpr int minValue = NEO_CLASS_RECON;
	constexpr int maxValue = NEO_CLASS_LOADOUTABLE_COUNT - 1;

	const auto nag = [&args]() {
		Msg("Format: %s <number between %d and %d>\n", args.Arg(0), minValue, maxValue);
	};

	if (args.ArgC() != 2)
	{
		nag();
		return;
	}

	const int botClass = V_atoi(args.Arg(1));
	if (botClass < minValue || botClass > maxValue)
	{
		nag();
		return;
	}

	for (int i = 1; i <= gpGlobals->maxClients; ++i)
	{
		auto* player = assert_cast<CNEO_Player*>(UTIL_PlayerByIndex(i));
		if (player && player->IsBot() && player->GetTeamNumber() >= FIRST_GAME_TEAM)
			player->RequestSetClass(botClass);
	}
}