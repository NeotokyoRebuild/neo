#pragma once

#include "NextBotBehavior.h"
#include "Path/NextBotPathFollow.h"

class CNEOBot;
class CNEO_InfoKOTHZone;

class CNEOBotKothSeek : public Action<CNEOBot>
{
public:
	ActionResult<CNEOBot> OnStart(CNEOBot *me, Action<CNEOBot> *priorAction) override;
	ActionResult<CNEOBot> Update(CNEOBot *me, float interval) override;
	ActionResult<CNEOBot> OnResume(CNEOBot *me, Action<CNEOBot> *interruptingAction) override;
	const char *GetName() const override { return "KothSeek"; }

private:
	void InvalidatePath(CNEOBot *me);
	void FindPath(CNEOBot *me, CNEO_InfoKOTHZone *zone, bool holding);

	CHandle<CNEO_InfoKOTHZone> m_zone;
	PathFollower m_path;
	CountdownTimer m_repathTimer;
	CountdownTimer m_retreatCheckTimer;
	int m_nextEntryCandidate = 0;
	bool m_wasCapturing = false;
};
