#ifndef NEO_PLAYER_H
#define NEO_PLAYER_H
#ifdef _WIN32
#pragma once
#endif

class CNEO_Player;
class INEOPlayerAnimState;
class CWeaponGhost;

#include "basemultiplayerplayer.h"
#include "simtimer.h"
#include "soundenvelope.h"
#include "utldict.h"
#include "hl2mp_player.h"
#include "in_buttons.h"
#include "neo_crosshair.h"
#include "neo_gamerules_restore.h"

#include "neo_player_shared.h"

enum EPauseMenuSelect
{
	PAUSE_MENU_SELECT_SHORT = 1,
	PAUSE_MENU_SELECT_LONG = 2,
	PAUSE_MENU_SELECT_DISMISS = 3,
};

enum EMenuSelectType
{
	MENU_SELECT_TYPE_NONE = 0,
	MENU_SELECT_TYPE_PAUSE,
};

// For rate-limiting thermoptic/etc visibility calculations
struct CNEO_Player_FogCacheEntry
{
	bool m_bIsHidden{false};
	float m_flUpdateTime{-1.0f};   // ensure update the first time
	float m_flObscuredRatio{1.0f}; // more handy for debugging
	float m_flHazard{0.0f};        // notice budget left in the current exposure
	float m_flLastInView{-1.0f};   // last time the target was in view
	float m_flLastOutOfSight{-1.0f}; // last sight check that found the target out of sight
	bool m_bNoticed{false};
	float m_flRollTime{-1.0f};     // fog roll for plainly visible targets
	bool m_bRollHidden{false};
	// the target life this entry describes
	int m_iTargetSerial{-1};
	int m_iTargetTeam{-1};
	float m_flTargetDeathTime{-1.0f};
};

class CNEO_Player : public CHL2MP_Player
{
	friend class CNEORules;
public:
	DECLARE_CLASS(CNEO_Player, CHL2MP_Player);

	CNEO_Player();
	virtual ~CNEO_Player(void);

	static CNEO_Player *CreatePlayer(const char *className, edict_t *ed)
	{
		CNEO_Player::s_PlayerEdict = ed;
		return (CNEO_Player*)CreateEntityByName(className);
	}

	void SendTestMessage(const char *message);
	void SetTestMessageVisible(bool visible);

	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	DECLARE_ENT_SCRIPTDESC();

	virtual void Precache(void) OVERRIDE;
	virtual void Spawn(void) OVERRIDE;
	virtual void PostThink(void) OVERRIDE;
	virtual void CalculateSpeed(void);
	virtual void PreThink(void) OVERRIDE;
	virtual void PlayerDeathThink(void) OVERRIDE;
	virtual bool HandleCommand_JoinTeam(int team) OVERRIDE;
	virtual bool ClientCommand(const CCommand &args) OVERRIDE;
	virtual void CreateViewModel(int viewmodelindex = 0) OVERRIDE;
	virtual bool BecomeRagdollOnClient(const Vector &force) OVERRIDE;
	virtual bool CanBecomeServerRagdoll(void) override { return GetClass() != NEO_CLASS_JUGGERNAUT; }
	virtual void Event_Killed(const CTakeDamageInfo &info) OVERRIDE;
	virtual float GetReceivedDamageScale(CBaseEntity* pAttacker) OVERRIDE;
	virtual bool WantsLagCompensationOnEntity(const CBasePlayer *pPlayer, const CUserCmd *pCmd, const CBitVec<MAX_EDICTS> *pEntityTransmitBits) const OVERRIDE;
	virtual void FireBullets(const FireBulletsInfo_t &info) OVERRIDE;
	virtual void Weapon_Equip(CBaseCombatWeapon* pWeapon) OVERRIDE;
	virtual bool Weapon_Switch(CBaseCombatWeapon *pWeapon, int viewmodelindex = 0) OVERRIDE;
	virtual bool Weapon_CanSwitchTo(CBaseCombatWeapon *pWeapon) OVERRIDE;
	virtual bool BumpWeapon(CBaseCombatWeapon *pWeapon) OVERRIDE;
	CNEOBaseCombatWeapon* Weapon_GetPosition(int slot, int position);
	virtual void ChangeTeam(int iTeam) OVERRIDE;
	virtual void PickupObject(CBaseEntity *pObject, bool bLimitMassAndSize) OVERRIDE;
	virtual void PlayStepSound(Vector &vecOrigin, surfacedata_t *psurface, float fvol, bool force) OVERRIDE;
	const char* GetOverrideStepSound(const char* pBaseStepSound) override;
	virtual void Splash() override;
	virtual void Weapon_Drop(CBaseCombatWeapon *pWeapon, const Vector *pvecTarget = NULL, const Vector *pVelocity = NULL) OVERRIDE;
	void Weapon_DropOnDeath(CNEOBaseCombatWeapon *pWeapon, Vector damageForce);
	void Weapon_DropAllOnDeath(const CTakeDamageInfo &info);
	virtual void UpdateOnRemove(void) OVERRIDE;
	virtual void DeathSound(const CTakeDamageInfo &info) OVERRIDE;
	virtual CBaseEntity* EntSelectSpawnPoint(void) OVERRIDE;
	virtual void EquipSuit(bool bPlayEffects = true) OVERRIDE;
	virtual void RemoveSuit(void) OVERRIDE;
	virtual void GiveDefaultItems(void) OVERRIDE;
	virtual int	OnTakeDamage_Alive(const CTakeDamageInfo& info) OVERRIDE;
	virtual CBaseEntity* GiveNamedItem(const char* szName, int iSubType = 0) override;
	virtual CBaseEntity* FindUseEntity() override;

	virtual void InitVCollision(const Vector& vecAbsOrigin, const Vector& vecAbsVelocity) OVERRIDE;
	virtual bool TestHitboxes(const Ray_t &ray, unsigned int fContentsMask, trace_t &tr) override;

	virtual void ModifyFireBulletsDamage(CTakeDamageInfo* dmgInfo) OVERRIDE;

	virtual const Vector GetPlayerMins(void) const OVERRIDE;
	virtual const Vector GetPlayerMaxs(void) const OVERRIDE;

	// -----------------------
	// For bots, calculate how obscuring "fog" variables like thermoptic camoflage affect the visibility of a target.
	// While the functions aren't actually about fog in the NT context, the abstraction of visibility percentage seemed to fit.
	// -----------------------
	virtual bool		IsHiddenByFog(CBaseEntity* target) const OVERRIDE;        ///< return true if given target cant be seen because of "fog"
	virtual float		GetFogObscuredRatio(CBaseEntity* target) const OVERRIDE;  ///< return 0-1 ratio where zero is not obscured, and 1 is completely obscured
	virtual float		GetFogObscuredRatio(float range) const OVERRIDE;		///< return 0-1 ratio where zero is not obscured, and 1 is completely obscured
	float				GetCloakNoticeRate(CNEO_Player* target, bool& seenAtOnce) const;	///< return the notice rate per second for a hidden target; seenAtOnce is set when the target is noticed at once
	// Bot sight of a player: inView says whether this check found the target in the view cone with a clear line of sight.
	// Returns true while the target is unnoticed or lost in fog.
	bool				IsHiddenFromSight(CNEO_Player* target, bool inView) const;
	// Bot sight of a player that this check found out of sight: ends the current stretch in view without the notice work.
	void				NoteOutOfSight(CNEO_Player* target) const;

	void AddNeoFlag(int flags)
	{
		m_NeoFlags.GetForModify() = (GetNeoFlags() | flags);
	}

	void RemoveNeoFlag(int flags)
	{
		m_NeoFlags.GetForModify() = (GetNeoFlags() & ~flags);
	}

	int GetNeoFlags() const { return m_NeoFlags.Get(); }

	void GiveLoadoutWeapon(void);
	void SetPlayerTeamModel(void);
	void SetDeadModel(const CTakeDamageInfo& info);
	void SetPlayerCorpseModel(int type);
	void SpawnSpecificGibs(float vMinVelocity, float vMaxVelocity, const char* cModelName);
	virtual void PickDefaultSpawnTeam(void) OVERRIDE;

	virtual bool StartObserverMode(int mode) OVERRIDE;
	virtual void StopObserverMode(void) OVERRIDE;
	virtual bool ModeWantsSpectatorGUI(int iMode) override;

	virtual bool	CanHearAndReadChatFrom(CBasePlayer *pPlayer) OVERRIDE;

	bool IsCarryingGhost(void) const;
	CWeaponGhost *GetBeaconingGhost(void) const;
	bool IsObjective(void) const;

	void Weapon_AimToggle(CNEOBaseCombatWeapon *pWep, const NeoWeponAimToggleE toggleType);

	const char *InternalGetNeoPlayerName(const CNEO_Player *viewFrom = nullptr) const;
	// "neo_name" if available otherwise "name"
	// Set "viewFrom" if fetching the name in the view of another player
	const char *GetNeoPlayerName(const CNEO_Player *viewFrom = nullptr) const;
	// "neo_name" even if it's nothing
	const char *GetNeoPlayerNameDirect() const;
	[[nodiscard]] bool SetNeoPlayerName(const char *newNeoName);
	void SetClientWantNeoName(const bool b);
	const char *GetNeoClantag() const;

	void Lean(void);
	void SoftSuicide(void);
	void GiveAllItems(void);
	bool ProcessTeamSwitchRequest(int iTeam);

	void Weapon_SetZoom(const bool bZoomIn);

	void RequestSetClass(int newClass);
	void RequestSetSkin(int newSkin);
	bool RequestSetLoadout(int loadoutNumber);
	void RequestSetStar(int newStar);

	int GetSkin() const { return m_iNeoSkin; }
	int GetClass() const { return m_iNeoClass; }
	void SetClass(int neoClass);
	int GetStar() const { return m_iNeoStar; }
	const char *GetStarName( int iStar ) const;
	bool IsInAim() const { return m_bInAim; }
	bool IsInScope() const;
	bool HasAimedAccuracy() const;
	bool SetScopedZoom(const bool bZoomIn);
	void LatchScopeState();
	int GetBotDetectableBleedingInjuryEvents() const { return m_iBotDetectableBleedingInjuryEvents; }

	bool IsAirborne() const { return (!(GetFlags() & FL_ONGROUND)); }
	bool IsAllowedToSuperJump(void);

	bool GetInThermOpticCamo() const { return m_bInThermOpticCamo; }
	// the classes whose vision mode the client draws as night vision (DoNEOVision)
	bool HasNightVision() const { return GetClass() == NEO_CLASS_RECON || GetClass() == NEO_CLASS_JUGGERNAUT; }
	// bots can't see anything, so they need an additional timer for cloak disruption events
	bool GetBotCloakStateDisrupted() const { return !m_botThermOpticCamoDisruptedTimer.IsElapsed(); }
	bool GetBotPauseFiring() const { return !m_botPauseFiringTimer.IsElapsed(); }
	bool GetSpectatorTakeoverPlayerPending() const { return m_bSpectatorTakeoverPlayerPending; }

	CNEO_Player* GetSpectatorTakeoverPlayerTarget() const { return m_hSpectatorTakeoverPlayerTarget.Get(); }
	CNEO_Player* GetSpectatorTakeoverPlayerImpersonatingMe() const { return m_hSpectatorTakeoverPlayerImpersonatingMe.Get(); }

	virtual void StartAutoSprint(void) OVERRIDE;
	virtual void StartSprinting(void) OVERRIDE;
	virtual void StopSprinting(void) OVERRIDE;
	virtual void InitSprinting(void) OVERRIDE;
	virtual bool CanSprint(void) OVERRIDE;
	virtual void EnableSprint(bool bEnable) OVERRIDE;

	virtual void StartWalking(void) OVERRIDE;
	virtual void StopWalking(void) OVERRIDE;
	bool IsMakingFootstepSounds(float* pVelRun={}, float* pSpeed={}, int* fLadder={}) const;
	bool IsInSilentMoveMode() const;
	int GetSilentMoveKeys(bool bCrouchFromPress) const;
	bool IsOnFootstepGround() const;
	bool IsLoudFootstep() const;
	float GetSurfaceStepVolume(const surfacedata_t *psurface, bool bLoud) const;
	void UpdateFootstepAverageVelocity();
	void UpdateFootstepLanding();
	void OnFootstepDecided();
	void UpdateHeldStep(bool bLoud, surfacedata_t *psurface, const Vector &vecOrigin);
	bool HoldStep(surfacedata_t *psurface, const Vector &vecOrigin);

	// Cloak Power Interface
	float CloakPower_Get(void) const ;
	void CloakPower_Update(void);
	bool CloakPower_Drain(float flPower);
	void CloakPower_Charge(float flPower);
	float CloakPower_Cap() const;

	bool CanBreatheUnderwater() const override { return false; }

	float GetNormSpeed_WithActiveWepEncumberment(void) const;
	float GetCrouchSpeed_WithActiveWepEncumberment(void) const;
	float GetSprintSpeed_WithActiveWepEncumberment(void) const;
	float GetNormSpeed_WithWepEncumberment(CNEOBaseCombatWeapon* pNeoWep) const;
	float GetCrouchSpeed_WithWepEncumberment(CNEOBaseCombatWeapon* pNeoWep) const;
	float GetSprintSpeed_WithWepEncumberment(CNEOBaseCombatWeapon* pNeoWep) const;
	float GetNormSpeed(void) const;
	float GetCrouchSpeed(void) const;
	float GetSprintSpeed(void) const;

	void HandleSpeedChangesLegacy();
#if 0
	void HandleSpeedChanges( CMoveData *mv ) override;
#endif
	
	int ShouldTransmit( const CCheckTransmitInfo *pInfo) OVERRIDE;

	void SetNameDupePos(const int dupePos);
	int NameDupePos() const;

	void StartShowDmgStats(const CTakeDamageInfo *info);

	void AddPoints(int score, bool bAllowNegativeScore, bool bIgnorePlayerTakeover = false);
	inline void SetDeathTime(const float deathTime) { m_flDeathTime.Set(deathTime); }

	IMPLEMENT_NETWORK_VAR_FOR_DERIVED(m_EyeAngleOffset);

	void InputSetPlayerModel( inputdata_t &inputData );
	void InputRefillAmmo( inputdata_t &inputData );
	void InputSetTeam( inputdata_t &inputdata);
	void CloakFlash(float time = 0.f);

	void BecomeJuggernaut();
	void SpawnJuggernautPostDeath();

	bool IsAFK() const;
	bool ValidTakeoverTargetFor(CNEO_Player* pPlayerTakingOver);

private:
	bool m_bAllowGibbing;

	// tracks time since last cloak disruption event for bots who can't actually see
	CountdownTimer m_botThermOpticCamoDisruptedTimer;
	// cooldown after inflicting accidental team damage
	CountdownTimer m_botPauseFiringTimer;

private:
	float GetActiveWeaponSpeedScale() const;

private:
	void CheckAimButtons();
	void CheckThermOpticButtons();
	void CheckVisionButtons();
	void CheckLeanButtons();
	void PlayCloakSound(bool removeLocalPlayer = true);
	void SetCloakState(bool state);
	void FixupOnGroundFlag();

public:
	CNetworkVar(int, m_iNeoClass);
	CNetworkVar(int, m_iNeoSkin);
	CNetworkVar(int, m_iNeoStar);
	CNetworkVar(int, m_iClassBeforeTakeover);

	CNetworkVar(int, m_iXP);

	struct NeoRestore
	{
		NextRoundPlayerRestoreFlags flags;
		int iXP;
		int iDeaths;
		int iSpawnEntIdx;
		int iLoadoutWepChoice;
	};
	NeoRestore m_iNextRestore = {};
	int m_iSpawnEntIdx;

	CNetworkVar(int, m_iLoadoutWepChoice);
	CNetworkVar(int, m_iNextSpawnClassChoice);

	CNetworkVar(bool, m_bShowTestMessage);
	CNetworkString(m_pszTestMessage, 32 * 2 + 1);

	CNetworkVar(bool, m_bInThermOpticCamo);
	CNetworkVar(bool, m_bLastTickInThermOpticCamo);
	CNetworkVar(bool, m_bInVision);
	CNetworkVar(bool, m_bInAim);
	CNetworkVar(float, m_flScopeUpTime);
	CNetworkVar(bool, m_bInScope);
	CNetworkVar(int, m_bInLean);
	CNetworkVar(bool, m_bCarryingGhost);
	CNetworkVar(bool, m_bIneligibleForLoadoutPick);
	CNetworkHandle(CBaseEntity, m_hServerRagdoll);

	CNetworkVar(float, m_flCamoAuxLastTime);
	CNetworkVar(float, m_flVisionLastTime);
	CNetworkVar(float, m_flJumpLastTime);
	CNetworkVar(float, m_flNextPingTime);

	// Used as 1-indexed, need MAX_PLAYERS_ARRAY_SAFE
	int m_riAttackersScores[MAX_PLAYERS_ARRAY_SAFE];
	float m_rflAttackersAccumlator[MAX_PLAYERS_ARRAY_SAFE];
	int m_riAttackersHits[MAX_PLAYERS_ARRAY_SAFE];

	CNetworkVar(unsigned char, m_NeoFlags);
	CNetworkString(m_szNeoName, MAX_PLAYER_NAME_LENGTH);
	CNetworkString(m_szNeoClantag, NEO_MAX_CLANTAG_LENGTH);
	char m_szNeoCrosshair[NEO_XHAIR_SEQMAX] = {};
	CNetworkVar(int, m_szNameDupePos);

	// NEO NOTE (nullsystem): As dumb as client sets -> server -> client it may sound,
	// cl_onlysteamnick directly doesn't even work properly for client set convars anyway
	CNetworkVar(bool, m_bClientWantNeoName);

	bool m_bIsPendingSpawnForThisRound;
	bool m_bSpawnedThisRound = false;
	bool m_bKilledInflicted = false; // Server-side var only
	int m_iTeamDamageInflicted = 0;
	int m_iTeamKillsInflicted = 0;
	bool m_bIsPendingTKKick = false; // To not spam the kickid ConCommand
	EMenuSelectType m_eMenuSelectType = MENU_SELECT_TYPE_NONE;
	bool m_bClientStreamermode = false;

	// Bot-only usage
	float m_flRanOutSprintTime = 0.0f;
	CNetworkHandle(CNEO_Player, m_hCommandingPlayer); // The player this bot is commanded by
	CHandle<CNEO_Player> m_hLeadingPlayer; // The player this bot is following
	CountdownTimer m_tBotPlayerPingCooldown; // The cooldown time for following player ping
	float m_flBotDynamicFollowDistanceSq; // The dynamic follow distance interval for bots
	CNetworkArray(Vector, m_vLastPingByStar, STAR__TOTAL); // The last ping location from this player for each squad star
	// Bot Functions
	void ResetBotCommandState();
	void SendMessageToCommander( const char *message );
	void SendMessageToPlayer( CNEO_Player *pPlayer, const char *message );
	void ToggleBotFollowCommander( CNEO_Player *pCommander );
	static const Vector VECTOR_INVALID_WAYPOINT;
	float m_flLastInputTime = gpGlobals->curtime;

private:
	bool m_bFirstDeathTick;
	bool m_bCorpseSet;
	bool m_bPreviouslyReloading;
	bool m_bNeoNameHasSet;

	// Non-network version of m_szNeoName with dupe checker index
	mutable char m_szNeoNameWDupeIdx[MAX_PLAYER_NAME_LENGTH + 10];
	mutable bool m_szNeoNameWDupeIdxNeedUpdate;

	// blood decals are client-side, so track injury event count for bots
	int m_iBotDetectableBleedingInjuryEvents = 0;
	bool m_bSpectatorTakeoverPlayerPending{false};

	// Cache for GetFogObscuredRatio for each player
	mutable CNEO_Player_FogCacheEntry m_playerFogCache[MAX_PLAYERS_ARRAY_SAFE];

	CNEO_Player_FogCacheEntry* GetSightCacheEntry(CNEO_Player* target) const;
	bool NoticeByBump(CNEO_Player* target, CNEO_Player_FogCacheEntry& cacheEntry) const;

private:
	CNEO_Player(const CNEO_Player&);

	// Spectator takeover player related functionality
	bool IsFakePlayer() const;
	void SpectatorTryReplacePlayer(CNEO_Player* pNeoPlayerToReplace);
	void SpectatorTakeoverPlayerPreThink();
	void SpectatorTakeoverPlayerInitiate(CNEO_Player* pPlayer);
	// moves what other players had noticed about pBody over to this player taking it over
	void TakeOverNoticeOf(const CNEO_Player* pBody);
	void SpectatorTakeoverPlayerRevert(bool bHardReset=true);

	CNetworkHandle(CNEO_Player, m_hSpectatorTakeoverPlayerTarget);
	CNetworkHandle(CNEO_Player, m_hSpectatorTakeoverPlayerImpersonatingMe);

	// Held step: the first audible step after pressing crouch, walk or aim, see UpdateHeldStep
	bool IsHeldStepPending() const;
	void PlayHeldStep(surfacedata_t *psurface, const Vector &vecOrigin);
	int m_iHeldStep = NEO_FS_HELD_NONE;
	int m_nHeldStepKeysDown = 0;
	int m_nHeldStepArmedKeys = 0;
	float m_flHeldStepQuietTime = -1.f;
	float m_flHeldStepDropTime = 0.f;
	float m_flHeldStepWindow = 0.f;

	// Landing, see UpdateFootstepLanding
	float m_flFootstepAirTime = -1.f;
	bool m_bFootstepLanding = false;

	// Ground velocity averaged over about the last step interval, see UpdateFootstepAverageVelocity
	Vector m_vecFootstepAvgVelocity = vec3_origin;
};

inline CNEO_Player *ToNEOPlayer(CBaseEntity *pEntity)
{
	if (!pEntity || !pEntity->IsPlayer())
	{
		return nullptr;
	}
	return assert_cast<CNEO_Player*>(pEntity);
}

inline const CNEO_Player *ToNEOPlayer(const CBaseEntity *pEntity)
{
	if (!pEntity || !pEntity->IsPlayer())
	{
		return nullptr;
	}
	return assert_cast<const CNEO_Player*>(pEntity);
}

#endif // NEO_PLAYER_H
