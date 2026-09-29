class XGunMuzzleRifle extends Emitter
	NoUniqueName;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XGunMuzzleRifle_SpriteEmitter0
        Acceleration=(X=0.000000,Y=0.000000,Z=50.000000)
        FadeOutStartTime=-5.000000
        FadeOut=True
        MaxParticles=3
        RespawnDeadParticles=False
        UseRotationFrom=PTRS_Normal
        SpinsPerSecondRange=(X=(Min=0.500000,Max=1.000000),Y=(Min=0.500000,Max=1.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=1.000000,RelativeSize=12.000000)
        StartSizeRange=(X=(Min=1.500000,Max=2.000000),Y=(Min=3.000000,Max=4.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_Black_Smoke_2_Brighten'
        LifetimeRange=(Min=0.500000,Max=1.000000)
        StartVelocityRange=(X=(Min=100.000000,Max=200.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        VelocityLossRange=(X=(Min=2.000000,Max=3.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XGunMuzzleRifle_SpriteEmitter0'
}
