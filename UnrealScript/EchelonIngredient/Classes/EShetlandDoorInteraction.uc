class EShetlandDoorInteraction extends EInteractObject;

function bool IsAvailable()
{
	return true;
}

function string GetDescription()
{
	return Localize("Interaction", "DoorOpen", "Localization\\HUD");
}

function InitInteract( Controller Instigator )
{
	local EShetlandDoor door;
	door = EShetlandDoor(Owner);
	EchelonLevelInfo(Level).SendPatternEvent( door.ShetlandPattern, door.ShetlandLabel );

	Instigator.Interaction = self;
	Instigator.GotoState('s_MemorableShetland');
}

function SetInteractLocation( Pawn InteractPawn )
{
	local Vector MovePos, X,Y,Z;
	local EPawn InteractEPawn;
	InteractEPawn = EPawn(InteractPawn);

	GetAxes(Owner.Rotation, X, Y, Z);

	MovePos = Owner.ToWorld(vect(-25.357,-51.207,0));
	AdjustPawnPosition(InteractPawn, MovePos);
	
	InteractEPawn.m_orientationEnd = Rotator(Y);
	InteractEPawn.m_locationEnd	= MovePos;
}
