#ifndef NEO_PLAYER_H
#define NEO_PLAYER_H
#ifdef _WIN32
#pragma once
#endif

#include "in_buttons.h"
#include "neo_crosshair.h"

class C_NEO_Player;
#include "c_hl2mp_player.h"

#include "neo_player_shared.h"

#define NEO_THERMAL_MODEL_MATERIAL "dev/thermal_model"
#define NEO_MOTION_MODEL_MATERIAL "dev/motion_model"

class C_NEOPredictedViewModel;
class INEOPlayerAnimState;

class C_NEO_Player : public C_HL2MP_Player
{
public:
	DECLARE_CLASS(C_NEO_Player, C_HL2MP_Player);

	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();
	DECLARE_INTERPOLATION();

	C_NEO_Player();
	virtual ~C_NEO_Player();

	static C_NEO_Player *GetLocalNEOPlayer() { return static_cast<C_NEO_Player*>(C_BasePlayer::GetLocalPlayer()); }
	static C_NEO_Player *GetVisionTargetNEOPlayer()
	{ // Returns the player we are spectating if in first person mode, or local player
		auto localNeoPlayer = GetLocalNEOPlayer();
		if (localNeoPlayer->IsObserver() && localNeoPlayer->GetObserverMode() == OBS_MODE_IN_EYE)
		{ // NEOTODO (Adam) clear m_hObserverTarget instead when exiting observer mode?
			auto targetNeoPlayer = static_cast<C_NEO_Player*>(localNeoPlayer->GetObserverTarget());
			if (targetNeoPlayer) { return targetNeoPlayer; }
		}
		return localNeoPlayer;
	}

	virtual int DrawModel( int flags );
	virtual void AddEntity( void );
	virtual void AddPoints(int score, bool bAllowNegativeScore, bool bIgnorePlayerTakeover = false);

	// Should this object cast shadows?
	virtual ShadowType_t		ShadowCastType( void );

	virtual C_BaseAnimating *BecomeRagdollOnClient();
	virtual const QAngle& GetRenderAngles();
	virtual RenderGroup_t GetRenderGroup() override;
	virtual bool UsesPowerOfTwoFrameBufferTexture() override;
	virtual bool ShouldDraw( void );
	//virtual bool ShouldInterpolate() { return true; }
	virtual void OnDataChanged( DataUpdateType_t type );
	virtual float GetFOV( void );
	virtual CStudioHdr *OnNewModel( void );
	virtual void TraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr, CDmgAccumulator *pAccumulator );
	virtual bool TestHitboxes(const Ray_t &ray, unsigned int fContentsMask, trace_t &tr) override;
	virtual void ItemPreFrame( void );
	virtual void ItemPostFrame( void );
	virtual float GetMinFOV()	const;
	virtual Vector GetAutoaimVector( float flDelta );
	virtual void NotifyShouldTransmit( ShouldTransmitState_t state );
	virtual void CreateLightEffects( void );
	virtual bool ShouldReceiveProjectedTextures( int flags );
	virtual void PostDataUpdate( DataUpdateType_t updateType );
	virtual void PlayStepSound( Vector &vecOrigin, surfacedata_t *psurface, float fvol, bool force );
	const char* GetOverrideStepSound(const char* pBaseStepSound) override;
	virtual void Splash() override;
	virtual void DoImpactEffect( trace_t &tr, int nDamageType );
	IRagdoll* GetRepresentativeRagdoll() const;
	virtual void CalcView( Vector &eyeOrigin, QAngle &eyeAngles, float &zNear, float &zFar, float &fov );
	virtual const QAngle& EyeAngles( void );
	
	virtual bool IsUseableEntity( CBaseEntity *pEntity, unsigned int requiredCaps ) override final;
	virtual CBaseEntity* FindUseEntity() override final;

	virtual void ModifyFireBulletsDamage(CTakeDamageInfo* dmgInfo) OVERRIDE;

	virtual void ClientThink( void );
	virtual void PreThink( void );
	virtual void CalculateSpeed( void );
	virtual void PostThink( void );
	virtual void Spawn( void );

	virtual void StartSprinting(void);
	virtual void StopSprinting(void);
	virtual bool CanSprint(void);

	virtual void StartWalking(void);
	virtual void StopWalking(void);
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

	void Lean(void);

	void AddNeoFlag(int flags)
	{
		m_NeoFlags = (GetNeoFlags() | flags);
	}

	void RemoveNeoFlag(int flags)
	{
		m_NeoFlags = (GetNeoFlags() & ~flags);
	}

	int GetNeoFlags() const { return m_NeoFlags; }

	virtual const Vector GetPlayerMins(void) const OVERRIDE;
	virtual const Vector GetPlayerMaxs(void) const OVERRIDE;

	virtual int GetMaxHealth(void) const override;

	float CloakPower_CurrentVisualPercentage(void) const;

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

private:
	float GetActiveWeaponSpeedScale() const;

public:
	float m_flSpecFOV = 0.0f;
	float m_flSpecFOVDrawTime = 0.0f;
	bool ShouldDrawHL2StyleQuickHud( void );

	int GetClass() const { return m_iNeoClass; }
	int GetStar() const { return m_iNeoStar; }
	int GetDisplayedHealth(int mode) const;

	bool IsCarryingGhost(void) const;
	bool IsObjective(void) const;

	virtual void SetLocalViewAngles( const QAngle &viewAngles ) OVERRIDE
	{
		BaseClass::SetLocalViewAngles(viewAngles);
	}
	virtual void SetViewAngles( const QAngle& ang ) OVERRIDE
	{
		BaseClass::SetViewAngles(ang);
	}

	void DrawCompass(void);

	void Weapon_AimToggle(C_NEOBaseCombatWeapon *pNeoWep, const NeoWeponAimToggleE toggleType);
	void Weapon_SetZoom(const bool bZoomIn);

	void Weapon_Drop(C_NEOBaseCombatWeapon *pWeapon);

	C_NEOPredictedViewModel *GetNEOViewModel() { return static_cast<C_NEOPredictedViewModel*>(GetViewModel()); }

	inline bool IsCloaked() const { return m_bInThermOpticCamo; }
	bool IsDrawnTransparent() const;
	float GetCloakFactor() const { return m_flTocFactor; }
	bool IsAirborne() const { return (!(GetFlags() & FL_ONGROUND)); }
	bool IsInVision() const { return m_bInVision; }
	bool IsInAim() const { return m_bInAim; }
	bool IsInScope() const;
	bool HasAimedAccuracy() const;
	bool SetScopedZoom(const bool bZoomIn);
	void LatchScopeState();
	bool IsAllowedToSuperJump(void);

	const char *InternalGetNeoPlayerName() const;
	const char *GetNeoPlayerName() const;
	bool ClientWantNeoName() const;
	const char *GetNeoClantag() const;

	virtual void CalcDeathCamView( Vector& eyeOrigin, QAngle& eyeAngles, float& fov ) override;
	virtual void TeamChange(int iNewTeam) override;

	// Spectator takeover
	bool m_bCopyOverTakeoverPlayerDetails{ false };
	CNetworkHandle(C_NEO_Player, m_hSpectatorTakeoverPlayerTarget);
	CNetworkHandle(C_NEO_Player, m_hSpectatorTakeoverPlayerImpersonatingMe);
	C_NEO_Player* GetSpectatorTakeoverPlayerTarget() const { return m_hSpectatorTakeoverPlayerTarget.Get(); }
	C_NEO_Player* GetSpectatorTakeoverPlayerImpersonatingMe() const { return m_hSpectatorTakeoverPlayerImpersonatingMe.Get(); }

	void CSpectatorTakeoverPlayerUpdateOnDataChanged();
	void CSpectatorTakeoverPlayerUpdate(C_NEO_Player* pPlayerTakeoverTarget);
	const char* GetPlayerNameWithTakeoverContext(int player_index);
#ifdef GLOWS_ENABLE
	void UpdateGlowEffects(int iNewTeam);
#endif // GLOWS_ENABLE
	C_NEO_Player* PlayerUseTraceLine();
	virtual void PlayerUse() override;
	
	bool ValidTakeoverTargetFor(CNEO_Player* pPlayerTakingOver);

	void AimPunch(float amount);

	void ViewKick(const QAngle &angleOffset);
	void ViewKickReset();

private:
	char m_sNameWithTakeoverContextProcessingBuffer[MAX_PLAYER_NAME_LENGTH];
	void CheckAimButtons();
	void CheckThermOpticButtons();
	void CheckVisionButtons();
	void CheckLeanButtons();
	void PlayCloakSound();
	void SetCloakState(bool state);
	void FixupOnGroundFlag();

	void ClearLocalPlayerDmgReports();

	// Spectator takeover player related functionality
	bool IsAFK() const;
	bool IsFakePlayer() const;

	void ApplyAimPunch();
	void ApplyViewKick();

public:
	CNetworkVar(bool, m_bShowTestMessage);
	CNetworkString(m_pszTestMessage, 32 * 2 + 1);
	//wchar_t m_pszTestMessage;

	CNetworkVar(int, m_iXP);
	CNetworkVar(int, m_iLoadoutWepChoice);
	CNetworkVar(int, m_iNextSpawnClassChoice);

	CNetworkVar(float, m_flCamoAuxLastTime);
	CNetworkVar(float, m_flVisionLastTime);
	CNetworkVar(float, m_flJumpLastTime);

	CNetworkVar(float, m_flNextPingTime);

	CNetworkArray(Vector, m_vLastPingByStar, STAR__TOTAL);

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
	CNetworkHandle(CBasePlayer, m_hCommandingPlayer);

	CNetworkVar(int, m_iNeoClass);
	CNetworkVar(int, m_iNeoSkin);
	CNetworkVar(int, m_iNeoStar);
	CNetworkVar(int, m_iClassBeforeTakeover);

	CNetworkString(m_szNeoName, MAX_PLAYER_NAME_LENGTH);
	CNetworkString(m_szNeoClantag, NEO_MAX_CLANTAG_LENGTH);
	CNetworkVar(int, m_szNameDupePos);
	CNetworkVar(bool, m_bClientWantNeoName);

	unsigned char m_NeoFlags;

private:
	friend C_HL2MP_Player;

	bool m_bFirstAliveTick;
	bool m_bFirstDeathTick;
	bool m_bPreviouslyReloading;
	bool m_bSpecRefreshedStates;

	float m_flTocFactor; // Cloak strength, controls tint, refraction amount. Lower values make player more difficult to spot

	// Non-network version of m_szNeoName with dupe checker index
	mutable char m_szNeoNameWDupeIdx[MAX_PLAYER_NAME_LENGTH + 10];
	mutable int m_szNeoNameLocalDupeIdx;

	float m_flAimPunchVel;
	float m_flAimPunchCurrent;

	QAngle m_vecViewKickVel;
	QAngle m_vecViewKickCurrent;
	QAngle m_vecViewKickPrev;

private:
	C_NEO_Player(const C_NEO_Player &);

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

inline C_NEO_Player *ToNEOPlayer(C_BaseEntity *pEntity)
{
	if (!pEntity || !pEntity->IsPlayer())
	{
		return NULL;
	}
#if _DEBUG
	Assert(dynamic_cast<C_NEO_Player*>(pEntity));
#endif
	return static_cast<C_NEO_Player*>(pEntity);
}

extern ConVar cl_drawhud_quickinfo;
extern ConVar loadout_choice;

extern ConCommand teammenu;

#endif // NEO_PLAYER_H
