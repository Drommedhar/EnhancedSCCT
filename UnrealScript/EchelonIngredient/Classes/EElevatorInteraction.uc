class EElevatorInteraction extends EPopObjectInteraction
	native;

var EElevatorPanel		Panel;

cpptext
{
	virtual void GetDescription( TArray<FstInteractionInfo>& actions, APlayerController *epc = NULL );
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void PostInteract( AController *instigator );
	virtual void SetInteractLocation( APawn *interactPawn );
	virtual UBOOL KeyEvent( const FString &key, EInputAction action, FLOAT delta, INT iKey, UBOOL bAuto );
	INT FindButtonAtCursorPos();
}

defaultproperties
{
    ViewRelativeLocation=(X=374.000000,Y=-155.000000,Z=0.000000)
    ViewRelativeRotation=(Pitch=-300,Yaw=25000,Roll=0)
    PopObjectType=EOBJTYPE_Elevator
}
