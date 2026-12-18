#include "cbase.h"
#include "bot/neo_bot.h"
#include "bot/neo_bot_path_compute.h"
#include "bot/behavior/neo_bot_attack.h"
#include "bot/behavior/neo_bot_koth_seek.h"
#include "nav_mesh.h"
#include "neo_info_koth_zone.h"
#include "neo_koth_nav.h"

#include "tier0/memdbgon.h"

extern ConVar neo_bot_allow_retreat;

namespace
{
constexpr int kPathAttempts = 4;

class CNEOBotKothAttack : public CNEOBotAttack
{
public:
	ActionResult<CNEOBot> Update(CNEOBot *me, float interval) override
	{
		if (NEORules()->GetGameType() != NEO_GAME_TYPE_KOTH ||
			NEOKothIsCapturing(me, NEOKothFindActiveZone()))
		{
			return Done("Reached the objective");
		}

		if (!me->GetVisionInterface()->GetPrimaryKnownThreat(true))
			return Done("Lost contact, returning to the objective");

		return CNEOBotAttack::Update(me, interval);
	}
};

struct KothDestination
{
	Vector goal;
	int exposure;
	float distanceSq;

	bool operator<(const KothDestination &other) const
	{
		if (exposure != other.exposure)
			return exposure < other.exposure;
		return distanceSq < other.distanceSq;
	}
};

int KothExposure(CNEOBot *me, const CNavArea *sector, const CUtlVector<CKnownEntity> &threats)
{
	int exposure = 0;
	FOR_EACH_VEC(threats, i)
	{
		const CKnownEntity &threat = threats[i];
		const CNavArea *threatArea = threat.GetLastKnownArea();
		if (threat.IsVisibleRecently() && threatArea && me->IsEnemy(threat.GetEntity()) &&
			threatArea->IsPotentiallyVisible(sector))
		{
			++exposure;
		}
	}
	return exposure;
}

class CNEOBotKothRetreat : public Action<CNEOBot>
{
public:
	ActionResult<CNEOBot> OnStart(CNEOBot *me, Action<CNEOBot> *priorAction) override
	{
		CNEO_InfoKOTHZone *zone = NEOKothFindActiveZone();
		CNavArea *start = me->GetLastKnownArea();
		if (!zone || !start)
			return Done("No cover outside the objective");

		m_zone = zone;
		CUtlVector<CNEO_TriggerKOTHZone *> triggers;
		NEOKothCollectTriggers(zone, triggers);
		CUtlVector<CKnownEntity> threats;
		me->GetVisionInterface()->CollectKnownEntities(&threats);
		const int currentExposure = KothExposure(me, start, threats);

		CUtlVector<CNavArea *> nearby;
		CollectSurroundingAreas(&nearby, start, 1000.0f);
		CUtlVector<KothDestination> destinations;
		FOR_EACH_VEC(nearby, i)
		{
			CNavArea *area = nearby[i];
			Vector goal = area->GetCenter();
			goal.z = area->GetZ(goal);
			if (area->IsBlocked(me->GetTeamNumber()) || NEOKothContainsPoint(triggers, goal))
				continue;

			const int exposure = KothExposure(me, area, threats);
			if (exposure < currentExposure)
				destinations.AddToTail({ goal, exposure, goal.DistToSqr(me->GetAbsOrigin()) });
		}
		destinations.Sort();

		m_path.SetMinLookAheadDistance(me->GetDesiredPathLookAheadRange());
		m_path.SetGoalTolerance(4.0f);
		for (int i = 0; i < Min(kPathAttempts, destinations.Count()); ++i)
		{
			if (CNEOBotPathCompute(me, m_path, destinations[i].goal, RETREAT_ROUTE, 1000.0f,
				PATH_TRUNCATE_INCOMPLETE_PATH, true))
			{
				m_timeout.Start(6.0f);
				return Continue();
			}
		}
		return Done("No reachable cover outside the objective");
	}

	ActionResult<CNEOBot> Update(CNEOBot *me, float interval) override
	{
		if (!m_zone.Get() || NEOKothFindActiveZone() != m_zone.Get() || m_timeout.IsElapsed())
			return Done("Returning to the objective");
		if (m_path.IsValid())
			m_path.Update(me);
		else if (!m_wait.HasStarted())
			m_wait.Start(1.5f);
		else if (m_wait.IsElapsed())
			return Done("Returning to the objective");
		return Continue();
	}

	QueryResultType ShouldRetreat(const INextBot *me) const override { return ANSWER_NO; }
	QueryResultType ShouldHurry(const INextBot *me) const override { return ANSWER_YES; }
	const char *GetName() const override { return "KothRetreat"; }

private:
	CHandle<CNEO_InfoKOTHZone> m_zone;
	PathFollower m_path;
	CountdownTimer m_timeout;
	CountdownTimer m_wait;
};
}

ActionResult<CNEOBot> CNEOBotKothSeek::OnStart(CNEOBot *me, Action<CNEOBot> *priorAction)
{
	m_path.SetGoalTolerance(4.0f);
	m_path.SetMinLookAheadDistance(me->GetDesiredPathLookAheadRange());
	return Continue();
}

ActionResult<CNEOBot> CNEOBotKothSeek::OnResume(CNEOBot *me, Action<CNEOBot> *interruptingAction)
{
	InvalidatePath(me);
	if (!m_wasCapturing)
		m_repathTimer.Invalidate();
	return Continue();
}

void CNEOBotKothSeek::InvalidatePath(CNEOBot *me)
{
	m_path.Invalidate();
	if (me->GetCurrentPath() == &m_path)
		me->SetCurrentPath(nullptr);
}

ActionResult<CNEOBot> CNEOBotKothSeek::Update(CNEOBot *me, float interval)
{
	if (NEORules()->GetGameType() != NEO_GAME_TYPE_KOTH)
		return Done("Game mode is no longer KOTH");

	CNEO_InfoKOTHZone *zone = NEOKothFindActiveZone(/*includeLocked=*/true);
	const bool capturing = NEOKothIsCapturing(me, zone);
	if (zone != m_zone.Get() || capturing != m_wasCapturing)
	{
		InvalidatePath(me);
		m_zone = zone;
		m_wasCapturing = capturing;
		m_nextEntryCandidate = 0;
		if (capturing)
			m_repathTimer.Start(RandomFloat(2.0f, 12.0f));
		else
			m_repathTimer.Invalidate();
	}

	m_path.SetMinLookAheadDistance(capturing ? 0.0f : me->GetDesiredPathLookAheadRange());

	if (!capturing)
	{
		const CKnownEntity *threat = me->GetVisionInterface()->GetPrimaryKnownThreat(true);
		if (threat && threat->IsVisibleInFOVNow())
			return SuspendFor(new CNEOBotKothAttack, "Engaging an enemy outside the objective");
	}

	if (!zone)
		return Continue();

	if (capturing && neo_bot_allow_retreat.GetBool() &&
		me->GetHealth() * 10 < me->GetMaxHealth() * 3 && m_retreatCheckTimer.IsElapsed())
	{
		m_retreatCheckTimer.Start(3.0f);
		CUtlVector<CKnownEntity> known;
		me->GetVisionInterface()->CollectKnownEntities(&known);
		int visibleEnemies = 0;
		FOR_EACH_VEC(known, i)
		{
			const CBaseEntity *enemy = known[i].GetEntity();
			if (enemy && enemy->IsPlayer() && known[i].IsVisibleInFOVNow() && me->IsEnemy(known[i].GetEntity()))
				++visibleEnemies;
		}
		if (visibleEnemies >= 2 && RandomFloat(0.0f, 1.0f) < 0.4f)
		{
			InvalidatePath(me);
			return SuspendFor(new CNEOBotKothRetreat, "Looking for cover outside the objective");
		}
	}

	// #NEO TODO(mngdd): temp behaviour, just for bot gameplay
	if (m_repathTimer.IsElapsed() && (capturing || !m_path.IsValid()))
	{
		FindPath(me, zone, capturing);
		m_repathTimer.Start(capturing ? RandomFloat(2.0f, 12.0f) : 1.0f);
	}

	if (m_path.IsValid())
		m_path.Update(me);
	else
		InvalidatePath(me);

	return Continue();
}

void CNEOBotKothSeek::FindPath(CNEOBot *me, CNEO_InfoKOTHZone *zone, bool holding)
{
	CUtlVector<CNEO_TriggerKOTHZone *> triggers;
	NEOKothCollectTriggers(zone, triggers);

	CUtlVector<CNavArea *> sectors;
	NEOKothCollectNavAreas(triggers, sectors);

	CUtlVector<CKnownEntity> threats;
	if (holding)
		me->GetVisionInterface()->CollectKnownEntities(&threats);
	const Vector start = me->GetAbsOrigin();
	const bool startInside = holding && NEOKothContainsPoint(triggers, start);
	const int currentExposure = startInside && me->GetLastKnownArea() ?
		KothExposure(me, me->GetLastKnownArea(), threats) : INT_MAX;

	CUtlVector<KothDestination> destinations;
	FOR_EACH_VEC(sectors, i)
	{
		CNavArea *sector = sectors[i];
		if (sector->IsBlocked(me->GetTeamNumber()))
			continue;

		Vector goal = sector->GetCenter();
		goal.z = sector->GetZ(goal);
		if (startInside)
		{
			const Vector spot = sector->GetRandomPoint();
			if (spot.DistToSqr(start) >= Square(16.0f) && NEOKothContainsPoint(triggers, spot))
				goal = spot;
		}

		const float distSq = goal.DistToSqr(start);
		if (!NEOKothContainsPoint(triggers, goal) || (startInside && distSq < Square(16.0f)))
			continue;

		const int exposure = KothExposure(me, sector, threats);
		if (exposure <= currentExposure)
			destinations.AddToTail({ goal, exposure, distSq });
	}
	destinations.Sort();

	const int count = destinations.Count();
	if (!count)
	{
		InvalidatePath(me);
		return;
	}

	const int first = m_nextEntryCandidate % count;
	const int attempts = Min(count, kPathAttempts);
	for (int i = 0; i < attempts; ++i)
	{
		const Vector &goal = destinations[(first + i) % count].goal;
		if (startInside)
		{
			CNEOBotPathCost cost(me, SAFEST_ROUTE);
			if (m_path.Compute(me, goal, cost, PATH_NO_LENGTH_LIMIT, PATH_TRUNCATE_INCOMPLETE_PATH, true) &&
				NEOKothPathStaysInside(triggers, start, m_path))
			{
				m_nextEntryCandidate = 0;
				return;
			}
		}
		else if (CNEOBotPathCompute(me, m_path, goal, DEFAULT_ROUTE,
			PATH_NO_LENGTH_LIMIT, PATH_TRUNCATE_INCOMPLETE_PATH, true))
		{
			m_nextEntryCandidate = 0;
			return;
		}
	}
	m_nextEntryCandidate = (first + attempts) % count;
	InvalidatePath(me);
}
