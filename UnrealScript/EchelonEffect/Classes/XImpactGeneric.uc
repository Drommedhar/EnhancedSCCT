class XImpactGeneric extends Emitter
	NoUniqueName;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XImpactGeneric_SpriteEmitter0
        MaxParticles=1
        RespawnDeadParticles=False
        UseRotationFrom=PTRS_Actor
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.500000,RelativeSize=250.000000)
        StartSizeRange=(X=(Min=0.075000,Max=0.100000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Flare.GFX_Flare_01_Brighten'
        LifetimeRange=(Min=0.200000,Max=0.200000)
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XImpactGeneric_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XImpactGeneric_SpriteEmitter1
        Acceleration=(X=0.000000,Y=0.000000,Z=-20.000000)
        FadeOutStartTime=-10.000000
        FadeOut=True
        MaxParticles=5
        RespawnDeadParticles=False
        UseRotationFrom=PTRS_Actor
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=1.000000,RelativeSize=3.000000)
        StartSizeRange=(X=(Min=2.000000,Max=8.000000),Y=(Min=2.000000,Max=8.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_Smoke_Grey_Alpha'
        LifetimeRange=(Min=2.000000,Max=3.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=-50.000000,Max=50.000000),Z=(Min=-50.000000,Max=50.000000))
        StartVelocityRadialRange=(Min=-500.000000,Max=500.000000)
        VelocityLossRange=(X=(Min=10.000000,Max=2.000000),Y=(Min=1.000000,Max=5.000000),Z=(Min=1.000000,Max=5.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XImpactGeneric_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XImpactGeneric_SpriteEmitter2
        Acceleration=(X=0.000000,Y=0.000000,Z=-900.000000)
        UseCollision=True
        DampingFactorRange=(X=(Min=0.000000,Max=0.500000),Y=(Min=0.000000,Max=0.500000),Z=(Min=0.000000,Max=0.250000))
        UseColorScale=True
        FadeOutStartTime=0.800000
        FadeOut=True
        MaxParticles=5
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=-1.000000,Max=1.000000),Z=(Min=-1.000000,Max=1.000000))
        UseRotationFrom=PTRS_Actor
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        DampRotation=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=5.000000)
        SizeScale(1)=(RelativeTime=0.500000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=0.200000,Max=2.000000),Y=(Min=0.200000,Max=2.000000),Z=(Min=0.200000,Max=2.000000))
        UniformSize=True
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Fragment.GFX_Stone_Grey_Alpha'
        LifetimeRange=(Min=3.000000,Max=5.000000)
        StartVelocityRange=(X=(Min=200.000000,Max=300.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=-100.000000,Max=100.000000))
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XImpactGeneric_SpriteEmitter2'
    Begin Object Class=SpriteEmitter Name=XImpactGeneric_SpriteEmitter3
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-1000.000000)
        UseCollision=True
        FadeOutStartTime=0.500000
        MaxParticles=4
        RespawnDeadParticles=False
        UseRotationFrom=PTRS_Actor
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.250000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=0.100000,Max=0.100000),Y=(Min=5.000000,Max=5.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Fire.GFX_Spark_02_Add'
        LifetimeRange=(Min=1.000000,Max=3.000000)
        StartVelocityRange=(X=(Min=400.000000,Max=250.000000),Y=(Min=-500.000000,Max=500.000000),Z=(Min=-500.000000,Max=500.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=2.000000),Y=(Min=0.000000,Max=2.000000),Z=(Min=0.000000,Max=2.000000))
    End Object
    Emitters(3)=SpriteEmitter'EchelonEffect.XImpactGeneric_SpriteEmitter3'
}
