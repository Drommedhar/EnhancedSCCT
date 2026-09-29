class EGameplayObjectPickup extends EGameplayObject
	native;

function bool NotifyPickup( Controller Instigator )
{
	Destroy();
	return false;
}
