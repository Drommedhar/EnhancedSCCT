class EPierceInteraction extends EInteractObject;

function string GetDescription()
{
	return Localize("Interaction", "Pierce", "Localization\\HUD");
}

function InitInteract(Controller Instigator)
{
	Instigator.Interaction = self;
	Instigator.GotoState('s_PierceObject');
}

function Interact(Controller Instigator)
{
	local vector piercePos;
	// Determine knife height
	piercePos = Owner.ToWorld(tmpVect(Owner.CollisionRadius, 0, 0));
	piercePos.Z = EPlayerController(Instigator).Knife.Location.Z;

	// Send trigger
	Owner.Trigger(Self, Instigator.Pawn);
	// Send damage
	Owner.TakeDamage(0, Instigator.Pawn, piercePos, Owner.ToWorldDir(vect(1, 0, 0)), Vect(0, 0, 0), DM_Knife);

	// Destroy interaction
	Destroy();
}

function SetInteractLocation(Pawn InteractPawn)
{
	local vector MovePos, X, Y, Z;
	local EPawn InteractEPawn;
	InteractEPawn = EPawn(InteractPawn);

	GetAxes(Owner.Rotation, X, Y, Z);

	MovePos	= Owner.Location;
	MovePos += InteractEPawn.CollisionRadius * 1.3 * X;
	MovePos += Owner.CollisionRadius * X;

	AdjustPawnPosition(InteractPawn, MovePos);
	InteractEPawn.m_orientationEnd	= Rotator(-X);
}
