class ELaptop extends EComputerSystem;

var(Computer)(Laptop) StaticMesh	MonitorMesh;
var(Computer)(Laptop) int			MonitorAngle;
var(Computer)(Laptop) vector		MonitorOffset;
var(Computer)(Laptop) bool			bBeginClosed;

function Trigger(Actor Other, Pawn EventInstigator, optional Name EventID)
{
	if (EventID == 'EVENT_Open')
	{
		Monitor.SetPhysics(PHYS_Rotating);
		Monitor.SetBase(self);
	}
	else
		Super.Trigger(Other, EventInstigator, EventID);
}

function PostBeginPlay()
{
	local int RealAngle;

	Super.PostBeginPlay();

	// force spawn monitor
	if (Monitor == None && MonitorMesh != None)
	{
		Monitor = spawn(class'EGameplayObjectDisplay', self, , ToWorld(MonitorOffset));
		Monitor.SetStaticMesh(MonitorMesh);
	}

	if (Monitor == None)
		return;
	if (MonitorAngle != 0)
		RealAngle = 65535 / (360 / float(MonitorAngle));

	Monitor.SetBase(self);
	Monitor.SetRelativeLocation(Vect(0, 0, 0));
	if (bBeginClosed)
		Monitor.SetRelativeRotation(Rot(0, 0, 0));
	else
		Monitor.SetRelativeRotation(Rot(1, 0, 0) * RealAngle);
}

defaultproperties
{
    bIsLaptop=True
    MalfunctionTime=5.0000000
    bDestroyWhenDestructed=False
    bDynSkinOverwrite=True
}