class ESniperAttach extends EScopeAttachment
	native;

#exec OBJ LOAD FILE=..\Sounds\SCX_FisherFoleyFinal.uax

var stAmmoPool		AmmoPool;
var	EMuzzleFlash	MuzzleFlash;

var Sound			SoundReload[3];
var EPlayerController.eReloadStep ReloadStep;

function PostBeginPlay()
{
	Super.PostBeginPlay();

	// This one wobble
	if( Sn != None )
		Sn.bRecoil = true;

	// Setup muzzle flash
	MuzzleFlash = spawn(class'EMuzzleFlash', self);
	MuzzleFlash.SetupRelative(self, vect(20,0,0), StaticMesh'Ingredients_obj.Sfx.MuzzleFlash_Sniper_SFX');
	MuzzleFlash.RotationAngle = 32767;
}

function FireEffect()
{
	if ( Epc.Pawn.Region.Zone.InteriorZone == true )
		Epc.Pawn.PlaySound(Sound'SCX_FisherGadget.Play_Sfx_FN2000_RT20_In', SLOT_SFX );
	else
	{
		if ( Epc.bRemote )
			Epc.Pawn.PlaySound(Sound'SCX_FisherGadget.Play_Sfx_FN2000_RT20_Out_mn', SLOT_SFX );
		else
			Epc.Pawn.PlaySound(Sound'SCX_FisherGadget.Play_Sfx_FN2000_RT20_Out', SLOT_SFX );
	}

	Weapon.Controller.Pawn.PlaySound(Sound'SCX_FisherFoleyFinal.Play_SilenceFoley', SLOT_SFX, 0.0, FADE_LINEAR, 100.0f, false);
	MakeNoise(GetSoundRad(100.0f), AI_HEAR_GUNFIRE, Location, Weapon.Controller.Pawn);

	// Effect
	MuzzleFlash.Flash();
	spawn(class'EchelonEffect.XGunMuzzleRifle', self,,toWorld(Vect(20,0,0)));
	Epc.RumbleShake(0.06, 1.0, 0.0);

	Epc.NotifyAltFiring();
}

function bool MayReload()
{
	return AmmoPool.ClipAmmo < AmmoPool.ClipCapacity && 
		   AmmoPool.TotalAmmo - AmmoPool.ClipAmmo > 0;
}

cpptext
{
	virtual void AltFire();
	virtual void StepReload( eReloadStep eStep );
}

defaultproperties
{
    AmmoPool=(ClipAmmo=6,ClipCapacity=6,TotalAmmo=6,BulletType=BU_Sniper)
    SoundReload(0)=Sound'SCX_FisherGadget.Play_Sfx_FN2000_RT20_Rel_1'
    SoundReload(1)=Sound'SCX_FisherGadget.Play_Sfx_FN2000_RT20_Rel_2'
    SoundReload(2)=Sound'SCX_FisherGadget.Play_Sfx_FN2000_RT20_Rel_3'
    FOVs(0)=20.000000
    FOVs(1)=15.000000
    FOVs(2)=10.000000
    ZoomLevel(0)=1.500000
    ZoomLevel(1)=2.500000
    ZoomLevel(2)=3.500000
}
