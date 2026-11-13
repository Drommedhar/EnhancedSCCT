class EMedKitInteraction extends EInteractObject
	native;

var EMedKit				MedKit;
var EGameplayObject		PickedMedicament;
var EPlayerController	EPC;

// Joshua - Elite checkpoint, the checkpoint is an actor so saved games keep it
event bool CanCheckpoint()
{
	local EMedKitCheckpoint Checkpoint;

	if (Level.m_eMissionDifficulty != EMISSIONDIFFICULTY_ELITE)
		return false;

	foreach DynamicActors(class'EMedKitCheckpoint', Checkpoint)
		if (Checkpoint.Owner == self)
			return false;

	return true;
}

// Joshua - Spawn actor before saving, so loading the checkpoint finds this medkit used
event CheckpointSave(Controller Instigator)
{
	local EPlayerController PC;

	PC = EPlayerController(Instigator);
	if (PC == None || !CanCheckpoint() || !PC.CanSaveGame())
		return;

	Spawn(class'EMedKitCheckpoint', self);
	PC.ConsoleCommand("QUICKSAVE");
}

cpptext
{
	virtual UBOOL IsAvailable();
	virtual void GetDescription( TArray<FstInteractionInfo>& actions, APlayerController *epc = NULL );
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void Interact( AController *instigator );
	virtual void PostInteract( AController *instigator );
	virtual void SetInteractLocation( APawn *interactPawn );
	virtual UBOOL KeyEvent( const FString &key, EInputAction action, FLOAT delta, INT iKey, UBOOL bAuto );
}
