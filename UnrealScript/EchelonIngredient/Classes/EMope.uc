class EMope extends EAccessory
	native;

var CleanerShader cleaner;
var Material	  dirtyFloorMaterial;

cpptext
{
	virtual UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );
    virtual UBOOL CollectTextures(TArray<UTexture*> &tex, const FZoneBits *_zonebits);
}

defaultproperties
{
    cleaner=CleanerShader'11_KokuboSosho_Tex.3_Floors.CleanerShader0'
    dirtyFloorMaterial=SCX_reflection_material'11_KokuboSosho_Tex.3_Floors.Reflection_Floor01_KKS'
    Begin Object Class=EHkRigidBody Name=EHkRigidBody2
        hkMass=5.000000
        hkFriction=0.800000
        hkRestitution=0.700000
        hkShapeType=HST_Convex
        hkShapeSize=(X=3.000000,Y=2.000000,Z=7.000000)
        hkCollisionLayer=10
    End Object
    HavokData=EHkRigidBody'EchelonIngredient.EHkRigidBody2'
}