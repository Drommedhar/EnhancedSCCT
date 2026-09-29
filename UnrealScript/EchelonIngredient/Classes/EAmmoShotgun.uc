class EAmmoShotgun extends EAmmo;

function EWeapon GetAmmoWeapon(EPlayerController EPC)
{
	return EPC.MainGun;
}

defaultproperties
{
    Ammo=7
    Type=BU_Shotgun
    ObjectName="AmmoShotgun"
    StaticMesh=StaticMesh'Ingredients_obj.Equipment_SAM.FN2000_SlugBox_SAM'
    CollisionRadius=5.000000
    CollisionHeight=8.500000
}
