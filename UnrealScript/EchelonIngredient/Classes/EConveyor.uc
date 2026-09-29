 class EConveyor extends EGamePlayObject
	 native
	 placeable;

// Cache structure
struct native  PREV_TRI_CACHE 
{
	var int iTri;
	var int iPrev;
};

const					PREV_TRIANGLE_CACHE_SIZE = 4;

var()   float			fSpeed; 	 
var()	NavMeshActor	AssociatedNavMesh;
var()   int				iNbBoxesToSpawn;
var()	float			SpawnDelay;
var		int				iCacheIndex;
var()	class<Actor>	SpawnClass;
var		PREV_TRI_CACHE	iPrevTriCache[PREV_TRIANGLE_CACHE_SIZE];
var		float			fInitTime; 
var		int				iNbSpawned;
var()   bool			bCeilingSystem;
var		bool			bInitialized;
var()   bool            bMovePawns;
var()	Array<Actor>    InitialObjects;
var()   array<StaticMeshActor>   OnMeshes;
var()   array<StaticMeshActor>   OffMeshes;

cpptext
{
	virtual void	PostLoad();
    virtual UBOOL   Tick( FLOAT DeltaTime, enum ELevelTick TickType );
    virtual void    SetPower( UBOOL bOn, APawn *pawnInstigator );
            UBOOL   GetPreviousTriangle(INT iCurrentTriangle, INT* piPrevTri);
            UBOOL   GetNextTriangle(INT iCurrentTriangle, INT* piNextTri);
            UBOOL   GetPreviousTriangleLinear(INT iCurrentTriangle, INT* piPrevTri);										
            UBOOL   GetSpeedDirection(FVector* poLocation, FVector* poSpeed, FVector* poRotation);
            UBOOL   FindPrevCache(INT iTri, INT* piResult);
            UBOOL   AddPrevCache(INT iTri, INT iResult);
            UBOOL   CheckAndSpawnBox();
            UBOOL   InitialSetup();
            UBOOL   AttachActor(AActor* poActor);
            UBOOL   IsInCircularPart(INT iTri, UBOOL* pbResult);
}

//-------------------------------------[Matthew Clarke - 20 jan 2004]-----
// Function : PostBeginPlay
// 
// Description : -
//------------------------------------------------------------------------
function PostBeginPlay()
{
	Super.PostBeginPlay();

	// Init Cache
	for(iCacheIndex = 0; iCacheIndex < PREV_TRIANGLE_CACHE_SIZE; iCacheIndex++)
	{
		iPrevTriCache[iCacheIndex].iTri = INVALID_TRIANGLE;
		iPrevTriCache[iCacheIndex].iPrev = INVALID_TRIANGLE;
	}

	bInitialized = false;

	// Reset to 0; important
	iCacheIndex = 0;

	if(AssociatedNavMesh == None)
	{
		return;
	}

	fInitTime = Level.TimeSeconds;
}

//------------------------------------[Matthew Clarke - 25 june 2004]-----
// Function : ToggleMeshes
// 
// Description : -
//------------------------------------------------------------------------
function ToggleMeshes(bool bShowOnMeshes)
{
    local int i;

    for(i = 0; i < OnMeshes.Length; i++)
    {
        if(OnMeshes[i] != None)
        {
            OnMeshes[i].bHidden = !bShowOnMeshes; 
        }
    }

    for(i = 0; i < OffMeshes.Length; i++)
    {
        if(OffMeshes[i] != None)
        {
            OffMeshes[i].bHidden = bShowOnMeshes; 
        }
    }
}

auto state() s_On
{
    function BeginState()
    {
        Super.BeginState();

        ToggleMeshes(true);
    }

    function Trigger( actor Other, pawn EventInstigator, optional Name EventID )
    {
        GotoState('s_Off');
    }
}

state() s_Off
{
    function BeginState()
    {
        Super.BeginState();

        ToggleMeshes(false);
    }

    function Trigger( actor Other, pawn EventInstigator, optional Name EventID )
    {
        GotoState('s_On');
    }
}

defaultproperties
{
    bMovePawns=true
    bDamageable=false
    bIgnoreStasis=true
}