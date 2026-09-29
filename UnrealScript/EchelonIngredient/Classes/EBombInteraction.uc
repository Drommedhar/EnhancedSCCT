class EBombInteraction extends EInteractObject;

function string	GetDescription()
{
	return Localize("Interaction", "Bomb", "Localization\\HUD");
}

function InitInteract( Controller Instigator )
{
	local EBomb Bomb;
	local EPlayerController EPC;
	EPC = EPlayerController(Instigator);
	
	EPC.Interaction = self;
	
	Bomb = EBomb(Owner);
	if( Bomb != None )
		EPC.m_Elongation = Bomb.DefuseTime;
	
	Owner.Trigger(Self, Instigator.Pawn);
	EPC.GotoState('s_DefuseBomb');
}

function PostInteract( Controller Instigator )
{
	Instigator.Interaction = None;
	Destroy();
}

function SetInteractLocation( Pawn InteractPawn )
{
	local Vector X, Y, Z, MovePos;
	local EPawn InteractEPawn;

	InteractEPawn = EPawn(InteractPawn);
	if (InteractEPawn == none)
		return;

	GetAxes(Owner.Rotation, X, Y, Z);
	
	MovePos = Owner.Location;
	MovePos += InteractEPawn.CollisionRadius * X;
	MovePos += Owner.CollisionRadius * X;
	MovePos.Z = InteractEPawn.Location.Z;
	
	InteractEPawn.m_locationStart	= InteractEPawn.Location;
	InteractEPawn.m_orientationStart= InteractEPawn.Rotation;
	InteractEPawn.m_locationEnd		= MovePos;
	InteractEPawn.m_orientationEnd	= Rotator(-X);
}
