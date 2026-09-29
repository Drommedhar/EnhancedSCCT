class ETwoHandedWeapon extends EWeapon
	abstract
	native;

defaultproperties
{
    BulletInfos(0)=(Damage=100,Impulse=50)
    BulletInfos(1)=(Damage=2000,Impulse=1000)
    BulletInfos(2)=(Damage=75,Impulse=50)
    BulletInfos(3)=(DType=DM_Electrocution)
    MuzzleMesh=StaticMesh'Ingredients_obj.Sfx.MuzzleFlash_Rifle_SFX'
    FireEffect=Class'EchelonEffect.XGunMuzzleRifle'
    BounceSound=Sound'GearCommon.Play_Sfx_Rifle_Fall'
}
