class ESearchManager extends Object
    native;

struct native SetA
{
	var int		iIdx;
	var int		iBorderIdx[2];
	var float	FlyDist;
	var float	WalkDist;
	var vector	vClosestLoc;
	var bool	bVisionCheck;
};


var EAIController		AI;							// pointer to Owner AI
var Array<EInfoPoint>	SearchPointList;			// current list of potentially valid search points
 
var Array<SetA>			SelectedTriangles;			// Triangles we already step on (for current search)
var Array<SetA>			VisionFailed;
var Array<SetA>			VisionSucceed;
var Array<SetA>			SortedFlyDist;
						
var Array<Vector>		LastMoveLocations;

var int					CurrentStep;
var int					CurrentIndex;
var int					UnderIdx;
var int					NearestIdx;
var vector				UnderLoc;
var vector				NearestLoc;
var float				NearestDist;
var float				UnderDist;
var float				EnemyWalkDist;
var	int					EnemyTriIdx;
var bool				bReachable;
var bool				bDebugMode;					// when true, show debug information
var	vector				LastSearchLocation;			// used by pattern to check search location reachability
var vector				LastNormal;
var vector				EnemyLocation;
var bool				bOutOfNavmesh;


//Secondary search points
var bool				bFirstTime;
var bool				bDirSearch;
var vector				SearchDirection;

cpptext
{
	void	Update();
	void	BuildSearchPointList(const FVector& StartPoint);
	void	BuildSearchPointList(const FVector& StartPoint, const FVector& Direction);
	void	ShowDebug(UBOOL bShowDebug);

	void	InitManager(AEAIController* _AI);
	void	InitSearchState();
	void	InitSecondarySearchState();
	void	InitSearchRequest();
	INT		ReachableSearch(FVector& SearchLocation,AActor* Instigator, FVector& MoveLocation);
	INT		UnReachableSearch(FVector& SearchLocation,AActor* Instigator, FVector& MoveLocation);
	INT		UpdateSearch(FVector& SearchLocation,FVector& Normal,AActor* Instigator, FVector& MoveLocation);
	INT		GetPrimarySearchPoint(FVector& SearchLocation, FVector& Normal,AActor* Instigator, FVector& MoveLocation);
	INT		GetSecondarySearchPoint(FVector& MoveLocation, FVector& Direction, AEInfoPoint** infopoint);
	void	UpdateSearchPoints(FVector CurrentPosition);
	void	ApplySearchAccuracy(FVector &Dest, FLOAT &CurrentDist, TArray<FVector>& PathVect);

	void	CheckRedundancy();
	UBOOL	CheckCircularPattern();
}


