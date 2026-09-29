class EMissileInteraction extends EPopObjectInteraction
	native;

var ECruiseMissile		Missile;
var ECruiseMissileHead	MissileHead;
var bool				bInverted;

cpptext
{
	virtual UBOOL IsAvailable();
	virtual void GetDescription( TArray<FstInteractionInfo>& actions, APlayerController *epc = NULL );
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void Interact( AController *instigator );
	virtual void PostInteract( AController *instigator );
	virtual void SetInteractLocation( APawn *interactPawn );
	virtual UBOOL KeyEvent( const FString &key, EInputAction action, FLOAT delta, INT iKey, UBOOL bAuto );
}

defaultproperties
{
    ViewRelativeLocation=(X=265.000000,Y=-1.500000,Z=-10.000000)
    ViewRelativeRotation=(Pitch=-3000,Yaw=30000,Roll=0)
    PopObjectType=EOBJTYPE_MissileHead
}
