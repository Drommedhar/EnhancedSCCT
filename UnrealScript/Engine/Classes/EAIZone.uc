class EAIZone extends Actor
	native
	placeable;

#exec Texture Import File=..\Engine\Textures\ic_AI.pcx Name=EAIZone_Pic Mips=Off MASKED=1 NOCONSOLE

// Alert level const's
const AL_NO_ALERT		= -1;
const AL_FIRST_ALERT	= 0;
const AL_SECOND_ALERT	= 1;
const AL_THIRD_ALERT	= 2;
const AL_BASE_ALERT		= 3;
const AL_ALERT_MAX		= 4;

struct native sAlertSet
{
	var()	array<sDefaultBehavior>	NewBehaviors;
	var()	array<Actor>			SecurityDevices;
	var()	array<Name>				DynEvents;
	var()	name					PatternID;
	var()	name					JumpLabel;
};

var()	array<Pawn>			Members;
var()	bool				bEnabled;
var()	bool				bEnableAtStart;
var()	array<EAIVolume>	Portals;
var()	array<EAIZone>		AdjacentZones;
var()	name				EnterPatternID;
var()	name				EnterJumpLabel;
var()	name				ExitPatternID;
var()	name				ExitJumpLabel;
var()	sAlertSet			AlertLayout[ALERTLEVELS];
var()	array<Actor>		AlarmTriggerDev;
var()	array<Actor>		AlarmEmergencyDev;
var()	array<INT>			BackupGroups;
var()	array<Pawn>			Players;

var()	array<NavigationPoint>	StartPoints;

var()   bool				bStagePending;
var()	bool				bZoneIsInAlarm;
var()	bool				bCanTriggerAlarm;
var()	int					CurrentAlertLevel;
var()	int					PatternTriggeringAlertLevel;
var()	int					PendingStage;
var()	int					NbOfAlarms;
var()	float				StartAlarmTime;
var()	float				ShutdownTime;
var		bool				m_bHelmetPending;

native(2261) final function EnableZone(bool bEnabled, Pawn Player);
native(2264) final function StartAlarm(optional Pawn Starter, optional Vector Loc, optional bool bForceAlarm, optional Actor InstigatorActor);

function Trigger( actor Other, pawn EventInstigator, optional Name EventID )
{
	Super.Trigger(Other, EventInstigator, EventID);

	if( EventID == 'DisableAlarmSystem' && Level != None )
	{
		Level.bAlarmSystemIsDisable = true;
	}
}

cpptext
{
#ifndef RETAIL
	virtual void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif

	UBOOL			Tick( FLOAT DeltaTime, enum ELevelTick TickType );
	virtual void	Spawned();
	virtual void	PostLoad();
	virtual void	PostScriptDestroyed();
	virtual void	PostBeginPlay();

	void	RemoveReferences(AActor* DeletedActor);
	void	RemoveReferences(FName DeletedName);
	void	RemoveSubNavMeshReferences(ANavMeshActor* NavMeshActor, FName SubNavMeshID);
	void	StartAlarm(UBOOL bCallFromZone=false,APawn* Starter=NULL, FVector _Loc=FVector::FVector0, UBOOL bForceAlarm=false, AActor* InstigatorActor=NULL);
	void	EnableZone(UBOOL _bEnabled, APawn* Player);
	UBOOL	ZoneIsInAlarm();
	void	UpdateAlertStages();
	UBOOL	PlayerIsInTheZone(APawn* Player);
	void	SwitchMember(AActor* MbrToSwitch, AActor* MbrToSwitchWith);
	UBOOL	NotAllMembersDeadOrUnconscious();
}

defaultproperties
{
    CurrentAlertLevel=-1
    PatternTriggeringAlertLevel=-1
    ShutdownTime=30.0000000
    bHidden=true
    bIgnoreStasis=true
    Texture=Texture'Engine.EAIZone_Pic'
}