class EXM8W extends ETwoHandedWeapon;

defaultproperties
{
    BulletInfos(0)=(DType=DM_None,Damage=100,Impulse=75)
    BulletInfos(1)=(DType=DM_None,Damage=2000,Impulse=1000)
    BulletInfos(2)=(DType=DM_None,Damage=75,Impulse=50)
    BulletInfos(3)=(DType=DM_Electrocution,Damage=0,Impulse=0)
    AmmoPool=(ClipAmmo=30,ClipCapacity=30,TotalAmmo=90,BulletType=BU_Standard)
    RateOfFire=0.070000
    FireNoiseLevel=81
    FireSingleShotSound=Sound'SCX_Gun.Play_Switch_Xm8_Sin'
    FireAutomaticSound=Sound'SCX_Gun.Play_Switch_Xm8_Bur'
    FireAutomaticEndSound=Sound'SCX_Gun.StopNgo_Xm8_Bur'
    ReloadSound=Sound'SCX_Gun.Play_Sfx_Xm8_Rel'
    EmptySound=Sound'SCx_GunCommon.Play_Sfx_Rifle_Empty'
    MuzzleOffset=(X=42.937119,Y=0.000000,Z=5.158200)
    MagazineMesh=StaticMesh'Ingredients_obj.Equipment_NPC.AssaultMag_NPC'
    MagazineOffset=(X=6.757370,Y=0.000000,Z=5.136180)
    bUsePhysic=True
    StaticMesh=StaticMesh'Ingredients_obj.Equipment_NPC.XM8_NPC'
    Begin Object Class=EHkRigidBody Name=EHkRigidBody43
        hkMass=15.000000
        hkRestitution=0.100000
        hkExtraRadius=0.000000
        hkShapeSize=(X=35.000000,Y=2.000000,Z=12.000000)
        hkCollisionLayer=10
    End Object
    HavokData=EHkRigidBody'EchelonIngredient.EHkRigidBody43'
}
