class ECraneControllerStick extends EGameplayObject
	native;

var ECraneController	CraneController;
var EPlayerController	User;
var sPartInfo			StickInfo, LevelerInfo;
var EGameplayObject		Stick, Leveler;

auto state s_Idle
{
}
state s_Use
{
}

event SetDefaults()
{
	if (StaticMesh == None || StaticMesh.Name == 'g_o')
	{
		SetStaticMesh(StaticMesh(DynamicLoadObject("IngredientsCoop_Obj.Crane_Controle.CraneCTRL_HRez_CHB", class'StaticMesh')));
		StickInfo.PartMesh = StaticMesh(DynamicLoadObject("IngredientsCoop_Obj.Crane_Controle.CraneCTRL_Arm01_CHB", class'StaticMesh'));
		LevelerInfo.PartMesh = StaticMesh(DynamicLoadObject("IngredientsCoop_Obj.Crane_Controle.CraneCTRL_Arm02_CHB", class'StaticMesh'));
	}
}

cpptext
{
	void LinkToController( AECraneController *contrl, AEPlayerController *epc );
	void CreatePart( AEGameplayObject **part, FsPartInfo *info );
	void MoveStick( const FLOAT &fVertical, const FLOAT &fHorizontal, const FLOAT& fDelta  );
	void GetStickValue(INT& fStickAxis, const FLOAT& fKeyMovement, const FLOAT& fDelta);
	void MoveLeveler( const UBOOL &bUp, const UBOOL &bDown, const FLOAT &delta );
	virtual void CustomizeViewPosRot( FVector &relPos, FRotator &relRot );
	virtual UBOOL CollectStaticMeshes(TArray<UStaticMesh*> &, const FZoneBits *_zonebits);
}

defaultproperties
{
    StickInfo=(PartMesh=None,PartCollMesh=None,PartTranslation=(X=0.000000,Y=0.000000,Z=0.000000),PartRotation=(Pitch=0,Yaw=0,Roll=0))
    LevelerInfo=(PartMesh=None,PartCollMesh=None,PartTranslation=(X=-3.000000,Y=-427.000000,Z=-113.500000),PartRotation=(Pitch=0,Yaw=0,Roll=0))
    bElectricObject=True
    bUseCollision=False
    HeatIntensity=0.300000
}
