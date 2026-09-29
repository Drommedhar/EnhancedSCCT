class ECryoTank extends EGameplayObject
	native;

enum eCryoColor
{
	eCRYOCOLOR_None,
	eCRYOCOLOR_Green,
	eCRYOCOLOR_Red,
	eCRYOCOLOR_Violet,
	eCRYOCOLOR_Blue,
	eCRYOCOLOR_Yellow,
	eCRYOCOLOR_Aqua,
};

enum eBloodType
{
	eCRYOBLOOD_TypeA,
	eCRYOBLOOD_TypeB,
	eCRYOBLOOD_TypeO,
};

enum eCryoDiffLevel
{
	eCRYODIFF_Easy,
	eCRYODIFF_Medium,
	eCRYODIFF_Hard,
};

enum eCryoSide
{
	eCRYOSIDE_A,
	eCRYOSIDE_B,
};

struct native stVialInfo
{
	var() eCryoColor		eVialColor;
	var() vector			VialRelPos;
	var	  int				iRemainingShots;
	var() EGameplayObject	VialObject;
};

struct native stRecipeInfo
{
	var int	iRecipeMixShot;	// Number of shot the player has to mix
	var int	iVialShots;		// Max number of shot per vial
	var int	iNbChances;		// Max number of chances to fail mixture
};

struct native stSteamInfo
{
	var() vector	SteamRelPos;
	var() rotator	SteamRelRot;
};

struct native stRecipeSequence
{
	var() eCryoColor	eColorA;
	var() eCryoColor	eColorB;
	var	  BYTE			__Pad0, __Pad1;
};

var()	eCryoDiffLevel			eCryoTankDiffLevel;		// Selected Difficulty level
var()	array<stSteamInfo>		SteamInfos;				// Steam when cryo tank resets
var()	class<Emitter>			SteamClass;
var()	array<stRecipeInfo>		RecipeDifficultyInfos;	// All difficulty levels info
var		stRecipeInfo			CurrentRecipeInfo;		// Current difficulty level info
var		array<stRecipeSequence>	CurrentMixture;			// Current mixture
var		eBloodType				eAntidoteBlood;			// Randomly chosen blood type
var		array<stRecipeSequence>	AntidoteRecipe;			// Randomly built recipe

var		array<eCryoColor>		ColorsSideA,
								ColorsSideB;

var		ECryoTankSide			TankSideA,				// Link on high res actor
								TankSideB;

var()	EGameplayObject			TestTube;

var()	name					FailedPatternID,		// When mo more chances
								FailedLabel;

var()	float					fMixAllowedDelay;		// Time between sequence mix on each side
var()	float					fResetTime;				// Time it takes to refill
var		float					fResetLeftTime;
var()	float					fLiquidRefillTime;		// For liquid
var		float					fMixTimeStamp;			// Time for first mix
var		bool					bBloodInserted;			// True when valid blood is in
var		bool					bMixCompleted;
var		bool					bResetting;

var		Sound					FillSound;
var		Sound					FinalSound;

native(2810) final function AddAntidoteToNotes();

function Trigger( Actor Other, Pawn EventInstigator, optional name EventID )
{
	if( EventID == 'EVENT_AddNote' )
		AddAntidoteToNotes();
	else
		Super.Trigger(Other, EventInstigator, EventID);
}

event SetDefaults()
{
	if(StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("03_ChemBunker_obj.Electronics.CT_MixerLowRes_00_CHB", class'StaticMesh')));
}

cpptext
{
	virtual void PostBeginPlay();
	virtual UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );
	void GenerateAntidote();
	void MainReset();
	void MainMixVial( const eCryoColor &color );
	void ResetAntidote();
	UBOOL IsValidVial( AECryoTankSide *tankSide ) const;
	eCryoSide GetColorSide( const eCryoColor &color ) const;
	eCryoColor GetRandomColor( const eCryoSide &side ) const;
}

defaultproperties
{
    SteamInfos(0)=(SteamRelPos=(X=0.000000,Y=0.000000,Z=14.000000),SteamRelRot=(Pitch=0,Yaw=16383,Roll=0))
    SteamInfos(1)=(SteamRelPos=(X=0.000000,Y=0.000000,Z=14.000000),SteamRelRot=(Pitch=0,Yaw=-16383,Roll=0))
    SteamClass=Class'EchelonIngredient.EExtinguisherEmitter'
    RecipeDifficultyInfos(0)=(iRecipeMixShot=3,iVialShots=4,iNbChances=5)
    RecipeDifficultyInfos(1)=(iRecipeMixShot=4,iVialShots=6,iNbChances=3)
    RecipeDifficultyInfos(2)=(iRecipeMixShot=5,iVialShots=6,iNbChances=2)
    CurrentRecipeInfo=(iRecipeMixShot=0,iVialShots=0,iNbChances=0)
    ColorsSideA(0)=eCRYOCOLOR_Green
    ColorsSideA(1)=eCRYOCOLOR_Red
    ColorsSideA(2)=eCRYOCOLOR_Violet
    ColorsSideB(0)=eCRYOCOLOR_Blue
    ColorsSideB(1)=eCRYOCOLOR_Yellow
    ColorsSideB(2)=eCRYOCOLOR_Aqua
    fMixAllowedDelay=1.500000
    fResetTime=5.000000
    fLiquidRefillTime=3.000000
    FillSound=Sound'Coop_ChemB_Sfx.Play_Sfx_C03_CryoFeed'
    FinalSound=Sound'Coop_ChemB_Sfx.Play_Sfx_C03_CryoMf'
    bDamageable=False
}
