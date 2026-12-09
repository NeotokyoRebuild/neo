#pragma once

#include "utlvector.h"

class CBaseEntity;
class CNavArea;
class CNEO_InfoKOTHZone;
class CNEO_TriggerKOTHZone;
class Path;

CNEO_InfoKOTHZone *NEOKothFindActiveZone(bool includeLocked = false);
void NEOKothCollectTriggers(CNEO_InfoKOTHZone *zone, CUtlVector<CNEO_TriggerKOTHZone *> &triggers);
bool NEOKothIsCapturing(const CBaseEntity *player, CNEO_InfoKOTHZone *zone);
bool NEOKothContainsPoint(const CUtlVector<CNEO_TriggerKOTHZone *> &triggers, const Vector &point);
bool NEOKothPathStaysInside(const CUtlVector<CNEO_TriggerKOTHZone *> &triggers, const Vector &start, const Path &path);
void NEOKothCollectNavAreas(const CUtlVector<CNEO_TriggerKOTHZone *> &triggers, CUtlVector<CNavArea *> &areas);
void NEOKothSplitNavAreas();
