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
    bCheckSum=false
    bForceOwnZoneVisibility=false
    bUseCollision=false
    StaticMesh=none
    InteractionClass=Class'EchelonIngredient.EDoorInteraction'
}