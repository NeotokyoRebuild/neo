#ifndef NEO_GAMERULES_H
#define NEO_GAMERULES_H
#ifdef _WIN32
#pragma once
#endif

#include "gamerules.h"
#include "teamplay_gamerules.h"
#include "gamevars_shared.h"
#include "hl2mp_gamerules.h"
#include "shareddefs.h"

#include "GameEventListener.h"
#include "neo_player_shared.h"
#include "neo_misc.h"
#include "weapon_ghost.h"
#include "neo_juggernaut.h"

#ifdef CLIENT_DLL
	#include "c_neo_player.h"
#else
	#include "neo_player.h"
	#include "neo_ghost_spawn_point.h"
	#include "utlhashtable.h"
	#include "neo_gamerules_restore.h"
#endif

#include "neo_player_shared.h"

#ifdef CLIENT_DLL
	#define CNEORules C_NEORules
	#define CNEOGameRulesProxy C_NEOGameRulesProxy
#endif

// NEO JANK (Rain): magic value for signaling a mp_restart originated from "neo_restart_this".
// This is a hack around neo_restart_this leaking edicts for some reason; for now, it just
// repurposes the mp_restartgame logic but without the HL2DM-style center print.
constexpr float MAGIC_NEO_RESTART_THIS = 0xdaff;

class CNEOGameRulesProxy : public CHL2MPGameRulesProxy
{
public:
	DECLARE_CLASS( CNEOGameRulesProxy, CHL2MPGameRulesProxy );
	DECLARE_NETWORKCLASS();

#ifdef CLIENT_DLL
	void OnDataChanged(DataUpdateType_t updateType) override;
#endif // CLIENT_DLL
};

class NEOViewVectors : public HL2MPViewVectors
{
public:
	NEOViewVectors( 
		// Same as HL2MP, passed to parent ctor
		Vector vView,
		Vector vHullMin,
		Vector vHullMax,
		Vector vDuckHullMin,
		Vector vDuckHullMax,
		Vector vDuckView,
		Vector vObsHullMin,
		Vector vObsHullMax,
		Vector vDeadViewHeight,
		Vector vCrouchTraceMin,
		Vector vCrouchTraceMax) :
			HL2MPViewVectors( 
				vView,
				vHullMin,
				vHullMax,
				vDuckHullMin,
				vDuckHullMax,
				vDuckView,
				vObsHullMin,
				vObsHullMax,
				vDeadViewHeight,
				vCrouchTraceMin,
				vCrouchTraceMax )
	{
	}
};

#ifdef GAME_DLL
class CNEOGhostCapturePoint;
class CNEO_Player;
class CWeaponGhost;
class CNEOBotCtgLoneWolf;
class CNEOBotCtgLoneWolfAmbush;
class CNEOBotCtgLoneWolfSeek;
class CNEOBotSeekAndDestroy;
class CNEO_KOTHMaster;

// this is not good, but it is used ONLY to indicate who controls the checkpoint.
// when its possible I prefer default TEAM_NSF/JINRAI vars
enum KothControllingTeams
{
	KOTH_NONE = 0,
	KOTH_BOTH,
	KOTH_NSF,
	KOTH_JINRAI,
};

extern ConVar sv_neo_koth_seconds_per_point;
extern ConVar sv_neo_koth_zone_switch_time;
extern ConVar sv_neo_koth_zone_pause_time;

extern ConVar sv_neo_mirror_teamdamage_multiplier;
extern ConVar sv_neo_mirror_teamdamage_duration;
extern ConVar sv_neo_mirror_teamdamage_immunity;
extern ConVar sv_neo_teamdamage_kick;

#else
class C_NEO_Player;
#endif

extern ConVar sv_neo_koth_max_score;

extern ConVar sv_neo_player_restore;

enum NeoGameType {
	NEO_GAME_TYPE_TDM = 0,
	NEO_GAME_TYPE_CTG,
	NEO_GAME_TYPE_VIP,
	NEO_GAME_TYPE_DM,
	NEO_GAME_TYPE_EMT,
	NEO_GAME_TYPE_TUT,
	NEO_GAME_TYPE_JGR,
	NEO_GAME_TYPE_ATK,
	NEO_GAME_TYPE_KOTH,

	NEO_GAME_TYPE__TOTAL // Number of game types
};

struct NeoGameTypeSettings {
	const char* gameTypeName;
	bool respawns;
	bool neoRulesThink;
	bool changeTeamClassLoadoutWhenAlive;
	bool comp;
	bool capPrevent;
};

extern const NeoGameTypeSettings NEO_GAME_TYPE_SETTINGS[NEO_GAME_TYPE__TOTAL];
extern const SZWSZTexts NEO_GAME_TYPE_DESC_STRS[NEO_GAME_TYPE__TOTAL];

enum NeoRoundStatus {
	Idle = 0,
	Warmup,
	PreRoundFreeze,
	RoundLive,
	Overtime,
	PostRound,
	Pause,
	Countdown,

	RoundStatusTotal
};

enum NeoWinReason {
	NEO_VICTORY_GHOST_CAPTURE = 0,
	NEO_VICTORY_VIP_ESCORT,
	NEO_VICTORY_VIP_ELIMINATION,
	NEO_VICTORY_TEAM_ELIMINATION,
	NEO_VICTORY_TIMEOUT_WIN_BY_NUMBERS,
	NEO_VICTORY_ATK_TIMEOUT,
	NEO_VICTORY_POINTS,
	NEO_VICTORY_FORFEIT,
	NEO_VICTORY_STALEMATE, // Not actually a victory
	NEO_VICTORY_MAPIO
};

#define NEO_HUD_BITS_UNDERLYING_TYPE int
enum NeoHudElements : NEO_HUD_BITS_UNDERLYING_TYPE {
	NEO_HUD_ELEMENT_INVALID = 0x0,

	NEO_HUD_ELEMENT_AMMO = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 0),
	NEO_HUD_ELEMENT_COMPASS = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 1),
	NEO_HUD_ELEMENT_CROSSHAIR = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 2),
	NEO_HUD_ELEMENT_DAMAGE_INDICATOR = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 3),
	NEO_HUD_ELEMENT_FRIENDLY_MARKER = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 4),
	NEO_HUD_ELEMENT_GAME_EVENT = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 5),
	NEO_HUD_ELEMENT_GHOST_BEACONS = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 6),
	NEO_HUD_ELEMENT_GHOST_CAP_POINTS = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 7),
	NEO_HUD_ELEMENT_GHOST_MARKER = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 8),
	NEO_HUD_ELEMENT_GHOST_UPLINK_STATE = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 9),
	NEO_HUD_ELEMENT_HEALTH_THERMOPTIC_AUX = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 10),
	NEO_HUD_ELEMENT_HINT = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 11),
	NEO_HUD_ELEMENT_ROUND_STATE = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 12),
	NEO_HUD_ELEMENT_WORLDPOS_MARKER = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 13),
	NEO_HUD_ELEMENT_SCOREBOARD = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 14),
	NEO_HUD_ELEMENT_PLAYER_PING = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 15),
	NEO_HUD_ELEMENT_WORLDPOS_MARKER_ENT = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 16),
	NEO_HUD_ELEMENT_SPECTATOR_OVERLAY = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 17),
	NEO_HUD_ELEMENT_PLACE_NAME = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 18),
	NEO_HUD_ELEMENT_WALKING_INDICATOR = (static_cast<NEO_HUD_BITS_UNDERLYING_TYPE>(1) << 19),
};

enum NeoSpectateEvent {
	NEO_SPECTATE_EVENT_LAST_HURT = 0,
	NEO_SPECTATE_EVENT_LAST_SHOOTER,
	NEO_SPECTATE_EVENT_LAST_EVENT,
	NEO_SPECTATE_EVENT_LAST_ATTACKER,
	NEO_SPECTATE_EVENT_LAST_KILLER,
	NEO_SPECTATE_EVENT_LAST_GHOSTER,
};

class CNEORules : public CHL2MPRules, public CGameEventListener
{
public:
	DECLARE_CLASS( CNEORules, CHL2MPRules );

// This makes datatables able to access our private vars.
#ifdef CLIENT_DLL
	DECLARE_CLIENTCLASS_NOBASE();
#else
	DECLARE_SERVERCLASS_NOBASE();
#endif

	CNEORules();
	virtual ~CNEORules();

#ifdef GAME_DLL
	virtual void Precache() OVERRIDE;

	virtual bool ClientConnected(edict_t *pEntity, const char *pszName, const char *pszAddress, char *reject, int maxrejectlen) OVERRIDE;

	virtual bool ClientCommand(CBaseEntity* pEdict, const CCommand& args) OVERRIDE;

	virtual void SetWinningTeam(int team, int iWinReason, bool bForceMapReset = true, bool bSwitchTeams = false, bool bDontAddScore = false, bool bFinal = false) OVERRIDE;
	void SetWinningDMPlayer(CNEO_Player *pWinner);

	virtual void ChangeLevel(void) OVERRIDE;

	virtual void ClientDisconnected(edict_t* pClient) OVERRIDE;

	CBaseEntity *GetPlayerSpawnSpot(CBasePlayer *pPlayer) override;

	virtual bool IsOfficialMap(void) override;

	virtual void MarkAchievement ( IRecipientFilter& filter, char const *pchAchievementName ) override;

	virtual void InitDefaultAIRelationships(void);
#endif
	virtual bool ShouldCollide( int collisionGroup0, int collisionGroup1 ) OVERRIDE;

	virtual const char* GetGameName() { return NEO_GAME_NAME; }

#ifdef NEO
	bool GetTeamPlayEnabled() const override;
#endif


#ifdef GAME_DLL
	virtual bool FPlayerCanRespawn(CBasePlayer* pPlayer) OVERRIDE;
#endif

	virtual int GetGameType(void) OVERRIDE;

	int GetHiddenHudElements() const { return m_iHiddenHudElements; }
	void SetHiddenHudElements(int bits);

	int GetForcedTeam();
	int GetForcedClass();
	int GetForcedSkin();
	int GetForcedWeapon();
	bool IsCyberspace();
	virtual const char* GetGameTypeName(void) OVERRIDE;
	bool CanChangeTeamClassLoadoutWhenAlive();
	bool CanRespawnAnyTime();

	void GetDMHighestScorers(
#ifdef GAME_DLL
			CNEO_Player *(*pHighestPlayers)[MAX_PLAYERS + 1],
#endif
			int *iHighestPlayersTotal,
			int *iHighestXP) const;

	virtual void Think( void ) OVERRIDE;
	virtual void CreateStandardEntities( void ) OVERRIDE;

	virtual const char *GetGameDescription( void ) OVERRIDE;
	virtual const CViewVectors* GetViewVectors() const OVERRIDE;

	const NEOViewVectors* GetNEOViewVectors() const;

	virtual void ClientSettingsChanged(CBasePlayer *pPlayer) OVERRIDE;

	virtual void ClientSpawned(edict_t* pPlayer) OVERRIDE;

	virtual void DeathNotice(CBasePlayer* pVictim, const CTakeDamageInfo& info) OVERRIDE
#ifdef CLIENT_DLL
	{ }
#else
	;
#endif

	bool RoundIsInSuddenDeath() const;
	bool RoundIsMatchPoint() const;
	bool RoundIsDoOrDie() const;

	virtual int DefaultFOV(void) override;

	float GetRemainingPreRoundFreezeTime(const bool clampToZero) const;

	float GetMapRemainingTime();

	void PurgeGhostCapPoints();

	void ResetGhostCapPoints();

#ifdef GAME_DLL
	// Nearest active capture zone that iTeam can deliver the ghost to, or VECTOR_INVALID_WAYPOINT if none
	Vector GetNearestGhostCapPoint(const int iTeam, const Vector &vecFrom) const;
#endif

	void SetGameRelatedVars();
	void ResetTDM();
	void ResetGhost();
	void ResetVIP();
	void ResetJGR();
	void ResetKOTH();

	void CheckRestartGame();

	void AwardRankUp(int client);
#ifdef CLIENT_DLL
	void AwardRankUp(C_NEO_Player *pClient);
#else
	void AwardRankUp(CNEO_Player *pClient);
#endif

	virtual bool CheckGameOver(void) OVERRIDE;

	void CheckOvertime();

	float GetRoundRemainingTime() const;
	float GetOverTime(NeoGameType eGameType) const;
	float GetRoundAccumulatedTime() const;
#ifdef GAME_DLL
	float MirrorDamageMultiplier() const;
#endif

#ifdef GAME_DLL
	void CheckIfCapPrevent(CNEO_Player *capPreventerPlayer);
#endif
	virtual void PlayerKilled(CBasePlayer *pVictim, const CTakeDamageInfo &info) OVERRIDE;

	// IGameEventListener interface:
	virtual void FireGameEvent(IGameEvent *event) OVERRIDE;

#ifdef CLIENT_DLL
	void CleanUpMap();
	void RestartGame();
#else
	virtual void CleanUpMap() OVERRIDE;
	virtual void RestartGame() OVERRIDE;

	virtual float FlPlayerFallDamage(CBasePlayer* pPlayer) OVERRIDE;
#endif
	bool IsRoundPreRoundFreeze() const;
	bool IsRoundLive() const;
	bool IsRoundOn() const;
	bool IsRoundOver() const;
#ifdef GAME_DLL
	void GatherGameTypeVotes();

	struct ReadyPlayers
	{
		int array[TEAM__TOTAL];
	};
	void CheckChatCommand(CNEO_Player *pNeoPlayer, const char *pSzChat);
	ReadyPlayers FetchReadyPlayers() const;
	CUtlHashtable<AccountID_t> m_readyAccIDs;
	bool m_bForceLive = false;
	bool ReadyUpPlayerIsReady(CNEO_Player *pNeoPlayer) const;

	void CheckGameType();
	void CheckGameConfig();
	void StartNextRound();
	void RoundTimeout();
	bool RoundTimeoutTDM();
	bool RoundTimeoutDM();
	bool RoundTimeoutJGR();
	bool RoundTimeoutATK();

	virtual const char* GetChatFormat(bool bTeamOnly, CBasePlayer* pPlayer) OVERRIDE;
	virtual const char* GetChatPrefix(bool bTeamOnly, CBasePlayer* pPlayer) OVERRIDE { return ""; } // handled by GetChatFormat
	virtual const char* GetChatLocation(bool bTeamOnly, CBasePlayer* pPlayer) OVERRIDE { return NULL; } // unimplemented
#endif
	bool CheckShouldNotThink();

	void SetRoundStatus(NeoRoundStatus status);
	NeoRoundStatus GetRoundStatus() const;

	// This is the supposed encrypt key on NT, although it has its issues.
	// See https://steamcommunity.com/groups/ANPA/discussions/0/1482109512299590948/
	// (and NT Discord) for discussions.
	virtual const unsigned char* GetEncryptionKey(void) OVERRIDE { return (unsigned char*)"tBA%-ygc"; }

	int GetGhosterTeam() const { return m_iGhosterTeam; }
	int GetGhosterPlayer() const { return m_iGhosterPlayer; }
	bool GhostExists() const { return m_bGhostExists; }
	const Vector& GetGhostPos() const;
	Vector GetGhostMarkerPos() const;

	int GetJuggernautPlayer() const { return m_iJuggernautPlayerIndex; }
	bool JuggernautItemExists() const;
	const Vector& GetJuggernautMarkerPos() const;
	bool IsJuggernautLocked() const;

	bool IsReadyUpEnabled() const;
	bool InReadyUpState() const;
	bool InRoundState() const;
#ifdef GAME_DLL
	// called by the currently active neo_info_koth_zone once it has accumulated whole points
	void AddKothScore(const int team, const int points);
#endif
	int GetKothTimeJinrai() const { return m_iKothTimeJinrai; }
	int GetKothTimeNSF() const { return m_iKothTimeNSF; }

	int GetOpposingTeam(const int team) const
	{
		if (team == TEAM_JINRAI) { return TEAM_NSF; }
		if (team == TEAM_NSF) { return TEAM_JINRAI; }
		Assert(false);
		return TEAM_SPECTATOR;
	}

	int GetOpposingTeam(const CBaseCombatCharacter* player) const
	{
		if (!player)
		{
			Assert(false);
			return TEAM_SPECTATOR;
		}

		return GetOpposingTeam(player->GetTeamNumber());
	}

	inline void SetRoundNumber(const int iNewVal) { m_iRoundNumber.Set(iNewVal); }
    inline int roundNumber() const { return m_iRoundNumber; }
    inline bool roundNumberIsEven() const { return (roundNumber() % 2 == 0); }
	int GetAttackingTeam() const;
	int GetDefendingTeam() const;

#ifdef GLOWS_ENABLE
	void GetTeamGlowColor(int teamNumber, float &r, float &g, float &b)
	{
		if (teamNumber == TEAM_JINRAI)
		{
			r = static_cast<float>(COLOR_JINRAI.r()/255.f);
			g = static_cast<float>(COLOR_JINRAI.g()/255.f);
			b = static_cast<float>(COLOR_JINRAI.b()/255.f);
		}
		else if (teamNumber == TEAM_NSF)
		{
			r = static_cast<float>(COLOR_NSF.r()/255.f);
			g = static_cast<float>(COLOR_NSF.g()/255.f);
			b = static_cast<float>(COLOR_NSF.b()/255.f);
		}
		else
		{
			r = 0.76f;
			g = 0.76f;
			b = 0.76f;
		}
	}
#endif

	const char *GetTeamClantag(const int iTeamNum) const;
#ifdef GAME_DLL
	void OnNavMeshLoad() override;
#endif // GAME_DL:

	// Class limit methods
	int GetClassCount(int team, int classId) const;
	bool IsClassFull(int team, int classId) const;
	int GetFallbackClass(int team, int preferredClass) const;

public:
#ifdef GAME_DLL
	// Workaround for bot spawning. See Bot_f() for details.
	bool m_bNextClientIsFakeClient;
	struct RestoreInfo
	{
		int xp;
		int deaths;
		bool spawnedThisRound;
		float deathTime;
	};
	// AccountID_t <- CSteamID::GetAccountID
	CUtlHashtable<AccountID_t, RestoreInfo> m_pRestoredInfos;

	float m_flPauseDur = 0.0f;
	int m_iPausingTeam = 0;
	int m_iPausingRound = 0;
	bool m_bPausedByPreRoundFreeze = false;
	bool m_bPausingTeamRequestedUnpause = false;
	bool m_bThinkCheckClantags = false;
	bool m_bRotatingMapRightNow = false;
#endif
	CNetworkVar(float, m_flPauseEnd);

private:
	void ResetMapSessionCommon();

#ifdef GAME_DLL
	const int GetScoreLimit() const;
	const int GetRoundLimit() const;

	void SpawnTheGhost(const Vector *origin = nullptr);
	void SpawnTheJuggernaut(const Vector *origin = nullptr);
	void SelectTheVIP();
public:
	void JuggernautActivated(CNEO_Player *pPlayer);
	void JuggernautDeactivated(CNEO_Juggernaut *pJuggernaut);
	void JuggernautTotalRemoval(CNEO_Juggernaut *pJuggernaut);

	void SetLastHurt(const int index) { m_iLastHurt = index; }
	void SetLastShooter(const int index) { m_iLastShooter = index; }
	void SetLastAttacker(const int index) { m_iLastAttacker = m_iLastEvent = index; }
	void SetLastKiller(const int index) { m_iLastKiller = m_iLastEvent = index; }
	void SetLastGhoster(const int index) { m_iLastGhoster = m_iLastEvent = index; }

	enum ReadyToggleFlag_
	{
		READYTOGGLEFLAG_NIL = 0,
		READYTOGGLEFLAG_UNREADY = 1 << 0,
		READYTOGGLEFLAG_PRINTCHANGE = 1 << 1,
	};
	typedef int ReadyToggleFlags;
	void ReadyToggle(CNEO_Player *pNeoPlayer, const ReadyToggleFlags flags);
#endif // GAME_DLL
public:
	const int GetLastHurt() const { return m_iLastHurt; }
	const int GetLastShooter() const { return m_iLastShooter; }
	const int GetLastEvent() const { return m_iLastEvent; }
	const int GetLastAttacker() const { return m_iLastAttacker; }
	const int GetLastKiller() const { return m_iLastKiller; }
	const int GetLastGhoster() const { return m_iLastGhoster; }
#ifdef GAME_DLL
private:
	CNEO_KOTHMaster *m_pKothMaster = nullptr;
	CNEO_Juggernaut *m_pJuggernautItem = nullptr;
	CNEO_Player *m_pJuggernautPlayer = nullptr;
	float m_flJuggernautDeathTime = 0.0f;
	int m_iLastJuggernautTeam = TEAM_INVALID;
	
	// For looking up the ghost
	friend class CNEOBotCtgLoneWolf;
	friend class CNEOBotCtgLoneWolfAmbush;
	friend class CNEOBotCtgLoneWolfSeek;
	friend class CNEOBotTacticalMonitor;

	CUtlVector<int> m_pGhostCaps;
	CWeaponGhost *m_pGhost = nullptr;
	CNEO_Player *m_pVIP = nullptr;
	int m_iVIPPreviousClass = 0;

	float m_flPrevThinkKick = 0.0f;
	float m_flPrevThinkMirrorDmg = 0.0f;
	bool m_bTeamBeenAwardedDueToCapPrevent = false;
	int m_arrayiEntPrevCap[MAX_PLAYERS + 1]; // This is to check for cap-prevention workaround attempts
	int m_iEntPrevCapSize = 0;
	int m_iPrintHelpCounter = 0;
	bool m_bGamemodeTypeBeenInitialized = false;
	bool m_bServerIsCurrentlyAutoRecording = false;
	friend class CNEO_GhostBoundary;
	friend class CNEOGhostSpawnPoint;
	friend class CNEOJuggernautSpawnPoint;
	friend class CMultiplayRules;
	CUtlVector<CHandle<CNEOGhostSpawnPoint>> m_ghostSpawns;
	CUtlVector<CHandle<CNEOJuggernautSpawnPoint>> m_jgrSpawns;
	Vector m_vecPreviousGhostSpawn = vec3_origin;
	Vector m_vecPreviousJuggernautSpawn = vec3_origin;
	bool m_bGotMatchWinner = false;
	int m_iMatchWinner = TEAM_UNASSIGNED;
#endif
	CNetworkVar(int, m_nRoundStatus);
	CNetworkVar(int, m_iHiddenHudElements);
	CNetworkVar(int, m_iForcedTeam);
	CNetworkVar(int, m_iForcedClass);
	CNetworkVar(int, m_iForcedSkin);
	CNetworkVar(int, m_iForcedWeapon);
	CNetworkVar(bool, m_bCyberspaceLevel);
	CNetworkVar(int, m_nGameTypeSelected);
	CNetworkVar(int, m_iRoundNumber);
	CNetworkVar(bool, m_bIsMatchPoint);
	CNetworkVar(bool, m_bIsDoOrDie);
	CNetworkVar(bool, m_bIsInSuddenDeath);
	CNetworkString(m_szNeoJinraiClantag, NEO_MAX_CLANTAG_LENGTH);
	CNetworkString(m_szNeoNSFClantag, NEO_MAX_CLANTAG_LENGTH);

	// Ghost networked variables
	CNetworkVar(int, m_iGhosterTeam);
	CNetworkVar(int, m_iGhosterPlayer);
	CNetworkVector(m_vecGhostMarkerPos);
	CNetworkVar(bool, m_bGhostExists);
	CNetworkVar(float, m_flGhostLastHeld);
	CNetworkHandle( CWeaponGhost, m_hGhost );

	// KOTH networked variables
	CNetworkVar(int, m_iKothTimeJinrai);
	CNetworkVar(int, m_iKothTimeNSF);

	// Juggernaut networked variables
	CNetworkVar(int, m_iJuggernautPlayerIndex);
	CNetworkVar(bool, m_bJuggernautItemExists);
	CNetworkHandle( CBaseEntity, m_hJuggernaut );

	CNetworkVar(float, m_flNeoRoundStartTime);
	CNetworkVar(float, m_flNeoNextRoundStartTime);

	// For spectator commands. Networked so can be saved in demos for hltv
	CNetworkVar(int, m_iLastHurt);
	CNetworkVar(int, m_iLastShooter);
	CNetworkVar(int, m_iLastEvent);
	CNetworkVar(int, m_iLastAttacker);
	CNetworkVar(int, m_iLastKiller);
	CNetworkVar(int, m_iLastGhoster);

	// Class limit networked variables
	CNetworkVar(int, m_iClassLimitRecon);
	CNetworkVar(int, m_iClassLimitAssault);
	CNetworkVar(int, m_iClassLimitSupport);

	// Class count networked variables (for client UI)
	CNetworkVar(int, m_iJinraiReconCount);
	CNetworkVar(int, m_iJinraiAssaultCount);
	CNetworkVar(int, m_iJinraiSupportCount);
	CNetworkVar(int, m_iNsfReconCount);
	CNetworkVar(int, m_iNsfAssaultCount);
	CNetworkVar(int, m_iNsfSupportCount);

public:
	// VIP networked variables
	CNetworkVar(int, m_iEscortingTeam);

#ifdef GAME_DLL
	// sv_neo_restore_...
	struct NeoRestore
	{
		NextRoundGameruleRestoreFlags flags;
		int iScoreJinrai;
		int iScoreNSF;
		int iRoundNumber;
		int iRoundsWonJinrai;
		int iRoundsWonNSF;
		int iGhostSpawnEntIdx;
	};
	NeoRestore m_iNextRestore = {};
	int m_iGhostSpawnEntIdx = -1;
#endif
};

inline CNEORules *NEORules()
{
	return static_cast<CNEORules*>(g_pGameRules);
}

#endif // NEO_GAMERULES_H
