class XEM_WaterUrinal extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_WaterUrinal_SpriteEmitter0
        UseDirectionAs=PTDU_Normal
        ProjectionNormal=(X=0.000000,Y=1.000000,Z=0.000000)
        Acceleration=(X=0.000000,Y=0.000000,Z=10.000000)
        FadeOutStartTime=0.500000
        FadeOut=True
        FadeInEndTime=0.500000
        FadeIn=True
        MaxParticles=200
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-5.000000,Max=5.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-10.000000,Max=10.000000))
        StartLocationPolarRange=(X=(Min=-5.000000,Max=5.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseRotationFrom=PTRS_Normal
        SpinParticles=True
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=-20.000000,RelativeSize=10.000000)
        SizeScale(1)=(RelativeTime=2.000000,RelativeSize=0.000000)
        StartSizeRange=(X=(Min=10.000000,Max=40.000000),Y=(Min=4.000000,Max=10.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=25.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_Bullet_Add'
        LifetimeRange=(Min=1.000000,Max=1.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-50.000000,Max=-50.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_WaterUrinal_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XEM_WaterUrinal_SpriteEmitter1
        Acceleration=(X=0.000000,Y=0.000000,Z=-10.000000)
        FadeOutStartTime=0.500000
        FadeOut=True
        FadeInEndTime=0.500000
        FadeIn=True
        MaxParticles=75
        RespawnDeadParticles=False
        StartLocationOffset=(X=0.000000,Y=0.000000,Z=-50.000000)
        StartLocationRange=(X=(Min=-5.000000,Max=5.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=-0.010000,Max=0.010000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-180.000000,Max=180.000000),Y=(Min=-180.000000,Max=180.000000),Z=(Min=-180.000000,Max=180.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=5.000000,Max=10.000000),Y=(Min=5.000000,Max=10.000000),Z=(Min=5.000000,Max=10.000000))
        UniformSize=True
        InitialParticlesPerSecond=10.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_Bullet_Add'
        LifetimeRange=(Min=1.000000,Max=2.000000)
        InitialDelayRange=(Min=0.500000,Max=0.500000)
        StartVelocityRange=(X=(Min=-5.000000,Max=5.000000),Y=(Min=-5.000000,Max=-5.000000),Z=(Min=5.000000,Max=10.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XEM_WaterUrinal_SpriteEmitter1'
    NoLightBrightness=28
    bUnlit=False
    DrawScale=0.250000
}
