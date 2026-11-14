class ECoopAltCommSync extends EInteractObject
	native;

var EInteractObject		CoopExitInteraction;
var ECoopInteractObject HostInteraction;

// Just to be sure nothing gets called.
function Touch(actor Other);
function UnTouch(actor Other);
function Tick(float DeltaTime);
function bool IsAvailable()
{
	return true;
}

cpptext
{
	virtual void GetDescription( TArray<FstInteractionInfo>& actions, APlayerController *epc = NULL );
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void PostInteract( AController *instigator );
}

defaultproperties
{
    iPriority=-1
    bExclusive=False
    bUseCollision=False
}