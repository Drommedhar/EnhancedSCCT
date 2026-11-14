class EKnob extends EDoorOpener
	native
	notplaceable;

function bool TakeHit()
{
	RotationComponent = None;
	return Super.TakeHit();
}

defaultproperties
{
    bCheckSum=False
    bForceOwnZoneVisibility=False
    bUseCollision=False
    StaticMesh=none
    InteractionClass=Class'EchelonIngredient.EDoorInteraction'
}