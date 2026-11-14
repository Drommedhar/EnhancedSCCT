class EObjectiveInteraction extends EInteractObject
	hideCategories(CollFlag, Display, DL, EchelonHeat, Havok, Object, Sound, Surface, Wind)
	native
	abstract
	placeable;

var(Objective)(TriggerPattern) Name			PatternID;//Id of the pattern to trigger
var(Objective)(TriggerPattern) Name			JumpLabel;//Label to jump to when the pattern is triggered

function Trigger(actor Other, pawn EventInstigator, optional Name EventID)
{
	SetCollision(!bUseCollision);
}

cpptext
{
	virtual void PostInteract( AController *instigator );
}

defaultproperties
{
    CollisionRadius=75.0000000
    CollisionHeight=75.0000000
}