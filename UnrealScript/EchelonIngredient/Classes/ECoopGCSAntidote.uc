class ECoopGCSAntidote extends EInteractObject
	placeable; 

function string	GetDescription()
{
	return Localize("Interaction", "TakeAntidote", "Localization\\HUD");
}

function bool IsAvailable()
{
	return Super.IsAvailable();
}

function InitInteract(Controller Instigator)
{
	// Make pawn interact
	Instigator.Interaction = self;
	Instigator.GotoState('s_GCSAntidote');
}

function Interact( Controller Instigator )
{
	Owner.Trigger(self, Instigator.pawn);
}

function PostInteract( Controller Instigator )
{
	Owner.Destroy();
}

function SetInteractLocation( Pawn InteractPawn )
{
	local vector MovePos, X,Y,Z;
	local EPawn InteractEPawn;
	local vector Direction;

	InteractEPawn = EPawn(InteractPawn);
	if( InteractEPawn == None )
		return;

	Direction = Owner.Location - InteractEPawn.Location;

	// common stuff
	GetAxes(Rotator(Direction), X,Y,Z);

	MovePos		= Owner.Location;
	InteractEPawn.m_orientationStart	= InteractPawn.Rotation;
	InteractEPawn.m_locationStart		= InteractPawn.Location;
	InteractEPawn.m_orientationEnd		= Rotator(Direction);

	MovePos    -= (X * InteractPawn.CollisionRadius); 
	InteractEPawn.m_locationEnd			= MovePos;
}

defaultproperties
{
    iPriority=4000
    bDirectional=true
}