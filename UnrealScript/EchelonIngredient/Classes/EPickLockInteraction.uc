class EPickLockInteraction extends EPopObjectInteraction
	native;

var ESwingingDoor		PickedDoor;
var ETrapMover			PickedTrap;
var EHandCuffs			PickedCuffs;
var EDualLock			PickedDualLock;
var EPickLockSystem		PLS;
var bool				bHasBeenInitInteracted;

// This is the worst hack ever .. since InitInteract is called from EPlayerController
// and the interface is normally in c++, we gotta find a way to call the c++ InitInteract
// from the script .. Hello shitty function!
native(2009) final function shittyInterInitInteract(Controller instigator);
function InitInteract(Controller instigator)
{
	shittyInterInitInteract(instigator);
}

function ProcessAxis( Controller C, float aForward, float aStrafe, float XAxis, float YAxis )
{
	if( PLS != None && bHasBeenInitInteracted )
		PLS.MoveAxis(aForward, aStrafe);
}

cpptext
{
	virtual void PostBeginPlay();
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void Interact( AController *instigator );
	virtual void PostInteract( AController *instigator );
	virtual void SetInteractLocation( APawn *interactPawn );
}

defaultproperties
{
    ViewRelativeLocation=(X=250.000000,Y=112.000000,Z=10.000000)
    ViewRelativeRotation=(Pitch=0,Yaw=-7000,Roll=0)
    PopObjectType=EOBJTYPE_Lockpick
    bUseCollision=False
}
