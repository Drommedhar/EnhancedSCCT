class ETrapInteraction extends EInteractObject
	native;

enum eTrapActions
{
	TACT_Open,
	TACT_Pick,
	TACT_Optic,
};

var ETrapMover		Trap;
var eTrapActions	MyActionType;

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

defaultproperties
{
    CollisionRadius=70.0000000
    CollisionHeight=35.0000000
}