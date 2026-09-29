class EF2000 extends EMainGun;

#exec OBJ LOAD FILE=..\Sounds\FisherEquipement.uax

defaultproperties
{
    ModeInfos(0)=(ScopeMesh=StaticMesh'Ingredients_obj.Weapons_SAM.FN2000_SAM_ReflexSight',GripMesh=StaticMesh'Ingredients_obj.Weapons_SAM.FN2000_SAM_Grip')
    ModeInfos(1)=(ScopeMesh=StaticMesh'Ingredients_obj.Weapons_SAM.FN2000_SAM_ReflexSight',GripMesh=StaticMesh'Ingredients_obj.Weapons_SAM.FN2000_SAM_Launcher')
    ModeInfos(2)=(ScopeMesh=StaticMesh'Ingredients_obj.Weapons_SAM.FN2000_SAM_Scope_MK2',GripMesh=StaticMesh'Ingredients_obj.Weapons_SAM.FN2000_SAM_Sniper')
    ModeInfos(3)=(ScopeMesh=StaticMesh'Ingredients_obj.Weapons_SAM.FN2000_SAM_ReflexSight',GripMesh=StaticMesh'Ingredients_obj.Weapons_SAM.FN2000_SAM_Shotgun')
    BulletInfos(0)=(DType=DM_None,Damage=100,Impulse=50)
    BulletInfos(1)=(DType=DM_None,Damage=2000,Impulse=1000)
    BulletInfos(2)=(DType=DM_None,Damage=75,Impulse=50)
    BulletInfos(3)=(DType=DM_Electrocution,Damage=0,Impulse=0)
    AmmoPool=(ClipAmmo=30,ClipCapacity=30,TotalAmmo=30,BulletType=BU_Standard)
    RateOfFire=0.072000
    FireNoiseLevel=80
    FireSingleShotSound=Sound'FisherEquipement.Play_FN2000SingleShot'
    FireAutomaticSound=Sound'FisherEquipement.Play_FN2000InfiniteShot'
    FireAutomaticEndSound=Sound'FisherEquipement.StopGo_FN2000ShotEnd'
    EmptySound=Sound'SCx_GunCommon.Play_Sfx_Rifle_Empty'
    MuzzleOffset=(X=34.000000,Y=0.000000,Z=5.400000)
    MuzzleMesh=StaticMesh'Ingredients_obj.Sfx.MuzzleFlash_Shotgun_SFX'
    FireEffect=Class'EchelonEffect.XGunMuzzleSil'
    MagazineMesh=StaticMesh'Ingredients_obj.Weapons_SAM.FN2000_SAM_Mag'
    MagazineOffset=(X=-14.491800,Y=0.000000,Z=3.592050)
    AttachHandIKRelPos=(X=15.000000,Y=-7.000000,Z=-5.000000)
    RecoilStrength=1.000000
    RecoilAngle=0.250000
    RecoilFadeIn=20.000000
    RecoilFadeOut=6.000000
    UseAccuracy=True
    AccuracyMovementModifier=6.000000
    AccuracyReturnModifier=16.000000
    AccuracyBase=0.500000
    ItemName="FN2000"
    StaticMesh=StaticMesh'Ingredients_obj.Weapons_SAM.FN2000_SAM_Frame'
}
