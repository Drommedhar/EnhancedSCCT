class XEM_LanternFire extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_LanternFire_SpriteEmitter0
        Acceleration=(X=0.000000,Y=0.000000,Z=20.000000)
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=65,G=103,R=233,A=0))
        ColorScale(1)=(RelativeTime=1.000000,Color=(B=130,G=130,R=130,A=0))
        ColorMultiplierRange=(X=(Min=1.000000,Max=1.000000),Y=(Min=0.500000,Max=0.600000),Z=(Min=0.200000,Max=0.300000))
        FadeOutStartTime=0.200000
        FadeOut=True
        FadeInEndTime=0.200000
        FadeIn=True
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.050000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=10.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=20.000000)
        StartSizeRange=(X=(Min=6.000000,Max=8.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=10000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_Glass_Smoke_Add'
        LifetimeRange=(Min=4.000000,Max=5.000000)
        StartVelocityRange=(X=(Min=-300.000000,Max=300.000000),Y=(Min=-300.000000,Max=300.000000),Z=(Min=-100.000000,Max=100.000000))
        VelocityLossRange=(X=(Min=5.000000,Max=6.000000),Y=(Min=5.000000,Max=6.000000),Z=(Min=2.000000,Max=2.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_LanternFire_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XEM_LanternFire_SpriteEmitter1
        Acceleration=(X=0.000000,Y=0.000000,Z=100.000000)
        FadeOutStartTime=-1.000000
        FadeOut=True
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.300000,Max=0.500000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=40.000000,Max=40.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=600.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Fire.Fire_A_Add'
        LifetimeRange=(Min=0.400000,Max=0.500000)
        StartVelocityRange=(X=(Min=-500.000000,Max=500.000000),Y=(Min=-500.000000,Max=500.000000),Z=(Min=-500.000000,Max=500.000000))
        VelocityLossRange=(X=(Min=9.000000,Max=9.000000),Y=(Min=9.000000,Max=9.000000),Z=(Min=9.000000,Max=9.000000))
    End Object
    Emitters(3)=SpriteEmitter'EchelonEffect.XEM_LanternFire_SpriteEmitter1'
    HeatRadius=2.000000
    HeatIntensity=4.000000
}
