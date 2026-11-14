////////////////////////////////////////////////////////////////////////////////////////////////////////////
//
// Name: ECoopInteractObject
//
// Description: Base class for cooperative interactions
//
////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ECoopInteractObject extends EInteractObject
	native;

var  bool				IsMaster;			// master or slave (while one instance for each player)
var  bool				SyncInteraction;	// Sync interaction or not
var  bool				Synched;			// Synched or not
var  PlayerController	PeerPC;				// used by slave to know which PC is master
var  name				JumpState;			// EPC state
var  name				MasterAnimation[2];
var  name				SlaveAnimation[2];
var  name				UsedAnimation;

struct native IEPCInfo
{
	var PlayerController  EPC;
	var EInteractObject   ExitInteract;
};

function DisableColision()
{
}

function SetupAnim()
{
	local int animIndex;
	local Pawn parentPawn;

	if (InteractionPlayerController != None)
		parentPawn = InteractionPlayerController.Pawn;
	else
		parentPawn = PlayerController(Owner).Pawn;
	log("SetupAnim " $ parentPawn $ "; Master: " $ IsMaster);

	// animIndex = 0 if crouch, else = 1
	if (parentPawn.bIsCrouched)
		animIndex = 0;
	else
		animIndex = 1;

	if (IsMaster)
		UsedAnimation = MasterAnimation[animIndex];
	else
		UsedAnimation = SlaveAnimation[animIndex];

}

/* used for dynamic share cooperation only
	while ECoopInteractObject instance is member of EPlayerController */
event Setup(bool master, PlayerController peer)
{
	IsMaster = master;

	SetupAnim();

	PeerPC			= peer;

}

function InitInteract(Controller Instigator)
{
	Super.InitInteract(Instigator);

	if (JumpState != '')
		Instigator.GotoState(JumpState);
}

function Interact(Controller Instigator)
{
	if (bDisplayOnly)
		return;

	Super.Interact(Instigator);
}


function PostInteract(Controller Instigator)
{
	Super.PostInteract(Instigator);

	Synched = false;
	Instigator.Interaction = None;
}

cpptext
{
	virtual void PostBeginPlay();
	virtual UBOOL IsValidCoopInteraction();
}

defaultproperties
{
    bCoopInteract=True
}