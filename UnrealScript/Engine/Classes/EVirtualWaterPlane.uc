class EVirtualWaterPlane extends Info
	native
	NotPlaceable;

var transient native Bool	bInitialized;
var transient native Bool	bUpdated;
var transient native Bool	bDrawn;
var	transient native Int	PatchSizeX;
var transient native Int	PatchSizeY;
var transient native Int	PatchWidth;
var transient native Int	PatchHeight;
var() Float					fRadius;	
var() Float					fCellSize;	
var() Vector				vExtent;
var() Vector				vCenter;
var transient native array<EWaterPatch>	PatchGrid;
var transient native EVirtualWaterPrimitive	Primitive;

cpptext
{
    AEVirtualWaterPlane(); 
    
	UPrimitive* GetPrimitive( UBOOL StaticMeshCylinder = false ); 
	virtual void Destroy();
	
	void AddDisturbers(FVector& DisturberPos);
	void SetWaterExtention(FVector iptExtent);
	void PropagateForces(void);
	void AdjustBoundaryPosition(void);
	void ComputePatches(void);
	void GeneratePatches(void);
	bool CheckWaterPatchVisibility(FLevelSceneNode* SceneNode, class AEOceanWaterInfo* water);
	void ComputePatches(class AEOceanWaterInfo* water);
#ifndef RETAIL
	INT GetPatchMemUsage();
#endif
}

///////////////////////////////////////////////////
// default properties /////////////////////////////
///////////////////////////////////////////////////

defaultproperties
{
    bHidden=false
    bUnlit=true
}