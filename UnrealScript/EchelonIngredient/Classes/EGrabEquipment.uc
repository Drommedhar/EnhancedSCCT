class EGrabEquipment extends EInteractObject;

function string	GetDescription()
{
	return Localize("Interaction", "Grabequipment", "Localization\\HUD");
}

function InitInteract( Controller Instigator )
{
	Instigator.Interaction = self;
	Instigator.GotoState('s_GrabEquipment');
	// Trigger object
	Owner.Trigger(Self, Instigator.Pawn);
}

function PostInteract( Controller Instigator )
{
	Super.PostInteract(Instigator);
	Destroy();
}

function SetInteractLocation( Pawn InteractPawn )
{
	local vector MovePos, X,Y,Z;
	local EPawn InteractEPawn;
	InteractEPawn = EPawn(InteractPawn);

	GetAxes(Owner.Rotation, X, Y, Z);

	MovePos	= Owner.Location;
	MovePos.Z = InteractEPawn.Location.Z;
	MovePos += InteractEPawn.CollisionRadius * Y;
	MovePos += Owner.CollisionRadius * Y;

	AdjustPawnPosition(InteractPawn, MovePos);
	InteractEPawn.m_orientationEnd	= Rotator(-Y);
}
