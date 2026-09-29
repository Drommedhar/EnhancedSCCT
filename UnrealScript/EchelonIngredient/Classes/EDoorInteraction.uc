class EDoorInteraction extends EInteractObject
	NoAutoLoad // will load itself and dependent classes only if in the map
	native;

enum eDoorActions
{
	DACT_Open,
	DACT_OpenSlide,
	DACT_Stealth,
	DACT_Bash,
	DACT_Break,
	DACT_Close,
	DACT_CloseSlide,
	DACT_Pick,
	DACT_Optic,
};

var EBaseDoor			MyDoor;
var Controller			MyOpener;
var eDoorActions		MyActionType;
var bool				bLeftSide;
var	bool				bStealthForceClose;
var bool				OccFading;
var float				TargetParam;

function Tick( float DeltaTime )
{
	Super.Tick(DeltaTime);

	if ( OccFading )
	{
		if ( TargetParam == 1.0f )
		{
			MyDoor.ForcedOpeningFactor += DeltaTime * 3;

			if ( MyDoor.ForcedOpeningFactor > 1.0f )
			{
				MyDoor.ForcedOpeningFactor = 1.0f;
				OccFading = false;
			}
		}
		else if ( TargetParam == 0.0f )
		{
			MyDoor.ForcedOpeningFactor -= DeltaTime / 2;

			if ( MyDoor.ForcedOpeningFactor < 0.0f )
			{
				MyDoor.ForcedOpeningFactor = 0.0f;
				OccFading = false;
			}
		}
	}
}

function bool CanUseOpenDoorType(eOpenDoorType openType)
{
	//every type is ok 
	return true;
}

function CallEndEvent()
{
	if(MyOpener!=None)
		MyOpener.EndEvent();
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
	virtual void SetActionIdx( BYTE actionIdx );
	virtual UBOOL KeyEvent( const FString &key, EInputAction action, FLOAT delta, INT iKey, UBOOL bAuto );
	virtual UBOOL IsLocked();
	FVector GetEndLocation( APawn *interactPawn ) const;
}

defaultproperties
{
    iPriority=5000
    ExclusiveMask=219
}