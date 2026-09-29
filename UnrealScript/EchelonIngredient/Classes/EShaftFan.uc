class EShaftFan extends EGameplayObject;

var enum eShaftFanState
{
	SHAFT_BeginRotating,
	SHAFT_Rotating,
	SHAFT_EndRotating,
	SHAFT_Idle,
} eState;

var() enum eShaftFanAxis
{
	SFTAXIS_X,
	SFTAXIS_Y,
	SFTAXIS_Z,
} eShaftAxis;

var() int			MaxSpeed;				// Rotating speed
var() int			NbPalms;				// To figure out stop steps
var() float			SpeedAcceleration;		// Acceleration when turned on
var() WindEmitter	Wind;					// Link to wind
var() bool			bSynchWindRotation,		// True will overwrite editor rotation to specificed fan axis
					bSmoothRotation;

var rotator			InitialRotation;		// Initial Rotation where we want to stop
var int				TargetRotationAxis;		// Rotation where we want to stop
var int				StopSteps;				// Figured from 65535/NbPalms. Closest stop point possible

function PostBeginPlay()
{
	local vector rotationVector;
	local vector X,Y,Z;

	Super.PostBeginPlay();
	InitialRotation = Rotation;

	RotationComponent.bFixedRotationDir = true;
	RotationComponent.RotationRate = Rot(0,0,0);
	SetAxis( RotationComponent.RotationRate, MaxSpeed );

	StopSteps = 65535 / NbPalms;

	// Wind gets rotation from fan
	if( Wind != None && bSynchWindRotation )
	{
		GetAxes(Rotation, X,Y,Z);
		if( eShaftAxis == SFTAXIS_X )
			rotationVector = X;
		else if( eShaftAxis == SFTAXIS_Y )
			rotationVector = Y;
		else
			rotationVector = Z;
		Wind.SetRotation(Rotator(rotationVector));
	}
}

function int GetAxis( rotator rot )
{
	if( eShaftAxis == SFTAXIS_X )
		return rot.Roll;
	else if( eShaftAxis == SFTAXIS_Y )
		return rot.Pitch;
	else
		return rot.Yaw;
}
function SetAxis( out rotator rot, int value )
{
	if( eShaftAxis == SFTAXIS_X )
		rot.Roll = value;
	else if( eShaftAxis == SFTAXIS_Y )
		rot.Pitch = value;
	else
		rot.Yaw = value;
}

function Tick( float deltaTime )
{
	local int target, nextStep;
	Super.Tick(deltaTime);

	switch( eState )
	{
	case SHAFT_BeginRotating:
		target = GetAxis(RotationComponent.RotationRate) + SpeedAcceleration * deltaTime;
		SetAxis( RotationComponent.RotationRate, target );
		if( target >= MaxSpeed )
		{
			SetAxis( RotationComponent.RotationRate, MaxSpeed );
			GotoState(,'Begin');
		}
		break;

	case SHAFT_EndRotating:
		target = GetAxis(RotationComponent.RotationRate) - SpeedAcceleration * deltaTime;
		if( target > MaxSpeed * 0.1 || bSmoothRotation )
		{
			SetAxis( RotationComponent.RotationRate, target );
			// Smooth movement stopped
			if( bSmoothRotation && GetAxis(RotationComponent.RotationRate) < 0 )
				EndedRotation();
		}
		else if( RotationComponent.bFixedRotationDir )
		{
			nextStep = GetAxis(Rotation) / StopSteps;
			nextStep += 1;
			TargetRotationAxis = nextStep * StopSteps;

			RotationComponent.bFixedRotationDir = false;
			RotationComponent.bRotateToDesired = true;
			RotationComponent.DesiredRotation = Rotation;
			SetAxis( RotationComponent.DesiredRotation, TargetRotationAxis);
		}
		break;

	}
}

auto state() s_On
{
	function BeginState()
	{
		//log("s_On BeginState");
		SetPhysics(PHYS_Rotating);
		RotationComponent.bFixedRotationDir = true;
		RotationComponent.bRotateToDesired = false;
		
		// Reduce wind
		if( Wind != None )
			Wind.SwitchIt(true);
	}

	function Trigger( Actor Other, Pawn EventInstigator, optional name EventID )
	{
		Super.Trigger(Other, EventInstigator, EventID);
		if( EventID == 'SwitchOff' || EventID == 'SwitchDestructed' || 
			EventID == 'Toggle' || EventID == 'Deactivate' )
			GotoState('s_Off', 'Decelerate');
	}

begin:
	//log("s_On begin");
	eState = SHAFT_Rotating;
	Disable('Tick');
	Stop;

Accelerate:
	//log("s_On accelerate");
	eState = SHAFT_BeginRotating;
	Enable('Tick');
}

state() s_Off
{
	Ignores Malfunction;

	function BeginState()
	{
		//log("s_Off BeginState");
		// Reduce wind
		if( Wind != None )
			Wind.SwitchIt(false);
	}

	function Trigger( Actor Other, Pawn EventInstigator, optional name EventID )
	{
		Super.Trigger(Other, EventInstigator, EventID);
		if( EventID == 'SwitchOn' || EventID == 'Toggle' || EventID == 'Activate' )
			GotoState('s_On', 'Accelerate');
	}

	function EndedRotation()
	{
		SetPhysics(PHYS_None);
		RotationComponent.bFixedRotationDir = true;
		RotationComponent.bRotateToDesired = false;
		GotoState(,'Begin');
	}

begin:
	//log("s_Off begin");
	eState = SHAFT_Idle;
	Disable('Tick');
	Stop;

Decelerate:
	//log("s_Off decelerate");
	eState = SHAFT_EndRotating;
	Enable('Tick');
}

event SetDefaults()
{
	if(StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("05_Displace_Obj.Industrial.Ventilateur2_DPL", class'StaticMesh')));
}

defaultproperties
{
    eShaftAxis=SFTAXIS_Z
    MaxSpeed=50000
    NbPalms=6
    SpeedAcceleration=10000.000000
    bSynchWindRotation=True
    InitialRotation=(Pitch=0,Yaw=0,Roll=0)
    bDamageable=False
    Begin Object Class=RotationComponent Name=ShaftFanRotationComponent
        bFixedRotationDir=True
    End Object
    RotationComponent=RotationComponent'EchelonIngredient.ShaftFanRotationComponent'
}
