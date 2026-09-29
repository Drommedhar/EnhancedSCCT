class ESRA extends Actor
	native;

// Constants
const						SRA_TIMEOUT	= 1.0f;

// Variables
var float					fLastPlayedTime;
var bool					bCachedVisibility;
var bool					bCurrentlyUsed;
var EPattern				SRAPattern;
var class<EPattern>			SRAPatternClass;

var	vector					MoveTo_RelativeLocation; 

var Name                    Entry_AnimName;

var	Name					Anim_AnimName;
var	Sound					Anim_Sound;
var bool					Anim_RootMotion;
var	Name					AnimB_AnimName;
var	Sound					AnimB_Sound;
var bool					AnimB_RootMotion;

var Name                    Exit_AnimName;

var	Name					MoveToB_AnimName;

var int						Attach_MemberIndex;
var Name					Attach_BoneName;

// C++ interface
cpptext
{
public:
			UBOOL	CalculateVisibility(const AGameInfo* poGameInfo);
			UBOOL   GetCachedVisibility() const;
	virtual	UBOOL	IsAvailable(AEAIController* poController) const;
			UBOOL	Setup(AEAIController* poUser, AEAIController* poOptionalUser = NULL);
			UBOOL	Use();
			UBOOL	ReleaseOwnerLock();
	    	UBOOL   AttachOn();
	    	UBOOL   AttachOff();
			UBOOL	AnimNotify(const AEAIController* poNotifier) const;
	virtual UBOOL	GetFocus(const AActor** poFocus,
							 const UBOOL bSecondPart) const; 
	virtual UBOOL	GetAttachee(AActor** poAttachee);
    virtual UBOOL	GetActionLocation(const AEAIController* poUser, 
                                      FVector* pvecLoc, 
                                      const UBOOL bSecondAction) const; 

private:
			UBOOL	IsVisibleTo(const AEPlayerController* poPC) const;

	virtual UBOOL	ApplyImpulse(const AEAIController* poKicker){return false;}
}


// Native functions
native(2305) final function vector GetActionLocation(EAIController PotentialUser, 
													 optional bool bSecondAction);
native(2306) final function ApplyImpulse(EAIController Kicker);
native(2307) final function ReleaseOwnerLock();
native(2308) final function AttachOn();
native(2309) final function AttachOff();
native(2310) final function Actor GetFocus(optional bool bSecondPart);
native(2311) final function AnimNotify(EAIController Notifier);



//-------------------------------------[Matthew Clarke - 01 Mar 2004]-----
// Function : PostBeginPlay
// 
// Description : -
//------------------------------------------------------------------------
function PostBeginPlay()
{
	Super.PostBeginPlay();

	SRAPattern = Spawn(SRAPatternClass, self);

	EchelonLevelInfo(Level).LevelAIManager.SubscribeToSRAManager(self);
}

//-------------------------------------[Matthew Clarke - 01 Mar 2004]-----
// Function : Destroyed
// 
// Description : -
//------------------------------------------------------------------------
function Destroyed()
{
	Super.Destroyed();

	EchelonLevelInfo(Level).LevelAIManager.UnSubscribeToSRAManager(self);
}

defaultproperties
{
    bDirectional=True
    DrawType=DT_None
}
