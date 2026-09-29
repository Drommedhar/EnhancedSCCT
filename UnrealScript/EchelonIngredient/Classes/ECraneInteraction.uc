class ECraneInteraction extends EPopObjectInteraction
	native;

var ECraneController	MyController;
var ECommInteraction	PeerCommunication;

cpptext
{
	virtual void GetDescription( TArray<FstInteractionInfo>& actions, APlayerController *epc = NULL );
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void PostInteract( AController *instigator );
	virtual UBOOL KeyEvent( const FString &key, EInputAction action, FLOAT delta, INT iKey, UBOOL bAuto );
}

defaultproperties
{
    ViewRelativeLocation=(X=1200.000000,Y=-102.000000,Z=150.000000)
    ViewRelativeRotation=(Pitch=-2500,Yaw=30000,Roll=0)
    PopObjectType=EOBJTYPE_Crane
}
