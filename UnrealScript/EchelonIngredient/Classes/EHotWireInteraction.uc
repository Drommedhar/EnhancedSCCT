class EHotWireInteraction extends EInteractObject;

function string GetDescription()
{
	return Localize("Interaction", "HotWire", "Localization\\HUD");
}

function InitInteract( Controller Instigator )
{
	Instigator.Interaction = self;
	Instigator.GotoState('s_HotWire');
}

function Interact( Controller Instigator )
{
	Owner.Trigger(Self, Instigator.Pawn);
	Destroy();
}

function SetInteractLocation( Pawn InteractPawn )
{
	local vector MovePos, X,Y,Z;
	local EPawn InteractEPawn;
	InteractEPawn = EPawn(InteractPawn);

	GetAxes(Owner.Rotation, X, Y, Z);

	MovePos	= Owner.Location;
	MovePos += InteractEPawn.CollisionRadius * X;
	MovePos += Owner.CollisionRadius * X;

	AdjustPawnPosition(InteractPawn, MovePos);
	InteractEPawn.m_orientationEnd	= Rotator(-X);
}
