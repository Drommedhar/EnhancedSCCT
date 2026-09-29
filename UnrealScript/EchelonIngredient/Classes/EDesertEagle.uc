class EDesertEagle extends EOneHandedWeapon;

defaultproperties
{
    BulletInfos(0)=(DType=DM_None,Damage=125,Impulse=75)
    BulletInfos(1)=(DType=DM_None,Damage=2000,Impulse=1000)
    BulletInfos(2)=(DType=DM_None,Damage=75,Impulse=50)
    BulletInfos(3)=(DType=DM_Electrocution,Damage=0,Impulse=0)
    AmmoPool=(ClipAmmo=7,ClipCapacity=7,TotalAmmo=21,BulletType=BU_Standard)
    RateOfFire=0.070000
    FireNoiseLevel=81
    FireSingleShotSound=Sound'SCX_Gun.Play_Switch_Desert_Sin'
    ReloadSound=Sound'SCX_Gun.Play_Sfx_Desert_Rel'
    EmptySound=Sound'SCx_GunCommon.Play_Sfx_Pistol_Empty'
    WhistleSound=Sound'SCx_GunCommon.Play_random_Sfx_Bul_Whistle_Pist'
    MuzzleOffset=(X=13.412530,Y=0.000000,Z=5.135350)
    MagazineOffset=(X=-6.016440,Y=0.000000,Z=-0.113800)
    bUsePhysic=True
    StaticMesh=StaticMesh'Ingredients_obj.Equipment_NPC.DesertEagle_NPC'
    Begin Object Class=EHkRigidBody Name=EHkRigidBody45
        hkMass=15.000000
        hkRestitution=0.100000
        hkExtraRadius=0.000000
        hkShapeSize=(X=15.000000,Y=2.000000,Z=10.000000)
        hkCollisionLayer=10
    End Object
    HavokData=EHkRigidBody'EchelonIngredient.EHkRigidBody45'
}
