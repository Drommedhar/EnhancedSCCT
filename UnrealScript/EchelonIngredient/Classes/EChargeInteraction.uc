class EChargeInteraction extends EObjectiveInteraction
	native;

var(Objective)	class<EPlaceableCharge> ChargeClass;
var		EPlaceableCharge				charge;
var		bool							bPlacedOnWall;

// Distance detonation stuff
var EPlayerController					PlacedBy;
var(Objective)(Detonation)	bool		bAllowDetonation,
										bIrrelevantToAI;
var(Objective)(Detonation)	float		fDetonationMinRange,
										fDetonationRange,
										fDetonationTimer,
										fDetonationMinRadius,
										fDetonationMaxRadius;
var(Objective)(Detonation)	name		placePatternID,
										placeLabel;

cpptext
{
	virtual UBOOL IsAvailable();
	virtual void GetDescription( TArray<FstInteractionInfo>& actions, APlayerController *epc = NULL );
	virtual void InitInteract( AController *instigator, BYTE actionIdx );
	virtual void Interact( AController *instigator );
	virtual void PostInteract( AController *instigator );
	virtual void SetInteractLocation( APawn *interactPawn );
}

defaultproperties
{
    ChargeClass=Class'EchelonIngredient.EC4'
    fDetonationRange=2000.0000000
    fDetonationTimer=-1.0000000
    fDetonationMinRadius=200.0000000
    fDetonationMaxRadius=1000.0000000
    bDirectional=True
}