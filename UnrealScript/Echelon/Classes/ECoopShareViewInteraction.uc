class ECoopShareViewInteraction extends EInteractObject;

var bool bActive;

function string	GetDescription()
{
	return Localize("Interaction", "ShareView", "Localization\\HUD");
}

// Just to be sure nothing gets called.
function Touch(actor Other);
function UnTouch(actor Other);
function Tick(float DeltaTime)
{
	local EPlayerController epc;

	if(bActive)
	{
		epc = EPlayerController(Owner);

		if( epc.CanAddInteract(self) )
			epc.IManager.AddInteractionObj(Self);
		else
			epc.IManager.RemoveInteractionObj(Self);
	}
}

function bool IsAvailable()
{
	return true;
}

function InitInteract( Controller Instigator )
{
	EPlayerController(Instigator).JumpLabel = Instigator.GetStateName();
	ECoopPlayerController(Instigator).bViewSharing = true;
	Instigator.GotoState('s_coopViewSharing');
}

defaultproperties
{
    iPriority=11000
    bExclusive=false
    bIgnoreStasis=true
    bUseCollision=false
}