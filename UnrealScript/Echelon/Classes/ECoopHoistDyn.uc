class ECoopHoistDyn extends ECoopHoistBase;

function InitInteract(Controller Instigator)
{
	if (firstPlayer == None)
	{
		if (Instigator.GetStateName() == 's_Ledge')
			JumpState = 's_CoopHoistDynLedge';
		else
			JumpState = 's_CoopHoistDynHPipe';
	}
	else
	{
		if (EPlayerController(Instigator).GetPeerEPC().GetStateName() == 's_CoopHoistDynLedge')
			JumpState = 's_CoopHoistDynClimb';
		else
			JumpState = 's_CoopHoistDynHPipeClimb';
		firstPlayer.WaitingCoopInteract = true;		// avoid the first player to abort
	}

	Super.InitInteract(Instigator);
}

function SetInteractLocation(Pawn InteractPawn)
{
	local vector MovePos, X, Y, Z;
	local EPawn InteractEPawn;
	local float ratio;

	InteractEPawn = EPawn(InteractPawn);
	if (InteractEPawn == None)
		return;

	if (InteractEPawn == firstPlayer.ePawn)
		return; // do not move, stay on the ledge

	// common stuff
	GetAxes(Self.Rotation, X, Y, Z);

	InteractEPawn.m_orientationStart	= InteractPawn.Rotation;
	InteractEPawn.m_locationStart		= InteractPawn.Location;
	InteractEPawn.m_orientationEnd		= Rotator(X);

	MovePos		= firstPlayer.ePawn.Location;
	if (PlayerController(InteractPawn.Owner).GetStateName() == 's_CoopHoistDynHPipeClimb')
	{
		log("Climb H Pipe");
		MovePos		-= X * 25.358;
		MovePos		-= Y * 3.893;
	}

	MovePos.Z	= InteractEPawn.Location.Z;
	InteractEPawn.m_locationEnd			= MovePos;
}


