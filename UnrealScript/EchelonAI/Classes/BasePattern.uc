///////////////////////////////////////////////////////////////////////////////////////
//BasePattern.uc
class BasePattern extends EPattern
	native;


var int			CurrentStep;
var float		Stress_LastEventTime;
var int			iNbConsecutiveOrganicEvent;
var array<vector> OrganicEventLocations;

native(2178) final function EAIEvent AIEventStressFilter(EAIEvent Event);

event bool IsSuspicious() { return (Stress_ReactionStep >= S_NormalA && Stress_ReactionStep <= S_Repetition ); }

//------------------------------------[Matthew Clarke - 17 June 2004]-----
// Function :       EventCallBack
// 
// Description :    Main Pattern Callback
//------------------------------------------------------------------------
event EventCallBack(EAIEvent Event,Actor TriggerActor)
{
    plog("BasePattern.uc EventCallBack Event.EventType = "$GetAIEventString(Event.EventType));

	Event.bOrganic = IsEventOrganic(Event);
	Event.bFollowSearch= Event.bOrganic;
	NewEvent = AIEventStressFilter(Event);
	
    switch(NewEvent.EventType)
    {
    case AI_CASUAL_EVENT:				EventJump('CASUAL_EVENT');				Break;
    case AI_HEAR_QUIET_FOOTSTEP:		EventJump('HEAR_QUIET_FOOTSTEP');		Break;
    case AI_SEE_ENEMY_BARELY:			EventJump('SEE_ENEMY_BARELY');			Break;
    case AI_SEE_ENEMY_SHADOW:			EventJump('SEE_ENEMY_SHADOW');			Break;
	case AI_SEE_ENEMY_MIRROR:			EventJump('SEE_ENEMY_MIRROR');			Break;
    case AI_CHANGED_DOOR_BROKEN:		EventJump('CHANGED_DOOR_BROKEN');		Break;
	case AI_CHANGED_DOOR_OPENING:		EventJump('CHANGED_DOOR_OPENING');		Break;
    case AI_CHANGED_MALFUNCTIONING:		EventJump('CHANGED_MALFUNCTIONING');	Break;
	case AI_JAMMED_CAMERA:				EventJump('JAMMED_CAMERA');				Break;
	case AI_HEAR_DISFUNCTION:			EventJump('HEAR_DISFUNCTION');			Break;
	case AI_CHANGED_DOOR_OPENED:		EventJump('CHANGED_DOOR_OPENED');		Break;
	case AI_CHANGED_FOG:				EventJump('CHANGED_FOG');				Break;
    case AI_HEAR_DOOR:					EventJump('HEAR_DOOR');					Break;
    case AI_HEAR_OBJECT:				EventJump('HEAR_OBJECT');				Break;
	case AI_HEAR_GAZ:					EventJump('HEAR_GAZ');					Break;
	case AI_HEAR_ALARM:					EventJump('HEAR_ALARM');				Break;
	case AI_CHANGED_OBJECT:				EventJump('CHANGED_OBJECT');			Break;
	case AI_CHANGED_DEVICE_ON:			EventJump('CHANGED_DEVICE_ON');			Break;
	case AI_CHANGED_DEVICE_OFF:			EventJump('CHANGED_DEVICE_OFF');		Break;
	case AI_CHANGED_DEVICE_HACKED:		EventJump('CHANGED_DEVICE_HACKED');		Break;
	case AI_CHANGED_TURRET:				EventJump('CHANGED_TURRET');			Break;
    case AI_CHANGED_LIGHT_OUT:			EventJump('CHANGED_LIGHT_OUT');			Break;
    case AI_CHANGED_LIGHT_SWITCHED:		EventJump('CHANGED_LIGHT_SWITCHED');	Break;
	case AI_CHANGED_STICKY_CAMERA:		EventJump('CHANGED_STICKY_CAMERA');		Break;
	case AI_CHANGED_MATERIAL_CUT:		EventJump('CHANGED_MATERIAL_CUT');		Break;
	case AI_HEAR_WHISTLE:				EventJump('HEAR_WHISTLE');				Break;
    case AI_HEAR_HEAVY_FOOTSTEP:		EventJump('HEAR_HEAVY_FOOTSTEP');		Break;
    case AI_SEE_ENEMY_PARTIALLY:		EventJump('SEE_ENEMY_PARTIALLY');		Break;
    case AI_CHANGED_BROKEN_OBJECT:		EventJump('CHANGED_BROKEN_OBJECT'); 	Break;
	case AI_CHANGED_BROKEN_CAMERA:		EventJump('CHANGED_BROKEN_CAMERA'); 	Break;
    case AI_SPRINKLER_ON:		        EventJump('SPRINKLER_ON');				Break;
    case AI_CHANGED_FLYING_OBJECT:		EventJump('CHANGED_FLYING_OBJECT'); 	Break;
    case AI_CHANGED_UNCONSCIOUS:		EventJump('CHANGED_UNCONSCIOUS');		Break;
    case AI_SEE_ENEMY_MOSTLY:			EventJump('SEE_ENEMY_MOSTLY');			Break;
	case AI_HIT_BY_OBJECT:				EventJump('HIT_BY_OBJECT');				Break;
    case AI_CHANGED_WALLMINE:			EventJump('CHANGED_WALLMINE');			Break;
    case AI_CHANGED_DEAD:				EventJump('CHANGED_DEAD');				Break;
    case AI_HEAR_EXPLOSION:				EventJump('HEAR_EXPLOSION');			Break;
    case AI_HEAR_SCREAM:				EventJump('HEAR_SCREAM');				Break;
    case AI_HEAR_GUNFIRE:				EventJump('HEAR_GUNFIRE');				Break;
	case AI_HEAR_FRIENDLY_GUNFIRE:		EventJump('HEAR_FRIENDLY_GUNFIRE');		Break;
    case AI_ALARM:						EventJump('ALARM');						Break;
    case AI_SHOT_JUST_MISSED:			EventJump('SHOT_JUST_MISSED');			Break;
    case AI_HEAR_WHISPER:				EventJump('HEAR_WHISPER');				Break;
    case AI_HEAR_RICOCHET:				EventJump('HEAR_RICOCHET');				Break;
    case AI_SEE_ENEMY_ALERT:			EventJump('SEE_ENEMY_ALERT');			Break;
    case AI_SEE_ENEMY_SURPRISED:		EventJump('SEE_ENEMY_SURPRISED');		Break;
    case AI_CHANGED_GRENADE:			EventJump('CHANGED_GRENADE');			Break;
	case AI_HEAR_GRENADE:				EventJump('HEAR_GRENADE');				Break;
    case AI_STRESSLEVEL_CHANGED:		EventJump('STRESSLEVEL_CHANGED');		Break;
    case AI_TAKE_DAMAGE:				EventJump('TAKE_DAMAGE');				Break;
    case AI_LOST_ENEMY:					EventJump('LOST_ENEMY');				Break;
    case AI_NEED_RELOAD:				EventJump('NEED_RELOAD');				Break;
    case AI_OUT_OF_SIGHT:				EventJump('OUT_OF_SIGHT');				Break;
    case AI_BACKUP_ATTACK:				EventJump('BACKUP_ATTACK');				Break;
    case AI_SHOT_BLOCKED:				EventJump('SHOT_BLOCKED');				Break;
    case AI_PATH_BLOCKED:				EventJump('PATH_BLOCKED');				Break;
    case AI_GET_DOWN:					EventJump('GET_DOWN');					Break;
    case AI_REQUEST_FINALA:				EventJump('REQUEST_FINALA');			Break;
    case AI_JOIN_FINAL:					EventJump('JOIN_FINAL');				Break;
    case AI_STOP_FINAL:					EventJump('STOP_FINAL');				Break;
    case AI_ENEMY_DEAD:					EventJump('ENEMY_DEAD');				Break;
    case AI_STOP_ATTACK:				EventJump('STOP_ATTACK');				Break;
    case AI_BACKUP_SEARCH:				EventJump('BACKUP_SEARCH');				Break;
    case AI_PANEL_TOUCHED:				EventJump('PANEL_TOUCHED');				Break;
    case AI_ENEMY_CHANGED:				EventJump('ENEMY_CHANGED');				Break;
    case AI_COOP_DEAD:					EventJump('COOP_DEAD');					Break;
    case AI_HEAR_LITTLE_VOICE:			EventJump('HEAR_LITTLE_VOICE');			Break;
    case AI_HEAR_VOICE:					EventJump('HEAR_VOICE');				Break;
    case AI_HEAR_SHOUT:					EventJump('HEAR_SHOUT');				Break;
    case AI_SEE_OTHER_ENEMY:			EventJump('SEE_OTHER_ENEMY');			Break;
    case AI_HEAR_OTHER_ENEMY:			EventJump('HEAR_OTHER_ENEMY');			Break;
    case AI_TAKE_DAMAGE_OTHER_ENEMY:    EventJump('TAKE_DAMAGE_OTHER_ENEMY');	Break;
    case AI_DESTINATION_OCCUPIED:		EventJump('DESTINATION_OCCUPIED');		Break;
    case AI_SWITCH_ALARM:				EventJump('SWITCH_ALARM');				Break;
    case AI_HIT_ENEMY:					EventJump('HIT_ENEMY');					Break;
    case AI_INTERRUPTED_CONV:			EventJump('INTERRUPTED_CONV');			Break;
	case AI_NAVMESH_CHANGED:			EventJump('NAVMESH_CHANGED');			Break;
    case AI_ACKNOWLEDGE:				EventJump('ACKNOWLEDGE');				Break;
    case AI_FOUND_DEAD_BODY:			EventJump('FOUND_DEAD_BODY');			Break;
	case AI_CHANGED_ENEMY_DEAD:			EventJump('CHANGED_ENEMY_DEAD');		Break;
    case AI_FOLLOWER_READY:				EventJump('FOLLOWER_READY');			Break;
    case AI_LEADER_CHANGED_EVENT:		EventJump('LEADER_CHANGED_EVENT');		Break;
    case AI_FOLLOWER_REACT:				EventJump('FOLLOWER_REACT');			Break;
    case AI_STOP_FOLLOW:				EventJump('STOP_FOLLOW');				Break;
    case AI_HELP_REQUEST:				EventJump('HELP_REQUEST');				Break;
    case AI_INCOMING_PAWN:				EventJump('INCOMING_PAWN');				Break;
    case AI_GO_STATE_DOOR:				EventJump('GO_STATE_DOOR');				Break;
    case AI_GO_OUT_STATE_DOOR:			EventJump('GO_OUT_STATE_DOOR');			Break;
    case AI_LEADER_DOOR_START:			EventJump('LEADER_DOOR_START');			Break;
    case AI_LEADER_DOOR_END:			EventJump('LEADER_DOOR_END');			Break;
    case AI_CANDLE_OUT:					EventJump('CANDLE_OUT');				Break;
    case AI_GO_STATE_FOLLOWER:			EventJump('GO_STATE_FOLLOWER');			Break;
    case AI_GO_STATE_FOLLOWER_FROMSCRIPTEDPATTERN:			EventJump('GO_STATE_FOLLOWER_FROMSCRIPTEDPATTERN');			Break;
    case AI_GRABBED:					EventJump('GRABBED');					Break;
    case AI_SPRINKLER_WET:				EventJump('SPRINKLER_WET');				Break;
    case AI_RAIN_WET:					EventJump('RAIN_WET');					Break;
	case AI_GO_STATE_PROVIDE_HELP:		EventJump('GO_STATE_PROVIDE_HELP');		Break;
	case AI_HEAR_BIG_SHATTER:			EventJump('HEAR_BIG_SHATTER');			Break;
	case AI_HEAR_SMALL_SHATTER:			EventJump('HEAR_SMALL_SHATTER');		Break;
	case AI_NPC_GRABBED:				EventJump('NPC_GRABBED');				Break;
	case AI_HAND_SIGNAL_OVER:			EventJump('HAND_SIGNAL_OVER');			Break;
	case AI_WAIT_FOLLOWER:				EventJump('WAIT_FOLLOWER');				Break;
	case AI_GET_OUT_LADDER_RADIUS:		EventJump('GET_OUT_LADDER_RADIUS');		Break;
	case AI_SEE_SEARCHING_FRIEND:		EventJump('SEE_SEARCHING_FRIEND');		Break;
	case AI_SEE_SMOKE:					EventJump('SEE_SMOKE');					Break;
	case AI_RECOVER_FROM_STUNNED:		EventJump('RECOVER_FROM_STUNNED');      Break;
	case AI_REQUEST_SWITCH_BRAIN:		EventJump('REQUEST_SWITCH_BRAIN');		Break;
	case AI_STEP_BACK:					EventJump('STEP_BACK');					Break;
	case AI_REACHED_ALARMCALL:			EventJump('REACHED_ALARMCALL');			Break;
    }
}

defaultproperties
{
    Stress_LastEventTime=-5.0000000
}