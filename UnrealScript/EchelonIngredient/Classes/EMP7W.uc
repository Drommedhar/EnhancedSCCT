class EMP7W extends EOneHandedWeapon;

defaultproperties
{
    BulletInfos(0)=(DType=DM_None,Damage=50,Impulse=75)
    BulletInfos(1)=(DType=DM_None,Damage=2000,Impulse=1000)
    BulletInfos(2)=(DType=DM_None,Damage=75,Impulse=50)
    BulletInfos(3)=(DType=DM_Electrocution,Damage=0,Impulse=0)
    AmmoPool=(ClipAmmo=20,ClipCapacity=20,TotalAmmo=60,BulletType=BU_Standard)
    RateOfFire=0.070000
    FireNoiseLevel=81
    FireSingleShotSound=Sound'SCX_Gun.Play_Switch_Mp7_Sin'
    FireAutomaticSound=Sound'SCX_Gun.Play_Switch_Mp7_Bur'
    FireAutomaticEndSound=Sound'SCX_Gun.StopNgo_Mp7_Bur'
    ReloadSound=Sound'SCX_Gun.Play_Sfx_Mp7_Rel'
    EmptySound=Sound'SCx_GunCommon.Play_Sfx_Pistol_Empty'
    WhistleSound=Sound'SCx_GunCommon.Play_random_Sfx_Bul_Whistle_Pist'
    MuzzleOffset=(X=15.723480,Y=0.000000,Z=2.620740)
    MagazineOffset=(X=-4.530280,Y=0.000000,Z=1.868420)
    bOnlySingle=False
    bUsePhysic=True
    StaticMesh=StaticMesh'Ingredients_obj.Equipment_NPC.MP7_NPC'
    Begin Object Class=EHkRigidBody Name=EHkRigidBody48
        hkMass=15.000000
        hkRestitution=0.100000
        hkExtraRadius=0.000000
        hkShapeSize=(X=18.000000,Y=2.000000,Z=8.000000)
        hkCollisionLayer=10
    End Object
    HavokData=EHkRigidBody'EchelonIngredient.EHkRigidBody48'
}
