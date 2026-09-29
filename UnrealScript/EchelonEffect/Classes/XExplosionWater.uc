class XExplosionWater extends Emitter
	NoUniqueName;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XExplosionWater_SpriteEmitter0
        Acceleration=(X=0.000000,Y=0.000000,Z=-350.000000)
        FadeOut=True
        MaxParticles=2
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=-25.000000,Max=25.000000),Z=(Min=0.000000,Max=0.000000))
        UseRotationFrom=PTRS_Actor
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.010000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=1.000000,RelativeSize=10.000000)
        StartSizeRange=(X=(Min=20.000000,Max=20.000000),Y=(Min=20.000000,Max=20.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_Bullet_Add'
        LifetimeRange=(Min=2.000000,Max=2.000000)
        StartVelocityRange=(X=(Min=-50.000000,Max=50.000000),Y=(Min=-50.000000,Max=50.000000),Z=(Min=200.000000,Max=350.000000))
        VelocityLossRange=(X=(Min=0.750000,Max=1.000000),Y=(Min=0.750000,Max=1.000000),Z=(Min=0.750000,Max=1.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XExplosionWater_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XExplosionWater_SpriteEmitter1
        UseColorScale=True
        ColorScale(0)=(RelativeTime=1.000000,Color=(B=225,G=243,R=255,A=0))
        FadeOut=True
        MaxParticles=3
        RespawnDeadParticles=False
        StartLocationOffset=(X=0.000000,Y=0.000000,Z=25.000000)
        UseRotationFrom=PTRS_Actor
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=4.000000,RelativeSize=0.000000)
        StartSizeRange=(X=(Min=100.000000,Max=200.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Flare.GFX_Flare_01_Brighten'
        LifetimeRange=(Min=1.000000,Max=1.500000)
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XExplosionWater_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XExplosionWater_SpriteEmitter2
        UseDirectionAs=PTDU_Right
        Acceleration=(X=0.000000,Y=0.000000,Z=-20.000000)
        FadeOut=True
        RespawnDeadParticles=False
        StartLocationShape=PTLS_Polar
        UseRotationFrom=PTRS_Actor
        SpinParticles=True
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=1.000000,RelativeSize=15.000000)
        StartSizeRange=(X=(Min=15.000000,Max=15.000000),Y=(Min=3.000000,Max=3.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_Bullet_Add'
        LifetimeRange=(Min=0.850000,Max=1.100000)
        StartVelocityRange=(X=(Min=-100.000000,Max=200.000000),Y=(Min=-100.000000,Max=200.000000),Z=(Min=25.000000,Max=50.000000))
        VelocityLossRange=(X=(Min=1.000000,Max=1.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XExplosionWater_SpriteEmitter2'
    Begin Object Class=SpriteEmitter Name=XExplosionWater_SpriteEmitter3
        UseDirectionAs=PTDU_Normal
        FadeOut=True
        MaxParticles=3
        RespawnDeadParticles=False
        UseRotationFrom=PTRS_Actor
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=1.000000,RelativeSize=5.000000)
        StartSizeRange=(X=(Min=10.000000,Max=20.000000),Y=(Min=25.000000,Max=50.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_Bullet_Add'
        LifetimeRange=(Min=1.000000,Max=4.000000)
        InitialDelayRange=(Min=0.100000,Max=0.100000)
        StartVelocityRange=(X=(Min=-50.000000,Max=50.000000),Y=(Min=-50.000000,Max=50.000000),Z=(Min=0.000000,Max=0.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.100000))
    End Object
    Emitters(3)=SpriteEmitter'EchelonEffect.XExplosionWater_SpriteEmitter3'
    Begin Object Class=SpriteEmitter Name=XExplosionWater_SpriteEmitter4
        UseDirectionAs=PTDU_Normal
        FadeOutStartTime=1.000000
        FadeOut=True
        MaxParticles=2
        RespawnDeadParticles=False
        UseRotationFrom=PTRS_Actor
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=5.000000,RelativeSize=30.000000)
        StartSizeRange=(X=(Min=25.000000,Max=50.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Ripple_Alpha'
        LifetimeRange=(Min=2.600000,Max=2.600000)
    End Object
    Emitters(4)=SpriteEmitter'EchelonEffect.XExplosionWater_SpriteEmitter4'
    Begin Object Class=SpriteEmitter Name=XExplosionWater_SpriteEmitter5
        UseDirectionAs=PTDU_Normal
        FadeOutStartTime=2.000000
        FadeOut=True
        RespawnDeadParticles=False
        AutoDestroy=False
        StartLocationRange=(X=(Min=-200.000000,Max=200.000000),Y=(Min=-200.000000,Max=200.000000),Z=(Min=0.000000,Max=0.000000))
        UseRotationFrom=PTRS_Actor
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=1.000000,RelativeSize=20.000000)
        StartSizeRange=(X=(Min=2.000000,Max=2.000000),Y=(Min=2.000000,Max=2.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Ripple_Alpha'
        LifetimeRange=(Min=5.000000,Max=6.000000)
        InitialDelayRange=(Min=0.500000,Max=0.500000)
    End Object
    Emitters(5)=SpriteEmitter'EchelonEffect.XExplosionWater_SpriteEmitter5'
    Begin Object Class=SpriteEmitter Name=XExplosionWater_SpriteEmitter6
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-450.000000)
        FadeOut=True
        MaxParticles=7
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=-20.000000,Max=20.000000),Z=(Min=0.000000,Max=0.000000))
        UseRotationFrom=PTRS_Actor
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=1.000000,RelativeSize=3.500000)
        StartSizeRange=(X=(Min=20.000000,Max=20.000000),Y=(Min=20.000000,Max=100.000000),Z=(Min=50.000000,Max=50.000000))
        InitialParticlesPerSecond=200.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_Bullet_Add'
        LifetimeRange=(Min=1.000000,Max=1.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=400.000000,Max=500.000000))
    End Object
    Emitters(6)=SpriteEmitter'EchelonEffect.XExplosionWater_SpriteEmitter6'
}
