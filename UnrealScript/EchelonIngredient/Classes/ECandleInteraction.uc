class ECandleInteraction extends EInteractObject;

var ECandle candle;

function PostBeginPlay()
{
	Super.PostBeginPlay();
	candle = ECandle(Owner);
}

function string	GetDescription()
{
	return Localize("Interaction", "BlowCandle", "Localization\\HUD");
}

function bool IsAvailable()
{
	local float floorHeight;
	floorHeight = InteractionPlayerController.Pawn.Location.z - InteractionPlayerController.Pawn.CollisionHeight;
	if( Owner.Location.z - floorHeight < 75 )
		return false;
	return Super.IsAvailable();
}

function InitInteract(Controller Instigator)
{
	// Make pawn interact
	Instigator.Interaction = self;
	Instigator.GotoState('s_BlowCandle');
}

function Interact( Controller Instigator )
{
	Owner.Trigger(self, Instigator.pawn);
}

function SetInteractLocation( Pawn InteractPawn )
{
	local Vector candleDir, MovePos;
	local EPawn InteractEPawn;

	InteractEPawn = EPawn(InteractPawn);

	candleDir = Normal(candle.Location - InteractEpawn.Location);

	MovePos	= Owner.Location;
	MovePos -= candleDir * 1.5 * InteractEPawn.CollisionRadius;

	AdjustPawnPosition(InteractPawn, MovePos);
	InteractEPawn.m_orientationEnd	= Rotator(candleDir) + rot(0,-2000,0);;
}
