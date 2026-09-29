class EHackingGameplay extends EGameplayObject
	native;

#exec OBJ LOAD FILE=..\Sounds\SCX_Hack.uax
#exec OBJ LOAD FILE=..\Sounds\SCX_Barks_Sam.uax

// Visual stuff
enum eHackPart
{
	// object
	eHACK_Device,
	eHACK_Plug,
	eHACK_AntennaLight,
	eHACK_ProgressBar,
	eHACK_Locked,
	eHACK_UnLocked,
	eHACK_Lock_0,
	eHACK_Lock_1,
	eHACK_Lock_2,
	eHACK_Lock_3,
	eHACK_Lock_4,
	eHACK_Lock_5,
	eHACK_Lock_6,
	eHACK_Lock_7,
	eHACK_Lock_8,
	// numbers
	eHACK_Dot,
	eHACK_10,
	eHACK_20,
	eHACK_30,
	eHACK_40,
	eHACK_66,
	eHACK_67,
	eHACK_68,
	eHACK_69,
	eHACK_191,
	eHACK_192,
	eHACK_193,
	eHACK_194,
	eHACK_NbSel_3,
	eHACK_NbSel_2,
	eHACK_Sel,
};

struct native stVisualIP
{
	var array<EGameplayObject>	IpNumbers;
};

var()	EPlayerController		Hacker;					// Pointer on PlayerController
var()	EGameplayObject			HackedObject;			// Current gameplay object being hacked
var		EGameplayObject			HackDevice,				// Right side device
								Plug,					// Visible or not if hack is on object or distant hack
								AntennaLight,
								HackPalmSel,
								IconProgressTime,		// Time elapsed bar
								IconLockStatus,			// Lock/Unlock icon
								IconLockQty;			// Nb lock left icon
var		array<EGameplayObject>	HackDeviceSels;
var		array<StaticMesh>		HighResMeshes;			// All meshes
var		vector					PalmTopStartPos,		// Start position for the upper palm screen
								PalmBottomStartPos,		// Start position for the lower palm screen
								DeviceProgressPos,
								DeviceStartPos,			// Start position on the device screen
								DeviceStatusPos,		// Lock/Unlock icon position
								LockLeftPos;			// Lock left indicator icon
var		float					CodeWidth,
								DotWidth,
								RowHeight;
//
// Framework
//
enum eHackingResult
{
	HCKRES_ChosenPassBit,
	HCKRES_Aborted,
	HCKRES_FailTimeOut,
};

struct native stHackingInfo
{
	var() float					fUpdateStep;
	var() float					fDuration;
	var() int					iNbLocks;
	var() float					fAbortRange;
};

struct native stHackingPassBit
{
	var() array<INT>			PassBits;
	var	  stVisualIP			IP;
	var() bool					bEliminated;
};

struct native stHackingTextBit
{
	var() array<eHackPart>		EnumBit;
	var() array<string>			TextBit;
};

var() array<stHackingInfo>		HackingInfos;		// Static Difficulty level hack definition
var() array<stHackingPassBit>	HackingPassBits;	// Generated from difficulty level
var() array<stHackingTextBit>	ColumnNumbers;

var() stHackingInfo				CurrentHackInfo;	// Current hackinfo from Setup'ed diff level
var() int						iChosenPassBit;		// THE passbit to find
var() int						iSelectedPassBit,	// Current passbit selection
								iSelectedBit;		// Current Bit selection
var() float						fCurrentDuration;	// From 0 to CurrentHackInfo.fDuration
var() float						fUpdateElapsedTime;	// Incremental counter for BITSET update
var() stHackingPassBit			BitSet;				// Boxed exposed bits
var() array<bool>				LockedBits;			// Locked bits from BitSet

var() bool						bActive;			// Allow keeping hacking around. True when in-gameplay, false otherwise

//Hacking Sounds
var	Sound						HackLoop;
var Sound						StopHackLoop;
var Sound						HackLock;
var Sound						HackSuccess;

const MAX_PASSBITS				= 16;
const HackingInteraction		= 99;

function PostBeginPlay()
{
	InteractionClass = class<EInteractObject>(DynamicLoadObject("EchelonIngredient.EHackingInteraction", class'Class'));
	Super.PostBeginPlay();
}

auto state s_Idle
{}

cpptext
{
	virtual UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );
	void Setup( AEPlayerController *epc, const struct FstHackedDevice *hd, const UBOOL &bAddDiffLevel);
	// Visual
	void UpdatePart( AEGameplayObject** part, AActor *partBase, const BYTE &val, const FVector &pos=FVector::FVector0, const FRotator &rot=0 );
	void UpdateScannedIP( const UBOOL &bInit=false );
	void UpdateBitsetIP( const UBOOL &bInit=false );
	void UpdateProgressBar();
	// Framework
	void UpdateBitsetBox( const UBOOL &bInit );
	INT GetNewSelection( const UBOOL &bUp, const UBOOL &bAuto=false );
	INT GetNewBit( const UBOOL &bLeft );
	FLOAT GetProgress() const;
	UBOOL IsAbortable() const;
	void SetHackingResult( const eHackingResult &res, UBOOL bCallPost=true );
	void LockBit();
	eHackPart GetEnumPart( const INT &bit, INT c ) const;
	TCHAR* GetEnumString( const INT &bit, INT c ) const;

	virtual void CustomizeViewPosRot( FVector &relPos, FRotator &relRot );
}

event PlayHackFailure()
{
	EPlayerController(Owner).EPawn.PlaySound( Sound'SCX_Hack.Play_Sfx_Hack_Nok', SLOT_Interface );
	if(!Level.bMultiplayerMap)
		EPlayerController(Owner).EPawn.AddSoundRequest( Sound'SCX_Barks_Sam.Play_random_Sam_Man_HackFail', SLOT_Barks, 1.5f);
}

defaultproperties
{
    HighResMeshes(0)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HackingDevice2'
    HighResMeshes(1)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HackingD_Plug'
    HighResMeshes(2)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HD_AntenaLight'
    HighResMeshes(3)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HD_Loading'
    HighResMeshes(4)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HD_Locked'
    HighResMeshes(5)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HD_UnLocked'
    HighResMeshes(7)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HD_1'
    HighResMeshes(8)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HD_2'
    HighResMeshes(9)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HD_3'
    HighResMeshes(10)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HD_4'
    HighResMeshes(11)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HD_5'
    HighResMeshes(12)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HD_6'
    HighResMeshes(13)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HD_7'
    HighResMeshes(14)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HD_8'
    HighResMeshes(15)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HDNumber_point'
    HighResMeshes(16)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HDNumber_10'
    HighResMeshes(17)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HDNumber_20'
    HighResMeshes(18)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HDNumber_30'
    HighResMeshes(19)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HDNumber_40'
    HighResMeshes(20)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HDNumber_66'
    HighResMeshes(21)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HDNumber_67'
    HighResMeshes(22)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HDNumber_68'
    HighResMeshes(23)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HDNumber_69'
    HighResMeshes(24)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HDNumber_191'
    HighResMeshes(25)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HDNumber_192'
    HighResMeshes(26)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HDNumber_193'
    HighResMeshes(27)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HDNumber_194'
    HighResMeshes(28)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HDNumber_Frame1'
    HighResMeshes(29)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HDNumber_Frame2'
    HighResMeshes(30)=StaticMesh'Ingredients_obj.HackingDevice.SCX_HD_Choice'
    PalmTopStartPos=(X=4.000000,Y=-10.000000,Z=88.000000)
    PalmBottomStartPos=(X=1.000000,Y=-10.000000,Z=-8.000000)
    DeviceProgressPos=(X=-24.000000,Y=-87.000000,Z=-42.500000)
    DeviceStartPos=(X=-24.000000,Y=-88.000000,Z=-46.500000)
    DeviceStatusPos=(X=-24.000000,Y=-136.000000,Z=-45.500000)
    LockLeftPos=(X=-24.000000,Y=-137.000000,Z=-50.500000)
    CodeWidth=12.000000
    DotWidth=4.000000
    RowHeight=8.000000
    HackingInfos(0)=(fUpdateStep=1.500000,fDuration=26.000000,iNbLocks=8,fAbortRange=1.000000)
    HackingInfos(1)=(fUpdateStep=1.400000,fDuration=24.000000,iNbLocks=7,fAbortRange=0.950000)
    HackingInfos(2)=(fUpdateStep=1.300000,fDuration=22.000000,iNbLocks=6,fAbortRange=0.900000)
    HackingInfos(3)=(fUpdateStep=1.200000,fDuration=20.000000,iNbLocks=5,fAbortRange=0.850000)
    HackingInfos(4)=(fUpdateStep=1.100000,fDuration=18.000000,iNbLocks=4,fAbortRange=0.800000)
    HackingInfos(5)=(fUpdateStep=1.000000,fDuration=16.000000,iNbLocks=3,fAbortRange=0.750000)
    HackingInfos(6)=(fUpdateStep=0.900000,fDuration=14.000000,iNbLocks=2,fAbortRange=0.700000)
    HackingInfos(7)=(fUpdateStep=0.800000,fDuration=12.000000,iNbLocks=1,fAbortRange=0.650000)
    HackingInfos(8)=(fUpdateStep=0.700000,fDuration=10.000000,fAbortRange=0.600000)
    ColumnNumbers(0)=(EnumBit=(eHACK_191,eHACK_192,eHACK_193,eHACK_194),TextBit=("191","192","193","194"))
    ColumnNumbers(1)=(EnumBit=(eHACK_66,eHACK_67,eHACK_68,eHACK_69),TextBit=("66","67","68","69"))
    ColumnNumbers(2)=(EnumBit=(eHACK_10,eHACK_20,eHACK_30,eHACK_40),TextBit=("10","20","30","40"))
    ColumnNumbers(3)=(EnumBit=(eHACK_10,eHACK_20,eHACK_30,eHACK_40),TextBit=("10","20","30","40"))
    HackLoop=Sound'SCX_Hack.Play_Sfx_Hack_Loop'
    StopHackLoop=Sound'SCX_Hack.StopNGo_Sfx_Hack_End'
    HackLock=Sound'SCX_Hack.Play_Sfx_Hack_Lock'
    HackSuccess=Sound'SCX_Hack.Play_Sfx_Hack_Ok'
    bElectricObject=True
    bUseCollision=False
    StaticMesh=StaticMesh'Ingredients_obj.HackingDevice.SCX_HackingDevice1'
    HeatIntensity=0.600000
}
