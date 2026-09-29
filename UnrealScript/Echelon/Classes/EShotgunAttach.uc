class EShotgunAttach extends EWeaponAttachment
	native;

#exec OBJ LOAD FILE=..\StaticMeshes\Ingredients_obj.usx
#exec OBJ LOAD FILE=..\Sounds\SCX_FisherGadget.uax
#exec OBJ LOAD FILE=..\Sounds\SCX_FisherFoleyFinal.uax

var stAmmoPool	AmmoPool;
var int			NbFrags;		// Nb bullets when firing
var int			SpreadDegree;	// Spread cone
var int			SpreadDistance;

var Sound		SoundReload[3];

var	EMuzzleFlash	MuzzleFlash;

var EPlayerController.eReloadStep ReloadStep;

function PostBeginPlay()
{
	Super.PostBeginPlay();

	// Setup muzzle flash
	MuzzleFlash = spawn(class'EMuzzleFlash', self);
	MuzzleFlash.SetupRelative(self, vect(20,0,0), StaticMesh'Ingredients_obj.Sfx.MuzzleFlash_Shotgun_SFX');
}

function FireEffect()
{
	if ( Weapon.Controller.Pawn.Region.Zone.InteriorZone == true )
		Weapon.Controller.Pawn.PlaySound(Sound'SCX_FisherGadget.Play_Sfx_FN2000_M4_In', SLOT_SFX );
	else
	{
		if (Weapon.Controller.bRemote)
			Weapon.Controller.Pawn.PlaySound(Sound'SCX_FisherGadget.Play_Sfx_FN2000_M4_Out_mn', SLOT_SFX );
		else
			Weapon.Controller.Pawn.PlaySound(Sound'SCX_FisherGadget.Play_Sfx_FN2000_M4_Out', SLOT_SFX );
	}

	Weapon.Controller.Pawn.PlaySound(Sound'SCX_FisherFoleyFinal.Play_SilenceFoley', SLOT_SFX, 0.0, FADE_LINEAR, 120.0f, false);
	MakeNoise(GetSoundRad(120.0f), AI_HEAR_GUNFIRE, Location, Weapon.Controller.Pawn);

	// Effect
	MuzzleFlash.Flash();
	spawn(class'EchelonEffect.XGunMuzzleShotgun', self,,toWorld(Vect(20,0,0)));
	EPlayerController(Weapon.Controller).RumbleShake(0.06, 1.0, 0.0);

	//EPlayerController(Weapon.Controller).NotifyAltFiring();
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
    AmmoPool=(ClipAmmo=7,ClipCapacity=7,TotalAmmo=7,BulletType=BU_Shotgun)
    NbFrags=8
    SpreadDegree=7
    SpreadDistance=1500
    SoundReload(0)=Sound'SCX_FisherGadget.Play_Sfx_FN2000_M4_Rel_1'
    SoundReload(1)=Sound'SCX_FisherGadget.Play_Sfx_FN2000_M4_Rel_2'
    SoundReload(2)=Sound'SCX_FisherGadget.Play_Sfx_FN2000_M4_Rel_3'
    AttachName="shotgun"
}
