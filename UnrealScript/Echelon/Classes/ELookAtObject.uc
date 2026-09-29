class ELookAtObject extends EGamePlayObject
	placeable
	native;

var(LookAt)     Actor               lookAtActor;    // defaults to Sam if Null
var(LookAt)     vector              scaleAngle;     // threshold for lookat rotation
var(LookAt)     RangeVector         clampAngle;     // threshold for lookat rotation

cpptext
{
    virtual void    PostEditChange();
	virtual UBOOL   Tick( FLOAT DeltaTime, enum ELevelTick TickType );
}

defaultproperties
{
    scaleAngle=(X=1.000000,Y=1.000000,Z=1.000000)
    clampAngle=(X=(Min=-32727.000000,Max=32727.000000),Y=(Min=-32727.000000,Max=32727.000000),Z=(Min=-32727.000000,Max=32727.000000))
    bDamageable=False
}
