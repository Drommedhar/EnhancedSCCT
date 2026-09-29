class ESRAElectrostatic extends ESRA
	native
	placeable;

var EGameplayObject			ElectroGO;

cpptext
{
public:
	virtual UBOOL	GetFocus( const AActor** poFocus,
							  const UBOOL bSecondPart) const;
	virtual	UBOOL	IsAvailable(AEAIController* poController) const;

private:
	virtual UBOOL	GetActionLocation(const AEAIController* poUser, 
									  FVector* pvecLoc,
									  const UBOOL bSecondLocation) const;	
}

//-------------------------------------[Matthew Clarke - 13 Apr 2004]-----
// Function : PostBeginPlay
// 
// Description : -
//------------------------------------------------------------------------
function PostBeginPlay()
{
    Super.PostBeginPlay();

    ElectroGO = EGameplayObject(Owner);
}

defaultproperties
{
    SRAPatternClass=Class'EchelonAI.ESRAElectrostaticPattern'
    MoveTo_RelativeLocation=(X=52.0000000,Y=0.0000000,Z=0.0000000)
    Entry_AnimName="TeleStAlBg2"
    Anim_AnimName="TeleStChkA2"
    AnimB_AnimName="TeleStChkB2"
    Exit_AnimName="TeleStAlEd2"
}