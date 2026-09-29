class EDetonatorInteraction extends EPopObjectInteraction
	native;

var EDetonator			Detonator;

cpptext
{
	virtual void GetDescription( TArray<FstInteractionInfo>& actions, APlayerController *epc = NULL );
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void PostInteract( AController *instigator );
	virtual void SetInteractLocation( APawn *interactPawn );
	virtual UBOOL KeyEvent( const FString &key, EInputAction action, FLOAT delta, INT iKey, UBOOL bAuto );
}

defaultproperties
{
    ViewRelativeLocation=(X=360.000000,Y=-60.000000,Z=15.000000)
    ViewRelativeRotation=(Pitch=3600,Yaw=28000,Roll=2000)
    PopObjectType=EOBJTYPE_Detonator
}
