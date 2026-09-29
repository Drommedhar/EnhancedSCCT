class EValveInteraction extends EInteractObject;

function string	GetDescription()
{
	return Localize("Interaction", "TurnValve", "Localization\\HUD");
}

function InitInteract(Controller Instigator)
{
	// Make pawn interact
	Instigator.Interaction = self;
	Instigator.GotoState('s_Valve');
}

function Interact( Controller Instigator )
{
	Owner.Trigger(self, Instigator.pawn);
	Owner.SetPhysics(PHYS_Rotating);
	if( Owner.RotationComponent != None )
	{
		Owner.RotationComponent.RotationRate.Roll =32767;
		Owner.RotationComponent.DesiredRotation.Roll = -16384;
		Owner.RotationComponent.bRotateToDesired = true;
	}
	else
		log("EValveInteraction::Interact Valve has no RotationComponent, allocate one");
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
