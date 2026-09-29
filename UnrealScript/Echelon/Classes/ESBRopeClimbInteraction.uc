class ESBRopeClimbInteraction extends EInteractObject placeable;

var() ESoftBodyActor Rope;
var() ETrapMover TrapDoor;

function PostBeginPlay()
{
	SetCollisionSize(35, 87.5);
}

function bool IsAvailable()
{
	local bool traceOK;
	local vector HitLocation, HitNormal;
	local actor HitActor;

    if((Rope == None) || (InteractionPlayerController == None))
		return false;

	if(Rope.IsRolled())
	{
		// lower Interaction is not available when rolled
		if(Location.Z < Rope.Location.Z)
			return false;

		// check if trap door opened...
		if(TrapDoor != None && TrapDoor.IsClosed())
			return false;
	}

	// from "almost" bottom of interact to pawn location
	HitActor = InteractionPlayerController.Pawn.Trace(HitLocation, HitNormal, InteractionPlayerController.Pawn.Location, ToWorld(tmpVect(10.0, 0.0, -(CollisionHeight - 20.0f))), , , ETT_AsProj);

	if(HitActor == None || HitActor.bIsPlayerPawn)
		traceOK = true;

	return traceOK && (Abs((InteractionPlayerController.Pawn.Location.Z - InteractionPlayerController.Pawn.CollisionHeight) - (Location.Z - CollisionHeight)) < 3.0); // must be at same height
}

function string	GetDescription()
{
	return Localize("Interaction", "GrabontoRope", "Localization\\HUD");
}

function InitInteract( Controller Instigator )
{
	local EPlayerController EPC;
	EPC = EPlayerController(Instigator);

	Super.InitInteract(Instigator);
	EPC.touchedSB = Rope;

	Rope.UnRoll();

	EPC.m_GECanGoBackward = (Rope.Location.Z < Instigator.Pawn.Location.Z);

	if(EPC.m_GECanGoBackward)
		EPC.JumpLabel = 'RopeStNrIn0';
	else
		EPC.JumpLabel = 'RopeStNrOn0';

	EPC.Pawn.UnCrouch(false);
	EPC.Pawn.bWantsToCrouch = false;
	EPC.GotoState('s_SBRopeClimb', 'In');
	EPC.Pawn.m_locationStart = EPC.Pawn.Location;
	EPC.Pawn.m_locationEnd = ToWorld(vect(-22.5, 0, 0));
	EPC.Pawn.m_orientationStart = EPC.Pawn.Rotation;
	EPC.Pawn.m_orientationEnd = Rotation;
}

function PostInteract( Controller Instigator )
{
	// reset interaction
	Super.PostInteract(Instigator);

	Instigator.Interaction = None;
}

defaultproperties
{
    iPriority=1000
    bDirectional=true
    CollisionRadius=15.0000000
    CollisionHeight=87.5000000
}