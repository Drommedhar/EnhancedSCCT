class EHackingInteraction extends EPopObjectInteraction
	native;

var EHackingGameplay	HackingGameplay;

cpptext
{
	virtual void PostBeginPlay();
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void Interact( AController *instigator );
	virtual void PostInteract( AController *instigator );
	virtual UBOOL KeyEvent( const FString &key, EInputAction action, FLOAT delta, INT iKey, UBOOL bAuto );
	virtual INT FindBoxIPAtCursorPos();
	virtual INT FindScannedIPAtCursorPos();
}

defaultproperties
{
    ViewRelativeLocation=(X=180.000000,Y=-67.000000,Z=0.000000)
    ViewRelativeRotation=(Pitch=0,Yaw=-32767,Roll=0)
    PopObjectType=EOBJTYPE_Hacking
    bSlave=True
    bUseCollision=False
}
