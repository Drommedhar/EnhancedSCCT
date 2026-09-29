class EOceanWaterInfo extends Info
	native
	DontSortProp
	placeable;

#exec Texture Import File=Textures\water_info.pcx Name=S_WaterInfo Mips=Off MASKED=1 NOCONSOLE

struct native WaterWaveInfo
{
	var() Float Height;
	var() Float Length;
	var() Float Angle;
	var() Float Speed;
};

var	transient native Int	PatchSizeX;
var transient native Int	PatchSizeY;
var transient native Int	PatchWidth;
var transient native Int	PatchHeight;
var const OceanPatchSet		m_patchSet;
var() Float					WaterWidth;
var() Float					WaterHeight;
var() Float					WaveHeight;
var() Float					WaveAngle;
var() Float					WaveSpeed;
var() WaterWaveInfo			WaveInfo[4];
var Vector					vExtent;
var() SCX_water_material	WaterMaterial;
var() bool					DistanceBlendingEnabled;
var() float					DistanceBlendingStart;
var() float					DistanceBlendingEnd;
var() Color					DistanceBlendingColor;
var() array<ZoneInfo>		ZoneList;

cpptext
{
    AEOceanWaterInfo(); 
    
	void PostEditChange();
	virtual void Serialize(FArchive& Ar);
	void PostLoad();
	virtual void Destroy();

	UBOOL Tick(FLOAT DeltaTime, enum ELevelTick);

	void Render(FLevelSceneNode* SceneNode, FRenderInterface* RI, class FVisibilityInterface* VI, TList<FDynamicLight*>* DynamicLights );
	UBOOL LineCheck( FCheckResult &Result, FVector End, FVector Start, FVector Extent);

	void GetWaveHeightValue(class UEWaterPatch* iptWaterPatch, FVector VirtualWaterCenter);
	void InitWaterWaveSource(void);
	
	FBox	GetBoundingBox();
	FSphere	GetBoundingSphere();

    UBOOL CollectTextures(TArray<UTexture*> &tex, const FZoneBits *_zonebits);
}

///////////////////////////////////////////////////
// default properties /////////////////////////////
///////////////////////////////////////////////////

defaultproperties
{
    WaveHeight=50.000000
    WaveSpeed=0.500000
    WaveInfo(0)=(Height=1.000000,Length=1043.000000,Angle=6.000000,speed=1.012300)
    WaveInfo(1)=(Height=1.000000,Length=823.000000,Angle=3.000000,speed=1.139200)
    WaveInfo(2)=(Height=1.000000,Length=934.000000,Angle=10.000000,speed=1.537200)
    WaveInfo(3)=(Height=1.000000,Length=1234.000000,Angle=-15.000000,speed=1.850100)
    DistanceBlendingStart=6000.000000
    DistanceBlendingEnd=10000.000000
    bIsOceanWaterInfo=True
    bHidden=False
    bUnlit=True
    Texture=Texture'Engine.S_WaterInfo'
}
