class SCMagmaInteractionPREGame extends SCMagmaInteraction
	native;

var bool			m_bNoCoopMenu;	//Disable coop menu (don't even create them) and show a messagebox that they are unavailable.

struct native SongData
{
	var int			m_iMapId;
	var string		m_strSongName;
	var sound		m_sndSong;
};

var Array<SongData>	m_arrSoundtrackList;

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
    virtual UBOOL Save(){return false;}
    virtual UBOOL Reload(){return false;}
	virtual void Serialize(FArchive& Ar);
    virtual UBOOL CanLoad(){return true;}

    virtual void ThrowMenuEvent(EMenuEvent eEvent, int iParam1 = 0, int iParam2 = 0);
	virtual void ThrowMenuEvent(APlayerController* pDestController, EMenuEvent eEvent, int iParam1 = 0, int iParam2 = 0);

    virtual UBOOL IsInitialScreenDisplayed();
	virtual void RestartMusic(UBOOL bLaunch = false);

protected:
	virtual void ProcessRendering(UCanvas* pCanvas);
	virtual void ProcessTick(FLOAT fDeltaTime);
	virtual UBOOL ProcessKeyType(EInputKey iKey);
	virtual UBOOL ProcessKeyEvent(EInputKey iKey, EInputAction eState, FLOAT fDelta );
}

defaultproperties
{
    m_arrSoundtrackList(0)=(m_iMapId=1,m_strSongName="Search",m_sndSong=Sound'SCX_Mus_01LightHouse.Play_01_StrStress')
    m_arrSoundtrackList(1)=(m_iMapId=1,m_strSongName="Stress",m_sndSong=Sound'SCX_Mus_01LightHouse.Play_01_StrStressHigh')
    m_arrSoundtrackList(2)=(m_iMapId=1,m_strSongName="Fight",m_sndSong=Sound'SCX_Mus_01LightHouse.Play_01_StrFight')
    m_arrSoundtrackList(3)=(m_iMapId=2,m_strSongName="Exploration",m_sndSong=Sound'SCX_Mus_02CargoShip.Play_02_StrExplo')
    m_arrSoundtrackList(4)=(m_iMapId=2,m_strSongName="Search",m_sndSong=Sound'SCX_Mus_02CargoShip.Play_02_StrStress')
    m_arrSoundtrackList(5)=(m_iMapId=2,m_strSongName="Stress",m_sndSong=Sound'SCX_Mus_02CargoShip.Play_02_StrStressHigh')
    m_arrSoundtrackList(6)=(m_iMapId=2,m_strSongName="Fight",m_sndSong=Sound'SCX_Mus_02CargoShip.Play_02_StrFight')
    m_arrSoundtrackList(7)=(m_iMapId=3,m_strSongName="Exploration",m_sndSong=Sound'SCX_Mus_03Bank.Play_03_StrExplo')
    m_arrSoundtrackList(8)=(m_iMapId=3,m_strSongName="Search",m_sndSong=Sound'SCX_Mus_03Bank.Play_03_StrStress')
    m_arrSoundtrackList(9)=(m_iMapId=3,m_strSongName="Stress",m_sndSong=Sound'SCX_Mus_03Bank.Play_03_StrStressHigh')
    m_arrSoundtrackList(10)=(m_iMapId=3,m_strSongName="Fight",m_sndSong=Sound'SCX_Mus_03Bank.Play_03_StrFight')
    m_arrSoundtrackList(11)=(m_iMapId=4,m_strSongName="Exploration",m_sndSong=Sound'SCX_Mus_04Penthouse.Play_04_StrExplo')
    m_arrSoundtrackList(12)=(m_iMapId=4,m_strSongName="Search",m_sndSong=Sound'SCX_Mus_04Penthouse.Play_04_StrStress')
    m_arrSoundtrackList(13)=(m_iMapId=4,m_strSongName="Stress",m_sndSong=Sound'SCX_Mus_04Penthouse.Play_04_StrStressHigh')
    m_arrSoundtrackList(14)=(m_iMapId=4,m_strSongName="Fight",m_sndSong=Sound'SCX_Mus_04Penthouse.Play_04_StrFight')
    m_arrSoundtrackList(15)=(m_iMapId=5,m_strSongName="Exploration",m_sndSong=Sound'SCX_Mus_05Displace.Play_05_StrExplo')
    m_arrSoundtrackList(16)=(m_iMapId=5,m_strSongName="Search",m_sndSong=Sound'SCX_Mus_05Displace.Play_05_StrStress')
    m_arrSoundtrackList(17)=(m_iMapId=5,m_strSongName="Stress",m_sndSong=Sound'SCX_Mus_05Displace.Play_05_StrStressHigh')
    m_arrSoundtrackList(18)=(m_iMapId=5,m_strSongName="Fight",m_sndSong=Sound'SCX_Mus_05Displace.Play_05_StrFight')
    m_arrSoundtrackList(19)=(m_iMapId=6,m_strSongName="Exploration",m_sndSong=Sound'SCX_Mus_06Hokkaido.Play_06_StrExplo')
    m_arrSoundtrackList(20)=(m_iMapId=6,m_strSongName="Search",m_sndSong=Sound'SCX_Mus_06Hokkaido.Play_06_StrStress')
    m_arrSoundtrackList(21)=(m_iMapId=6,m_strSongName="Stress",m_sndSong=Sound'SCX_Mus_06Hokkaido.Play_06_StrStressHigh')
    m_arrSoundtrackList(22)=(m_iMapId=6,m_strSongName="Fight",m_sndSong=Sound'SCX_Mus_06Hokkaido.Play_06_StrFight')
    m_arrSoundtrackList(23)=(m_iMapId=7,m_strSongName="Exploration",m_sndSong=Sound'SCX_Mus_07Battery.Play_07_StrExplo')
    m_arrSoundtrackList(24)=(m_iMapId=7,m_strSongName="Search",m_sndSong=Sound'SCX_Mus_07Battery.Play_07_StrStress')
    m_arrSoundtrackList(25)=(m_iMapId=7,m_strSongName="Stress",m_sndSong=Sound'SCX_Mus_07Battery.Play_07_StrStressHigh')
    m_arrSoundtrackList(26)=(m_iMapId=7,m_strSongName="Fight",m_sndSong=Sound'SCX_Mus_07Battery.Play_07_StrFight')
    m_arrSoundtrackList(27)=(m_iMapId=10,m_strSongName="Exploration",m_sndSong=Sound'SCX_Mus_12Bathouse.Play_12_StrExplo')
    m_arrSoundtrackList(28)=(m_iMapId=10,m_strSongName="Exploration2",m_sndSong=Sound'SCX_Mus_12Bathouse.Play_12_StrExploVar')
    m_arrSoundtrackList(29)=(m_iMapId=10,m_strSongName="Search",m_sndSong=Sound'SCX_Mus_12Bathouse.Play_12_StrStress')
    m_arrSoundtrackList(30)=(m_iMapId=10,m_strSongName="Stress",m_sndSong=Sound'SCX_Mus_12Bathouse.Play_12_StrStressHigh')
    m_arrSoundtrackList(31)=(m_iMapId=10,m_strSongName="Fight",m_sndSong=Sound'SCX_Mus_10BathHouse.Play_10_StrFight')
    m_arrSoundtrackList(32)=(m_iMapId=11,m_strSongName="Exploration",m_sndSong=Sound'SCX_Mus_11KokuboSosho.Play_11_StrExplo')
    m_arrSoundtrackList(33)=(m_iMapId=11,m_strSongName="Search",m_sndSong=Sound'SCX_Mus_11KokuboSosho.Play_11_StrStress')
    m_arrSoundtrackList(34)=(m_iMapId=11,m_strSongName="Stress",m_sndSong=Sound'SCX_Mus_11KokuboSosho.Play_11_StrStressHigh')
    m_arrSoundtrackList(35)=(m_iMapId=11,m_strSongName="Fight",m_sndSong=Sound'SCX_Mus_11KokuboSosho.Play_11_StrFight')
    m_arrMenuPackNames(0)="system_PC.mgb"
    m_arrMenuPackNames(1)="main_PC.mgb"
    m_arrMenuPackNames(2)="online_PC.mgb"
    m_arrMenuPackNames(3)="options_PC.mgb"
    m_arrMenuPackNames(4)="Save_Load_PC.mgb"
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
    m_sndMusicList(0)=Sound'SCX_Mus_01LightHouse.Play_01_StrExplo'
    m_sndMusicList(1)=Sound'SCX_Mus_02CargoShip.Play_02_StrExplo'
    m_sndMusicList(2)=Sound'SCX_Mus_03Bank.Play_03_StrExplo'
    m_sndMusicList(3)=Sound'SCX_Mus_04Penthouse.Play_04_StrExplo'
    m_sndMusicList(4)=Sound'SCX_Mus_05Displace.Play_05_StrExplo'
    m_sndMusicList(5)=Sound'SCX_Mus_06Hokkaido.Play_06_StrExplo'
    m_sndMusicList(6)=Sound'SCX_Mus_07Battery.Play_07_StrExplo'
    m_sndMusicList(7)=Sound'SCX_Mus_12Bathouse.Play_12_StrExplo'
    m_sndMusicList(8)=Sound'SCX_Mus_11KokuboSosho.Play_11_StrExplo'
    bActive=True
    bVisible=True
}
