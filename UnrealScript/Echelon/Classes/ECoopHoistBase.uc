class ECoopHoistBase extends ECoopInteractObject;

var EPlayerController	firstPlayer;		// player that crouch
var EPlayerController	secondPlayer;		// player that jump over the other
var EInteractObject		CoopExitInteraction;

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
	return "ECoopHoistBase error";		// should be never called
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
	}
	else
	{
		PeerPC = firstPlayer;
		secondPlayer = EPC;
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
		log("ECoopHoistBase.PostInteract() Error");

	Super.PostInteract(Instigator);
}

defaultproperties
{
    iPriority=4000
    bExclusive=False
    bDirectional=True
}