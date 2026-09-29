class EComputerIntHckCoop extends EComputerInteraction
	native;

cpptext
{
	virtual UBOOL IsAvailable();
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void Interact( AController *instigator );
	virtual void PostInteract( AController *instigator );
	virtual void SetInteractLocation( APawn *interactPawn );
}
