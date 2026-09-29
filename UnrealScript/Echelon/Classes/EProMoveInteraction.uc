class EProMoveInteraction extends EInteractObject;

function PostBeginPlay()
{
	SetCollision(false);
}

function bool IsAvailable()
{
	return true;
}

function string	GetDescription()
{
	return Localize("Interaction", "NpcZone1", "Localization\\HUD");
}

function InitInteract( Controller Instigator )
{
	Super.InitInteract(Instigator);

	if(EPlayerController(Instigator) != None)
		EPlayerController(Instigator).ProcessAltFire();
}

defaultproperties
{
    iPriority=1000
}