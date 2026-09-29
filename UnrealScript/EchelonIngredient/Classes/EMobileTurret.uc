class EMobileTurret extends EBaseTurret
	native;

#exec OBJ LOAD FILE=..\Sounds\SCX_Turret.uax

var(ETurret) int	iRailLength;
var(ETurret) float	fRailMoveTime;
VAR(ETurret) float	fRailStopTime;

var float		fInitialRailMoveTime;
var	float		fIncrementer;
var	vector		InitialLocation;

var Sound		RailStart;
var Sound		RailEnd;

state s_Alert
{
	function BeginState()
	{
		Super.BeginState();
		SetPhysics(PHYS_None);
		PlaySound( Sound_Rot_End, SLOT_SFX );
		PlaySound( RailEnd, SLOT_SFX );
	}
	function EndState()
	{
		Super.EndState();
		SetPhysics(PHYS_Linear);
		PlaySound( Sound_Rot_Loop, SLOT_SFX );
		PlaySound( RailStart, SLOT_SFX );
	}
}

event SetDefaults()
{
	if(Mesh == None)
		SetMesh(SkeletalMesh(DynamicLoadObject("Ingredients_skel.SCX_Turret_MK3", class'SkeletalMesh')));

	if(SensorHeadMesh == None)
		SensorHeadMesh = StaticMesh(DynamicLoadObject("Ingredients_obj.Turret.SCX_Turret_MK03_Cam_COLL", class'StaticMesh'));

	if(SensorBaseMesh == None)
		SensorBaseMesh = StaticMesh(DynamicLoadObject("Ingredients_obj.Turret.SCX_Turret_MK03_Base_COLL", class'StaticMesh'));
}

cpptext
{
	virtual void PostBeginPlay();
	virtual void performPhysics(FLOAT DeltaSeconds);
	virtual void SetSensorRotation( const FRotator &NewRotation );
}

defaultproperties
{
    iRailLength=300
    fRailMoveTime=4.000000
    fRailStopTime=1.000000
    InitialLocation=(X=0.000000,Y=0.000000,Z=0.000000)
    RailStart=Sound'SCX_Turret.Play_Sfx_AirTurret_Start_1'
    RailEnd=Sound'SCX_Turret.Play_Sfx_AirTurret_End_1'
    MuzzleOffset=(X=20.000000,Y=0.000000,Z=0.000000)
    SoundBurstStart=Sound'SCX_Turret.Play_Sfx_AirTurret_Bur_1'
    SoundBurstEnd=Sound'SCX_Turret.StopNgo_AirTurret_Bur'
    PatrolAngle=360
    VisionOffset=(X=14.000000,Y=3.700000,Z=-3.000000)
    HeadBone="Cam"
    BodyBone="arm"
    ArmBone="arm"
    Sound_Rot_Loop=Sound'SCX_Turret.Play_Sfx_AirTurret_Idle_1'
    Sound_Rot_End=Sound'SCX_Turret.Stop_Sfx_AirTurret_Idle_1'
    SoundZoom=Sound'SCX_Turret.Play_Sfx_AirTurret_Detect_1'
    SoundReverse=Sound'SCX_Turret.Play_Sfx_AirTurret_Switch_1'
    SoundDisable=Sound'SCX_Turret.Play_Sfx_AirTurret_Off_1'
    Physics=PHYS_Linear
    CollisionRadius=30.000000
    CollisionHeight=60.000000
}
