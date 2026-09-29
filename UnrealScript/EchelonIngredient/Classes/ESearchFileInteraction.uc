class ESearchFileInteraction extends EInteractObject;

function bool IsAvailable()
{
	local vector PawnDir, OwnerDir;
	local float fDot;
	local bool traceBool;

	PawnDir		= InteractionPlayerController.Pawn.Location;
	PawnDir.Z	= Owner.Location.Z;
	PawnDir		= Normal(PawnDir - Owner.Location);
	OwnerDir	= vector(Owner.Rotation);
	fDot		= OwnerDir dot PawnDir;
	if( fDot < 0.7f )
		return false;

	// Remove proj flag before tracing to prevent returning false
	EFileCabinet(Owner).Drawer.ColFlagProj = ECF_None;
	traceBool = Super.IsAvailable();
	EFileCabinet(Owner).Drawer.ColFlagProj = ECF_Block;
	return traceBool;
}

function string GetDescription()
{
	return Localize("Interaction", "SearchCabinet", "Localization\\HUD");
}

function InitInteract( Controller Instigator )
{
	Instigator.Interaction = self;
	Instigator.GotoState('s_ScanFiles');
}

function Interact( Controller Instigator )
{
	Owner.Trigger(self, Instigator.Pawn);
	if(Level.bMultiplayerMap)
		SetCollision(false);
}

function PostInteract( Controller Instigator )
{
	// Allow multiple use and being able to call INTERACTION_(De)Activate on it afterward
	if(!Level.bMultiplayerMap)
		SetCollision(false);

	Super.PostInteract(Instigator);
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
