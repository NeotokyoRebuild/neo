#include "cbase.h"
#include "fmtstr.h"

#include "neo_gamerules.h"
#include "neo_koth_nav.h"
#include "nav_ladder.h"
#include "NextBot/NavMeshEntities/func_nav_prerequisite.h"

#include "bot/neo_bot.h"
#include "bot/neo_bot_manager.h"
#include "bot/neo_bot_path_reservation.h"

#include "bot/behavior/neo_bot_detpack_trigger.h"
#include "bot/behavior/neo_bot_tactical_monitor.h"
#include "bot/behavior/neo_bot_scenario_monitor.h"

#include "bot/behavior/neo_bot_seek_and_destroy.h"
#include "bot/behavior/neo_bot_seek_weapon.h"
#include "bot/behavior/neo_bot_retreat_to_cover.h"
#include "bot/behavior/neo_bot_retreat_from_grenade.h"
#include "bot/behavior/neo_bot_retreat_from_hazard_area.h"
#include "bot/behavior/neo_bot_ladder_approach.h"
#include "bot/behavior/neo_bot_ladder_climb.h"
#include "bot/behavior/neo_bot_path_clear_breakable.h"
#include "bot/behavior/neo_bot_pause.h"
#if 0 // NEO TODO (Adam) Fix picking up weapons, search for dropped weapons to pick up ammo
#include "bot/behavior/neo_bot_get_ammo.h"
#endif
#include "bot/behavior/nav_entities/neo_bot_nav_ent_destroy_entity.h"
#include "bot/behavior/nav_entities/neo_bot_nav_ent_move_to.h"
#include "bot/behavior/nav_entities/neo_bot_nav_ent_wait.h"
#include "neo/neo_player_shared.h"
#include "neo_detpack.h"
#include "weapon_detpack.h"
#include "weapon_ghost.h"
#include "nav_mesh.h"

ConVar neo_bot_force_jump( "neo_bot_force_jump", "0", FCVAR_CHEAT, "Force bots to continuously jump" );

ConVar neo_bot_scavenge_upgrade_delay( "neo_bot_scavenge_upgrade_delay", "4", FCVAR_GAMEDLL,
	"Delay in seconds between checking for a better weapon if the bot already has a primary weapon.", true, 1, false, 0 );

////////////////////////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////////////////////////
// Attempts to kick/despawn the bot in the Update()

class CNEODespawn : public Action< CNEOBot >
{
public:
	virtual ActionResult< CNEOBot >	Update( CNEOBot* me, float interval );
	virtual const char* GetName( void ) const { return "Despawn"; };
};


ActionResult< CNEOBot > CNEODespawn::Update( CNEOBot* me, float interval )
{
	// players need to be kicked, not deleted
	if ( me->GetEntity()->IsPlayer() )
	{
		CBasePlayer* player = static_cast< CBasePlayer* >( me->GetEntity() );
		engine->ServerCommand( UTIL_VarArgs( "kickid %d\n", player->GetUserID() ) );
	}
	else
	{
		UTIL_Remove( me->GetEntity() );
	}
	return Continue();
}

////////////////////////////////////////////////////////////////////////////////////////////////////

CNEOBotTacticalMonitor::CNEOBotTacticalMonitor()
{
	m_pIgnoredWeapons = std::make_unique<CNEOIgnoredWeaponsCache>();
}

CNEOBotTacticalMonitor::~CNEOBotTacticalMonitor() = default;


Action< CNEOBot > *CNEOBotTacticalMonitor::InitialContainedAction( CNEOBot *me )
{
	return new CNEOBotScenarioMonitor;
}


//-----------------------------------------------------------------------------------------
ActionResult< CNEOBot >	CNEOBotTacticalMonitor::OnStart( CNEOBot *me, Action< CNEOBot > *priorAction )
{
	m_pIgnoredWeapons->Reset();
	m_hazardCheckTimer.Start( 0.5f );
	return Continue();
}


//-----------------------------------------------------------------------------------------
ActionResult< CNEOBot > CNEOBotTacticalMonitor::MonitorArmedDetpack( CNEOBot *me )
{
	if ( !m_detpackCheckTimer.IsElapsed() )
	{
		return Continue();
	}

	CWeaponDetpack *pDetWeapon = assert_cast<CWeaponDetpack*>( me->Weapon_OwnsThisType( "weapon_remotedet" ) );
	if ( !pDetWeapon || pDetWeapon->m_bRemoteHasBeenTriggered )
	{
		// Longer delay assuming that a detpack pickup would be rare
		// Players usually don't realize they picked up a detpack anyway
		m_detpackCheckTimer.Start( 10.0f );
		return Continue();
	}

	if ( !pDetWeapon->m_bThisDetpackHasBeenThrown )
	{
		// Based on GetArmingTime plus need to get away
		m_detpackCheckTimer.Start( 3.0f );
		return Continue();
	}
	m_detpackCheckTimer.Start( 0.5f );

	CBaseEntity *pDetpackEnt = pDetWeapon->GetDetpackEntity();
	if ( !pDetpackEnt )
	{
		return Continue();
	}

	const Vector& vecDetpackPos = pDetpackEnt->GetAbsOrigin();

	// Check if I am too close to the detpack
	if ( me->GetAbsOrigin().DistToSqr( vecDetpackPos ) <= Square( NEO_DETPACK_DAMAGE_RADIUS ) )
	{
		return Continue();
	}

	float flThresholdMultiplier;
	switch ( me->GetDifficulty() )
	{
	case CNEOBot::EASY:
		flThresholdMultiplier = 1.05f;
		break;
	case CNEOBot::NORMAL:
		flThresholdMultiplier = 0.95f;
		break;
	case CNEOBot::HARD:
		flThresholdMultiplier = 0.85f;
		break;
	case CNEOBot::EXPERT:
		flThresholdMultiplier = 0.75f;
		break;
	default:
		flThresholdMultiplier = 0.95f;
		break;
	}

	const float flMaxRadiusSq = Square( NEO_DETPACK_DAMAGE_RADIUS * flThresholdMultiplier );
	bool bShouldDetonate = false;

	// Check if any known threat or teammate is in range
	CUtlVector< CKnownEntity > knownVector;
	me->GetVisionInterface()->CollectKnownEntities( &knownVector );
	bool bIsTeamplay = NEORules()->IsTeamplay();

	for ( int i = 0; i < knownVector.Count(); ++i )
	{
		if ( knownVector[i].IsObsolete() )
		{
			continue;
		}

		CBaseEntity *pEntity = knownVector[i].GetEntity();
		if ( !pEntity )
		{
			continue;
		}

		if ( vecDetpackPos.DistToSqr( knownVector[i].GetLastKnownPosition() ) <= flMaxRadiusSq )
		{
			if ( bIsTeamplay && me->InSameTeam( pEntity ) )
			{
				// Teammate in blast radius
				return Continue();
			}

			// Enemy in range.
			bShouldDetonate = true;
		}
	}

	// Check if ghost carrier is in range
	if ( !bShouldDetonate )
	{
		if ( CWeaponGhost *pGhost = NEORules()->m_pGhost )
		{
			CBaseCombatCharacter *pGhostOwner = pGhost->GetOwner();
			if ( pGhostOwner && !me->InSameTeam( pGhostOwner ) )
			{
				if ( vecDetpackPos.DistToSqr( pGhostOwner->GetAbsOrigin() ) <= flMaxRadiusSq )
				{
					bShouldDetonate = true;
				}
			}
		}
	}

	if ( bShouldDetonate && !CNEOBotDetpackTrigger::IsTeammateInBlast( me, vecDetpackPos, NEO_DETPACK_DAMAGE_RADIUS ) )
	{
		return SuspendFor( new CNEOBotDetpackTrigger(), "Triggering detpack!" );
	}

	return Continue();
}


//-----------------------------------------------------------------------------------------
void CNEOBotTacticalMonitor::AvoidBumpingFriends( CNEOBot *me )
{
	const float avoidRange = 32.0f;

	if ( !NEORules()->IsTeamplay() )
	{
		return;
	}

	// stepping straight away from a teammate can step off a ledge
	if ( me->IsOnPreciseArea() )
	{
		return;
	}

	CUtlVector< CNEO_Player * > friendVector;
	CollectPlayers( &friendVector, me->GetTeamNumber(), COLLECT_ONLY_LIVING_PLAYERS );

	CNEO_Player *closestFriend = NULL;
	float closestRangeSq = avoidRange * avoidRange;

	for( int i=0; i<friendVector.Count(); ++i )
	{
		CNEO_Player *friendly = friendVector[i];

		if ( friendly == me->GetEntity() )
			continue;

		float rangeSq = ( friendly->GetAbsOrigin() - me->GetAbsOrigin() ).LengthSqr();
		if ( rangeSq < closestRangeSq )
		{
			closestFriend = friendly;
			closestRangeSq = rangeSq;
		}
	}

	if ( !closestFriend )
		return;

	// avoid unless hindrance returns a definitive "no"
	if ( me->GetIntentionInterface()->IsHindrance( me, closestFriend ) == ANSWER_UNDEFINED )
	{
		me->ReleaseForwardButton();
		me->ReleaseLeftButton();
		me->ReleaseRightButton();
		me->ReleaseBackwardButton();

		Vector away = me->GetAbsOrigin() - closestFriend->GetAbsOrigin();
		if ( away.AsVector2D().IsZero() )
		{
			// stacked on the same spot (e.g. an overflowed spawn point): "away" has no direction, so pick one at random
			const QAngle randomYaw( 0.0f, RandomFloat( 0.0f, 360.0f ), 0.0f );
			AngleVectors( randomYaw, &away );
		}

		me->GetLocomotionInterface()->Approach( me->GetLocomotionInterface()->GetFeet() + away );
	}
}



//-----------------------------------------------------------------------------------------
ActionResult< CNEOBot > CNEOBotTacticalMonitor::WatchForLadders( CNEOBot *me )
{
	// Check if our current path has an approaching ladder segment
	const PathFollower *path = me->GetCurrentPath();
	if ( !path || !path->IsValid() )
	{
		return Continue();
	}

	const Path::Segment *goal = path->GetCurrentGoal();
	if ( !goal || !goal->ladder )
	{
		return Continue();
	}

	// We're approaching a ladder - check distance
	const float ladderApproachRange = CNEOBotLadderApproach::ALIGN_RANGE;
	bool goingUp = (goal->how == GO_LADDER_UP);
	Vector ladderPos = (goal->how == GO_LADDER_UP) 
		? goal->ladder->m_bottom 
		: goal->ladder->m_top;

	// Sometimes we accidentally run into a ladder without expecting to
	if ( me->IsOnLadder() )
	{
		return SuspendFor(
			new CNEOBotLadderClimb( goal->ladder, goingUp ),
			goingUp ? "Encountered ladder up" : "Encountered ladder down" 
		);
	}

	if ( me->GetAbsOrigin().DistToSqr( ladderPos ) < Square(ladderApproachRange) )
	{
		return SuspendFor( 
			new CNEOBotLadderApproach( goal->ladder, goingUp ), 
			goingUp ? "Approaching ladder up" : "Approaching ladder down" 
		);
	}

	return Continue();
}


//-----------------------------------------------------------------------------------------
// A bot in a hurry does not retreat from the tank, so it cloaks in the tank's line of fire and keeps going:
// the tank's motion vision ignores cloaked players under 180 u/s
void CNEOBotTacticalMonitor::CloakPastNpcTurret( CNEOBot *me )
{
	if ( me->m_hCommandingPlayer.Get() )
	{
		return;
	}

	CNavArea *myArea = me->GetLastKnownArea();
	if ( !myArea || !CNEOBotPathReservations()->IsAreaNpcTurretHazard( myArea->GetID(), me ) )
	{
		return;
	}

	me->EnableCloak( 3.0f );

	// An Assault stays under that speed unless it sprints, while a Recon is over it anyway and keeps its pace
	if ( me->IsCloakEnabled() && ( me->GetClass() == NEO_CLASS_ASSAULT ) )
	{
		// the child behaviors moved first this update, so this cancels their run press
		me->ReleaseRunButton();
	}
}

//-----------------------------------------------------------------------------------------
// How often a bot looks for a deployed detpack it can see
static constexpr float ENEMY_DETPACK_CHECK_INTERVAL = 0.5f;
// A detpack is small: a bot notices one only within this range
static constexpr float DETPACK_NOTICE_RANGE = 1000.0f;

//-----------------------------------------------------------------------------------------
// Whether I know the plan behind a detpack: my own, or a teammate's, who would have told me
static bool IsFriendlyDetpack( const CNEOBot *me, CBaseEntity *pDetpack )
{
	const CBaseEntity *pOwner = static_cast< CBaseGrenade* >( pDetpack )->GetThrower();
	if ( !pOwner )
	{
		return false;
	}

	if ( pOwner == me )
	{
		return true;
	}

	return NEORules()->IsTeamplay() && ( pOwner->GetTeamNumber() == me->GetTeamNumber() );
}

//-----------------------------------------------------------------------------------------
// When I see a detpack that is not my team's, mark its blast radius as deadly for my team
void CNEOBotTacticalMonitor::MonitorEnemyDetpack( CNEOBot *me )
{
	if ( !m_enemyDetpackTimer.IsElapsed() )
	{
		return;
	}

	m_enemyDetpackTimer.Start( ENEMY_DETPACK_CHECK_INTERVAL );

	// one entity search every half second, shared by every bot, while no detpack is deployed
	const CUtlVector< DeployedDetpack_t > &detpacks = CNEOBotPathReservations()->GetDeployedDetpacks();
	if ( detpacks.Count() == 0 )
	{
		return;
	}

	const int iTeam = me->GetTeamNumber();
	const CNavArea *myArea = me->GetLastKnownArea();
	for ( int i = 0; i < detpacks.Count(); ++i )
	{
		CBaseEntity *pDetpack = detpacks[i].hDetpack.Get();
		if ( !pDetpack || IsFriendlyDetpack( me, pDetpack ) )
		{
			continue;
		}

		if ( CNEOBotPathReservations()->IsDetpackMarkFresh( pDetpack, iTeam ) )
		{
			continue;
		}

		if ( me->GetAbsOrigin().DistToSqr( pDetpack->GetAbsOrigin() ) > Square( DETPACK_NOTICE_RANGE ) )
		{
			continue;
		}

		// the nav visibility lists rule out most detpacks before any trace
		if ( myArea && detpacks[i].pArea && !myArea->IsPotentiallyVisible( detpacks[i].pArea ) )
		{
			continue;
		}

		if ( me->GetVisionInterface()->IsAbleToSee( pDetpack, IVision::USE_FOV ) )
		{
			CNEOBotPathReservations()->MarkDetpackBlast( pDetpack, iTeam );
		}
	}

	RepathAroundNewDetpackMark( me );
}

//-----------------------------------------------------------------------------------------
// A path computed before my team marked a detpack may run through its blast radius: drop it so my behavior re-paths
void CNEOBotTacticalMonitor::RepathAroundNewDetpackMark( CNEOBot *me )
{
	const int iTeam = me->GetTeamNumber();
	const float flMarkTime = CNEOBotPathReservations()->GetLastDetpackMarkTime( iTeam );
	const PathFollower *path = me->GetCurrentPath();
	if ( ( flMarkTime < 0.0f ) || !path || !path->IsValid() )
	{
		return;
	}

	const float flPathBuiltTime = gpGlobals->curtime - path->GetAge();
	if ( flPathBuiltTime >= flMarkTime )
	{
		return;
	}

	for ( const Path::Segment *seg = path->GetCurrentGoal(); seg; seg = path->NextSegment( seg ) )
	{
		if ( seg->area && CNEOBotPathReservations()->IsAreaDetpackHazard( seg->area->GetID(), iTeam ) )
		{
			// the follower is owned by the active behavior, which recomputes an invalid path on its next update
			const_cast< PathFollower* >( path )->Invalidate();
			return;
		}
	}
}


//-----------------------------------------------------------------------------------------
ActionResult< CNEOBot >	CNEOBotTacticalMonitor::Update( CNEOBot *me, float interval )
{
	if ( neo_bot_force_jump.GetBool() )
	{
		if ( !me->GetLocomotionInterface()->IsClimbingOrJumping() )
		{
			me->GetLocomotionInterface()->Jump();
		}
	}

	CNEO_InfoKOTHZone *zone = NEOKothFindActiveZone();
	const bool holdingZone = NEOKothIsCapturing(me, zone);
	CBaseEntity *dangerousGrenade = CNEOBotRetreatFromGrenade::FindDangerousGrenade( me, !holdingZone );
	if ( dangerousGrenade )
	{
		return SuspendFor( new CNEOBotRetreatFromGrenade( dangerousGrenade, holdingZone ? zone : nullptr ), "Fleeing from grenade!" );
	}

	ActionResult< CNEOBot > result = WatchForLadders( me );
	if ( result.IsRequestingChange() )
	{
		return result;
	}

	if ( CBaseEntity *breakable = CNEOBotPathClearBreakable::GetBreakableInPath( me ) )
	{
		return SuspendFor( new CNEOBotPathClearBreakable( breakable ), "Clearing breakable in path" );
	}

	// before the hazard check below, so a bot reacts to a new mark on this update even when hurrying
	MonitorEnemyDetpack( me );

	const bool bInAHurry = ( me->GetIntentionInterface()->ShouldHurry( me ) == ANSWER_YES );

	if ( !bInAHurry )
	{
		// check if we need to get to cover,
		// but not from the ghost carrier, since RetreatToCover would end at once and the next check would start it again
		const CKnownEntity *threat = me->GetVisionInterface()->GetPrimaryKnownThreat( true );
		QueryResultType shouldRetreat = (holdingZone || IsThreatGhostCarrier( threat )) ? ANSWER_NO : me->GetIntentionInterface()->ShouldRetreat( me );

		if ( shouldRetreat == ANSWER_YES )
		{
			return SuspendFor( new CNEOBotRetreatToCover, "Backing off" );
		}
		else if ( shouldRetreat != ANSWER_NO )
		{
			// retreat if we need to do a full reload
			if ( me->IsDifficulty( CNEOBot::HARD ) || me->IsDifficulty( CNEOBot::EXPERT ) )
			{
				CNEOBaseCombatWeapon *weapon = (CNEOBaseCombatWeapon*) me->GetActiveWeapon();
				if ( weapon && weapon->GetPrimaryAmmoCount() > 0 && me->IsBarrageAndReloadWeapon(weapon))
				{
					if ( weapon->Clip1() <= 1 )
					{
						return SuspendFor( new CNEOBotRetreatToCover, "Moving to cover to reload" );
					}
				}
			}
		}

		// Don't want to interfere with human squad leader's control just to ignore hazards
		// Might be annoying if bots ignored following or waypoints (e.g. smoke sightlines avoidance)
		if ( !holdingZone && !me->m_hCommandingPlayer.Get() && m_hazardCheckTimer.IsElapsed() )
		{
			m_hazardCheckTimer.Start( 0.5f );
			CNavArea *myArea = me->GetLastKnownArea();
			if ( myArea )
			{
				if ( CNEOBotPathReservations()->IsAreaHazardous( myArea->GetID(), me ) )
				{
					return SuspendFor( new CNEOBotRetreatFromHazardArea( ), "Avoiding hazard area" );
				}
			}
		}

		if ( !holdingZone )
		{
			ActionResult< CNEOBot > scavengeResult = ScavengeForPrimaryWeapon( me );
			if ( scavengeResult.IsRequestingChange() )
			{
				return scavengeResult;
			}
		}
	}
	else
	{
		CloakPastNpcTurret( me );
	}

#if 0 // NEO TODO (Adam) search for dropped weapons to resupply ammunition
	bool isAvailable = ( me->GetIntentionInterface()->ShouldHurry( me ) != ANSWER_YES );

	// collect ammo and health kits, unless we're in a big hurry
	if ( isAvailable )
	{
		if ( m_maintainTimer.IsElapsed() )
		{
			m_maintainTimer.Start( RandomFloat( 0.3f, 0.5f ) );

			if ( me->IsAmmoLow() && CNEOBotGetAmmo::IsPossible( me ) )
			{
				return SuspendFor( new CNEOBotGetAmmo, "Grabbing nearby ammo" );
			}
		}
	}
#endif

	ActionResult< CNEOBot > detpackResult = MonitorArmedDetpack( me );
	if ( detpackResult.IsRequestingChange() )
	{
		return detpackResult;
	}

	if ( !holdingZone && !(me->m_nButtons & (IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT | IN_USE)) )
	{
		AvoidBumpingFriends( me );
	}

	const CKnownEntity *threat = me->GetVisionInterface()->GetPrimaryKnownThreat();
	if ( !threat )
	{
		me->ReloadIfLowClip();
	}

	me->UpdateDelayedThreatNotices();

	return Continue();
}


//-----------------------------------------------------------------------------------------
ActionResult< CNEOBot > CNEOBotTacticalMonitor::ScavengeForPrimaryWeapon( CNEOBot *me )
{
	if ( !m_maintainTimer.IsElapsed() )
	{
		return Continue();
	}

	// Avoid swapping weapon in the middle of a fight
	if ( me->GetTimeSinceWeaponFired() < 3.0f )
	{
		return Continue();
	}

	CBaseCombatWeapon *pPrimary = me->Weapon_GetSlot( 0 );
	const bool bHasPrimaryAmmo = ( pPrimary != nullptr && pPrimary->HasAnyAmmo() );
	const float flDelay = bHasPrimaryAmmo ? neo_bot_scavenge_upgrade_delay.GetFloat() : 1.0f;
	m_maintainTimer.Start( flDelay );
	
	CBaseEntity *pNearestWeapon = FindNearestPrimaryWeapon( me, false, m_pIgnoredWeapons.get() );
	if ( pNearestWeapon )
	{
		return SuspendFor( new CNEOBotSeekWeapon( pNearestWeapon, m_pIgnoredWeapons.get() ), "Scavenging for a new primary weapon" );
	}

	return Continue();
}


//-----------------------------------------------------------------------------------------
EventDesiredResult< CNEOBot > CNEOBotTacticalMonitor::OnOtherKilled( CNEOBot *me, CBaseCombatCharacter *victim, const CTakeDamageInfo &info )
{
	return TryContinue();
}


//-----------------------------------------------------------------------------------------
EventDesiredResult< CNEOBot > CNEOBotTacticalMonitor::OnNavAreaChanged( CNEOBot *me, CNavArea *newArea, CNavArea *oldArea )
{
	return TryContinue();
}

//-----------------------------------------------------------------------------------------
EventDesiredResult< CNEOBot > CNEOBotTacticalMonitor::OnCommandString( CNEOBot *me, const char *command )
{
	if ( FStrEq( command, "despawn" ) )
	{
		return TrySuspendFor( new CNEODespawn(), RESULT_CRITICAL, "Received command to go to de-spawn" );
	}

	return TryContinue();
}
