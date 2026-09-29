class EAmmoSniper extends EAmmo;

function EWeapon GetAmmoWeapon(EPlayerController EPC)
{
	return EPC.MainGun;
}

defaultproperties
{
    Ammo=6
    Type=BU_Sniper
    ObjectName="AmmoSniper"
    StaticMesh=StaticMesh'Ingredients_obj.Equipment_SAM.FN2000_20mmBox_SAM'
    CollisionRadius=5.000000
    CollisionHeight=8.500000
}
