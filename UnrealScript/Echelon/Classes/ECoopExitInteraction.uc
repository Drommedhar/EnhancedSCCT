class ECoopExitInteraction extends EExitInteraction
	native;

var  name				JumpLabel;

function string	GetDescription()
{
	return Localize("Interaction", "Abort", "Localization\\HUD");
}

function InitInteract( Controller Instigator )
{
	//log("ECoopExitInteraction.InitInteract()");

	ECoopPlayerController(Instigator).ActionAborted = true;
	EPlayerController(Instigator).GoToState(, JumpLabel);
	EPlayerController(Instigator).PrepareGetOut();
}

defaultproperties
{
    JumpLabel="abort"
    iPriority=5000
}