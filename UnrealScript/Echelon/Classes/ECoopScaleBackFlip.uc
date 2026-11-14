class ECoopScaleBackFlip extends ECoopScaleBase;

function string	GetDescription()
{
	if (firstPlayer == None)
		return Localize("Interaction", "Initlongjump", "Localization\\HUD");
	else
		return Localize("Interaction", "Completelongjump", "Localization\\HUD");
}

function InitInteract(Controller Instigator)
{
	local EPlayerController EPC;

	Instigator.Interaction = self;
	EPC = EPlayerController(Instigator);

	if (firstPlayer == None)
	{
		firstPlayer = EPC;
		JumpState = 's_ScaleDownFlip';
	}
	else
	{
		PeerPC = firstPlayer;
		secondPlayer = EPC;
		PeerPC.WaitingCoopInteract = true;		// avoid the first player to abort
		JumpState = 's_ScaleOverFlip';
	}

	Instigator.GotoState(JumpState);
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
		MovePos.Z   = InteractPawn.Location.Z;
	}
	else if (InteractEPawn == secondPlayer.ePawn)
	{
		ratio = 180.0 / 360.0;
		InteractEPawn.m_orientationEnd.Yaw	+= (ratio * 65535); // adjust orientation
		MovePos    += (InteractEPawn.CollisionRadius * 2.0) * X;
	}
	else
	{
		log("EScaleInteraction.SetInteractLocation() Error");
		return;
	}

	InteractEPawn.m_locationEnd			= MovePos;
}


