class ECoopTeammateShoulders extends ECoopInteractObject
	native;

var array<IEPCInfo> Instigators;

function Touch(actor Other);
function UnTouch(actor Other);

function PostBeginPlay()
{
	Super.PostBeginPlay();

	SetCollisionSize(64, 10);	// override
}

function DisableColision()
{
	local int i;

	for (i = 0; i < Instigators.Length; i++)
	{
		if (Instigators[i].EPC != None)
		{
			Instigators[i].EPC.Pawn.ColFlagPlayer = ECF_None;
		}
	}
}

function InitInteract(Controller Instigator)
{
	local EPlayerController EPC;

	Instigator.Interaction = self;

	EPC = EPlayerController(Instigator);

	if (Instigators.Length == 0)
	{
		Instigators.Insert(0, 2);
		Instigators[0].EPC = EPC;
		Instigators[0].ExitInteract = EPC.spawn(class'ECoopExitInteraction', EPC);
		EPC.Imanager.AddInteractionObj(Instigators[0].ExitInteract);
		JumpState = 's_CoopTeamShouldersPrimary';
	}
	else
	{
		PeerPC = Instigators[0].EPC;
		Instigators[1].EPC = EPC;
		Instigators[1].ExitInteract = EPC.spawn(class'ECoopExitInteraction', EPC);
		EPC.Imanager.AddInteractionObj(Instigators[1].ExitInteract);
		JumpState = 's_CoopTeamShouldersSecondary';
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
	local int i;

	for (i = 0; i < Instigators.Length; i++)
	{
		if (Instigators[i].ExitInteract != None)
		{
			Instigators[i].EPC.Imanager.RemoveInteractionObj(Instigators[i].ExitInteract);
			Instigators[i].ExitInteract.Destroy();
			Instigators[i].ExitInteract = None;
		}
	}
	Instigators.Remove(0, 2);
	Super.PostInteract(Instigator);
}

function SetInteractLocation(Pawn InteractPawn)
{
	local vector MovePos, X, Y, Z;
	local EPawn InteractEPawn;

	InteractEPawn = EPawn(InteractPawn);
	if (InteractEPawn == None)
		return;

	// common stuff
	GetAxes(Self.Rotation, X, Y, Z);

	MovePos		= Self.Location;
	InteractEPawn.m_orientationStart	= InteractPawn.Rotation;
	InteractEPawn.m_locationStart		= InteractPawn.Location;
	InteractEPawn.m_orientationEnd		= Rotator(X);

	if (Instigators[1].EPC != None && InteractEPawn == Instigators[1].EPC.Pawn)
	{
		MovePos    -= (2.0 * X * InteractPawn.CollisionRadius);
	}

	InteractEPawn.m_locationEnd			= MovePos;
}

cpptext
{
	virtual UBOOL IsAvailable();
	virtual void GetDescription( TArray<FstInteractionInfo>& actions, APlayerController *epc = NULL );
}

defaultproperties
{
    iPriority=4000
    bExclusive=False
    bDirectional=True
}