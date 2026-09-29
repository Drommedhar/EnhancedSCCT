class EComputerInteraction extends EInteractObject
	native;

enum eComputerActions
{
	COMPACT_Boot,
	COMPACT_Shutdown,
	COMPACT_Use,
};

var EPlayerController	EPC;
var EComputerSystem		Computer;
var eComputerActions	MyActionType;

cpptext
{
	virtual void PostBeginPlay();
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
    iPriority=9000
}