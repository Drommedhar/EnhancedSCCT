class WindEmitter extends Actor
		native
		placeable;
		

enum EWindEvent
{
    Wind_Start,
    Wind_End,
    Wind_Tick
};

// weather based properties
struct native WindWeatherProp
{
    var() name              windWeatherName;
    var() float             accel;
    var() float             decel;
    var() float             duration;
    var() float             interval;
    var() float             speed;
    var() float             dirTurbulence;
    var() Sound             oneShotSound;
};

// common
var() int                       currentPropIdx;
var() array<WindWeatherProp>    weatherPropArray;
var() array<Actor>              affectee;


// in-game vars

var float               curAccel;
var LinInterpol         accelInterpol;
var float               curDecel;
var LinInterpol         decelInterpol;

var notextexport int    state;
var float     curSpeed;
var vector    velocity;
var float     elapsed;
var float     curMaxSpeed;
var float     curDuration;
var float     curInterval;
var vector    noisedVelocity;
var vector    noisedDirection;
var float     noiseSeed;

function SwitchIt( bool bOn )
{
	if( bOn )
	{
		weatherPropArray[0].duration = 1;
		weatherPropArray[0].interval = 0;
	}
	else
	{
		weatherPropArray[0].duration = 0;
		weatherPropArray[0].interval = 1;
	}
}

function Trigger( Actor Other, Pawn EventInstigator, optional Name EventID )
{
	Super.Trigger(Other, EventInstigator, EventID);
	switch( EventID )
	{
	case 'Activate':
		SwitchIt(true);
		break;
	case 'Deactivate':
		SwitchIt(false);
		break;
	case 'Toggle':
	default:
		SwitchIt(weatherPropArray[0].duration!=1);
		break;
	}
}

event PlayOneShot( Actor Act )
{
    if ( weatherPropArray.Length > currentPropIdx )
       if ( weatherPropArray[currentPropIdx].oneShotSound != None )
          Level.PlayOneShot( weatherPropArray[currentPropIdx].oneShotSound, Act );
}

defaultproperties
{
    weatherPropArray(0)=(accel=500.000000,decel=500.000000,duration=10.000000,interval=3.000000,speed=3000.000000,dirTurbulence=400.000000)
    bHidden=True
    bDirectional=True
}
