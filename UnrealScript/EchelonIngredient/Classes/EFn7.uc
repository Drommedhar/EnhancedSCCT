class EFn7 extends EHandGun;

#exec OBJ LOAD FILE=..\Sounds\FisherEquipement.uax
#exec OBJ LOAD FILE=..\Sounds\SCX_FisherGadget.uax

defaultproperties
{
    BulletInfos(0)=(DType=DM_None,Damage=100,Impulse=50)
    BulletInfos(1)=(DType=DM_None,Damage=2000,Impulse=1000)
    BulletInfos(2)=(DType=DM_None,Damage=75,Impulse=50)
    BulletInfos(3)=(DType=DM_Electrocution,Damage=0,Impulse=0)
    AmmoPool=(ClipAmmo=20,ClipCapacity=20,TotalAmmo=20,BulletType=BU_Standard)
    RateOfFire=0.187000
    FireNoiseLevel=20
    FireSingleShotSound=Sound'FisherEquipement.Play_FisherPistolSingleShot'
    EmptySound=Sound'SCx_GunCommon.Play_Sfx_Pistol_Empty'
    WhistleSound=Sound'SCx_GunCommon.Play_random_Sfx_Bul_Whistle_Pist'
    AltFireSound=Sound'SCX_FisherGadget.Play_SFX_LBeamTrigger'
    MagazineMesh=StaticMesh'Ingredients_obj.Weapons_SAM.FN57_SAM_Mag'
    MagazineOffset=(X=-2.157270,Y=0.000000,Z=0.662870)
    RecoilStrength=1.000000
    RecoilAngle=10.000000
    RecoilStartAlpha=1.000000
    RecoilFadeOut=4.000000
    UseAccuracy=True
    AccuracyMovementModifier=9.000000
    AccuracyReturnModifier=24.000000
    AccuracyBase=0.800000
    ItemName="FN7"
    StaticMesh=StaticMesh'Ingredients_obj.Weapons_SAM.FN57_SAM_Frame'
    CollisionRadius=6.000000
    CollisionHeight=6.000000
}
