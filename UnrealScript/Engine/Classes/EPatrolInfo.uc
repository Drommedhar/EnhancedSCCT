//=============================================================================
//	EPatrolInfo
//
//	Info class for Patrol Points (referenced by NavigationPoints)
//
//=============================================================================


class EPatrolInfo extends Object
	native;


struct native SubPath
{
    var()               int                     Percent;
    var()               int                     Resolution;
    var()		        int						n;
    var()		        int						t;
    var()               Array<Vector>           ControlPoints;
    var()   transient   Array<Vector>           SplinePoints;
};


var() EInfoPoint	Point;

var() float		SleepTime;				// WHEN REACHED : how long we will pause at this waypoint (seconds)
var() int		AnimPercent;			// Percentage of playing the animation
var() float		RandomStopPercentage;	// WHEN REACHED : how likely [0..1] we are to stop at this  point
var() Actor		WaitFocus;				// WHEN REACHED : tag of object to use as focus
var() Name		PatternName;
var() Name		JumpLabel;

var() Actor		MoveFocus;				// WHILE MOVING TO : tag of object to use as focus

var() bool		bSelectRandomly;		// Instead of going through all anims, just pick one and play it once
var() Name		Anim[5];				// WHEN REACHED : animation to play
var() int		Cycle[5];				// # of times to play animation

var() bool		bNoStop;

var() MoveFlags	MoveFlag;		
var() MoveFlags	WaitFlag;
var() float		WalkSpeedRatio;			//value from 0.0 to 1.0

var() SubPath	SubPaths[3];

defaultproperties
{
    WalkSpeedRatio=0.6000000
}