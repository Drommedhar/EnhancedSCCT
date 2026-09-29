class EOneHandedWeapon extends EWeapon
	abstract
	native;

cpptext
{
	virtual void PostBeginPlay();
}

defaultproperties
{
    BulletInfos(0)=(Damage=100,Impulse=50)
    BulletInfos(1)=(Damage=2000,Impulse=1000)
    BulletInfos(2)=(Damage=75,Impulse=50)
    BulletInfos(3)=(DType=DM_Electrocution)
    MuzzleMesh=StaticMesh'Ingredients_obj.Sfx.MuzzleFlash_Shotgun_SFX'
    FireEffect=Class'EchelonEffect.XGunMuzzleSil'
    bOnlySingle=True
    BounceSound=Sound'GearCommon.Play_Sfx_Pistol_Fall'
}
