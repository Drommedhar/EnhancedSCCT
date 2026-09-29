class EScalingActor extends Actor
	placeable
	native;

enum eScaleState
{
	SCALE_None,
	SCALE_In,
	SCALE_Out,
};

var() eScaleState	eState;
var() float			ScaleInTime, ScaleOutTime;
var() bool			bDestroyWhenScaledOut;

native(1077) final function SwitchState( eScaleState newState );

cpptext
{
	virtual void PostBeginPlay();
	virtual UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );
	void SwitchState( eScaleState newState );
}

defaultproperties
{
    ScaleInTime=2.000000
    ScaleOutTime=5.000000
    bDestroyWhenScaledOut=True
    DrawType=DT_StaticMesh
}
