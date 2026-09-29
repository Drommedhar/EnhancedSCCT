class XRedSignalFlare extends Emitter
	NoUniqueName;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XRedSignalFlare_SpriteEmitter0
        Acceleration=(X=0.500000,Y=0.000000,Z=200.000000)
        FadeOutStartTime=-15.000000
        FadeOut=True
        MaxParticles=100
        ResetAfterChange=True
        RespawnDeadParticles=False
        StartLocationOffset=(X=10.000000,Y=0.000000,Z=0.000000)
        UseRotationFrom=PTRS_Actor
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=-0.200000,Max=0.200000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=1.000000,RelativeSize=8.000000)
        StartSizeRange=(X=(Min=5.000000,Max=10.000000),Y=(Min=5.000000,Max=10.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        ParticlesPerSecond=10.000000
        InitialParticlesPerSecond=40.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_DustGray_Add'
        LifetimeRange=(Min=1.000000,Max=2.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=80.000000,Max=100.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.250000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XRedSignalFlare_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XRedSignalFlare_SpriteEmitter1
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=39,G=146,R=224,A=0))
        ColorScale(1)=(RelativeTime=1.000000,Color=(B=32,G=126,R=255,A=0))
        FadeOutStartTime=0.500000
        FadeOut=True
        FadeInEndTime=0.200000
        FadeIn=True
        CoordinateSystem=PTCS_Relative
        MaxParticles=30
        ResetAfterChange=True
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.800000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=0.200000)
        StartSizeRange=(X=(Min=10.000000,Max=20.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.Flare.GFX_Flare_01_Brighten'
        LifetimeRange=(Min=1.000000,Max=1.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=10.000000,Max=40.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XRedSignalFlare_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XRedSignalFlare_SpriteEmitter2
        ColorMultiplierRange=(X=(Min=1.000000,Max=1.000000),Y=(Min=0.600000,Max=0.600000),Z=(Min=0.600000,Max=0.600000))
        LightingAttenuationFactor=0.000000
        FadeOutStartTime=0.500000
        FadeOut=True
        FadeInEndTime=0.500000
        FadeIn=True
        CoordinateSystem=PTCS_Relative
        MaxParticles=5
        UseRotationFrom=PTRS_Actor
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.200000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSizeRange=(X=(Min=10.000000,Max=20.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.Flare.GFX_Flare_01_Brighten'
        LifetimeRange=(Min=1.000000,Max=1.000000)
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XRedSignalFlare_SpriteEmitter2'
    Begin Object Class=SpriteEmitter Name=XRedSignalFlare_SpriteEmitter3
        UseDirectionAs=PTDU_Up
        ColorMultiplierRange=(X=(Min=1.000000,Max=1.000000),Y=(Min=0.500000,Max=0.500000),Z=(Min=0.500000,Max=0.500000))
        FadeOutStartTime=0.300000
        FadeOut=True
        FadeInEndTime=0.300000
        FadeIn=True
        CoordinateSystem=PTCS_Relative
        ResetAfterChange=True
        StartLocationRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-4.000000,Max=-4.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=4.000000,Max=6.000000),Y=(Min=10.000000,Max=20.000000),Z=(Min=1.000000,Max=1.000000))
        Material=SCX_particle_material'SFX_Tex.Fire.GFX_Fire_Propane_Add'
        LifetimeRange=(Min=0.500000,Max=0.500000)
        InitialDelayRange=(Min=0.200000,Max=0.200000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=30.000000,Max=50.000000))
    End Object
    Emitters(3)=SpriteEmitter'EchelonEffect.XRedSignalFlare_SpriteEmitter3'
    HeatIntensity=1.000000
}
