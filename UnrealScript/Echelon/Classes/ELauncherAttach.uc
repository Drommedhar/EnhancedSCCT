class ELauncherAttach extends EWeaponAttachment
	native;

var ESecondaryAmmo		SecondaryAmmo;
var bool				bReady;

var Sound				SoundReload[3];
var EPlayerController.eReloadStep ReloadStep;

// Script stuff for AltFire()
function FireEffect()
{
	//quiet by default
	EPlayerController(Weapon.Controller).Pawn.PlaySound(Sound'FisherEquipement.Play_FN2000Launch', SLOT_SFX, 0.0f, FADE_LINEAR, 20.0f);

	// Effect
	spawn(class'EchelonEffect.XGunMuzzleLauncher', self, , toWorld(Vect(20, 0, 0)));
	EPlayerController(Weapon.Controller).RumbleShake(0.06, 1.0, 0.0);
}

function bool MayReload()
{
	return SecondaryAmmo != None && !bReady;
}

cpptext
{
	virtual void AltFire();
	virtual void StepReload( eReloadStep eStep );
}

defaultproperties
{
    bReady=True
    AttachOffset=(X=30.0000000,Y=0.0000000,Z=-3.0000000)
    AttachName="launcher"
    bCheckSum=False
    SoundRadiusSaturation=500.0000000
}