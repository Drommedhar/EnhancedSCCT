class ECryoTankSide extends EGameplayObject
	dependsOn(ECryoTank)
	native;

var stVialInfo				TestTube;
var	array<stVialInfo>		VialInfos;

var	int						iSelectedVial,			// Current selected vial liquid
							iSelMin,				// To prevent selecting other player's vial
							iSelMax;
var	EPlayerController		Mixer;					// Player using it
var	ECryoTank				MainCryoTank;			// Main tank to send message to

// Assets
var		StaticMesh			VialLiquidMesh,
							TestTubeLiquidMesh;
var		Material			selMaterial;			// Skin to change on vial liquid

auto state s_Idle
{
}

event SetDefaults()
{
	if (StaticMesh == None || StaticMesh.Name == 'g_o')
	{
		SetStaticMesh(StaticMesh(DynamicLoadObject("IngredientsCoop_Obj.CHB_Mixer.CryoTankMixer_00_CHB", class'StaticMesh')));
		selMaterial = SCX_glow_material(DynamicLoadObject("IngredientsCoop_Tex.CHB_Mixer.CryoGreenSelection_00_CHB", class'SCX_glow_material'));
	}
	if (VialLiquidMesh == None)
		VialLiquidMesh = StaticMesh(DynamicLoadObject("IngredientsCoop_Obj.CHB_Mixer.CryoTankLiquid_01_CHB", class'StaticMesh'));
	if (TestTubeLiquidMesh == None)
		TestTubeLiquidMesh = StaticMesh(DynamicLoadObject("IngredientsCoop_Obj.CHB_Mixer.CryoTankLiquid_07_CHB", class'StaticMesh'));
}

cpptext
{
	virtual UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );
	void CreatePart( FstVialInfo *info );
	void LinkToTank( AECryoTank *mainTank, class AECryoTankInteraction *cryoInt, AEPlayerController *epc );
	void InitAll();
	void SelectVial( const UBOOL &bNext );
	void RefreshVials();
	void MixVial();
	void MixAntidote();
	virtual void CustomizeViewPosRot( FVector &relPos, FRotator &relRot );
	virtual UBOOL CollectTextures(TArray<UTexture*> &tex, const FZoneBits *_zonebits = NULL);
}

defaultproperties
{
    TestTube=(eVialColor=eCRYOCOLOR_None,VialRelPos=(X=5.840000,Y=0.125000,Z=165.139999),iRemainingShots=0,VialObject=None)
    VialInfos(0)=(eVialColor=eCRYOCOLOR_Green,VialRelPos=(X=-138.171997,Y=83.382004,Z=58.738998),iRemainingShots=0,VialObject=None)
    VialInfos(1)=(eVialColor=eCRYOCOLOR_Red,VialRelPos=(X=6.227000,Y=166.460007,Z=58.738998),iRemainingShots=0,VialObject=None)
    VialInfos(2)=(eVialColor=eCRYOCOLOR_Violet,VialRelPos=(X=151.093002,Y=83.382004,Z=58.738998),iRemainingShots=0,VialObject=None)
    VialInfos(3)=(eVialColor=eCRYOCOLOR_Blue,VialRelPos=(X=150.255753,Y=-83.663116,Z=58.738998),iRemainingShots=0,VialObject=None)
    VialInfos(4)=(eVialColor=eCRYOCOLOR_Yellow,VialRelPos=(X=5.621000,Y=-168.126007,Z=58.738998),iRemainingShots=0,VialObject=None)
    VialInfos(5)=(eVialColor=eCRYOCOLOR_Aqua,VialRelPos=(X=-138.171997,Y=-83.383003,Z=58.738998),iRemainingShots=0,VialObject=None)
    bUseCollision=False
}
