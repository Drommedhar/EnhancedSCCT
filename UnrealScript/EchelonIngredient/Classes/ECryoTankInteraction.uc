class ECryoTankInteraction extends EPopObjectInteraction
	placeable
	native;

enum eCryoTankLetter
{
	eCryo_A,
	eCryo_B,
};

var()	ECryoTank		MainCryoTank;
var()	EGameplayObject	CryoConsole;
var()	eCryoTankLetter	CryoLetter;
var		ECryoTankSide	PlayerCryoSide;

cpptext
{
	virtual void GetDescription( TArray<FstInteractionInfo>& actions, APlayerController *epc = NULL );
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void Interact( AController *instigator );
	virtual void PostInteract( AController *instigator );
	virtual void SetInteractLocation( APawn *interactPawn );
	virtual UBOOL KeyEvent( const FString &key, EInputAction action, FLOAT delta, INT iKey, UBOOL bAuto );
}

defaultproperties
{
    ViewRelativeLocation=(X=600.000000,Y=-135.000000,Z=-64.000000)
    ViewRelativeRotation=(Pitch=0,Yaw=12500,Roll=0)
    PopObjectType=EOBJTYPE_CryoTank
}
