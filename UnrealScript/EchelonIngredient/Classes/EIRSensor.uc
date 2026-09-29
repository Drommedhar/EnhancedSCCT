class EIRSensor extends EGameplayObject
	native;

enum eIRSensorState
{
	IRSTATE_On,
	IRSTATE_Off,
};

enum eIRType
{
	IRT_Emitter,
	IRT_Receiver
};

enum eIRVisualType
{
	IRVT_Normal,
	IRVT_NightAndThermal,
};

var()				EIRSensor		Receiver;
var()				eIRType			SensorType;
var()				eIRVisualType	VisualType;
var()(Activation)	float			ActiveTime;
var()(Activation)	float			InactiveTime;
var()(Unaffection)	bool			UnaffectedByAll;
var()(Unaffection)	array<EPawn>	UnaffectedPawns;
var()(Unaffection)	FLOAT			UnaffectedRadius;

var		bool				bPawnInside;

var		EVolumeTrigger		DetectionVolume;
var		eIRSensorState		eState;
var		EGameplayObject		Laser;
var		StaticMesh			LaserMesh;
var		Sound				LaserSound;

native(1040) final function AdjustScale( vector end );
native(1041) final function SetLaser( bool b );

auto state() s_On
{
	function BeginState()
	{
		// Set this to On and check if pawn is inside to prevent raytracing for nothing
		eState = IRSTATE_On;
		// Make sure to compute bPawnInside right now
		if( SensorType == IRT_Emitter )
			UnTouch(None);
	}
	function EndState()
	{
		Deactivate();
		SetTimer(0, false);
	}
	function Trigger( actor Other, pawn EventInstigator, optional Name EventID )
	{
		if( EventID == 'Deactivate' || EventID == 'SwitchOff' || EventID == 'Toggle' )
			GotoState('s_Off');
		else
			Super.Trigger(Other, EventInstigator, EventID);
	}

	function Touch( Actor Other )
	{
		if( Other.bIsPawn && SensorType == IRT_Emitter )
			bPawnInside = true;
	}
	function UnTouch( Actor Other )
	{
		local int i;
		if( DetectionVolume == None || SensorType == IRT_Receiver )
			return;
		for( i=0; i<DetectionVolume.Touching.Length; i++ )
		{
			if( DetectionVolume.Touching[i].bIsPawn && (Other==None || DetectionVolume.Touching[i]!=Other) )
			{
				bPawnInside = true;
				return;
			}
		}
		bPawnInside = false;
	}

	function Activate()
	{
		eState = IRSTATE_On;
		SetLaser(true);
		// Only deactivate if inactive time has been specified
		if( InactiveTime > 0.0f )
			SetTimer(ActiveTime, true);
	}
	function Deactivate()
	{
		eState = IRSTATE_Off;
		if( Laser == None )
			return;
		SetLaser(false);
		SetTimer(InactiveTime, true);
	}

	function Timer()
	{
		if( eState == IRSTATE_Off )
			Activate();
		else
			Deactivate();
	}

Begin:
	// call once to activate on startup
	if( SensorType == IRT_Receiver )
		Stop;
	Activate();
	AdjustScale(Receiver.Location);
}

state() s_Off
{
	Ignores Malfunction;

	function BeginState()
	{
		eState = IRSTATE_Off;
		bEEVActive = false;
	}
	function EndState()
	{
		bEEVActive = true;
	}

	function Trigger( actor Other, pawn EventInstigator, optional Name EventID )
	{
		if( EventID == 'Activate' || EventID == 'SwitchOn' || EventID == 'Toggle' )
			GotoState('s_On');
		else
			Super.Trigger(Other, EventInstigator, EventID);
	}
}

state s_Malfunctioning
{
	function BeginState()
	{
		Super.BeginState();
		eState = IRSTATE_Off;
	}
	function ReturnFromMalfunctionning()
	{
		GotoState('s_On');
	}
}

event SetDefaults()
{
	if(StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("Ingredients_obj.LaserSensor.SCX_LaserSensor", class'StaticMesh')));

	if(LaserMesh == None)
		LaserMesh = StaticMesh(DynamicLoadObject("Ingredients_obj.LaserSensor.SCX_LaserBeam", class'StaticMesh'));
}

cpptext
{
	virtual void PostBeginPlay();
	virtual void PostScriptDestroyed();
	virtual UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );
	virtual void CheckForErrors();
#ifndef RETAIL
	virtual void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif
	void CreateLaserBeam();
	UBOOL IsUnaffected( AActor *actor );
	void AdjustScale(FVector end);
	void SetLaser( const UBOOL &b );
}

defaultproperties
{
    VisualType=IRVT_NightAndThermal
    ActiveTime=3.000000
    UnaffectedRadius=200.000000
    bCheckSum=False
    bEEVActive=True
    bElectricObject=True
    bIgnoreOCP=False
    bDamageable=False
    InitialState="s_On"
}
