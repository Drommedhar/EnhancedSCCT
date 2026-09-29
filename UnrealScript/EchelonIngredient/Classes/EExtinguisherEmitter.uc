class EExtinguisherEmitter extends EConeDamageEmitter;

function PostBeginPlay()
{
	Super.PostBeginPlay();
	PlaySound(Sound'FisherEquipement.Play_GasGrenadeExplosion', SLOT_SFX );
	SetBase(Owner);
}

function StopDamage()
{
	Kill();
	Super.StopDamage();
}

function FadeSound()
{
	Super.FadeSound();
	PlaySound(Sound'FisherEquipement.Stop_GasGrenadeExplosion', SLOT_SFX);
}

defaultproperties
{
    SprayDistance=225.0000000
    SprayDamage=4
    StopDamageTime=5.0000000
    Begin Object Class=SpriteEmitter Name=CO2
        Acceleration=(X=0.000000,Y=0.000000,Z=200.000000)
        UseCollision=True
        ExtentMultiplier=(X=0.200000,Y=0.200000,Z=0.200000)
        FadeOutStartTime=0.100000
        FadeOut=True
        FadeInEndTime=0.100000
        FadeIn=True
        MaxParticles=50
        ResetAfterChange=True
        UseRotationFrom=PTRS_Actor
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        DampRotation=True
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.100000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=40.000000,Max=40.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        ParticlesPerSecond=10.000000
        InitialParticlesPerSecond=10.000000
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_GazGrenade'
        LifetimeRange=(Min=0.500000,Max=0.750000)
        StartVelocityRange=(X=(Min=400.000000,Max=500.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        VelocityLossRange=(X=(Min=2.000000,Max=2.000000),Y=(Min=2.000000,Max=2.000000),Z=(Min=2.000000,Max=2.000000))
        bUseSynchedRand=True
    End Object
    Emitters[0]=SpriteEmitter'EchelonIngredient.CO2'
}