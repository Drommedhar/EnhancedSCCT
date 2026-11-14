class ECoopTomoeBase extends ECoopInteractObject;

var EPlayerController	firstPlayer;		// player that crouch
var EPlayerController	secondPlayer;		// player that jump over the other

function DisableColision()
{
	firstPlayer.EPawn.ColFlagPlayer = ECF_None;
	secondPlayer.EPawn.ColFlagPlayer = ECF_None;
}

function PostBeginPlay()
{
	Super.PostBeginPlay();
}

function bool IsAvailable()
{
	return false;
}

function InitInteract(Controller Instigator)
{
	local EPlayerController EPC;

	Instigator.Interaction = self;

	EPC = EPlayerController(Instigator);

	if (firstPlayer == None)
	{
		firstPlayer = EPC;
		JumpState = 's_CoopTomoeP';
	}
	else
	{
		PeerPC = firstPlayer;
		secondPlayer = EPC;
		JumpState = 's_CoopTomoeS';
		PeerPC.WaitingCoopInteract = true;		// avoid the first player to abort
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

	Super.PostInteract(Instigator);
}

function SetInteractLocation(Pawn InteractPawn)
{
	local vector MovePos, X, Y, Z;
	local EPawn InteractEPawn;
	local EPlayerController peerEPC;

	// called by the secondary player only

	InteractEPawn = EPawn(InteractPawn);
	if (InteractEPawn == None)
		return;

	if (InteractEPawn == firstPlayer.ePawn)
	{
		InteractEPawn.m_orientationStart	= InteractPawn.Rotation;
		InteractEPawn.m_locationStart		= InteractPawn.Location;
		InteractEPawn.m_orientationEnd		= Self.Rotation;
		InteractEPawn.m_locationEnd			= Self.Location;
	}
	else
	{
		peerEPC = EPlayerController(PlayerController(InteractEPawn.Owner).GetPeerEPC());

		// common stuff
		GetAxes(peerEPC.EPawn.Rotation, X, Y, Z);

		MovePos		= peerEPC.EPawn.Location;
		InteractEPawn.m_orientationStart	= InteractPawn.Rotation;
		InteractEPawn.m_locationStart		= InteractPawn.Location;
		InteractEPawn.m_orientationEnd		= peerEPC.EPawn.Rotation;

		InteractEPawn.m_orientationEnd.Yaw	+= ((180.0 / 360.0) * 65535); // adjust orientation
		MovePos    += (100.837 * X);

		InteractEPawn.m_locationEnd			= MovePos;
	}
}

defaultproperties
{
    iPriority=4000
    bExclusive=False
    bDirectional=True
}