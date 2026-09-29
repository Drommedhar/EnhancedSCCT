class EAmmoFn7 extends EAmmo;

function EWeapon GetAmmoWeapon(EPlayerController EPC)
{
	return EPC.HandGun;
}

defaultproperties
{
    Ammo=20
    ObjectName="AmmoFn7"
    StaticMesh=StaticMesh'Ingredients_obj.Equipment_SAM.FN57_BulletBox_SAM'
    CollisionRadius=4.0000000
    CollisionHeight=5.0000000
}