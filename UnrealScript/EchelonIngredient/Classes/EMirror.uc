////////////////////////////////////////////////////////////////////////////////////////////////////////////
//
////////////////////////////////////////////////////////////////////////////////////////////////////////////
class EMirror extends EGlass;

var(AI)(MIRROR) float	AttenuationFactor;

function PostBeginPlay()
{
	local EchelonLevelInfo ELevel;

	ELevel = EchelonLevelInfo(Level);

	ELevel.Mirrors[ELevel.Mirrors.Length] = self;

	Super.PostBeginPlay();
}

event float GetAttenuationFactor()
{
	return AttenuationFactor;
}

defaultproperties
{
    AttenuationFactor=1.000000
    SpawnableObjects(0)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonEffect.XGlassParticle',SpawnOnImpact=False,SpawnOffset=(X=0.000000,Y=0.000000,Z=0.000000),SpawnAtDamagePercent=100.000000,TriggerableActor=None,TriggerableParticleIdx=0)
}
