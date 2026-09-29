//=============================================================================
// SCMagmaInteraction - An interaction for Magma menus.
//=============================================================================

class SCMagmaInteraction extends Interaction
	abstract
    native;

enum EMENUPAGE
{
    EMENUPAGE_NONE,
	EMENUPAGE_MATCHLIST_OFFLINE,
	EMENUPAGE_GAMEMODE,
    EMENUPAGE_SOLOMENU,
    EMENUPAGE_COOPMENU,
    EMENUPAGE_CREATEMATCH_ONLINE,
    EMENUPAGE_CREATEMATCH_LAN,
    EMENUPAGE_CREATEMATCH_SPLIT,
    EMENUPAGE_MATCHLIST_ONLINE,
    EMENUPAGE_CREATEMATCH_OFFLINE,
    EMENUPAGE_MATCHLIST_LAN,   
    EMENUPAGE_QUICKMATCH,
    EMENUPAGE_FRIENDSLIST,
};

enum EMenuEvent
{
	eMenuEvent_EndMission,	
	eMenuEvent_Goggles,
	eMenuEvent_ViewChanged,
	eMenuEvent_InteractListChanged,
	eMenuEvent_WeaponChanged,
	eMenuEvent_Opsat,
	eMenuEvent_Pause,
	eMenuEvent_QuickInventory,
	eMenuEvent_Computer,
	eMenuEvent_Countdown,
    eMenuEvent_FadeToBlack,
    eMenuEvent_ObjectiveChanged,
    eMenuEvent_ObjectiveRead,
    eMenuEvent_NoteChanged,
    eMenuEvent_NoteRead,
    eMenuEvent_Briefing,
    eMenuEvent_InventoryAccepted,
    eMenuEvent_LoadProfile,
    eMenuEvent_SaveGameSuccess,
    eMenuEvent_SaveGameStatus,
    eMenuEvent_LoadGameStatus,
    eMenuEvent_TrainingInfo,
    eMenuEvent_TrainingInfoConfirm,
    eMenuEvent_MessageReceived,
	eMenuEvent_CommunicationReceived,
    eMenuEvent_SyncEvent,
    eMenuEvent_ControllerReconnected,
    eMenuEvent_ControllerDisconnected,
	eMenuEvent_DivergenceDetected,
	eMenuEvent_NetworkDisconnected,
    eMenuEvent_AutoSave,
	eMenuEvent_QuickSave,
	eMenuEvent_QuickLoad,
	eMenuEvent_Reset,	
    eMenuEvent_EndMissionHACK,
    eMenuEvent_ReloadInventoryHACK,
	eMenuEvent_DisableHud,
	eMenuEvent_KeyPad,
	eMenuEvent_ShowInGameChat,
	eMenuEvent_HideInGameChat,
	eMenuEvent_QueryQuit
};


var Array<String>	m_arrMenuPackNames;	// Magma menu packages (xml file to load)
var int				m_pMenusManager;	// Magma menu manager (current context)
var EMENUPAGE       m_eMenuPage;        // Keep track on last known menu page 

// Sounds
var sound			m_sndComputerSelect;
var	sound			m_sndPlayNavigateQInventory;
var	sound			m_sndPlayOpenQInventory;
var	sound			m_sndPlayCloseQInventory;
var sound			m_sndOpenMenu;
var sound			m_sndCloseMenu;
var sound			m_sndSelect;
var sound			m_sndHighlight;
var sound			m_sndOpenPopUp;
var sound			m_sndScrollPopUp;
var sound			m_sndSelectPopUp;
var sound			m_sndYes;
var sound			m_sndNo;
var sound			m_sndProfileLetter;
var sound			m_sndProfileName;
var sound			m_sndOpenSoundMenu;
var sound			m_sndCloseSoundMenu;
var Array<Sound>	m_sndMusicList;


native function bool KeyType( out EInputKey Key );
native function bool KeyEvent(out EInputKey Key, out EInputAction Action, FLOAT Delta);
native function Tick(float DeltaTime);
native function PostRender(canvas Canvas);

cpptext
{
public:	
	static void StaticInit();
	virtual UBOOL Load(UEngine* pEngine);
	virtual UBOOL UnLoad();	
    virtual UBOOL Save(){return false;}
    virtual UBOOL Reload(){return false;}
    virtual UBOOL Travel();
	virtual void Serialize(FArchive& Ar);
    virtual UBOOL Fullscreen(bool bFullscreen) {return false;}
    virtual UBOOL IsFullScreen(){return false;}
    virtual void BlurView(bool bBlur){}
    virtual UBOOL IsPendingOperation(APlayerController* pDestController){return false;}
    virtual UBOOL CanPause(){return false;}
    virtual UBOOL CanSave(){return false;}
    virtual UBOOL CanLoad(){return false;}

	virtual void ThrowMenuEvent(EMenuEvent eEvent, int iParam1 = 0, int iParam2 = 0){};
	virtual void ThrowMenuEvent(APlayerController* pDestController, EMenuEvent eEvent, int iParam1 = 0, int iParam2 = 0){};
	virtual void DisplayEngineError(const FString& fstrError);
	virtual void DisplayLoadingScreen(bool bDisplay, const FString& szMap, bool bShowPressAKey=false);
	virtual bool DisplaySavingScreen(bool bDisplay, const FString& szMsg, UBOOL bShowBack =false);
    virtual bool DisplayLoadGameScreen(bool bDisplay, const FString& szMsg);
	virtual void ShowLoadingPressAKey(bool bShow);
	virtual void SetRandomTip(int iTip);
    virtual void UpdateProgressScreen(FLOAT fProgress);
    virtual UBOOL IsInitialScreenDisplayed(){return false;}
	virtual void RestartMusic(UBOOL bLaunched = false){}
   
	bool AddMaterialToPackage(magma::Package* pPackage, const char* szName, const char* szPath, const char *szForcePath=NULL);
    bool AddMaterialToPackage(magma::Package* pPackage, const char* szName, const UTexture* pTexture);
	bool RemoveMaterialFromPackage(magma::Package* pPackage, const char* szName);
    bool RemoveMaterialFromPackage(magma::Package* pPackage, const magma::Id& iMatId);
	
	UViewport* GetViewport();
    UINT GetViewportID();
	UEngine* GetGameEngine();
	APlayerController* GetController();

	virtual float GetViewportResX();
	virtual float GetViewportResY();

	virtual UBOOL IsInPauseMenu();
	virtual UBOOL IsInBriefing();
	virtual void  PauseBriefing(UBOOL bPause);

protected:
	virtual void ProcessRendering(UCanvas* pCanvas);
	virtual void ProcessTick(FLOAT fDeltaTime);	
	virtual UBOOL ProcessKeyType(EInputKey iKey);
	virtual UBOOL ProcessKeyEvent(EInputKey iKey, EInputAction eState, FLOAT fDelta );	

	virtual UBOOL ProcessInputPressState(EInputKey iKey, FLOAT fDelta);
	virtual UBOOL ProcessInputHoldState(EInputKey iKey, FLOAT fDelta);
	virtual UBOOL ProcessInputReleaseState(EInputKey iKey, FLOAT fDelta);
	virtual UBOOL ProcessInputAxisState(EInputKey iKey, FLOAT fDelta);
}

defaultproperties
{
    m_arrMenuPackNames[0]=""
    bActive=false
    bRequiresTick=true
}