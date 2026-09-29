class EAmmoF2000 extends EAmmo;

function EWeapon GetAmmoWeapon(EPlayerController EPC)
{
	return EPC.MainGun;
}

defaultproperties
{
    Ammo=30
    ObjectName="AmmoF2000"
    StaticMesh=StaticMesh'Ingredients_obj.Equipment_SAM.FN2000_BulletBox_SAM'
    CollisionRadius=5.0000000
    CollisionHeight=8.5000000
}