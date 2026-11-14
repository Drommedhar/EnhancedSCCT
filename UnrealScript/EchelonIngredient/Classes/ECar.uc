class ECar extends EGameplayObject
	native;

var(Car)(Wheel)		sPartInfo	FL_Wheel, FR_Wheel, RL_Wheel, RR_Wheel;
var(Car)(Door)		sPartInfo	FL_Door, FR_Door, RL_Door, RR_Door, Rear_Door;
var(Car)(Window)	sPartInfo	FL_Window, FR_Window, RL_Window, RR_Window, Front_Window, Rear_Window;
var(Car)(Mirror)	sPartInfo	L_Mirror, R_Mirror;
var(Car)(Light)		sPartInfo	FL_Light, FR_Light, RL_Light, RR_Light;
var(Car)(Misc)		sPartInfo	Hood;
var(Car)(Misc) array<sPartInfo>	MoreParts;

var notextexport EGameplayObject goFL_Wheel, goFR_Wheel, goRL_Wheel, goRR_Wheel;
var notextexport EGameplayObject goFL_Door, goFR_Door, goRL_Door, goRR_Door, goRear_Door;
var notextexport EGameplayObject goFL_Window, goFR_Window, goRL_Window, goRR_Window, goFront_Window, goRear_Window;
var notextexport EGameplayObject goL_Mirror, goR_Mirror;
var notextexport EGameplayObject goFL_Light, goFR_Light, goRL_Light, goRR_Light;
var notextexport EGameplayObject goHood;
var notextexport array<EGameplayObject> goMoreParts;

cpptext
{
	virtual void PostScriptDestroyed();
	virtual void SelectLinked(TArray<AActor*> &LinkedActors);
	void RefreshAllParts();
	void UpdatePart( AEGameplayObject** part, const FsPartInfo &info, AEGameplayObject* partBase, UBOOL bGlass = false );
    virtual UBOOL CollectStaticMeshes(TArray<UStaticMesh*> &sm, const FZoneBits *_zonebits);
}

defaultproperties
{
    bDamageable=False
}