class EUAVGun extends EWeapon;

defaultproperties
{
    BulletInfos(0)=(DType=DM_None,Damage=100,Impulse=75)
    BulletInfos(1)=(DType=DM_None,Damage=2000,Impulse=1000)
    BulletInfos(2)=(DType=DM_None,Damage=75,Impulse=50)
    BulletInfos(3)=(DType=DM_Electrocution,Damage=0,Impulse=0)
    AmmoPool=(ClipAmmo=3000000,ClipCapacity=3000000,TotalAmmo=900000,BulletType=BU_Standard)
    RateOfFire=0.070000
    FireNoiseLevel=100
    FireAutomaticSound=Sound'SCX_Drone.Play_Sfx_Drone_Bur_1'
    FireAutomaticEndSound=Sound'SCX_Drone.StopNGo_Play_Drone_BurEnd'
    MuzzleOffset=(X=40.000000,Y=0.000000,Z=0.000000)
    MuzzleMesh=StaticMesh'Ingredients_obj.Sfx.MuzzleFlash_Shotgun_SFX'
    bOnlyAuto=True
    StaticMesh=StaticMesh'Ingredients_obj.VTUAV.SCX_VTUAV_Cannon'
}
