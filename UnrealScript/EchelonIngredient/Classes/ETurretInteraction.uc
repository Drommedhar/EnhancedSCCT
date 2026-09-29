class ETurretInteraction extends EInteractObject
	NoAutoLoad // ETurretConsole will take care of loading this class only if there is a ETurretConsole in the map
	native;

var  ETurretConsole TurretConsole;
var	 byte			MyActionType;

cpptext
{
	virtual void PostBeginPlay();
	virtual void GetDescription( TArray<FstInteractionInfo>& actions, APlayerController *epc = NULL );
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void Interact( AController *instigator );
	virtual void SetInteractLocation( APawn *interactPawn );
}
