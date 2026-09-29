class ELaserMicVolume extends EVolume
	native;

var() bool PatternTriggered;
var   bool Deactivated;
var() Array<Actor> LinkedDynamicOccluders;

function PostBeginPlay()
{
	Super.PostBeginPlay();
	Deactivated = false;
}
function Trigger( actor Other, pawn EventInstigator,optional  Name EventID  )
{
	Super.Trigger(Other, EventInstigator, EventID);
	Deactivated = true;
}
