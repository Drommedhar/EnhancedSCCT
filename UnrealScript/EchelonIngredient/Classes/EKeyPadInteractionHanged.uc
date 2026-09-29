class EKeyPadInteractionHanged extends EKeyPadInteraction
	native;


cpptext
{
	virtual UBOOL IsAvailable();
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void PostInteract( AController *instigator ); 
	virtual void SetInteractLocation( APawn *interactPawn );
}
