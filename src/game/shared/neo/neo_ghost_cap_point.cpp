#include "cbase.h"
#include "neo_ghost_cap_point.h"

#include "neo_player_shared.h"

#ifdef GAME_DLL
#include "weapon_neobasecombatweapon.h"
#if(0) // wide name localize helpers
#include "tier3/tier3.h"
#include "vgui/ILocalize.h"
#endif
#endif

#ifdef CLIENT_DLL
#include "ui/neo_hud_ghost_cap_point.h"
#include "materialsystem/imaterialsystem.h"
#include "neo_smoke_visual_state.h"
#include "model_types.h"
#include "clientleafsystem.h"
#include "debugoverlay_shared.h"
#include "smoke_fog_overlay.h"
#include "view.h"
#include <math.h>
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// In seconds, how often should the client think to update capzone graphics info.
// This is *not* the framerate, only info like which team it belongs to, etc.
// Actual rendering happens in the element's Paint() loop.
static constexpr int NEO_GHOSTCAP_GRAPHICS_THINK_INTERVAL = 1;

// NEO NOTE (Rain). These limits defined in original NT FGD as (48 - 256),
// but it seems not even offical maps follow it. I haven't actually checked
// if there's clamping in the original, but setting some sane limits here
// anyways. These are in Hammer units.
static constexpr float NEO_CAP_MIN_RADIUS = 8.0f;
static constexpr float NEO_CAP_MAX_RADIUS = 10240.0f;
static constexpr int INITIAL_RING_OPACITY = 128;

static constexpr int NEO_FGD_TEAMNUM_ATTACKER = 0;
static constexpr int NEO_FGD_TEAMNUM_DEFENDER = 1;
static constexpr int NEO_FGD_TEAMNUM_NEUTRAL = 2;

LINK_ENTITY_TO_CLASS(neo_ghost_retrieval_point, CNEOGhostCapturePoint);

#ifdef GAME_DLL
IMPLEMENT_SERVERCLASS_ST(CNEOGhostCapturePoint, DT_NEOGhostCapturePoint)
	SendPropFloat(SENDINFO(m_flCapzoneRadius)),
	SendPropInt(SENDINFO(m_iOwningTeam)),
	SendPropBool(SENDINFO(m_bIsActive)),
END_SEND_TABLE()
#else
#ifdef CNEOGhostCapturePoint
#undef CNEOGhostCapturePoint
#endif
IMPLEMENT_CLIENTCLASS_DT(C_NEOGhostCapturePoint, DT_NEOGhostCapturePoint, CNEOGhostCapturePoint)
	RecvPropFloat(RECVINFO(m_flCapzoneRadius)),
	RecvPropInt(RECVINFO(m_iOwningTeam)),
	RecvPropBool(RECVINFO(m_bIsActive)),
END_RECV_TABLE()
#define CNEOGhostCapturePoint C_NEOGhostCapturePoint
#endif

BEGIN_DATADESC(CNEOGhostCapturePoint)
#ifdef GAME_DLL
	DEFINE_THINKFUNC(Think_CheckMyRadius),
#endif

// These keyfields come from NT's FGD definition
	DEFINE_KEYFIELD(m_flCapzoneRadius, FIELD_FLOAT, "Radius"),
	DEFINE_KEYFIELD(m_iOwningTeam, FIELD_INTEGER, "team"),

#ifdef GAME_DLL
// These are new
	DEFINE_KEYFIELD(m_bStartDisabled, FIELD_BOOLEAN, "StartDisabled"),

// Inputs
	DEFINE_INPUTFUNC(FIELD_VOID, "Enable", InputEnable),
	DEFINE_INPUTFUNC(FIELD_VOID, "Disable", InputDisable),

// Outputs
	DEFINE_OUTPUT(m_OnCap, "OnCap"),
#endif
END_DATADESC()

enum NeoCapEdgeType
{
	NEO_CAP_EDGE_OFF = 0, 		// disabled
	NEO_CAP_EDGE_LINE,			// show only a line around the capzone
	NEO_CAP_EDGE_LINE_LOGO,		// show the line + a team logo

	NEO_CAP_EDGE__TOTAL,
};

#ifdef CLIENT_DLL

ConVar cl_neo_cap_zone_edge("cl_neo_cap_zone_edge", "2", FCVAR_ARCHIVE, "Cap zone edge rendering", true, 0, true, NEO_CAP_EDGE__TOTAL - 1);
ConVar cl_neo_cap_ring_smoke_debug("cl_neo_cap_ring_smoke_debug", "0", FCVAR_CHEAT,
	"Draw the smoke spheres that hide the cap zone ring (magenta) and the ring's render box while smoke overlaps it (yellow).");
#endif

CNEOGhostCapturePoint::CNEOGhostCapturePoint()
{
	m_flCapzoneRadius = -1;
	m_iOwningTeam = NEO_FGD_TEAMNUM_ATTACKER;
	m_bIsActive = true;

#ifdef CLIENT_DLL
	m_pHUDCapPoint = NULL;
#endif
}

CNEOGhostCapturePoint::~CNEOGhostCapturePoint()
{
#ifdef CLIENT_DLL
	if (m_pHUDCapPoint)
	{
		m_pHUDCapPoint->DeletePanel();
		m_pHUDCapPoint = NULL;
	}
#endif
}

#ifdef GAME_DLL
int CNEOGhostCapturePoint::UpdateTransmitState()
{
	return FL_EDICT_ALWAYS;
}

bool CNEOGhostCapturePoint::IsGhostCaptured(int& outTeamNumber, int& outCaptorClientIndex)
{
	if (m_bIsActive && m_bGhostHasBeenCaptured)
	{
		outCaptorClientIndex = m_iSuccessfulCaptorClientIndex;
		
		CBaseEntity* pCaptor = UTIL_PlayerByIndex(m_iSuccessfulCaptorClientIndex);
		if (!pCaptor) // The capzone will be the activator if we can't find the guy who capped it
		{
			pCaptor = this;
			outTeamNumber = owningTeamAlternate();
		}
		else
		{
			outTeamNumber = pCaptor->GetTeamNumber();
		}
		m_OnCap.FireOutput(pCaptor, this);

		return true;
	}

	return false;
}
#endif

int CNEOGhostCapturePoint::owningTeamAlternate() const
{
	const bool alternate = NEORules()->roundNumberIsEven();
	int owningTeam = m_iOwningTeam;
	if (!alternate && owningTeam != TEAM_ANY)
	{
		owningTeam = (owningTeam == TEAM_JINRAI) ? TEAM_NSF : (owningTeam == TEAM_NSF) ? TEAM_JINRAI : owningTeam;
	}
	return owningTeam;
}

void CNEOGhostCapturePoint::Spawn(void)
{
	Precache();
	BaseClass::Spawn();

	AddEFlags(EFL_FORCE_CHECK_TRANSMIT);

#ifdef GAME_DLL
	// This is a Jinrai capzone
	if (m_iOwningTeam == NEO_FGD_TEAMNUM_ATTACKER)
	{
		m_iOwningTeam = TEAM_JINRAI;
	}
	// This is an NSF capzone
	else if (m_iOwningTeam == NEO_FGD_TEAMNUM_DEFENDER)
	{
		m_iOwningTeam = TEAM_NSF;
	}
	else if (m_iOwningTeam == NEO_FGD_TEAMNUM_NEUTRAL)
	{
		m_iOwningTeam = TEAM_ANY;
	}
	else
	{
		// We could recover, but it's probably better to break the capzone
		// and throw a nag message in console so the mapper can fix their error.
		Warning("Capzone at position %.1f %.1f %.1f had an invalid owning team: %i. "
			"Expected %i (Jinrai), %i (NSF), or %i (neutral).\n",
			GetAbsOrigin().x, GetAbsOrigin().y, GetAbsOrigin().z,
			m_iOwningTeam.Get(), NEO_FGD_TEAMNUM_ATTACKER, NEO_FGD_TEAMNUM_DEFENDER, NEO_FGD_TEAMNUM_NEUTRAL);

		// Nobody will be able to cap here.
		m_iOwningTeam = TEAM_INVALID;
	}

	// Warning messages for the about-to-occur clamping, if we've hit limits.
	if (m_flCapzoneRadius < NEO_CAP_MIN_RADIUS)
	{
		Warning("Capzone had too small radius: %f, clamping! (Expected a minimum of %f)\n",
			m_flCapzoneRadius.Get(), NEO_CAP_MIN_RADIUS);
	}
	else if (m_flCapzoneRadius > NEO_CAP_MAX_RADIUS)
	{
		Warning("Capzone had too large radius: %f, clamping! (Expected a minimum of %f)\n",
			m_flCapzoneRadius.Get(), NEO_CAP_MAX_RADIUS);
	}
	// Actually clamp.
	m_flCapzoneRadius = clamp(m_flCapzoneRadius, NEO_CAP_MIN_RADIUS, NEO_CAP_MAX_RADIUS);

	if (!m_bStartDisabled)
	{
		// Set cap zone active if we've got a valid owner.
		SetActive(m_iOwningTeam == TEAM_JINRAI || m_iOwningTeam == TEAM_NSF || m_iOwningTeam == TEAM_ANY);
	}
	else
	{
		SetActive(false);
	}

	RegisterThinkContext("CheckMyRadius");
	SetContextThink(&CNEOGhostCapturePoint::Think_CheckMyRadius,
		gpGlobals->curtime, "CheckMyRadius");
#else
	m_pRingMaterial = materials->FindMaterial("effects/cap_zone_ring", TEXTURE_GROUP_CLIENT_EFFECTS);
	m_pRingNsfMaterial = materials->FindMaterial("effects/cap_zone_ring_nsf", TEXTURE_GROUP_CLIENT_EFFECTS);
	m_pRingJinraiMaterial = materials->FindMaterial("effects/cap_zone_ring_jinrai", TEXTURE_GROUP_CLIENT_EFFECTS);
	AddToLeafSystem(RENDER_GROUP_TRANSLUCENT_ENTITY);
	SetNextClientThink(CLIENT_THINK_ALWAYS);
#endif
}

#ifdef GAME_DLL
// Purpose: Checks if we have a valid ghoster inside our radius.
void CNEOGhostCapturePoint::Think_CheckMyRadius(void)
{
	if (m_bGhostHasBeenCaptured)
	{
		// We should have been reset after a cap before thinking!
		Assert(false);
		return;
	}

	// This round has already ended, we can't be capped into
	if (NEORules()->IsRoundOver())
	{
		return;
	}

	const int checksPerSecond = 10;

	//DevMsg("CNEOGhostCapturePoint::Think_CheckMyRadius\n");
	if (NEORules()->IsRoundLive() && m_bIsActive)
	{ // VIP can escort themselves if sitting in their extract as the round restarts
		for (int i = 1; i <= gpGlobals->maxClients; i++)
		{
			CNEO_Player *player = static_cast<CNEO_Player*>(UTIL_EntityByIndex(i));

			if (!player)
			{
				continue;
			}

			if (player->IsCarryingGhost() || player->GetClass() == NEO_CLASS_VIP)
			{
				const int team = player->GetTeamNumber();

				Assert(team == TEAM_JINRAI || team == TEAM_NSF);
				bool isNotTeamCap = (m_iOwningTeam == TEAM_ANY) ? false : (team != owningTeamAlternate());

				// Is this our team's capzone?
				// NEO TODO (Rain): newbie UI helpers for attempting wrong team cap
				if (isNotTeamCap)
				{
					continue;
				}

				const Vector dir = player->GetAbsOrigin() - GetAbsOrigin();
				const int distance = static_cast<int>(dir.Length());

				Assert(distance >= 0);

				// Has the ghost carrier reached inside our radius?
				// NEO TODO (Rain): newbie UI helpers for approaching wrong team cap
				if (distance > m_flCapzoneRadius)
				{
					continue;
				}

				// We did it!
				m_bGhostHasBeenCaptured = true;
				m_iSuccessfulCaptorClientIndex = i;

				DevMsg("Player got ghost inside my radius\n");

				// Return early; we pass next think responsibility to gamerules,
				// whenever it sees fit to start capzone thinking again.
				return;
			}
		}
	}

	SetContextThink(&CNEOGhostCapturePoint::Think_CheckMyRadius,
		gpGlobals->curtime + (1.0f / checksPerSecond), "CheckMyRadius");
}
#else
// --- Cap ring vs smoke ---
//
// The ring and smoke grenades are both translucent and neither writes depth,
// so which one covers the other only depends on the engine's translucent sort:
// every renderable is filed under the nearest visible BSP leaf its render box
// touches (nearer leaves draw later), then sorted by its bbox centre depth.
//
// While smoke overlaps the zone, the ring steers that sort so it always draws
// right after the smoke:
// - its render box also covers the smoke's render box, so its leaf is never
//   farther than the smoke's (GetRenderBoundsWorldspace());
// - its sort point is placed just in front of the smoke (GetRenderBounds()).
// The ring therefore draws over the smoke, and ring vertices that are behind
// the smoke are faded out on the CPU (NeoCapRing_SmokeVisibility()).

// The occluding sphere follows the smoke's real expanding sphere (radius
// 0 -> ~330 over SMOKESPHERE_EXPAND_TIME). The visibly opaque core is smaller
// than that radius (density falls off towards the edge), so this scales it down.
static constexpr float SMOKE_OCCLUDER_SCALE = 0.575f;
// A smoke's expanding sphere never exceeds SMOKEGRENADE_PARTICLERADIUS *
// NUM_PARTICLES_PER_DIMENSION (see smoke_fog_overlay.h).
static const float SMOKE_MAX_EXPAND_RADIUS = SMOKEPARTICLE_SIZE * NUM_PARTICLES_PER_DIMENSION;
// While the smoke dissipates its fade goes 1 -> 0 but its radius stays the
// same. It hides the ring fully down to SMOKE_FADE_SOLID, then less and less
// until SMOKE_FADE_CLEAR, so the ring comes back before the smoke is gone.
static constexpr float SMOKE_FADE_SOLID = 0.75f;
static constexpr float SMOKE_FADE_CLEAR = 0.25f;
// Length of smoke along the line of sight that hides the ring completely.
static constexpr float SMOKE_FULL_OCCLUSION_DEPTH = 64.0f;
// How far (along the view direction) in front of its nearest smoke the ring's
// sort point is placed.
static constexpr float SMOKE_SORT_BIAS = 1.0f;
static constexpr int SMOKE_MAX_STEER_COUNT = 8;

// ring bar segments sizes
static constexpr float SEGMENT_SIZE = 8.0f;
static constexpr float RING_BOTTOM = 4.0f;
// ring logo segments sizes
static constexpr float LOGO_SIZE = 16.0f;
static constexpr float LOGO_BOTTOM = 2.0f;
static constexpr float LOGO_ROTATION_SPEED = 5.0f;


// lowest and highest Z of the ring's render box, relative to the capzone origin.
static const float RING_BOUNDS_BOTTOM = LOGO_BOTTOM;
static const float RING_BOUNDS_TOP = LOGO_BOTTOM + LOGO_SIZE;

struct NeoCapSmokeOccluder_t
{
	Vector center;
	float radius;
	// 0 = doesn't hide the ring at all, 1 = hides it fully.
	float strength;
};

// How much of the ring at worldPos is visible through the smoke occluders when
// looked at from eyePos: 1 = fully visible, 0 = fully hidden.
static float NeoCapRing_SmokeVisibility(const Vector& eyePos, const Vector& worldPos, const CUtlVector<NeoCapSmokeOccluder_t>& occluders)
{
	const Vector toPoint = worldPos - eyePos;
	const float distanceToPoint = toPoint.Length();
	if (distanceToPoint < 0.001f)
	{
		return 1.0f;
	}
	const Vector viewDirection = toPoint / distanceToPoint;

	float visibility = 1.0f;
	FOR_EACH_VEC(occluders, occluderIndex)
	{
		const NeoCapSmokeOccluder_t& occluder = occluders[occluderIndex];

		// Intersect the line of sight with the sphere: entry/exit distances
		// along it are centerAlongRay -/+ halfChord.
		const Vector eyeToCenter = occluder.center - eyePos;
		const float centerAlongRay = DotProduct(eyeToCenter, viewDirection);
		const float centerToRaySqr = eyeToCenter.LengthSqr() - centerAlongRay * centerAlongRay;
		const float halfChordSqr = occluder.radius * occluder.radius - centerToRaySqr;
		if (halfChordSqr <= 0.0f)
		{
			continue;
		}
		const float halfChord = sqrtf(halfChordSqr);

		// Only the smoke between the eye and the ring point hides it.
		const float smokeStart = max(centerAlongRay - halfChord, 0.0f);
		const float smokeEnd = min(centerAlongRay + halfChord, distanceToPoint);
		if (smokeEnd <= smokeStart)
		{
			continue;
		}
		// NEO TODO: for future thermals update Smoke particles, while still visible, are much less so in thermals, and while the cap ring itself 
		// is very difficult to see in thermals, you can see the cutoff point if you look closely in certain situations.
		const float occlusion = clamp((smokeEnd - smokeStart) / SMOKE_FULL_OCCLUSION_DEPTH, 0.0f, 1.0f);
		visibility *= 1.0f - occluder.strength * occlusion;
	}

	return visibility;
}

// Purpose: Set up clientside HUD graphics for capzone.
void CNEOGhostCapturePoint::ClientThink(void)
{
	BaseClass::ClientThink();

	// Every frame, before the leaf system's PreRender, so the render box and
	// sort point follow smokes as they appear and disappear.
	UpdateSmokeSteering();

	if (gpGlobals->curtime >= m_flNextHudUpdateTime)
	{
		m_flNextHudUpdateTime = gpGlobals->curtime + NEO_GHOSTCAP_GRAPHICS_THINK_INTERVAL;

		// If we haven't set up capzone HUD graphics yet
		if (!m_pHUDCapPoint)
		{
			m_pHUDCapPoint = new CNEOHud_GhostCapPoint("hudCapZone");
		}

		m_pHUDCapPoint->SetPos(GetAbsOrigin());
		m_pHUDCapPoint->SetRadius(m_flCapzoneRadius);
		m_pHUDCapPoint->SetTeam(owningTeamAlternate());
		m_pHUDCapPoint->SetVisible(m_bIsActive);
	}

	SetNextClientThink(CLIENT_THINK_ALWAYS);
}

// Collects the smoke grenades overlapping the zone and the union of their
// render boxes. The overlap test uses the smoke's maximum size, so the set
// doesn't change while the smoke expands.
void CNEOGhostCapturePoint::UpdateSmokeSteering()
{
	const bool hadSteerSmokes = !m_SteerSmokes.IsEmpty();
	const Vector oldSteerMins = m_vecSteerMins;
	const Vector oldSteerMaxs = m_vecSteerMaxs;

	m_SteerSmokes.RemoveAll();
	Vector steerMins, steerMaxs;
	ClearBounds(steerMins, steerMaxs);

	if (m_bIsActive && cl_neo_cap_zone_edge.GetInt() != NEO_CAP_EDGE_OFF)
	{
		const Vector2D capOrigin2D = GetAbsOrigin().AsVector2D();
		const float maxOverlapDistance = m_flCapzoneRadius + SMOKE_MAX_EXPAND_RADIUS * SMOKE_OCCLUDER_SCALE;

		for (int smokeIndex = 0; smokeIndex < NeoGetSmokeGrenadeCount(); smokeIndex++)
		{
			C_BaseEntity *pSmoke = NeoGetSmokeGrenade(smokeIndex);

			// Returns false until the smoke's volume has formed.
			NeoSmokeGrenadeVisualState_t state;
			if (!NeoGetSmokeGrenadeVisualState(pSmoke, state))
			{
				continue;
			}

			// The ring is a low, flat circle but the smoke extends as far in Z
			// as in XY, so test overlap in the XY plane only.
			if (capOrigin2D.DistTo(state.center.AsVector2D()) > maxOverlapDistance)
			{
				continue;
			}

			AddPointToBounds(state.boundsMins, steerMins, steerMaxs);
			AddPointToBounds(state.boundsMaxs, steerMins, steerMaxs);

			// Layers of one grenade (sv_neo_smoke_bloom_layers) share an origin:
			// keep only one of them.
			bool isAnotherLayer = false;
			FOR_EACH_VEC(m_SteerSmokes, steerIndex)
			{
				if (m_SteerSmokes[steerIndex].center.DistToSqr(state.center) < 1.0f)
				{
					isAnotherLayer = true;
					break;
				}
			}

			if (!isAnotherLayer && m_SteerSmokes.Count() < SMOKE_MAX_STEER_COUNT)
			{
				SteerSmoke_t& steerSmoke = m_SteerSmokes[m_SteerSmokes.AddToTail()];
				steerSmoke.hSmoke = pSmoke;
				steerSmoke.center = state.center;
			}
		}
	}

	const bool hasSteerSmokes = !m_SteerSmokes.IsEmpty();
	if (hasSteerSmokes)
	{
		// Smoke boxes can wobble a little from frame to frame; only re-file the
		// ring into the leaves when its box has to grow. A box bigger than
		// needed is harmless and is dropped once no smoke overlaps any more.
		const bool fitsOldBox = hadSteerSmokes
			&& steerMins.x >= oldSteerMins.x && steerMins.y >= oldSteerMins.y && steerMins.z >= oldSteerMins.z
			&& steerMaxs.x <= oldSteerMaxs.x && steerMaxs.y <= oldSteerMaxs.y && steerMaxs.z <= oldSteerMaxs.z;
		if (fitsOldBox)
		{
			return;
		}

		m_vecSteerMins = steerMins;
		m_vecSteerMaxs = steerMaxs;
	}
	else if (!hadSteerSmokes)
	{
		return;
	}

	if (RenderHandle() != INVALID_CLIENT_RENDER_HANDLE)
	{
		ClientLeafSystem()->RenderableChanged(RenderHandle());
	}
}

bool CNEOGhostCapturePoint::ShouldDraw()
{
	return m_bIsActive;
}

RenderGroup_t CNEOGhostCapturePoint::GetRenderGroup()
{
	return RENDER_GROUP_TRANSLUCENT_ENTITY;
}

// The leaf system and frustum culling use this box. While smoke overlaps the
// zone it also covers the smoke's box, so the ring's nearest leaf is never
// farther than the smoke's and the ring is drawn after it.
void CNEOGhostCapturePoint::GetRenderBoundsWorldspace(Vector& mins, Vector& maxs)
{
	const Vector& origin = GetAbsOrigin();
	const float r = m_flCapzoneRadius;
	mins = origin + Vector(-r, -r, RING_BOUNDS_BOTTOM);
	maxs = origin + Vector(r, r, RING_BOUNDS_TOP);

	if (!m_SteerSmokes.IsEmpty())
	{
		VectorMin(mins, m_vecSteerMins, mins);
		VectorMax(maxs, m_vecSteerMaxs, maxs);
	}
}

// GetRenderBoundsWorldspace() is overridden, so this local box is only used
// for the translucent sort (CClientLeafSystem::SortEntities()), which orders
// renderables in one leaf by the depth of the box centre. While smoke overlaps
// the zone, the centre is placed just in front of the nearest smoke's centre
// for the view being set up, so the ring is drawn right after it.
void CNEOGhostCapturePoint::GetRenderBounds(Vector& mins, Vector& maxs)
{
	const float r = m_flCapzoneRadius;
	mins = Vector(-r, -r, RING_BOUNDS_BOTTOM);
	maxs = Vector(r, r, RING_BOUNDS_TOP);

	if (m_SteerSmokes.IsEmpty())
	{
		return;
	}

	const Vector& viewOrigin = CurrentViewOrigin();
	const Vector& viewForward = CurrentViewForward();
	const Vector& renderOrigin = GetRenderOrigin();

	float sortDepth = DotProduct(renderOrigin + (mins + maxs) * 0.5f - viewOrigin, viewForward);
	FOR_EACH_VEC(m_SteerSmokes, steerIndex)
	{
		const float smokeDepth = DotProduct(m_SteerSmokes[steerIndex].center - viewOrigin, viewForward);
		sortDepth = min(sortDepth, smokeDepth - SMOKE_SORT_BIAS);
	}

	mins = maxs = viewOrigin + viewForward * sortDepth - renderOrigin;
}

int CNEOGhostCapturePoint::DrawModel(int flags)
{
	// Never draw into the shadow/SSAO depth passes.
	if (flags & (STUDIO_SHADOWDEPTHTEXTURE | STUDIO_SSAODEPTHTEXTURE)) {
		return 0;
	}

	int cl_neo_cap_zone_edge_value = cl_neo_cap_zone_edge.GetInt();

	if (!m_bIsActive || !m_pRingMaterial || !m_pRingJinraiMaterial || !m_pRingNsfMaterial || cl_neo_cap_zone_edge_value == NEO_CAP_EDGE_OFF) {
		return 0;
	}

	// Mirror the arrow color logic from CNEOHud_GhostCapPoint::DrawNeoHudElement exactly
	const int capTeam = owningTeamAlternate();
	Color ringColor = (capTeam == TEAM_ANY) ? COLOR_SPEC : ((capTeam == TEAM_JINRAI) ? COLOR_JINRAI : COLOR_NSF);

	auto *player = C_NEO_Player::GetLocalNEOPlayer();

	const Vector& capOrigin = GetAbsOrigin();
	int ringOpacity = INITIAL_RING_OPACITY;
	constexpr float MAX_VISIBILITY_RANGE = 768.0f;

	if (player)
	{
		const int playerTeam = player->GetTeamNumber();
		const bool playerIsPlaying = (playerTeam == TEAM_JINRAI || playerTeam == TEAM_NSF);

		if (playerIsPlaying && capTeam != TEAM_ANY && playerTeam != capTeam)
		{
			ringColor = COLOR_RED;
		}

		const Vector& playerOrigin = player->GetAbsOrigin();
		const float distanceToCap = max(0.f, playerOrigin.DistTo(capOrigin) - m_flCapzoneRadius);

		if (distanceToCap > MAX_VISIBILITY_RANGE) {
			return 0; // Don't draw the ring if the player is too far away
		}

		// smooth fade out of ring opacity based on distance to player
		const float opacityCoef = distanceToCap / MAX_VISIBILITY_RANGE;
		ringOpacity = static_cast<int>(INITIAL_RING_OPACITY * (1.0f - opacityCoef));
	}

	ringColor[3] = ringOpacity;

	// The smokes overlapping the zone have already been drawn (see
	// UpdateSmokeSteering()); ring vertices behind them are faded out.
	CUtlVector<NeoCapSmokeOccluder_t> smokeOccluders;
	const bool debugSmoke = cl_neo_cap_ring_smoke_debug.GetBool();
	FOR_EACH_VEC(m_SteerSmokes, steerIndex)
	{
		NeoSmokeGrenadeVisualState_t state;
		if (!NeoGetSmokeGrenadeVisualState(m_SteerSmokes[steerIndex].hSmoke.Get(), state))
		{
			continue;
		}

		NeoCapSmokeOccluder_t occluder;
		occluder.center = state.center;
		occluder.radius = state.expandRadius * SMOKE_OCCLUDER_SCALE;
		occluder.strength = RemapValClamped(state.fade, SMOKE_FADE_CLEAR, SMOKE_FADE_SOLID, 0.0f, 1.0f);
		if (occluder.radius <= 0.0f || occluder.strength <= 0.0f)
		{
			continue;
		}
		smokeOccluders.AddToTail(occluder);

		if (debugSmoke)
		{
			NDebugOverlay::Sphere(occluder.center, occluder.radius, 255, 0, 255, true, 0.0f);
		}
	}

	if (debugSmoke && !m_SteerSmokes.IsEmpty())
	{
		Vector boundsMins, boundsMaxs;
		GetRenderBoundsWorldspace(boundsMins, boundsMaxs);
		NDebugOverlay::Box(vec3_origin, boundsMins, boundsMaxs, 255, 255, 0, 0, 0.0f);
	}

	// draw bars ring
	const int segments = (int)round(M_PI_F * 2.0f * m_flCapzoneRadius / SEGMENT_SIZE);
	const float zBottom = capOrigin.z + RING_BOTTOM;
	const float radius = m_flCapzoneRadius;

	CMatRenderContextPtr pRenderContext(materials);
	pRenderContext->Bind(m_pRingMaterial);
	IMesh *pMesh = pRenderContext->GetDynamicMesh(true);
	CMeshBuilder meshBuilder;
	meshBuilder.Begin(pMesh, MATERIAL_QUADS, segments);

	DrawBarRing(meshBuilder, segments, zBottom, SEGMENT_SIZE, radius, capOrigin, ringColor, smokeOccluders);

	meshBuilder.End(false, true);

	if (cl_neo_cap_zone_edge_value != NEO_CAP_EDGE_LINE_LOGO || capTeam == TEAM_ANY) {
		return 1;
	}

	// draw logo ring
	const float logoRadius = m_flCapzoneRadius - 1.0f;
	// draw logo only 3 or 5 times
	const int LOGO_SEGMENTS = m_flCapzoneRadius > 128.0f ? 5 : 3;
	const float zLogoBottom = capOrigin.z + LOGO_BOTTOM;

	pRenderContext->Bind(capTeam == TEAM_JINRAI ? m_pRingJinraiMaterial : m_pRingNsfMaterial);
	IMesh* pMeshTeam = pRenderContext->GetDynamicMesh(true);
	CMeshBuilder meshBuilderTeam;
	meshBuilderTeam.Begin(pMeshTeam, MATERIAL_QUADS, LOGO_SEGMENTS);

	DrawLogoRing(meshBuilderTeam, LOGO_SEGMENTS, zLogoBottom, LOGO_SIZE, logoRadius, capOrigin, ringColor, smokeOccluders);

	meshBuilderTeam.End(false, true);

	return 1;
}

void CNEOGhostCapturePoint::DrawBarRing(CMeshBuilder& builder, int segments, float zBottom, float segmentSize, float radius, const Vector& capOrigin, Color ringColor, const CUtlVector<NeoCapSmokeOccluder_t>& occluders)
{
	// for portal effect add currentRotationInRad to angle0, maybe use it for the cap effect?
	//constexpr float BAR_ROTATION_SPEED = 45.0f;
	//const float currentRotationInRad = BAR_ROTATION_SPEED * gpGlobals->curtime * (M_PI_F / 180.0f);
	constexpr float CIRCLE_LENGTH = M_PI_F * 2.0f;

	for (int i = 0; i < segments; i++)
	{
		const float angle0 = ((float)i / segments) * CIRCLE_LENGTH;
		const float angle1 = ((float)(i + 1) / segments) * CIRCLE_LENGTH;
		DrawSegment(builder, angle0, angle1, zBottom, zBottom + segmentSize, radius, capOrigin, ringColor, occluders);
	}
}

void CNEOGhostCapturePoint::DrawLogoRing(CMeshBuilder& builder, int segmentsToFill, float zBottom, float segmentSize, float radius, const Vector& capOrigin, Color ringColor, const CUtlVector<NeoCapSmokeOccluder_t>& occluders)
{
	constexpr float CIRCLE_LENGTH = M_PI_F * 2.0f;
	const float currentRotationInRad = LOGO_ROTATION_SPEED * gpGlobals->curtime * (M_PI_F / 180.0f);
	// calculate the number of segments to fill based on the segment size and radius
	const int segmentsCountBySize = (int)round(CIRCLE_LENGTH * radius / segmentSize);

	for (int i = 0; i < segmentsToFill; i++)
	{
		const float angle0 = ((float)i / segmentsToFill) * CIRCLE_LENGTH + currentRotationInRad;
		// we take angle0 and add angle increment based on single segment size to get angle1
		// that way we are achieving a partial fill of the ring based on the segment size and radius
		const float angle1 = angle0 + ((float)1 / segmentsCountBySize) * CIRCLE_LENGTH;
		DrawSegment(builder, angle0, angle1, zBottom, zBottom + segmentSize, radius, capOrigin, ringColor, occluders);
	}
}

void CNEOGhostCapturePoint::DrawSegment(CMeshBuilder& builder, float angle0, float angle1, float zBottom, float zTop, float radius, const Vector& capOrigin, Color ringColor, const CUtlVector<NeoCapSmokeOccluder_t>& occluders)
{
	const float cos0 = cosf(angle0), sin0 = sinf(angle0);
	const float cos1 = cosf(angle1), sin1 = sinf(angle1);

	const Vector& eyePos = CurrentViewOrigin();

	auto emitVertex = [&](float cosAngle, float sinAngle, float z, float u, float v)
	{
		const Vector position(capOrigin.x + cosAngle * radius, capOrigin.y + sinAngle * radius, z);

		int alpha = ringColor.a();
		if (!occluders.IsEmpty())
		{
			alpha = (int)(alpha * NeoCapRing_SmokeVisibility(eyePos, position, occluders));
		}

		builder.Position3f(position.x, position.y, position.z);
		builder.Normal3f(cosAngle, sinAngle, 0.0f);
		builder.Color4ub(ringColor.r(), ringColor.g(), ringColor.b(), alpha);
		builder.TexCoord2f(0, u, v);
		builder.AdvanceVertex();
	};

	emitVertex(cos0, sin0, zBottom, 0.0f, 1.0f);
	emitVertex(cos1, sin1, zBottom, 1.0f, 1.0f);
	emitVertex(cos1, sin1, zTop, 1.0f, 0.0f);
	emitVertex(cos0, sin0, zTop, 0.0f, 0.0f);
}
#endif

void CNEOGhostCapturePoint::Precache(void)
{
	BaseClass::Precache();

	AddEFlags(EFL_FORCE_CHECK_TRANSMIT);

	#ifdef CLIENT_DLL
	PrecacheMaterial("effects/cap_zone_ring");
	PrecacheMaterial("effects/cap_zone_ring_nsf");
	PrecacheMaterial("effects/cap_zone_ring_jinrai");
	#endif
}

#ifdef GAME_DLL
void CNEOGhostCapturePoint::SetActive(bool isActive)
{
	m_bIsActive = isActive;
}

bool CNEOGhostCapturePoint::GetActive()
{
	return m_bIsActive;
}

void CNEOGhostCapturePoint::InputEnable(inputdata_t &inputData)
{
	if (m_iOwningTeam == TEAM_JINRAI || m_iOwningTeam == TEAM_NSF || m_iOwningTeam == TEAM_ANY)
	{
		SetActive(true);
	}
}

void CNEOGhostCapturePoint::InputDisable(inputdata_t &inputData)
{
	SetActive(false);
}
#endif
