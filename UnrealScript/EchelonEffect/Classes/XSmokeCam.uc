class XSmokeCam extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XSmokeCam_SpriteEmitter0
        Acceleration=(X=0.000000,Y=0.000000,Z=2.000000)
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=229,G=229,R=229,A=0))
        ColorScale(1)=(RelativeTime=0.200000,Color=(B=31,G=31,R=31,A=0))
        ColorScale(2)=(RelativeTime=0.500000,Color=(B=31,G=31,R=31,A=0))
        ColorScale(3)=(RelativeTime=1.000000,Color=(B=255,G=255,R=255,A=0))
        FadeOutStartTime=3.000000
        FadeOut=True
        MaxParticles=50
        RespawnDeadParticles=False
        UseRotationFrom=PTRS_Actor
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.100000,Max=0.150000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.750000)
        SizeScale(1)=(RelativeTime=0.250000,RelativeSize=3.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=5.000000)
        StartSizeRange=(X=(Min=20.000000,Max=20.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_SmokeBain_HOK_Brighten'
        LifetimeRange=(Min=5.000000,Max=10.000000)
        StartVelocityRange=(X=(Min=100.000000,Max=500.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=-10.000000,Max=10.000000))
        VelocityLossRange=(X=(Min=2.200000,Max=2.200000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-0.035000,Max=-0.035000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XSmokeCam_SpriteEmitter0'
    bUseSynchedRand=True
}
