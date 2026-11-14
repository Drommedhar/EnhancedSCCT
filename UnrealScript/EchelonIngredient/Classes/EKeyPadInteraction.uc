class EKeyPadInteraction extends EPopObjectInteraction
	native;

var EKeyPad		MyKeyPad;

function LockOwner(bool bLocked)
{
	if (MyKeyPad == None)
		return;

	if (bLocked)
		MyKeyPad.GotoState('s_Use');
	else if (MyKeyPad.GetStateName() != 's_Malfunctioning')//Will go to s_Idle once Timer of s_Malfunctioning is over
		MyKeyPad.GotoState('s_Idle');
}

function bool CanUseOpenDoorType(eOpenDoorType openType)
{
	if (openType == ODT_Normal)
		return true;

	return false;
}

function EnteringInteraction()
{
	if (MyKeyPad != None && InteractionPlayerController != None)
		MyKeyPad.ShowDoorCode(InteractionPlayerController);
}

cpptext
{
	virtual void PostBeginPlay();
	virtual UBOOL IsAvailable();
	virtual void GetDescription( TArray<FstInteractionInfo>& actions, APlayerController *epc = NULL );
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void PostInteract( AController *instigator );
	virtual void SetInteractLocation( APawn *interactPawn );
	virtual UBOOL KeyEvent( const FString &key, EInputAction action, FLOAT delta, INT iKey, UBOOL bAuto );
	int GetValidKey();
	INT FindButtonAtCursorPos();
}

defaultproperties
{
    ViewRelativeLocation=(X=260.000000,Y=-67.000000,Z=0.000000)
    ViewRelativeRotation=(Pitch=0,Yaw=26000,Roll=0)
    PopObjectType=EOBJTYPE_Keypad
}
