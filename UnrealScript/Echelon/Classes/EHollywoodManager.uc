
class EHollywoodManager extends Object
        native;

// Structures
struct HOLLYWOOD_OBJECT_INFO
{
    var EGameplayObject     Object;             // The object
    var float               fScore;             // Its Hollywood factor
};

struct HOLLYWOOD_ACTOR_INFO
{
    var EAIController                   User;   // The NPC
    var array<INT>    CurrentlyReachableProps;  // The props its could shoot, right now
};

const HOLLYWOOD_CONE_COSINE = 0.923f;


// Member Variables
var array<HOLLYWOOD_ACTOR_INFO>     HollywoodActorList;
var array<HOLLYWOOD_OBJECT_INFO>    HollywoodPropList;
var LevelInfo                       LevelRef; 

var int                             iActorUpdateIndex;  // Index for update purposes
var int                             iObjectUpdateIndex; // Index for update purposes

// C++ Interface
cpptext
{


public:
    UBOOL   SubscribeActor(AEAIController* poHWActor);
    UBOOL   UnsubscribeActor(const AEAIController* poHWActor);
    UBOOL   SubscribeProp(AEGameplayObject* poHWProp);
    UBOOL   UnsubscribeProp(const AEGameplayObject* poHWProp);
    UBOOL   FindPropToShoot(const AEAIController* poShooter,
                            const AEGameplayObject** ppoPropToShoot,
                            FVector* poDirection,   
                            FLOAT*   pfHollywoodScore);
    UBOOL   Update();
    UEHollywoodManager();

private:
    UBOOL   FindActor(const AEAIController* poHWActor,  
                       FHOLLYWOOD_ACTOR_INFO** ppoHWActorInfo);
    UBOOL   UpdateObjectScore(FHOLLYWOOD_OBJECT_INFO* poHWObject);
    UBOOL   UpdateOneActorObjectCouple();
    UBOOL   AddActorObjectCouple(INT iActorIndex, INT iObjectIndex);
    UBOOL   RemoveActorObjectCouple(INT iActorIndex, INT iObjectIndex);
    UBOOL   CheckIndexes();
    UBOOL   ShowDebug() const;
    UBOOL   AreActorAndObjectSameOrConnectedZones() const;
    UBOOL   CheckConeAndTrace() const;
    UBOOL   ObjectIsInActorsCone(INT iObjectIndex, const AEAIController& roActor) const;

    static  QSORT_RETURN CDECL HollywoodPropCompare(const INT* piHollywoodPropA, 
                                                    const INT* piHollywoodPropB);
    static  UEHollywoodManager* s_poStaticRef;

}
