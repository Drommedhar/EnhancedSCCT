class EShoulderChargeInteraction extends EChargeInteraction
	native;

cpptext
{
	virtual UBOOL IsAvailable();
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void PostInteract( AController *instigator );
}

defaultproperties
{
    iPriority=4000
    bExclusive=false
}