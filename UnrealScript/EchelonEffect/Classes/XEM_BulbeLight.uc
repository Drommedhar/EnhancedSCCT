class XEM_BulbeLight extends Emitter;

defaultproperties
{
    Begin Object Class=SparkEmitter Name=XEM_BulbeLight_SparkEmitter0
        LineSegmentsRange=(Min=0.000000,Max=0.025000)
        TimeBeforeVisibleRange=(Min=0.000000,Max=0.025000)
        TimeBetweenSegmentsRange=(Min=0.000000,Max=0.025000)
        Acceleration=(X=0.000000,Y=0.000000,Z=-220.000000)
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=100.000000)
        StartSizeRange=(X=(Min=50.000000,Max=50.000000),Y=(Min=50.000000,Max=50.000000),Z=(Min=50.000000,Max=50.000000))
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Fire.GFX_Spark_01_Add'
        LifetimeRange=(Min=0.000000,Max=0.350000)
        StartVelocityRange=(X=(Min=-50.000000,Max=50.000000),Y=(Min=-50.000000,Max=-50.000000),Z=(Min=-200.000000,Max=200.000000))
    End Object
    Emitters(0)=SparkEmitter'EchelonEffect.XEM_BulbeLight_SparkEmitter0'
    Begin Object Class=SpriteEmitter Name=XEM_BulbeLight_SpriteEmitter0
        UseDirectionAs=PTDU_Normal
        ProjectionNormal=(X=0.000000,Y=1.000000,Z=0.000000)
        Acceleration=(X=0.000000,Y=0.000000,Z=-440.000000)
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=193,G=24,R=0,A=0))
        ColorScale(1)=(RelativeTime=0.100000,Color=(B=193,G=24,R=0,A=0))
        LightingAttenuationFactor=0.000000
        FadeInEndTime=10.000000
        MaxParticles=25
        ResetAfterChange=True
        RespawnDeadParticles=False
        StartLocationShape=PTLS_Sphere
        RotationOffset=(Pitch=1,Yaw=1,Roll=1)
        StartSpinRange=(X=(Min=-180.000000,Max=180.000000),Y=(Min=-180.000000,Max=180.000000),Z=(Min=-180.000000,Max=180.000000))
        RotationNormal=(X=1.000000,Y=1.000000,Z=1.000000)
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=-10.000000,RelativeSize=5.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=0.000000)
        StartSizeRange=(X=(Min=25.000000,Max=100.000000),Y=(Min=12.000000,Max=50.000000),Z=(Min=12.000000,Max=50.000000))
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Flare.GFX_Flare_01_Brighten'
        LifetimeRange=(Min=0.000000,Max=0.500000)
        StartVelocityRange=(X=(Min=-50.000000,Max=50.000000),Y=(Min=-50.000000,Max=50.000000),Z=(Min=250.000000,Max=-500.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=5.000000),Y=(Min=0.000000,Max=5.000000),Z=(Min=0.000000,Max=10.000000))
        GetVelocityDirectionFrom=PTVD_AddRadial
        WarmupTicksPerSecond=1.000000
        RelativeWarmupTime=1.000000
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XEM_BulbeLight_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XEM_BulbeLight_SpriteEmitter1
        UseDirectionAs=PTDU_UpAndNormal
        Acceleration=(X=0.000000,Y=0.000000,Z=-440.000000)
        UseCollision=True
        DampingFactorRange=(X=(Min=0.100000,Max=1.000000),Y=(Min=0.100000,Max=1.000000),Z=(Min=0.100000,Max=1.000000))
        UseMaxCollisions=True
        MaxCollisions=(Min=10.000000,Max=10.000000)
        MaxParticles=20
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=10.000000,Max=10.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=-10.000000,Max=10.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=-1.000000,Max=1.000000),Z=(Min=-1.000000,Max=1.000000))
        StartSpinRange=(X=(Min=-180.000000,Max=180.000000),Y=(Min=-180.000000,Max=180.000000),Z=(Min=-180.000000,Max=180.000000))
        DampRotation=True
        RotationDampingFactorRange=(X=(Min=0.000000,Max=0.100000),Y=(Min=0.000000,Max=0.100000),Z=(Min=0.000000,Max=0.100000))
        UseSizeScale=True
        SizeScale(0)=(RelativeTime=10.000000,RelativeSize=0.000000)
        StartSizeRange=(X=(Min=0.100000,Max=8.000000),Y=(Min=0.100000,Max=4.000000),Z=(Min=0.100000,Max=2.000000))
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Fragment.GFX_Glass_Peices_Alpha'
        LifetimeRange=(Min=0.000000,Max=5.000000)
        StartVelocityRange=(X=(Min=-100.000000,Max=100.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=-100.000000,Max=200.000000))
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XEM_BulbeLight_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XEM_BulbeLight_SpriteEmitter2
        UseDirectionAs=PTDU_Right
        Acceleration=(X=0.000000,Y=0.000000,Z=-1.000000)
        FadeOutStartTime=-100.000000
        FadeOut=True
        MaxParticles=50
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-10.000000,Max=10.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=-20.000000,Max=20.000000))
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.100000),Y=(Min=0.000000,Max=0.100000),Z=(Min=0.000000,Max=0.100000))
        StartSpinRange=(X=(Min=-180.000000,Max=180.000000),Y=(Min=-180.000000,Max=180.000000),Z=(Min=-180.000000,Max=180.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=2.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=45.000000,Max=75.000000),Y=(Min=12.000000,Max=25.000000),Z=(Min=25.000000,Max=50.000000))
        InitialParticlesPerSecond=25.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_SmokeBain_HOK_Brighten'
        LifetimeRange=(Min=6.000000,Max=8.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=-2.500000))
    End Object
    Emitters(3)=SpriteEmitter'EchelonEffect.XEM_BulbeLight_SpriteEmitter2'
    bUnlit=False
    DrawScale=0.100000
}
