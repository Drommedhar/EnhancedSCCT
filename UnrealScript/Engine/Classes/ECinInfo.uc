//=============================================================================
//	ECinInfo
//
//	Info class for Cinematics
//
//=============================================================================


class ECinInfo extends Object
	native;

struct native CamNode
{
	var()	INT	  	BSplineIndex;
	var() FLOAT		FOV;
	var()	FLOAT		SleepTime;
	var()	FLOAT		Velocity;
	var()	Rotator	Direction;
	var() Actor		FollowActor;
	var() BOOL		FollowBSpline;
	var()	Name		PatternID;
	var()	Name		JumpLabel;
	var() FLOAT		DistToPrevCamNode;
};

struct native Play
{
	var()	BSpline BS;
	var() INT			CamNodeIdx;
	var() CamNode NextCamNode;
	var() CamNode CurrCamNode;	
	var() FLOAT		DistDoneBetweenCamNodes;
	var() INT			NextPtIdx;
	var()	INT			CurrPtIdx;
	var() Vector  CurrPtLocation;
	var() Vector  NextPtLocation;
	var() Vector  DirToNextPt;
	var() FLOAT		DistToNextPt;
	var() FLOAT		DistDoneBetweenSplinePoints;
	var() FLOAT		ElapseSleepTime;
	var() BOOL		Initialized;
	var()	BOOL		WeHaveSlept;
};

var() CinData Array<CamNode> CamNodes;

var() Play					 CinPlay;

var() CinData	EInfoPoint		 CinStartPoint;
var() CinData	EInfoPoint		 CinEndPoint;

var() CinData	INT				 ResAttFact;
var() CinData	INT				 Resolution;
var() CinData	INT				 n;
var() CinData	INT				 t;
var() INT						 SelectedCamNode;
var() CinData	Array<Vector>	 ControlPoints;
var() CinData	Array<Vector>	 SplinePoints;

