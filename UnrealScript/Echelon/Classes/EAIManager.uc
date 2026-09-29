class EAIManager extends actor
    native;

struct native CoverZone
{

	var int			IdxA1;  //Summit 1 of Edge A (StartA)
	var int			IdxA2;  //Summit 2 of Edge A
	var int			CNormA; //Corner normal A
	var int			IdxB1;  //Summit 1 of Edge B (StartB)
	var int			IdxB2;  //Summit 2 of Edge B
	var Vector		StartA; //Critical Corner A
	var Vector		StartB; //Critical Corner B
	var int			CNormB; //Corner normal B
	var Vector		DirA;   //Vector Between Hostile source and Corner A
	var Vector		DirB;	//Vector Between Hostile source and Corner B
	var Vector		NormA;  //Vector to indicate safe zone (Combine with DirA)
	var Vector		NormB;	//Vector to indicate safe zone (Combine with DirB)
	var Vector		Near;   //Normal to check the near plan
	var vector		RealNormA;
	var vector		RealNormB;
	var int			bNormalA;
	var int			bNormalB;
	var int			infoB;
	var int			infoA;
	var array<INT>	AllVertexIdx; //All vertex index of the subcontour
};

//by NavMesh
struct native InfoSet
{
	var ENavMesh			Nav;
	var Name				SubNavMesh;
	var array<CoverZone>	CoverZones;
};


struct native CoverInfo
{
	var Actor				ActorRef;
	var float				Radius;
	var float				FOV;
	var int					LastProcessFrame;
	var bool				bOnlyCoverZones;
	var bool				bAreSoldiers;
	var array<InfoSet>		InfoSets;
	var array<Vector>		CoverPoints;	
	var array<EPattern>		Users;
	var array<INT>			CoverTriangles;
};

struct native SDistCont
{
	var EAIController	C;
	var float			fDist;
};


struct native TriSet
{
	var	int		iIndex;
	var float	fDist;
};

struct native VisPoint
{
	var	int		iIndex;
	var vector	SourceLoc;
	var float	LastTime;
};

struct native VisSet
{
	var ENavMesh			Nav;
	var array<VisPoint>		Points;
	var int					iCurrentTriangle;
	var vector				RefLoc;
	var bool				bPair;
};

struct native Enemy
{
	var EPawn					EnemyPawn;
	var vector					NPCLastKnownLocation;
	var float					NPCLastKnownTimeUpdate;
	var EPawn					FinalApproachNPC;
	var	vector					FinalOrigin;
	var array<INT>				DeductionSegments;
	var vector					DeductionBaseLocation;
	var EAIZone					LastSeenZone;
	var int						iChoke;
	var int						iCurrentNavMesh;
	var int						iCurrentAIZone;
	var array<VisSet>			VisSets;
};


var array<CoverInfo>    CoverInfos;
var INT                 CoverInfoIdx;
var actor               CurrentCoverActor;

var int					iCurrentEnemy;


var array<NavMeshActor>     NavMeshes;
var array<EAIEvent>         EventList;
var array<EAIEvent>         InternList;
var array<ELight>           ShadowDetectLights;
var	EBarkManager            BarkManager;
var EChangedActorManager    ChangedActorManager;
var ESRAManager             SRAManager;
var EHollywoodManager       HollywoodManager;
var EPawn					GrenadeThrower;
var float					LastTimeFragGrenadeThrown;

var bool                    bFindCoverPathLocked; //only one npc can find cover
var EPawn                   FindCornerLocked;
var	EPawn                   FindCoverLocked;

var Enemy                   Enemies[2];
var EPawn                   CombatSlots[2]; //only 2 NPCs firing at the same time

var array<AIEventType>		BroadCastEvents;
var int						NPCReactingToGrenade;
var int						ExplosionReactIdx;

struct native sAllContours
{
	var array<INT> ContourIndexes;
};
var array< sAllContours >	AllContours;

struct native sAICtrlAndGTicks
{
	var EAIController	pEAICtrl;
	var int				iGTicks;
};
var array< sAICtrlAndGTicks >	AICtrlNavigationList;
var array< sAICtrlAndGTicks >	AICtrlStrategyList;
var array< sAICtrlAndGTicks >	AICtrlSearchList;
var array< sAICtrlAndGTicks >	AICtrlPatternTickList;
var array< sAICtrlAndGTicks >	AICtrlVisionList;
var array< sAICtrlAndGTicks >	AICtrlAwarenessList;
var array< sAICtrlAndGTicks >	AICtrlFindCornerList;


var int							PathRequestCounter;
var int							m_iCurrentGoalIDNumber;

//Stack Behavior
var int			BehaviorID;

native(1400) final function AIEventCallBack(EAIController Instigator, EAIEvent Event);
native(1577) final function SubscribeToChangedActorManager(actor user, optional eScannedActorType type, optional bool	bTestLuminosity);
native(1578) final function UnSubscribeToChangedActorManager(actor user);
native(3459) final function RemoveFromAllUsersAcknowledgeList(actor exChangedActor);
native(2303) final function SubscribeToSRAManager(ESRA poSRA);
native(2304) final function UnSubscribeToSRAManager(ESRA poSRA);
native(2316) final function SubscribeActorToHWManager(EAIController poHWActor);
native(2317) final function SubscribeObjectToHWManager(EGameplayObject poGO);
native(2318) final function UnSubscribeActorToHWManager(EAIController poHWActor);
native(2319) final function UnSubscribeObjectToHWManager(EGameplayObject poGO);
native(1810) final function SetEnemy(EPawn enemyPawn);
native(1811) final function EPawn GetFinalApproachNPC(Pawn Enemy);
native(1812) final function vector GetNPCLastKnownLoc(Pawn Enemy);
native(1813) final function float GetNPCLastKnownTimeUpdate(Pawn Enemy);
native(1814) final function EAIZone GetNPCLastZone(Pawn Enemy);
native(1815) final function DoSomethingIfAnotherNPCIsOnTheSameEvent(EAIController aAEAIController);


function PostBeginPlay()
{
    // BarkManager 
    BarkManager                 = new class'EBarkManager';
    BarkManager.Level           = Level;

    // ChangedActorManager
    ChangedActorManager         = Spawn(class'EChangedActorManager', Level);
    ChangedActorManager.Init();

    // Side Routine Actions (SRAs) Manager
    SRAManager					= new class'ESRAManager';
    SRAManager.LevelRef			= Level;

    // HollywoodManager (missing-bullet manager)
    HollywoodManager            = new class'EHollywoodManager';
    HollywoodManager.LevelRef   = Level;

    //reset enemies
    Enemies[0].EnemyPawn=None;
    Enemies[1].EnemyPawn=None;

}

defaultproperties
{
    BroadCastEvents(0)=AI_HEAR_GRENADE
    BroadCastEvents(1)=AI_HEAR_EXPLOSION
    BroadCastEvents(2)=AI_HEAR_ALARM
    bHidden=True
    bIgnoreStasis=True
}
