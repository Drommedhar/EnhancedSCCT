class EFakeTrigger extends Actor
	hideCategories(Advanced, AI, CollFlag, Collision, Display, DL, EchelonHeat, Events, Havok, Interaction, Movement, Object, Sound, Surface, Wind)
	collapseCategories
	placeable;

var() actor	FakeTarget;
var() name	FakeTag;
var() name	FakeEventID;

function Trigger(Actor Other, Pawn EventInstigator, optional name EventID)
{
	log("*** FAKE TRIGGER by:" $ Other $ " pawn:" $ EventInstigator $ " fromID:" $ EventID);
	log("*** Target:" @ FakeTarget @ "Tag:" @ FakeTag @ "EventID:" @ FakeEventID);
	if (FakeTarget != None)
		FakeTarget.Trigger(Other, EventInstigator, FakeEventID);
	else
		TriggerEvent(FakeTag, Other, EventInstigator, FakeEventID);
}

defaultproperties
{
    InteractionClass=Class'EchelonIngredient.ETriggerInteraction'
}