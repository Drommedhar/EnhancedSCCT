class EBugPhoneHanged extends EInteractObject;

function PostBeginPlay()
{
	Super.PostBeginPlay();
}

function bool IsAvailable()
{
	local float distanceFromPhone;

	distanceFromPhone = abs(InteractionPlayerController.Pawn.Location.Z - Owner.Location.Z);

	if( (InteractionPlayerController.GetStateName() == 's_CoopHackRopePrimary') )
	{
		if( (distanceFromPhone > 85) && (distanceFromPhone < 100) )
			return true;
		else
			return false;
	}
	else
		return true;
}

function string	GetDescription()
{
	return Localize("Interaction", "BugPhone", "Localization\\HUD");
}

function InitInteract(Controller Instigator)
{
	if( (InteractionPlayerController.GetStateName() == 's_CoopHackRopePrimary') )
	{
		ECoopPlayerController(Instigator).SecondInteraction = Self;
		Instigator.GotoState(,'bugPhone');
	}
	else
	{
		InteractionPlayerController.Interaction = Self;
		Instigator.GotoState('s_bugPhone');
	}
	Owner.Trigger(self, Instigator.pawn);
}

function Interact( Controller Instigator )
{
	SetCollision(false);
}

function SetInteractLocation( Pawn InteractPawn )
{
	local vector MovePos, X,Y,Z;
	local EPawn InteractEPawn;
	local vector Direction;

	if( (InteractionPlayerController.GetStateName() == 's_bugPhone') )
	{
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

		MovePos    -= (X * InteractPawn.CollisionRadius * 1.5); 
		InteractEPawn.m_locationEnd			= MovePos;
	}
}
