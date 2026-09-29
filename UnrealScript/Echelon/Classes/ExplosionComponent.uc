class ExplosionComponent extends Object
	hideCategories(Object)
	editInLineNew
	native;

var(Explosion)	class<Emitter>	ExplosionClass;			// Emitter to be spawn upon explosion
var(Explosion)	Actor.eDamageType DamageType;
var(Explosion)	float			Damage;					// Damage for the explosion
var(Explosion)	float			MinRadius;				// Min Radius within which the damage will be maximal
var(Explosion)	float			MaxRadius;				// Max range at which the explosion will do damage
var(Explosion)	int				Momentum;				// multiplier for force of explosion
var(Explosion)	float			ExplodeTimer;			// how long after tossing we set us up the bomb
var(Explosion)	float			DbIntensity;			// 0=Irrelevant to AI

var(Sound) SoundData Sound		WaterExplosionSound;	// Noise when explodes in water
var(Sound) SoundData Sound		ExplosionSound;			// Noise when explodes
var(Sound) SoundData Sound		LFEEffectSound;			// LFE effect sound when the obj explodes.. straight to the subwoofer!!
var(Sound) SoundData int		NbWaveBlastObjects;		// Number of sound objects that will be spawned for the wave blast sound effect
var(Sound) SoundData Sound		WaveBlastSoundL;		// Sound used for wave blast
var(Sound) SoundData Sound		WaveBlastSoundR;		// Sound used for wave blast
var(Sound) SoundData Sound		WaveBlastimpactSoundL;	// Sound for wave blast when they impact a wall or something
var(Sound) SoundData Sound		WaveBlastimpactSoundR;	// Sound for wave blast when they impact a wall or something
var(Sound) SoundData float		FragmentationAngle;		// Angle at which the wave blast emitters will travel.
var(Sound) SoundData float		FragmentationSpeed;		// Speed at which the wave blast emitters will travel.
var(Sound) SoundData float		WaveBlastDistance;		// Distance the wave blast emitters will travel.
var(Sound) SoundData float		WaveBlastDelay;			// Delay after the explosion that we launch the wave blast emitters.
var(Sound) SoundData ESoundMaskingIntensity MaskingType;

defaultproperties
{
    explosionClass=Class'EchelonEffect.XExplosionGeneric'
    DamageType=DM_Fire
    Damage=200.000000
    MinRadius=200.000000
    MaxRadius=500.000000
    Momentum=500
    DbIntensity=120.000000
}
