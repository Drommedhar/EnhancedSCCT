class ERappellingObject extends EGameplayObject;

var()	float			RappellingHeight;
var()	bool			ActiveInteraction;
var		ERapelRopeActor	Rope;

function PostBeginPlay()
{
	Super.PostBeginPlay();
	if (!ActiveInteraction)
		Interaction.SetCollision(false);
}

function bool IsUnrolled()
{
	return Rope != None && Rope.IsUnrolled();
}

function Trigger(Actor Other, Pawn EventInstigator, optional name EventID)
{
	Super.Trigger(Other, EventInstigator, EventID);
	switch (EventID)
	{
		case 'Toggle':
			Interaction.SetCollision(!Interaction.bUseCollision);
			break;
		case 'Activate':
			Interaction.SetCollision(true);
			break;
		case 'Deactivate':
			Interaction.SetCollision(false);
			break;
	}
}

defaultproperties
{
    RappellingHeight=2000.000000
    ActiveInteraction=True
    bDamageable=False
    bDirectional=True
    bUseSimpleCol=True
    DrawScale=0.500000
    CollisionRadius=11.000000
    CollisionHeight=37.000000
    ColFlagPlayer=ECF_Block
    ColFlagNPC=ECF_Block
    InteractionClass=Class'EchelonIngredient.ERappellingInteraction'
}
