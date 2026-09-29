class XexplosionBulb extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XExplosionBulb_SpriteEmitter0
        Acceleration=(X=0.000000,Y=0.000000,Z=-980.000000)
        UseCollision=True
        DampingFactorRange=(X=(Min=0.000000,Max=1.000000),Y=(Min=0.000000,Max=1.000000),Z=(Min=0.000000,Max=0.650000))
        MaxParticles=20
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=1.000000,Max=2.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSizeRange=(X=(Min=1.000000,Max=2.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Fragment.GFX_Glass_Sprite_Brighten'
        StartVelocityRange=(X=(Min=0.000000,Max=500.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=-100.000000,Max=100.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XExplosionBulb_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XExplosionBulb_SpriteEmitter1
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=192,G=192,R=192,A=0))
        ColorScale(1)=(RelativeTime=1.000000,Color=(B=192,G=192,R=192,A=0))
        FadeOut=True
        MaxParticles=1
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=1.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=20.000000,Max=20.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Explosion.explosion_Add_Comb'
        LifetimeRange=(Min=0.500000,Max=0.500000)
        InitialDelayRange=(Min=0.050000,Max=0.050000)
        StartVelocityRange=(X=(Min=50.000000,Max=50.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XExplosionBulb_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XExplosionBulb_SpriteEmitter2
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=95,G=95,R=95,A=0))
        ColorScale(1)=(RelativeTime=1.000000,Color=(B=95,G=95,R=95,A=0))
        FadeOut=True
        MaxParticles=5
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.250000,Max=0.500000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.500000)
        StartSizeRange=(X=(Min=20.000000,Max=20.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_Smoke_Brighten'
        LifetimeRange=(Min=1.560000,Max=1.540000)
        StartVelocityRange=(X=(Min=0.000000,Max=50.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        VelocityLossRange=(X=(Min=2.000000,Max=2.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XExplosionBulb_SpriteEmitter2'
    Begin Object Class=SpriteEmitter Name=XExplosionBulb_SpriteEmitter3
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=183,G=219,R=255,A=0))
        ColorScale(1)=(RelativeTime=1.000000,Color=(B=183,G=219,R=255,A=0))
        FadeOut=True
        MaxParticles=1
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=20.000000,Max=20.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Lightning.GFX_Lightning_Add'
        LifetimeRange=(Min=0.350000,Max=0.350000)
        InitialDelayRange=(Min=0.150000,Max=0.150000)
        StartVelocityRange=(X=(Min=50.000000,Max=50.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        VelocityLossRange=(X=(Min=1.500000,Max=1.500000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(3)=SpriteEmitter'EchelonEffect.XExplosionBulb_SpriteEmitter3'
    Begin Object Class=SpriteEmitter Name=XExplosionBulb_SpriteEmitter4
        UseDirectionAs=PTDU_Normal
        ProjectionNormal=(X=0.000000,Y=1.000000,Z=0.000000)
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=255,G=255,R=255,A=0))
        ColorScale(1)=(RelativeTime=1.000000,Color=(B=0,G=128,R=255,A=0))
        ColorScaleRepeats=10.000000
        FadeOutStartTime=2.000000
        FadeOut=True
        FadeInEndTime=1.000000
        FadeIn=True
        MaxParticles=2
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-3.000000,Max=-3.000000))
        SpinParticles=True
        StartSpinRange=(X=(Min=-16384.000000,Max=-16384.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=2.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=0.500000,Max=0.500000),Y=(Min=2.000000,Max=2.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.Fire_petit_Comb'
        InitialDelayRange=(Min=0.500000,Max=0.500000)
    End Object
    Emitters(4)=SpriteEmitter'EchelonEffect.XExplosionBulb_SpriteEmitter4'
    Begin Object Class=SpriteEmitter Name=XExplosionBulb_SpriteEmitter5
        UseDirectionAs=PTDU_Normal
        ProjectionNormal=(X=1.000000,Y=0.000000,Z=0.000000)
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=0,G=128,R=255,A=0))
        ColorScale(1)=(RelativeTime=1.000000,Color=(B=255,G=255,R=255,A=0))
        ColorScaleRepeats=10.000000
        FadeOutStartTime=2.000000
        FadeOut=True
        FadeInEndTime=1.000000
        FadeIn=True
        MaxParticles=1
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-3.000000,Max=-3.000000))
        SpinParticles=True
        StartSpinRange=(X=(Min=32768.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=2.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=0.500000,Max=0.500000),Y=(Min=2.000000,Max=2.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.Fire_petit_Comb'
        InitialDelayRange=(Min=0.400000,Max=0.400000)
    End Object
    Emitters(5)=SpriteEmitter'EchelonEffect.XExplosionBulb_SpriteEmitter5'
    Begin Object Class=SpriteEmitter Name=XExplosionBulb_SpriteEmitter6
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=183,G=219,R=255,A=0))
        ColorScale(1)=(RelativeTime=1.000000,Color=(B=255,G=255,R=255,A=0))
        FadeOut=True
        MaxParticles=1
        RespawnDeadParticles=False
        SpinParticles=True
        SpinCCWorCW=(X=1.000000,Y=1.000000,Z=1.000000)
        SpinsPerSecondRange=(X=(Min=0.500000,Max=0.500000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSizeRange=(X=(Min=5.000000,Max=5.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Lightning.Spec_Comb'
        LifetimeRange=(Min=5.000000,Max=5.000000)
    End Object
    Emitters(6)=SpriteEmitter'EchelonEffect.XExplosionBulb_SpriteEmitter6'
    Begin Object Class=SpriteEmitter Name=XExplosionBulb_SpriteEmitter7
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=183,G=219,R=255,A=0))
        ColorScale(1)=(RelativeTime=1.000000,Color=(B=255,G=255,R=255,A=0))
        FadeOutStartTime=0.250000
        FadeOut=True
        FadeInEndTime=0.250000
        FadeIn=True
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.125000,Max=0.250000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.250000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.500000)
        StartSizeRange=(X=(Min=8.000000,Max=8.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=5.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_SmokeBain_HOK_Brighten'
        LifetimeRange=(Min=2.000000,Max=2.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=10.000000),Y=(Min=-5.000000,Max=5.000000),Z=(Min=-2.000000,Max=7.000000))
    End Object
    Emitters(7)=SpriteEmitter'EchelonEffect.XExplosionBulb_SpriteEmitter7'
    DrawScale=0.100000
}
