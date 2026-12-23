#include "cbase.h"
#include "neo_koth_nav.h"
#include "neo_info_koth_zone.h"
#include "neo_trigger_koth_zone.h"
#include "nav_mesh.h"
#include "NextBot/Path/NextBotPath.h"
#include "engine/ivmodelinfo.h"
#include "touchlink.h"

#include "tier0/memdbgon.h"

namespace
{
constexpr float kMinSectorSize = 12.0f;
constexpr float kFloorOffset = 1.0f;

bool IsInsideKothBrush(CNEO_TriggerKOTHZone *trigger, const Vector &pos)
{
	Ray_t ray;
	ray.Init(pos, pos);
	trace_t trace;
	enginetrace->ClipRayToCollideable(ray, MASK_ALL, trigger->CollisionProp(), &trace);
	return trace.startsolid;
}

template <typename Contains>
void AppendKothNavCells(const CUtlVector<float> (&planes)[3], const Contains &contains, CUtlVector<Extent> &boxes)
{
	for (int x = 1; x < planes[0].Count(); ++x)
	{
		for (int y = 1; y < planes[1].Count(); ++y)
		{
			for (int z = 1; z < planes[2].Count(); ++z)
			{
				Extent box;
				box.lo.Init(planes[0][x - 1], planes[1][y - 1], planes[2][z - 1]);
				box.hi.Init(planes[0][x], planes[1][y], planes[2][z]);
				if (contains((box.lo + box.hi) * 0.5f))
					boxes.AddToTail(box);
			}
		}
	}
}

// The BSP faces give exact boundaries, including the exterior of a compound
// trigger. Clip the cell centers against the brush to keep just its volume.
bool AppendKothNavBoxes(CNEO_TriggerKOTHZone *trigger, CUtlVector<Extent> &boxes)
{
	const model_t *model = trigger->GetModel();
	if (!model)
		return false;

	CUtlVector<float> planes[3];
	const int faceCount = modelinfo->GetBrushModelPlaneCount(model);
	for (int i = 0; i < faceCount; ++i)
	{
		Vector point;
		cplane_t localPlane, worldPlane;
		modelinfo->GetBrushModelPlane(model, i, localPlane, &point);
		MatrixTransformPlane(trigger->EntityToWorldTransform(), localPlane, worldPlane);

		// Treat near-axis rotation noise as zero, and leave angled brushes alone.
		int axis = 0;
		while (axis < 3 && fabsf(worldPlane.normal[axis]) < 0.999999f)
			++axis;
		if (axis == 3 || fabsf(worldPlane.normal[(axis + 1) % 3]) > 0.000001f ||
			fabsf(worldPlane.normal[(axis + 2) % 3]) > 0.000001f)
		{
			return false;
		}

		const float edge = worldPlane.dist / worldPlane.normal[axis];
		if (!planes[axis].HasElement(edge))
			planes[axis].AddToTail(edge);
	}

	// Bound the cost for unusual, highly subdivided brush models.
	constexpr int kMaxCells = 4096;
	int cellCount = 1;
	for (int axis = 0; axis < 3; ++axis)
	{
		const int count = planes[axis].Count() - 1;
		if (count < 1 || count > kMaxCells / cellCount)
			return false;
		cellCount *= count;
		planes[axis].Sort();
	}

	const int firstBox = boxes.Count();
	AppendKothNavCells(planes, [trigger](const Vector &point) { return IsInsideKothBrush(trigger, point); }, boxes);
	return boxes.Count() > firstBox;
}

enum class KothCellCoverage
{
	Outside,
	Inside,
	Mixed
};

KothCellCoverage GetKothNavCellCoverage(CNavArea *area, const CUtlVector<Extent> &boxes,
	float x0, float y0, float x1, float y1)
{
	const float x = (x0 + x1) * 0.5f;
	const float y = (y0 + y1) * 0.5f;
	const float z00 = area->GetZ(x0, y0) + kFloorOffset;
	const float z10 = area->GetZ(x1, y0) + kFloorOffset;
	const float z01 = area->GetZ(x0, y1) + kFloorOffset;
	const float z11 = area->GetZ(x1, y1) + kFloorOffset;
	const float minZ = Min(Min(z00, z10), Min(z01, z11));
	const float maxZ = Max(Max(z00, z10), Max(z01, z11));

	// Adjacent cells from separate brushes or height bands can cover the
	// entire height interval. Do not treat their shared faces as boundaries.
	float coveredThrough = minZ;
	for (;;)
	{
		float extended = coveredThrough;
		bool overlaps = false;
		FOR_EACH_VEC(boxes, i)
		{
			const Extent &box = boxes[i];
			if (x <= box.lo.x || x >= box.hi.x || y <= box.lo.y || y >= box.hi.y ||
				box.hi.z < minZ || box.lo.z > maxZ)
			{
				continue;
			}

			overlaps = true;
			if (box.lo.z <= coveredThrough && box.hi.z >= coveredThrough)
			{
				if (box.hi.z >= maxZ)
					return KothCellCoverage::Inside;
				extended = Max(extended, box.hi.z);
			}
		}
		if (extended == coveredThrough)
			return overlaps ? KothCellCoverage::Mixed : KothCellCoverage::Outside;
		coveredThrough = extended;
	}
}

bool FindKothNavCut(CNavArea *area, const CUtlVector<Extent> &boxes, int &cutAxis, float &cut)
{
	Extent extent;
	area->GetExtent(&extent);
	if (area->GetSizeX() <= kMinSectorSize || area->GetSizeY() <= kMinSectorSize)
		return false;

	CUtlVector<Extent> overlaps;
	CUtlVector<float> edges[2];
	for (int axis = 0; axis < 2; ++axis)
	{
		edges[axis].AddToTail(extent.lo[axis]);
		edges[axis].AddToTail(extent.hi[axis]);
	}

	FOR_EACH_VEC(boxes, i)
	{
		const Extent &box = boxes[i];
		const float x0 = Max(extent.lo.x, box.lo.x);
		const float x1 = Min(extent.hi.x, box.hi.x);
		const float y0 = Max(extent.lo.y, box.lo.y);
		const float y1 = Min(extent.hi.y, box.hi.y);
		if (x0 >= x1 || y0 >= y1)
			continue;

		if (extent.hi.z + kFloorOffset < box.lo.z || extent.lo.z + kFloorOffset > box.hi.z)
			continue;

		overlaps.AddToTail(box);
		const float lo[] = { x0, y0 };
		const float hi[] = { x1, y1 };
		for (int axis = 0; axis < 2; ++axis)
		{
			if (!edges[axis].HasElement(lo[axis]))
				edges[axis].AddToTail(lo[axis]);
			if (!edges[axis].HasElement(hi[axis]))
				edges[axis].AddToTail(hi[axis]);
		}
	}

	for (int axis = 0; axis < 2; ++axis)
		edges[axis].Sort();

	// Between consecutive box edges, coverage is constant. Compare it on
	// both sides of a cut so shared faces within the union do not split it.
	for (int axis = 0; axis < 2; ++axis)
	{
		const int across = 1 - axis;
		for (int i = 1; i < edges[axis].Count() - 1; ++i)
		{
			const float edge = edges[axis][i];
			if (edge - extent.lo[axis] <= kMinSectorSize || extent.hi[axis] - edge <= kMinSectorSize)
				continue;

			for (int j = 1; j < edges[across].Count(); ++j)
			{
				float lo[2], hi[2];
				lo[across] = edges[across][j - 1];
				hi[across] = edges[across][j];
				lo[axis] = edges[axis][i - 1];
				hi[axis] = edge;
				const auto before = GetKothNavCellCoverage(area, overlaps, lo[0], lo[1], hi[0], hi[1]);
				lo[axis] = edge;
				hi[axis] = edges[axis][i + 1];
				const auto after = GetKothNavCellCoverage(area, overlaps, lo[0], lo[1], hi[0], hi[1]);
				if (before != after && before != KothCellCoverage::Mixed && after != KothCellCoverage::Mixed)
				{
					cutAxis = axis;
					cut = edge;
					return true;
				}
			}
		}
	}
	return false;
}
}

CNEO_InfoKOTHZone *NEOKothFindActiveZone(bool includeLocked)
{
	if (!NEORules() || NEORules()->GetGameType() != NEO_GAME_TYPE_KOTH)
		return nullptr;

	CBaseEntity *entity = nullptr;
	CNEO_InfoKOTHZone *lockedZone = nullptr;
	while ((entity = gEntList.FindEntityByClassname(entity, "neo_info_koth_zone")) != nullptr)
	{
		auto *zone = static_cast<CNEO_InfoKOTHZone *>(entity);
		if (zone->IsCapturable())
			return zone;
		if (includeLocked && !lockedZone && zone->IsVisible())
			lockedZone = zone;
	}
	return lockedZone;
}

void NEOKothCollectTriggers(CNEO_InfoKOTHZone *zone, CUtlVector<CNEO_TriggerKOTHZone *> &triggers)
{
	triggers.RemoveAll();
	CBaseEntity *entity = nullptr;
	while ((entity = gEntList.FindEntityByClassname(entity, "neo_trigger_koth_zone")) != nullptr)
	{
		auto *trigger = static_cast<CNEO_TriggerKOTHZone *>(entity);
		if (gEntList.FindEntityByName(nullptr, STRING(trigger->m_iszZoneName)) == zone)
			triggers.AddToTail(trigger);
	}
}

bool NEOKothIsCapturing(const CBaseEntity *player, CNEO_InfoKOTHZone *zone)
{
	if (!zone || !zone->IsCapturable())
		return false;

	CUtlVector<CNEO_TriggerKOTHZone *> triggers;
	NEOKothCollectTriggers(zone, triggers);
	FOR_EACH_VEC(triggers, i)
	{
		// The KOTH trigger overrides CBaseTrigger::StartTouch, so its base
		// trigger touch list is not populated. Read its physics touch links.
		auto *root = static_cast<touchlink_t *>(triggers[i]->GetDataObject(TOUCHLINK));
		if (root)
		{
			for (const touchlink_t *link = root->nextLink; link != root; link = link->nextLink)
			{
				if ((link->flags & FTOUCHLINK_START_TOUCH) && link->entityTouched.Get() == player)
					return true;
			}
		}
	}
	return false;
}

bool NEOKothContainsPoint(const CUtlVector<CNEO_TriggerKOTHZone *> &triggers, const Vector &point)
{
	const Vector aboveFloor = point + Vector(0, 0, kFloorOffset);
	FOR_EACH_VEC(triggers, i)
	{
		if (IsInsideKothBrush(triggers[i], aboveFloor))
			return true;
	}
	return false;
}

void NEOKothCollectNavAreas(const CUtlVector<CNEO_TriggerKOTHZone *> &triggers, CUtlVector<CNavArea *> &areas)
{
	areas.RemoveAll();
	FOR_EACH_VEC(triggers, i)
	{
		Extent extent;
		triggers[i]->CollisionProp()->WorldSpaceAABB(&extent.lo, &extent.hi);
		extent.lo.z -= kFloorOffset;
		CUtlVector<CNavArea *> overlaps;
		TheNavMesh->CollectAreasOverlappingExtent(extent, &overlaps);
		FOR_EACH_VEC(overlaps, j)
		{
			if (!areas.HasElement(overlaps[j]))
				areas.AddToTail(overlaps[j]);
		}
	}
}

void NEOKothSplitNavAreas()
{
	CBaseEntity *entity = nullptr;
	while ((entity = gEntList.FindEntityByClassname(entity, "neo_info_koth_zone")) != nullptr)
	{
		CUtlVector<CNEO_TriggerKOTHZone *> triggers;
		NEOKothCollectTriggers(static_cast<CNEO_InfoKOTHZone *>(entity), triggers);
		if (triggers.IsEmpty())
		{
			Msg("KOTH nav: zone '%s' has no linked triggers\n", STRING(entity->GetEntityName()));
			continue;
		}

		CUtlVector<Extent> boxes;
		bool supported = true;
		FOR_EACH_VEC(triggers, i)
		{
			if (!AppendKothNavBoxes(triggers[i], boxes))
				supported = false;
		}
		if (!supported)
		{
			Msg("KOTH nav: zone '%s' has unsupported trigger geometry, keeping existing sectors\n", STRING(entity->GetEntityName()));
			continue;
		}

		CUtlVector<CNavArea *> areas;
		NEOKothCollectNavAreas(triggers, areas);
		const int originalCount = areas.Count();
		int cuts = 0;
		FOR_EACH_VEC(areas, i)
		{
			int axis;
			float cut;
			if (FindKothNavCut(areas[i], boxes, axis, cut))
			{
				CNavArea *first, *second;
				if (areas[i]->SplitEdit(axis == 1, cut, &first, &second))
				{
					++cuts;
					areas.AddToTail(first);
					areas.AddToTail(second);
				}
			}
		}
		Msg("KOTH nav: zone '%s', %d triggers, %d candidate sectors, %d cuts\n",
			STRING(entity->GetEntityName()), triggers.Count(), originalCount, cuts);
	}
}

bool NEOKothPathStaysInside(const CUtlVector<CNEO_TriggerKOTHZone *> &triggers, const Vector &start, const Path &path)
{
	CUtlVector<Extent> boxes;
	FOR_EACH_VEC(triggers, i)
		AppendKothNavBoxes(triggers[i], boxes);

	Vector from = start + Vector(0, 0, kFloorOffset);
	for (const Path::Segment *seg = path.FirstSegment(); seg; seg = path.NextSegment(seg))
	{
		const Vector to = seg->pos + Vector(0, 0, kFloorOffset);
		const Vector delta = to - from;
		float coveredUntil = 0.0f;
		while (coveredUntil < 1.0f)
		{
			float extended = coveredUntil;
			FOR_EACH_VEC(boxes, i)
			{
				float lo = 0.0f, hi = 1.0f;
				for (int axis = 0; axis < 3 && lo <= hi; ++axis)
				{
					if (delta[axis] == 0.0f)
					{
						if (from[axis] < boxes[i].lo[axis] || from[axis] > boxes[i].hi[axis])
							hi = -1.0f;
						continue;
					}

					const float a = (boxes[i].lo[axis] - from[axis]) / delta[axis];
					const float b = (boxes[i].hi[axis] - from[axis]) / delta[axis];
					lo = Max(lo, Min(a, b));
					hi = Min(hi, Max(a, b));
				}
				if (lo <= coveredUntil && hi > extended)
					extended = hi;
			}
			if (extended == coveredUntil)
				return false;
			coveredUntil = extended;
		}
		from = to;
	}
	return path.IsValid();
}
