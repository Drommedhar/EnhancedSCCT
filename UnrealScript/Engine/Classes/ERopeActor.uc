class ERopeActor extends Actor native;

var ERope Rope;
var float Radius;
var float scaleU;
var float lengthV;
var int   nbSeg;

native(2903) final function bool IsRolledNative();

function bool IsUnrolled()
{
	return !IsRolledNative();
}

defaultproperties
{
    bIsRope=True
    bRenderLast=True
    bForceOwnZoneVisibility=False
    bUnlit=True
    CollisionRadius=0.0000000
    CollisionHeight=0.0000000
}