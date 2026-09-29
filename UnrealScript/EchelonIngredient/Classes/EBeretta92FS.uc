class EBeretta92FS extends EOneHandedWeapon;

defaultproperties
{
    BulletInfos(0)=(DType=DM_None,Damage=125,Impulse=75)
    BulletInfos(1)=(DType=DM_None,Damage=2000,Impulse=1000)
    BulletInfos(2)=(DType=DM_None,Damage=75,Impulse=50)
    BulletInfos(3)=(DType=DM_Electrocution,Damage=0,Impulse=0)
    AmmoPool=(ClipAmmo=7,ClipCapacity=7,TotalAmmo=21,BulletType=BU_Standard)
    RateOfFire=0.070000
    FireNoiseLevel=81
    FireSingleShotSound=Sound'SCX_Gun.Play_Switch_Magnum_Sin'
    ReloadSound=Sound'SCX_Gun.Play_Sfx_Magnum_Rel'
    EmptySound=Sound'SCx_GunCommon.Play_Sfx_Pistol_Empty'
    WhistleSound=Sound'SCx_GunCommon.Play_random_Sfx_Bul_Whistle_Pist'
    MuzzleOffset=(X=9.702540,Y=0.000000,Z=4.586480)
    MagazineOffset=(X=-4.988310,Y=0.000000,Z=1.649010)
    bUsePhysic=True
    StaticMesh=StaticMesh'Ingredients_obj.Equipment_NPC.92FS_NPC'
    Begin Object Class=EHkRigidBody Name=EHkRigidBody44
        hkMass=15.000000
        hkRestitution=0.100000
        hkExtraRadius=0.000000
        hkShapeSize=(X=10.000000,Y=2.000000,Z=6.000000)
        hkCollisionLayer=10
    End Object
    HavokData=EHkRigidBody'EchelonIngredient.EHkRigidBody44'
}
