class ECoopHackRope extends ECoopInteractObject
	native;

var	ERapelRopeActor		Rope;
var float fLength;							// now sets by ECoopInteractionDispatch

var array<IEPCInfo> Instigators;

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
		if (fLength < 155.0)
			fLength = 155.0;

		Instigators.Insert(0, 2);
		Instigators[0].EPC = EPC;
		Instigators[0].ExitInteract = EPC.spawn(class'ECoopExitInteraction', EPC);
		EPC.Imanager.AddInteractionObj(Instigators[0].ExitInteract);
		JumpState = 's_CoopHackRopePrimary';
	}
	else
	{
		PeerPC = Instigators[0].EPC;
		Instigators[1].EPC = EPC;
		Instigators[1].ExitInteract = EPC.spawn(class'ECoopExitInteraction', EPC);
		ECoopExitInteraction(Instigators[1].ExitInteract).JumpLabel = 'getout';
		EPC.Imanager.AddInteractionObj(Instigators[1].ExitInteract);
		JumpState = 's_CoopHackRopeSecondary';
		PeerPC.WaitingCoopInteract = true;		// avoid the first player to abort
		EPC.bInTransition = true;

		Rope = ERapelRopeActor(EPC.RapelRope);
		// Create Rope
		if (Rope == None)
			Rope = Spawn(class'ERapelRopeActor', self);

		EPlayerController(PeerPC).RapelRope = Rope;
	}

	Super.InitInteract(Instigator);
}

function Interact(Controller Instigator)
{
	Super.Interact(Instigator);

	if (Instigators[0].ExitInteract != None)
	{
		Instigators[0].EPC.Imanager.RemoveInteractionObj(Instigators[0].ExitInteract);
		Instigators[0].ExitInteract.Destroy();
		Instigators[0].ExitInteract = None;
	}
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

	if (InteractPawn.Owner == Instigators[1].EPC)
	{
		InteractEPawn.m_orientationEnd.Yaw	+= (65535 / 2.0); // adjust orientation
		MovePos    += (2.0 * X * InteractPawn.CollisionRadius);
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
    fLength=250.0000000
    iPriority=4000
    bExclusive=False
    bDirectional=True
}