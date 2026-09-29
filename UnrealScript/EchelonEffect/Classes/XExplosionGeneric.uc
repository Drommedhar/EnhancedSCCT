class XExplosionGeneric extends Emitter
	NoUniqueName;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XExplosionGeneric_SpriteEmitter0
        UseDirectionAs=PTDU_Up
        FadeOutStartTime=-1.000000
        FadeOut=True
        MaxParticles=3
        RespawnDeadParticles=False
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.010000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.100000,RelativeSize=10.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=15.000000)
        StartSizeRange=(X=(Min=10.000000,Max=15.000000),Y=(Min=30.000000,Max=40.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Explosion.GFX_explosion_02_Add'
        LifetimeRange=(Min=0.250000,Max=0.250000)
        StartVelocityRange=(X=(Min=-100.000000,Max=100.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=-100.000000,Max=100.000000))
        VelocityLossRange=(X=(Min=0.750000,Max=1.000000),Y=(Min=0.750000,Max=1.000000),Z=(Min=0.750000,Max=1.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XExplosionGeneric_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XExplosionGeneric_SpriteEmitter1
        UseDirectionAs=PTDU_Up
        FadeOut=True
        FadeInEndTime=5.000000
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-20.000000,Max=20.000000),Y=(Min=-20.000000,Max=20.000000),Z=(Min=-15.000000,Max=-20.000000))
        SphereRadiusRange=(Min=0.000000,Max=150.000000)
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.010000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.100000,RelativeSize=10.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=15.000000)
        StartSizeRange=(X=(Min=3.000000,Max=5.000000),Y=(Min=20.000000,Max=30.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=10000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_Black_Smoke_2_Alpha'
        LifetimeRange=(Min=0.500000,Max=0.800000)
        StartVelocityRange=(X=(Min=-500.000000,Max=500.000000),Y=(Min=-500.000000,Max=500.000000),Z=(Min=850.000000,Max=1000.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XExplosionGeneric_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XExplosionGeneric_SpriteEmitter2
        Acceleration=(X=0.000000,Y=0.000000,Z=500.000000)
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=28,G=89,R=217,A=0))
        ColorScale(1)=(RelativeTime=1.000000,Color=(B=83,G=83,R=83,A=0))
        FadeOut=True
        FadeInEndTime=0.500000
        MaxParticles=2
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-50.000000,Max=50.000000),Y=(Min=-50.000000,Max=50.000000),Z=(Min=50.000000,Max=50.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.020000,Max=0.100000),Y=(Min=-0.400000,Max=0.400000),Z=(Min=0.000000,Max=0.050000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=10.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=25.000000)
        StartSizeRange=(X=(Min=10.000000,Max=15.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=10000.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.GFX_Fire_A_Comb'
        LifetimeRange=(Min=0.500000,Max=1.000000)
        StartVelocityRange=(X=(Min=-150.000000,Max=150.000000),Y=(Min=-150.000000,Max=150.000000),Z=(Min=500.000000,Max=800.000000))
        VelocityLossRange=(X=(Min=0.400000,Max=0.500000),Y=(Min=0.400000,Max=0.500000),Z=(Min=2.500000,Max=5.000000))
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XExplosionGeneric_SpriteEmitter2'
    Begin Object Class=SpriteEmitter Name=XExplosionGeneric_SpriteEmitter3
        UseDirectionAs=PTDU_Up
        FadeOutStartTime=-1.000000
        FadeOut=True
        FadeInEndTime=5.000000
        MaxParticles=5
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-20.000000,Max=20.000000),Y=(Min=-20.000000,Max=20.000000),Z=(Min=0.000000,Max=5.000000))
        SphereRadiusRange=(Min=0.000000,Max=150.000000)
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.010000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.100000,RelativeSize=10.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=15.000000)
        StartSizeRange=(X=(Min=15.000000,Max=10.000000),Y=(Min=40.000000,Max=50.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=10000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_Smoke_Black_Alpha'
        LifetimeRange=(Min=0.600000,Max=0.800000)
        StartVelocityRange=(X=(Min=-50.000000,Max=50.000000),Y=(Min=-50.000000,Max=50.000000),Z=(Min=100.000000,Max=150.000000))
    End Object
    Emitters(3)=SpriteEmitter'EchelonEffect.XExplosionGeneric_SpriteEmitter3'
    Begin Object Class=SpriteEmitter Name=XExplosionGeneric_SpriteEmitter4
        Acceleration=(X=0.000000,Y=0.000000,Z=-850.000000)
        FadeOutStartTime=-4.000000
        FadeOut=True
        FadeIn=True
        MaxParticles=4
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-50.000000,Max=50.000000),Y=(Min=-50.000000,Max=50.000000),Z=(Min=-50.000000,Max=50.000000))
        SpinsPerSecondRange=(X=(Min=-0.200000,Max=0.200000),Y=(Min=0.000000,Max=0.050000),Z=(Min=0.000000,Max=0.050000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.200000,RelativeSize=5.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=10.000000)
        StartSizeRange=(X=(Min=50.000000,Max=60.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=10000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_SmokeBain2_HOK_Particle'
        LifetimeRange=(Min=2.000000,Max=2.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=500.000000,Max=700.000000))
    End Object
    Emitters(4)=SpriteEmitter'EchelonEffect.XExplosionGeneric_SpriteEmitter4'
    Begin Object Class=SpriteEmitter Name=XExplosionGeneric_SpriteEmitter5
        FadeOutStartTime=-1.000000
        FadeOut=True
        MaxParticles=15
        RespawnDeadParticles=False
        StartLocationShape=PTLS_Polar
        StartLocationPolarRange=(X=(Min=-200.000000,Max=200.000000),Y=(Min=100.000000,Max=100.000000),Z=(Min=50.000000,Max=50.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.400000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=1.000000,RelativeSize=8.000000)
        StartSizeRange=(X=(Min=50.000000,Max=80.000000),Y=(Min=10.000000,Max=10.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_Smoke_Black_Alpha02'
        LifetimeRange=(Min=1.000000,Max=1.000000)
        StartVelocityRange=(X=(Min=-1500.000000,Max=1500.000000),Y=(Min=-1500.000000,Max=1500.000000),Z=(Min=250.000000,Max=200.000000))
        StartVelocityRadialRange=(Min=-400.000000,Max=-500.000000)
        VelocityLossRange=(X=(Min=3.000000,Max=3.000000),Y=(Min=3.000000,Max=3.000000),Z=(Min=0.000000,Max=0.000000))
        GetVelocityDirectionFrom=PTVD_AddRadial
    End Object
    Emitters(5)=SpriteEmitter'EchelonEffect.XExplosionGeneric_SpriteEmitter5'
    Begin Object Class=SpriteEmitter Name=XExplosionGeneric_SpriteEmitter6
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-1500.000000)
        UseCollision=True
        DampingFactorRange=(X=(Min=0.000000,Max=0.250000),Y=(Min=0.000000,Max=0.250000),Z=(Min=0.000000,Max=0.500000))
        UseMaxCollisions=True
        MaxCollisions=(Min=5.000000,Max=10.000000)
        FadeOutStartTime=1.000000
        FadeOut=True
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-100.000000,Max=100.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=-100.000000,Max=100.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=2.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        StartSizeRange=(X=(Min=1.000000,Max=10.000000),Y=(Min=1.000000,Max=10.000000),Z=(Min=1.000000,Max=2.000000))
        UniformSize=True
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Fragment.GFX_Stone_Grey_Alpha'
        LifetimeRange=(Min=4.000000,Max=2.000000)
        StartVelocityRange=(X=(Min=-300.000000,Max=300.000000),Y=(Min=-300.000000,Max=300.000000),Z=(Min=500.000000,Max=1200.000000))
    End Object
    Emitters(6)=SpriteEmitter'EchelonEffect.XExplosionGeneric_SpriteEmitter6'
    Begin Object Class=SpriteEmitter Name=XExplosionGeneric_SpriteEmitter7
        Acceleration=(X=0.000000,Y=0.000000,Z=-1000.000000)
        UseCollision=True
        DampingFactorRange=(X=(Min=0.000000,Max=0.500000),Y=(Min=0.000000,Max=1.000000),Z=(Min=0.500000,Max=0.500000))
        FadeOutStartTime=0.500000
        FadeOut=True
        FadeInEndTime=0.500000
        MaxParticles=35
        RespawnDeadParticles=False
        StartSizeRange=(X=(Min=1.000000,Max=2.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=200.000000
        AutomaticInitialSpawning=False
        Material=SCX_glow_material'SFX_Tex.Fire.FirePaper_Glow'
        LifetimeRange=(Min=1.000000,Max=2.000000)
        StartVelocityRange=(X=(Min=-250.000000,Max=250.000000),Y=(Min=-250.000000,Max=250.000000),Z=(Min=800.000000,Max=1000.000000))
    End Object
    Emitters(9)=SpriteEmitter'EchelonEffect.XExplosionGeneric_SpriteEmitter7'
}
