class ECoopScaleBase extends ECoopInteractObject;

var EPlayerController	firstPlayer;		// player that crouch
var EPlayerController	secondPlayer;		// player that jump over the other

function DisableColision()
{
	firstPlayer.EPawn.ColFlagPlayer = ECF_None;
}

function PostBeginPlay()
{
	Super.PostBeginPlay();
}

function bool IsAvailable()
{
	return false;
}

function string	GetDescription()
{
	return "ScaleBase error";	// should never be called
}

function InitInteract(Controller Instigator)
{
	local EPlayerController EPC;

	if (bDisplayOnly)
		return;

	Instigator.Interaction = self;

	EPC = EPlayerController(Instigator);

	if (firstPlayer == None)
	{
		firstPlayer = EPC;
		JumpState = 's_ScaleDown';
		SetCollisionSize(EPC.CollisionRadius * 1.5, EPC.CollisionHeight * 1.5);
	}
	else
	{
		PeerPC = firstPlayer;
		secondPlayer = EPC;
		PeerPC.WaitingCoopInteract = true;		// avoid the first player to abort
		JumpState = 's_ScaleOver';
	}

	Super.InitInteract(Instigator);
}

function Interact(Controller Instigator)
{
	Super.Interact(Instigator);
}


function PostInteract(Controller Instigator)
{
	// clear local references
	if (Instigator == firstPlayer)
		firstPlayer = None;
	else if (Instigator == secondPlayer)
	{	// terminate coop move
		secondPlayer = None;
	}
	else
		log("EScaleInteraction.PostInteract() Error");

	Super.PostInteract(Instigator);
}

function SetInteractLocation(Pawn InteractPawn)
{
	local vector MovePos, X, Y, Z;
	local EPawn InteractEPawn;
	local float ratio;

	InteractEPawn = EPawn(InteractPawn);
	if (InteractEPawn == None)
		return;

	// common stuff
	GetAxes(Self.Rotation, X, Y, Z);

	MovePos		= Self.Location;
	InteractEPawn.m_orientationStart	= InteractPawn.Rotation;
	InteractEPawn.m_locationStart		= InteractPawn.Location;
	InteractEPawn.m_orientationEnd		= Rotator(X);

	if (InteractEPawn == firstPlayer.ePawn)
	{
		MovePos    -= InteractEPawn.CollisionRadius * X * 0.5;
		MovePos.Z   = InteractPawn.Location.Z;
	}
	else if (InteractEPawn == secondPlayer.ePawn)
	{
		ratio = 180.0 / 360.0;
		InteractEPawn.m_orientationEnd.Yaw	+= (ratio * 65535); // adjust orientation

		MovePos    += (InteractEPawn.CollisionRadius * 1.5) * X;
	}
	else
	{
		log("EScaleInteraction.SetInteractLocation() Error");
		return;
	}

	InteractEPawn.m_locationEnd			= MovePos;
}

defaultproperties
{
    iPriority=4000
    bExclusive=False
    bDirectional=True
}