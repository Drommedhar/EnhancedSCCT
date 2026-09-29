class EMedKit extends EGameplayObject
	native;

var()	int						Shots;
var()	int						RestorationPerShot;
var		EGameplayObject			MyDoor;
var		StaticMesh				DoorMesh;

var		array<sPartInfo>		MedInfos;
var		array<EGameplayObject>	Medicaments;

cpptext
{
	virtual void PostBeginPlay();
	UBOOL IsClosed() const;
	void TriggerDoor( bool bOpen );
    virtual UBOOL CollectStaticMeshes(TArray<UStaticMesh*> &, const FZoneBits *_zonebits);
}

defaultproperties
{
    Shots=3
    RestorationPerShot=150
    DoorMesh=StaticMesh'Ingredients_obj.MediKit.SCX_MediKit_Door'
    MedInfos(0)=(PartMesh=StaticMesh'Ingredients_obj.MediKit.SCX_MediKit_PillBottle',PartCollMesh=None,PartTranslation=(X=-5.000000,Y=-4.000000,Z=7.400000),PartRotation=(Pitch=0,Yaw=0,Roll=0))
    MedInfos(1)=(PartMesh=StaticMesh'Ingredients_obj.MediKit.SCX_MediKit_SerumBottle',PartCollMesh=None,PartTranslation=(X=-4.000000,Y=-11.000000,Z=9.500000),PartRotation=(Pitch=0,Yaw=0,Roll=0))
    MedInfos(2)=(PartMesh=StaticMesh'Ingredients_obj.MediKit.SCX_MediKit_LittleSerumBottle',PartCollMesh=None,PartTranslation=(X=-5.000000,Y=4.000000,Z=3.200000),PartRotation=(Pitch=0,Yaw=0,Roll=0))
    MedInfos(3)=(PartMesh=StaticMesh'Ingredients_obj.MediKit.SCX_Syringue02',PartCollMesh=None,PartTranslation=(X=-6.000000,Y=9.000000,Z=-18.000000),PartRotation=(Pitch=0,Yaw=-16383,Roll=16383))
    bDamageable=False
    StaticMesh=StaticMesh'Ingredients_obj.MediKit.SCX_MediKit'
    CollisionPrimitive=StaticMesh'Ingredients_obj.MediKit.SCX_MediKit_COL'
    ColFlagPlayer=ECF_BlockCP
    ColFlagNPC=ECF_BlockCP
    ColFlagCamera=ECF_BlockCP
    ColFlagNPCShot=ECF_Block
    InteractionClass=Class'EchelonIngredient.EMedKitInteraction'
}
