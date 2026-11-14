class ECruiseMissileHead extends EGameplayObject
	native;

var ECruiseMissile			Missile;
var EPlayerController		Defuser;
var array<EGameplayObject>	Wires;
var array<StaticMesh>		WireMeshes;
var Material				selMaterial;
var	Sound					CutWireSound;
var int						iSelectedWire;
var bool					bInverted;

const MISSILE_NB_WIRES = 4;

auto state s_Idle
{
}

event SetDefaults()
{
	if (StaticMesh == None || StaticMesh.Name == 'g_o')
	{
		SetStaticMesh(StaticMesh(DynamicLoadObject("IngredientsCoop_Obj.missile.MidRes_MissileBody", class'StaticMesh')));
		selMaterial = SCX_glow_material(DynamicLoadObject("IngredientsCoop_Tex.Missile.MissileGreenSelection_CHB", class'SCX_glow_material'));

		WireMeshes.Insert(0, 8);
		WireMeshes[0] = StaticMesh(DynamicLoadObject("IngredientsCoop_Obj.missile.MidRes_Wire1", class'StaticMesh'));
		WireMeshes[1] = StaticMesh(DynamicLoadObject("IngredientsCoop_Obj.missile.MidRes_Wire2", class'StaticMesh'));
		WireMeshes[2] = StaticMesh(DynamicLoadObject("IngredientsCoop_Obj.missile.MidRes_Wire3", class'StaticMesh'));
		WireMeshes[3] = StaticMesh(DynamicLoadObject("IngredientsCoop_Obj.missile.MidRes_Wire4", class'StaticMesh'));
		WireMeshes[4] = StaticMesh(DynamicLoadObject("IngredientsCoop_Obj.missile.MidRes_Wire5", class'StaticMesh'));
		WireMeshes[5] = StaticMesh(DynamicLoadObject("IngredientsCoop_Obj.missile.MidRes_Wire6", class'StaticMesh'));
		WireMeshes[6] = StaticMesh(DynamicLoadObject("IngredientsCoop_Obj.missile.MidRes_Wire7", class'StaticMesh'));
		WireMeshes[7] = StaticMesh(DynamicLoadObject("IngredientsCoop_Obj.missile.MidRes_Wire8", class'StaticMesh'));
	}
}

cpptext
{
	void LinkToMissile( AECruiseMissile *missile, AEMissileInteraction *missileInt, AEPlayerController *epc );
	void InitAll();
	void CreateWire( AEGameplayObject **wire, INT i );
	void SelectWire( const UBOOL &bNext );
	void RefreshWires();
	virtual void CustomizeViewPosRot( FVector &relPos, FRotator &relRot );
	virtual UBOOL CollectTextures(TArray<UTexture*> &tex, const FZoneBits *_zonebits);
	virtual UBOOL CollectStaticMeshes(TArray<UStaticMesh*> &, const FZoneBits *_zonebits);
}

defaultproperties
{
    CutWireSound=Sound'Coop_GCS_SFX.Play_Bomb_CutW'
    bElectricObject=True
    bUseCollision=False
    HeatIntensity=0.3000000
}