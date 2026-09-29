class EUMP extends ETwoHandedWeapon;

defaultproperties
{
    BulletInfos(0)=(DType=DM_None,Damage=115,Impulse=75)
    BulletInfos(1)=(DType=DM_None,Damage=2000,Impulse=1000)
    BulletInfos(2)=(DType=DM_None,Damage=75,Impulse=50)
    BulletInfos(3)=(DType=DM_Electrocution,Damage=0,Impulse=0)
    AmmoPool=(ClipAmmo=25,ClipCapacity=25,TotalAmmo=75,BulletType=BU_Standard)
    RateOfFire=0.070000
    FireNoiseLevel=81
    FireSingleShotSound=Sound'SCX_Gun.Play_Switch_Ump_Sin'
    FireAutomaticSound=Sound'SCX_Gun.Play_Switch_Ump_Bur'
    FireAutomaticEndSound=Sound'SCX_Gun.StopNgo_Ump_Bur'
    ReloadSound=Sound'SCX_Gun.Play_Sfx_Ump_Rel'
    EmptySound=Sound'SCx_GunCommon.Play_Sfx_Rifle_Empty'
    MuzzleOffset=(X=28.113979,Y=0.000000,Z=6.173030)
    MagazineMesh=StaticMesh'Ingredients_obj.Equipment_NPC.AK47_Mag_NPC'
    MagazineOffset=(X=7.047280,Y=0.000000,Z=1.622670)
    bUsePhysic=True
    StaticMesh=StaticMesh'Ingredients_obj.Equipment_NPC.UMP_NPC'
    Begin Object Class=EHkRigidBody Name=EHkRigidBody41
        hkMass=15.000000
        hkRestitution=0.100000
        hkExtraRadius=0.000000
        hkShapeSize=(X=30.000000,Y=2.000000,Z=12.000000)
        hkCollisionLayer=10
    End Object
    HavokData=EHkRigidBody'EchelonIngredient.EHkRigidBody41'
}
