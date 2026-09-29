class EShutterInteraction extends EInteractObject
	native;

var ESwitchObject  ShutterSwitch;

cpptext
{
	virtual void PostBeginPlay();
	virtual void GetDescription( TArray<FstInteractionInfo>& actions, APlayerController *epc = NULL );
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
}
