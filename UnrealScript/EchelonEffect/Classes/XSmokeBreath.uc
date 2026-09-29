class XSmokeBreath extends Emitter
	NoUniqueName;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XSmokeBreath_SpriteEmitter0
        Acceleration=(X=0.500000,Y=0.000000,Z=5.000000)
        ColorMultiplierRange=(X=(Min=0.100000,Max=0.100000),Y=(Min=0.100000,Max=0.100000),Z=(Min=0.100000,Max=0.100000))
        FadeOutStartTime=0.700000
        FadeOut=True
        FadeInEndTime=0.200000
        FadeIn=True
        MaxParticles=5
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=-1.000000,Max=1.000000),Z=(Min=-1.000000,Max=1.000000))
        UseRotationFrom=PTRS_Actor
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=-0.200000,Max=0.200000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.500000,RelativeSize=7.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=15.000000)
        StartSizeRange=(X=(Min=1.000000,Max=2.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=50.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_DustGray_Add'
        LifetimeRange=(Min=3.000000,Max=4.000000)
        StartVelocityRange=(X=(Min=5.000000,Max=20.000000),Y=(Min=-1.000000,Max=1.000000),Z=(Min=-1.000000,Max=1.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.250000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XSmokeBreath_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XSmokeBreath_SpriteEmitter1
        Acceleration=(X=0.500000,Y=0.000000,Z=5.000000)
        ColorMultiplierRange=(X=(Min=0.100000,Max=0.100000),Y=(Min=0.100000,Max=0.100000),Z=(Min=0.100000,Max=0.100000))
        FadeOutStartTime=0.700000
        FadeOut=True
        FadeInEndTime=0.200000
        FadeIn=True
        CoordinateSystem=PTCS_Relative
        MaxParticles=5
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=-1.000000,Max=1.000000),Z=(Min=-1.000000,Max=1.000000))
        UseRotationFrom=PTRS_Actor
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=-0.200000,Max=0.200000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.500000,RelativeSize=7.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=15.000000)
        StartSizeRange=(X=(Min=1.000000,Max=2.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=50.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_DustGray_Add'
        LifetimeRange=(Min=3.000000,Max=4.000000)
        StartVelocityRange=(X=(Min=5.000000,Max=20.000000),Y=(Min=-1.000000,Max=1.000000),Z=(Min=-1.000000,Max=1.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.250000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XSmokeBreath_SpriteEmitter1'
}
