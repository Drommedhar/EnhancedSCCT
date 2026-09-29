class XExplosionElectric extends Emitter;

defaultproperties
{
    Begin Object Class=SparkEmitter Name=XExplosionElectric_SparkEmitter0
        LineSegmentsRange=(Min=0.000000,Max=0.025000)
        TimeBeforeVisibleRange=(Min=0.000000,Max=0.025000)
        TimeBetweenSegmentsRange=(Min=0.000000,Max=0.025000)
        Acceleration=(X=0.000000,Y=0.000000,Z=-220.000000)
        MaxParticles=50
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
    Emitters(0)=SparkEmitter'EchelonEffect.XExplosionElectric_SparkEmitter0'
    Begin Object Class=SpriteEmitter Name=XExplosionElectric_SpriteEmitter0
        UseDirectionAs=PTDU_Normal
        ProjectionNormal=(X=0.000000,Y=1.000000,Z=0.000000)
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=193,G=24,R=0,A=0))
        ColorScale(1)=(RelativeTime=0.100000,Color=(B=193,G=24,R=0,A=0))
        ColorScaleRepeats=1.000000
        LightingAttenuationFactor=0.000000
        MaxParticles=20
        RespawnDeadParticles=False
        StartLocationShape=PTLS_Sphere
        SphereRadiusRange=(Min=0.000000,Max=10.000000)
        UseRotationFrom=PTRS_Normal
        SpinParticles=True
        RotationOffset=(Pitch=1,Yaw=1,Roll=1)
        StartSpinRange=(X=(Min=-180.000000,Max=180.000000),Y=(Min=-180.000000,Max=180.000000),Z=(Min=-180.000000,Max=180.000000))
        RotationNormal=(X=1.000000,Y=1.000000,Z=1.000000)
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=2.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=0.000000)
        StartSizeRange=(X=(Min=30.000000,Max=60.000000),Y=(Min=15.000000,Max=30.000000),Z=(Min=15.000000,Max=30.000000))
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Flare.GFX_Flare_01_Brighten'
        LifetimeRange=(Min=0.000000,Max=0.200000)
        StartVelocityRange=(X=(Min=-50.000000,Max=50.000000),Y=(Min=-50.000000,Max=50.000000),Z=(Min=-50.000000,Max=50.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XExplosionElectric_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XExplosionElectric_SpriteEmitter1
        UseDirectionAs=PTDU_Right
        Acceleration=(X=0.000000,Y=0.000000,Z=1.000000)
        FadeOutStartTime=-50.000000
        FadeOut=True
        MaxParticles=100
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
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=10.000000))
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XExplosionElectric_SpriteEmitter1'
    Begin Object Class=MeshEmitter Name=XExplosionElectric_MeshEmitter0
        StaticMesh=StaticMesh'SFX_Obj.Fragment.GFX_Plastic_Parts_B'
        RenderTwoSided=True
        UseFade=True
        Acceleration=(X=0.000000,Y=0.000000,Z=-980.000000)
        UseCollision=True
        MaxParticles=5
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-20.000000,Max=20.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=-20.000000,Max=20.000000))
        AcceptsProjectors=True
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.100000,Max=1.000000),Y=(Min=0.100000,Max=1.000000),Z=(Min=0.100000,Max=1.000000))
        StartSpinRange=(X=(Min=-180.000000,Max=180.000000),Y=(Min=-180.000000,Max=180.000000),Z=(Min=-180.000000,Max=180.000000))
        DampRotation=True
        RotationDampingFactorRange=(X=(Min=0.100000,Max=0.200000),Y=(Min=0.100000,Max=0.200000),Z=(Min=0.100000,Max=0.200000))
        StartSizeRange=(X=(Min=3.000000,Max=7.000000),Y=(Min=3.000000,Max=7.000000),Z=(Min=3.000000,Max=7.000000))
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        LifetimeRange=(Min=8.000000,Max=10.000000)
        StartVelocityRange=(X=(Min=-100.000000,Max=100.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=100.000000,Max=200.000000))
    End Object
    Emitters(3)=MeshEmitter'EchelonEffect.XExplosionElectric_MeshEmitter0'
    Begin Object Class=SpriteEmitter Name=XExplosionElectric_SpriteEmitter2
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=255,G=0,R=13,A=0))
        ColorScale(1)=(RelativeTime=0.000000,Color=(B=201,G=57,R=3,A=0))
        FadeOut=True
        ResetAfterChange=True
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-10.000000,Max=10.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=-10.000000,Max=10.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.100000),Y=(Min=0.000000,Max=0.100000),Z=(Min=0.000000,Max=0.100000))
        StartSpinRange=(X=(Min=-180.000000,Max=180.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=1.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=0.000000)
        StartSizeRange=(X=(Min=15.000000,Max=50.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Explosion.GFX_explosion_02_Add'
        LifetimeRange=(Min=0.100000,Max=0.300000)
        StartVelocityRange=(X=(Min=-25.000000,Max=25.000000),Y=(Min=-25.000000,Max=25.000000),Z=(Min=-25.000000,Max=25.000000))
    End Object
    Emitters(4)=SpriteEmitter'EchelonEffect.XExplosionElectric_SpriteEmitter2'
    Begin Object Class=MeshEmitter Name=XExplosionElectric_MeshEmitter1
        StaticMesh=StaticMesh'SFX_Obj.Fragment.GFX_Plastic_Parts_C'
        RenderTwoSided=True
        UseParticleColor=True
        UseFade=True
        Acceleration=(X=0.000000,Y=0.000000,Z=-980.000000)
        MaxParticles=5
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-20.000000,Max=20.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=-20.000000,Max=20.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.100000,Max=1.000000),Y=(Min=0.100000,Max=1.000000),Z=(Min=0.100000,Max=1.000000))
        StartSizeRange=(X=(Min=1.000000,Max=7.000000),Y=(Min=1.000000,Max=7.000000),Z=(Min=1.000000,Max=7.000000))
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=None
        LifetimeRange=(Min=8.000000,Max=10.000000)
        StartVelocityRange=(X=(Min=-100.000000,Max=100.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=0.000000,Max=200.000000))
    End Object
    Emitters(5)=MeshEmitter'EchelonEffect.XExplosionElectric_MeshEmitter1'
    Begin Object Class=SpriteEmitter Name=XExplosionElectric_SpriteEmitter3
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=128,G=128,R=128,A=0))
        ColorScale(1)=(RelativeTime=1.000000,Color=(B=0,G=0,R=0,A=0))
        FadeOut=True
        MaxParticles=5
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.025000,Max=0.050000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.250000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=20.000000,Max=40.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=20.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_SmokeBain_HOK_Brighten'
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=5.000000,Max=20.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.500000,Max=0.500000))
    End Object
    Emitters(6)=SpriteEmitter'EchelonEffect.XExplosionElectric_SpriteEmitter3'
}
