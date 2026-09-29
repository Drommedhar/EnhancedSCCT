class ESRAKickable extends ESRA
	native
	placeable;

var EGameplayObject			SRAGO;
var() class<EGameplayObject>	SRAGOClass;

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
	virtual UBOOL	ApplyImpulse(const AEAIController* poKicker);
	
}

//-------------------------------------[Matthew Clarke - 15 Mar 2004]-----
// Function : PostBeginPlay
// 
// Description : -
//------------------------------------------------------------------------
function PostBeginPlay()
{
	Super.PostBeginPlay();

	SRAGO = Spawn(SRAGOClass, self, , ToWorld(Vect(0.0f, 0.0f, 0.0f)));
}

defaultproperties
{
    SRAGOClass=Class'EchelonAI.ESoccerBall'
    SRAPatternClass=Class'EchelonAI.ESRAPlayAnimPattern'
    MoveTo_RelativeLocation=(X=100.000000,Y=0.000000,Z=0.000000)
    Anim_AnimName="SoccStNmKi2"
    Anim_RootMotion=True
    Attach_MemberIndex=1
    Attach_BoneName="WeaponBone"
    DrawType=DT_Sprite
}
