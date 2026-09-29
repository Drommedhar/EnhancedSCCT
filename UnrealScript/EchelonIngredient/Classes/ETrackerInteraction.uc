class ETrackerInteraction extends EInteractObject;

function PostBeginPlay()
{
	Super.PostBeginPlay();
	SetCollisionSize(Owner.CollisionRadius+50, 10);
}

function string	GetDescription()
{
	return Localize("Interaction", "PlaceTracker", "Localization\\HUD");
}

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

function InitInteract(Controller Instigator)
{
	// Make pawn interact
	Instigator.Interaction = self;
	Instigator.GotoState('s_Tracker');
}

function Interact( Controller Instigator )
{
	Owner.Trigger(self, Instigator.pawn);
}

function PostInteract( Controller Instigator )
{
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
