class ESoftBodyHolder extends EGameplayObject;

var() ESoftBodyActor TargetSoftbody;

function PostBeginPlay()
{
	Super.PostBeginPlay();

	TargetSoftbody.Holder = self;
}

function Trigger( actor Other, pawn EventInstigator, optional name EventID )
{
	Super.Trigger(Other, EventInstigator, EventID);

	TargetSoftbody.Holder = None;

	DestroyObject();
}

function Destructed()
{
	if( TargetSoftbody != None )
		TargetSoftbody.HolderSlash();

	TargetSoftbody.Holder = None;

	Super.Destructed();
}

defaultproperties
{
    InteractionClass=Class'EchelonIngredient.EDetachInteraction'
}