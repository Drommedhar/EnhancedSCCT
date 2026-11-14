class ECommInteraction extends EInteractObject
	native;

var EPlayerController Communicator;

cpptext
{
	virtual UBOOL IsAvailable();
	virtual void GetDescription( TArray<FstInteractionInfo>& actions, APlayerController *epc = NULL );
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void PostInteract( AController *instigator );
	virtual UBOOL KeyEvent( const FString &key, EInputAction action, FLOAT delta, INT iKey, UBOOL bAuto );
}

defaultproperties
{
    bExclusive=False
}