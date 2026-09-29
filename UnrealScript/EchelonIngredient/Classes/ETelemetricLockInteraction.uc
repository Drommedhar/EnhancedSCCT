class ETelemetricLockInteraction extends EInteractObject
	native;

var EPlayerController	Epc;
var EDualLock			LockedDevice;
var ETelemetricDevice	TelemetricDevice;

cpptext
{
	virtual void PostBeginPlay();
	virtual UBOOL IsAvailable();
	virtual void GetDescription( TArray<FstInteractionInfo>& actions, APlayerController *epc = NULL );
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void Interact( AController *instigator );
	virtual void PostInteract( AController *instigator );
	virtual void SetInteractLocation( APawn *interactPawn );
}
