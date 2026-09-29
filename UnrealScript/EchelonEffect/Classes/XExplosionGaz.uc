class XExplosionGaz extends Emitter
	NoUniqueName;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XExplosionGaz_SpriteEmitter0
        UseDirectionAs=PTDU_Up
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=255,G=255,R=255,A=0))
        ColorScale(1)=(RelativeTime=1.000000,Color=(B=0,G=0,R=81,A=0))
        ColorScaleRepeats=2.000000
        FadeOutStartTime=-0.500000
        FadeOut=True
        FadeInEndTime=1.000000
        CoordinateSystem=PTCS_Relative
        MaxParticles=100
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=3.000000,Max=6.000000),Y=(Min=10.000000,Max=20.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=40.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_DustGray_Add'
        LifetimeRange=(Min=0.100000,Max=0.200000)
        InitialDelayRange=(Min=0.200000,Max=0.200000)
        StartVelocityRange=(X=(Min=200.000000,Max=250.000000),Y=(Min=-50.000000,Max=50.000000),Z=(Min=-50.000000,Max=50.000000))
        VelocityLossRange=(X=(Min=1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XExplosionGaz_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XExplosionGaz_SpriteEmitter1
        Acceleration=(X=0.500000,Y=0.000000,Z=0.500000)
        FadeOutStartTime=-50.000000
        FadeOut=True
        CoordinateSystem=PTCS_Relative
        RespawnDeadParticles=False
        StartLocationOffset=(X=15.000000,Y=0.000000,Z=0.000000)
        StartLocationRange=(X=(Min=-20.000000,Max=20.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=-0.200000,Max=0.200000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=1.000000,RelativeSize=50.000000)
        StartSizeRange=(X=(Min=5.000000,Max=10.000000),Y=(Min=5.000000,Max=10.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=10.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_DustGray_Add'
        LifetimeRange=(Min=5.000000,Max=10.000000)
        StartVelocityRange=(X=(Min=15.000000,Max=40.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=-5.000000,Max=5.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.250000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XExplosionGaz_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XExplosionGaz_SpriteEmitter2
        UseDirectionAs=PTDU_Up
        FadeOut=True
        CoordinateSystem=PTCS_Relative
        MaxParticles=1
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        StartSizeRange=(X=(Min=5.000000,Max=5.000000),Y=(Min=5.000000,Max=20.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Explosion.GFX_explosion_01_Add'
        LifetimeRange=(Min=0.000001,Max=0.500000)
        StartVelocityRange=(X=(Min=10.000000,Max=10.000000),Y=(Min=-2.000000,Max=2.000000),Z=(Min=-2.000000,Max=2.000000))
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XExplosionGaz_SpriteEmitter2'
    Begin Object Class=SpriteEmitter Name=XExplosionGaz_SpriteEmitter3
        Acceleration=(X=0.000000,Y=0.000000,Z=1.000000)
        ColorMultiplierRange=(X=(Min=0.200000,Max=0.200000),Y=(Min=0.200000,Max=0.200000),Z=(Min=0.200000,Max=0.200000))
        FadeOutStartTime=10.000000
        FadeOut=True
        FadeInEndTime=2.000000
        FadeIn=True
        CoordinateSystem=PTCS_Relative
        MaxParticles=15
        RespawnDeadParticles=False
        StartLocationOffset=(X=100.000000,Y=0.000000,Z=0.000000)
        StartLocationRange=(X=(Min=-100.000000,Max=100.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=0.000000,Max=0.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=-0.010000,Max=0.010000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=50.000000,RelativeSize=100.000000)
        StartSizeRange=(X=(Min=50.000000,Max=50.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=20.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_DustGray_Add'
        LifetimeRange=(Min=10.000000,Max=15.000000)
        StartVelocityRange=(X=(Min=1.000000,Max=1.000000),Y=(Min=-1.000000,Max=1.000000),Z=(Min=0.000000,Max=10.000000))
    End Object
    Emitters(3)=SpriteEmitter'EchelonEffect.XExplosionGaz_SpriteEmitter3'
    bUseSynchedRand=True
}
