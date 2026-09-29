class ERapelBottomInteraction extends EInteractObject placeable;

var() ERappellingObject RapelObj;

function PostBeginPlay()
{
	SetCollisionSize(35, 87.5);
}

function bool IsAvailable()
{
	return RapelObj != None && RapelObj.IsUnrolled() && Super.IsAvailable();
}

function string	GetDescription()
{
	return Localize("Interaction", "ClimbUp", "Localization\\HUD");
}

function SetInteractLocation( Pawn InteractPawn )
{
	InteractPawn.m_locationStart = InteractPawn.Location;
	InteractPawn.m_orientationStart = InteractPawn.Rotation;
	InteractPawn.m_orientationEnd = Rotation;
	InteractPawn.m_locationEnd = Location;
}

function InitInteract( Controller Instigator )
{
	local EPlayerController EPC;

	Super.InitInteract(Instigator);
	EPC = EPlayerController(Instigator);
	EPC.bIntransition = true;
	EPC.GotoState('s_Rappelling', 'FromBottom');
	SetInteractLocation(EPC.Pawn);
	EPC.RapelRope = RapelObj.Rope;
}

defaultproperties
{
    iPriority=1000
    bDirectional=true
    CollisionRadius=35.0000000
    CollisionHeight=87.5000000
}