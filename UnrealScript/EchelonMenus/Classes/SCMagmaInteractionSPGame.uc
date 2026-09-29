class SCMagmaInteractionSPGame extends SCMagmaInteraction
	native;

native function StaticInit();

event Initialized()
{
	StaticInit();
}

cpptext
{
public:
	virtual UBOOL Load(UEngine* pEngine);
	virtual UBOOL UnLoad();
    virtual UBOOL Save();
	virtual UBOOL Reload();
	virtual void Serialize(FArchive& Ar);
    virtual UBOOL IsPendingOperation(APlayerController* pDestController);
    virtual UBOOL CanPause();
    virtual UBOOL CanSave();
    virtual UBOOL CanLoad();

	virtual void ThrowMenuEvent(EMenuEvent eEvent, int iParam1 = 0, int iParam2 = 0);
	virtual void ThrowMenuEvent(APlayerController* pDestController, EMenuEvent eEvent, int iParam1 = 0, int iParam2 = 0);

	virtual UBOOL IsInPauseMenu();
	virtual UBOOL IsInBriefing();
	virtual void  PauseBriefing(UBOOL bPause);

protected:
	virtual void ProcessRendering(UCanvas* pCanvas);
	virtual void ProcessTick(FLOAT fDeltaTime);
	virtual UBOOL ProcessKeyType(EInputKey iKey);
	virtual UBOOL ProcessKeyEvent(EInputKey iKey, EInputAction eState, FLOAT fDelta );
}

defaultproperties
{
    m_arrMenuPackNames(0)="system_PC.mgb"
    m_arrMenuPackNames(1)="hud_PC.mgb"
    m_arrMenuPackNames(2)="pause_PC.mgb"
    m_arrMenuPackNames(3)="Save_Load_PC.mgb"
    m_arrMenuPackNames(4)="options_PC.mgb"
    m_arrMenuPackNames(5)="opsat_PC.mgb"
    m_arrMenuPackNames(6)="computer_PC.mgb"
    m_arrMenuPackNames(7)="briefing_PC.mgb"
    m_arrMenuPackNames(8)="loadout_single_PC.mgb"
    m_arrMenuPackNames(9)="mission_review_PC.mgb"
    m_sndComputerSelect=Sound'SCX_Hack.Play_Sfx_Hack_Button'
    m_sndPlayNavigateQInventory=Sound'Interface.Play_NavigatePackSac'
    m_sndPlayOpenQInventory=Sound'Interface.Play_OpenPackSac'
    m_sndPlayCloseQInventory=Sound'Interface.Play_ClosePackSac'
    m_sndOpenMenu=Sound'SCX_Menu.Play_Menu_OpenMenu'
    m_sndCloseMenu=Sound'SCX_Menu.Play_Men_CloseMenu'
    m_sndSelect=Sound'SCX_Menu.Play_Men_Select'
    m_sndHighlight=Sound'SCX_Menu.Play_Men_HighLight'
    m_sndOpenPopUp=Sound'SCX_Menu.Play_Men_OpenPopUp'
    m_sndScrollPopUp=Sound'SCX_Menu.Play_Men_Scroll'
    m_sndSelectPopUp=Sound'SCX_Menu.Play_Men_Validate'
    m_sndYes=Sound'SCX_Menu.Play_Men_Yes'
    m_sndNo=Sound'SCX_Menu.Play_Men_No'
    m_sndProfileLetter=Sound'SCX_Menu.Play_Men_ScrollTurn'
    m_sndProfileName=Sound'SCX_Menu.Play_Men_ValidateProfile'
    m_sndOpenSoundMenu=Sound'SCX_Menu.Play_Men_OpenMenuSon'
    m_sndCloseSoundMenu=Sound'SCX_Menu.Play_Men_CloseMenuSon'
    bActive=True
    bVisible=True
}
