class EPumpInteraction extends EInteractObject;

function bool IsAvailable()
{
	local vector PawnDir, OwnerDir;
	local float fDot;
	PawnDir		= InteractionPlayerController.Pawn.Location;
	PawnDir.Z	= Owner.Location.Z;
	PawnDir		= Normal(PawnDir - Owner.Location);
	OwnerDir	= vector(Owner.Rotation);
	fDot		= OwnerDir dot PawnDir;
	if( fDot < 0.7f )
		return false;

	return Super.IsAvailable();
}

function string GetDescription()
{
	return Localize("Interaction", "Pump", "Localization\\HUD");
}

function InitInteract( Controller Instigator )
{
	Instigator.Interaction = self;
	EPlayerController(Instigator).JumpLabel = 'ForceKeyboardStand';
	Instigator.GotoState('s_Keyboard');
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
