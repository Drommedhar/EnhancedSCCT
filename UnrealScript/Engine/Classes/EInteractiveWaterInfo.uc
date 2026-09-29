class EInteractiveWaterInfo extends Info
	native
	NotPlaceable;

#exec Texture Import File=Textures\water_info.pcx Name=S_WaterInfo Mips=Off MASKED=1 NOCONSOLE

var transient native Bool	bInitialized;
var transient native Bool	bUpdated;
var transient native Bool	bDrawn;
var	transient native Int	PatchSizeX;
var transient native Int	PatchSizeY;
var transient native Int	PatchWidth;
var transient native Int	PatchHeight;
var Int						lTurbulanceFactor;
var Float					fCurrentDeltaT;	
var Float					fTurbulanceAmplitude;	
var Float					fRadius;	
var Float					fRadiusCut;	
var Float					fDamping;	
var Float					fDampingOutsideRadius;	
var Float					fPerturbanceAmplitudeModifier;	
var Float					fPropagationSpeed;	
var() Float					fCellSize;	
var() Byte					WaveHeight;
var() Float					WaterWidth;
var() Float					WaterHeight;
var	Vector					vExtent;
var	Int						RenderOrder;
var transient native array<EWaterPatch>			PatchGrid;
var transient native EWaterPrimitive			Primitive;
var SCX_water_material							WaterMaterial;

cpptext
{
    AEInteractiveWaterInfo(); 
    
	void PostEditChange();
	virtual void Serialize(FArchive& Ar);
	void PostLoad();
	virtual void Destroy();

	UBOOL Tick(FLOAT DeltaTime, enum ELevelTick);

	UPrimitive* GetPrimitive( UBOOL StaticMeshCylinder = false ); 
	void Render(FLevelSceneNode* SceneNode, FRenderInterface* RI, class FVisibilityInterface* VI, TList<FDynamicLight*>* DynamicLights );
	UBOOL LineCheck( FCheckResult &Result, FVector End, FVector Start, FVector Extent);

	void AddDisturbers(FVector& DisturberPos);
	void PropagateForces(void);
	void AdjustBoundaryPosition(void);
	void ComputePatches(void);
	void GeneratePatches(void);
}

///////////////////////////////////////////////////
// default properties /////////////////////////////
///////////////////////////////////////////////////

defaultproperties
{
    bHidden=false
    bUnlit=true
    Texture=Texture'Engine.S_WaterInfo'
}