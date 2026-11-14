class ERetinalScannerInteraction extends EInteractObject
	native;

var ERetinalScanner		Scanner;

function bool CanUseOpenDoorType(eOpenDoorType openType)
{
	if (openType == ODT_Normal)
		return true;

	return false;
}

cpptext
{
	virtual void PostBeginPlay();
	virtual UBOOL IsAvailable();
	virtual void GetDescription( TArray<FstInteractionInfo>& actions, APlayerController *epc = NULL );
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void Interact( AController *instigator );
	virtual void PostInteract( AController *instigator );
	virtual void SetInteractLocation( APawn *interactPawn );
	void GetScanner();
}

defaultproperties
{
    iPriority=4000
}