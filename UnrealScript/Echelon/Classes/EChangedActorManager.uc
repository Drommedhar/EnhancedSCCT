class EChangedActorManager extends Actor
    native;

var int		CurrentStep;

//ChangedActor stats
var int     SingleLineCheckCount;
var int     PointLuminosityCount;
var int     PointLuminositySaved;
var bool    bAlreadyRenderDebug;
var float   fProcessTime;

var EAIEvent tmpAEAIEvent;

struct native UserInfo
{
	var Actor				User;
	var INT					iScanType;
	var bool				bTestLuminosity;
	var array<actor>		ValidTo;
};

var array<UserInfo>		    UserList;
var int		iScanFlags;
var bool	bGoToNexActor;
var actor	CurrentProcessedActor;
var bool	bProcessingChangedActor;

native(1579) final function Init();
native(2334) final function AddToAcknowledgeList(actor CurrentUser, actor ChangedActor);
native(2335) final function RemoveFromAcknowledgeList(actor CurrentUser, actor ChangedActor);
native(2342) final function RemoveFromAllUsersAcknowledgeList(actor exChangedActor, optional actor ExcepThisUser);
native(2343) final function SyncAcknowledgedList(actor NPC_One, actor NPC_Two);
native(2348) final function CheckAcknowledgeList(actor CurrentUser);

cpptext
{
	enum eChangedFlags
	{
		ECHANGEFLAGS_Players		= 0x00000001,
		ECHANGEFLAGS_NPCs			= 0x00000002,
		ECHANGEFLAGS_ChangedNPCs	= 0x00000004,
		ECHANGEFLAGS_ChangedObjects = 0x00000008,
	};

    void    Subscribe(AActor *pActor, eScannedActorType ScanType, UBOOL	bTestLuminosity);
    void    UnSubscribe(AActor *pActor);
    void    ProcessChangedActor();
    UBOOL   IsInChangedActorList(AActor* poToCheck);
    INT     UpdateProcessVars(eScannedActorType ScanType) const;
    UBOOL   FindNextProcessActor(AActor** ppActor, UBOOL bProcessingChangedActor);
    void    AddToAcknowledgeList(AActor* CurrentUser, AActor* ChangedActor);
    void    RemoveFromAcknowledgeList(AActor* CurrentUser, AActor* ChangedActor);
    void	RemoveFromAllUsersAcknowledgeList(AActor* exChangedActor, AActor* ExcepThisUser=NULL);
	void	SyncAcknowledgedList(AActor* NPC_One, AActor* NPC_Two);
	void	CheckAcknowledgeList(AActor* CurrentUser);
#ifndef RETAIL
    void    RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif
}

defaultproperties
{
    bHidden=true
    bIgnoreStasis=true
}