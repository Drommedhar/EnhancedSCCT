class EBarkManager extends Object
    native;

const BARK_INTERVAL = 10;
const INVALID_BINGO = -1;

struct native MemberBark
{
	var Sound			SingleBark;
	var array<Sound>	BarkSteps;
};

struct native BarkRequest
{
    var EPawn           Members[2];
    var AIEventType     EventID;
    var int             CurrentStep;
    var float           TimeStamp;
    var int             GenericType; //0:NO 1:AUDIO 2:VISUAL	
    var EBarkChoice     BarkChoice;
    var int             Bingo;
    var bool            bLocalized;
    var bool            bRepetition;
    var bool            bNotifyEnding;
    var bool            bMultipleSteps;
	var	int				StressStep;
	var int				Variation;
	var MemberBark		Barks[2];
};

//Barks that have been used recently
struct native UsedBarkInfo
{
	var AIEventType 	EventID;
	var float			NextValidTime;
	var EPawn			Members[2];
	var EBarkChoice		BarkType;
};

var Array < UsedBarkInfo >		RecentBarks;

var Array< BarkRequest > 	CurrentRequestList;
var Array< BarkRequest >	PendingRequests;

//Time HINTS
//var FLOAT					LastSingleBark;
//var FLOAT					LastBarkConversation;
//var FLOAT					LastLocalized;
var FLOAT					LastRepetition;

//History
var Array< int >            BarkTypeMemory;

//Timers
var FLOAT					PendingRequestTimer;
var FLOAT					CurrentRequestTimer;

var	LevelInfo               Level;

native(1575) final function SendBarkRequest(EPawn  Instigator, 
                                            AIEventType EventID, 
                                            optional bool bNotifyEnding, 
                                            optional EPawn Partner, 
                                            optional EBarkChoice eBarkChoice,
											optional int StressStep);

native(3505) final function ClearBarkRequestLists();

cpptext
{
#define IS_ATTACK_BARK(x) ((x > AI_BARK_ATT_START) && (x < AI_BARK_ATT_END))

public:
            void	    SendBarkRequest(AEPawn* poPawn, 
                                        AIEventType EventID, 
                                        UBOOL bNotifyEnding = false, 
                                        UBOOL bAddToMemory = false, 
                                        AEPawn* poPartner = NULL, 
                                        EBarkChoice BarkType = BaC_NONE,
										INT StressStep=0);

            void        ProcessRequestList(FLOAT DeltaTime);
            UBOOL       Tick(FLOAT DeltaTime);
    static  UBOOL       CanCommunicate(AEPawn *poPawn);
            void        ProcessPendingRequests();
            UBOOL       FindNearPawn(FBarkRequest *poRequest,AEPawn* poPawn, AEPawn** ppoPossiblyNearPawn);
            FBarkEvent* GetBarkEvent(AIEventType EventID);
    static  void	    NotifyPattern(AEPawn* poPawn);
			UBOOL	BarkIsInLists(AEPawn* P, AIEventType _EventID);

private:
    UBOOL               FillBarkRequest(FBarkRequest *poRequest, AEPawn* poPawn, 
                                        AIEventType EventID, UBOOL bNotifyEnding, 
                                        AEPawn* poPartner, EBarkChoice eBarkChoice, int StressStep) const;
    UBOOL               CheckBarkValidity(FBarkRequest *poRequest);
    UBOOL               CheckAndAddToPendingRequests(FBarkRequest *poRequest);
    UBOOL               CheckAgainstCurrReqList(INT iPendingRequestIndex);
    UBOOL               IsInCurrentRequestList(AEPawn* poPawn);
    UBOOL               HandleNotifies(FBarkRequest *poRequest);
    UBOOL               TransferToCurrentRequests(FBarkRequest *poRequest, INT& iIndex);
    void			    AssignBarkSet(FBarkRequest *poRequest, FBarkEvent*	poEvent);
	void				AssignBarks(FBarkRequest *poRequest, FBarkEvent* poEvent);
    UBOOL               SelectBark(FBarkRequest *poRequest,FLOAT& fIntervalTime); 
    UBOOL               ProcessLocalisedAndRepetition(FBarkRequest *poRequest, INT& CurrentMember, AEchelonLevelInfo* LInfo);
    UBOOL               HandleSingleStep(FBarkRequest* poRequest, FBarkEvent* poEvent, INT& iCurrentIndex);
    UBOOL               HandleMultiStep(FBarkRequest* poRequest, FBarkEvent* poEvent, INT& iCurrentIndex,
                                        INT& StepStatus, INT& CurrentMember,
                                        INT& OtherMember, AEPawn** ppoRemainingPawn);
    UBOOL               HandleCompletionAndFailure(FBarkRequest* poRequest, INT	StepStatus, INT& iCurrentIndex);
}
