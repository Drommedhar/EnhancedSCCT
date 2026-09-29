class XWaveCrash extends Emitter
	NoUniqueName;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XWaveCrash_SpriteEmitter0
        Acceleration=(X=0.000000,Y=0.000000,Z=-400.000000)
        FadeOutStartTime=-2.000000
        FadeOut=True
        MaxParticles=3
        RespawnDeadParticles=False
        AutoDestroy=False
        StartLocationRange=(X=(Min=-25.000000,Max=25.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseRotationFrom=PTRS_Actor
        StartSpinRange=(X=(Min=-0.050000,Max=0.050000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=1.000000,RelativeSize=5.000000)
        StartSizeRange=(X=(Min=45.000000,Max=50.000000),Y=(Min=45.000000,Max=50.000000),Z=(Min=45.000000,Max=50.000000))
        UniformSize=True
        InitialParticlesPerSecond=200.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_Bullet_Add'
        LifetimeRange=(Min=1.750000,Max=1.750000)
        StartVelocityRange=(X=(Min=-0.500000,Max=0.500000),Y=(Min=-15.000000,Max=15.000000),Z=(Min=200.000000,Max=300.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XWaveCrash_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XWaveCrash_SpriteEmitter1
        Acceleration=(X=0.000000,Y=0.000000,Z=-200.000000)
        FadeOutStartTime=-1.000000
        FadeOut=True
        MaxParticles=3
        RespawnDeadParticles=False
        AutoDestroy=False
        StartLocationRange=(X=(Min=-10.000000,Max=10.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseRotationFrom=PTRS_Actor
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.250000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=50.000000,Max=55.000000),Y=(Min=50.000000,Max=55.000000),Z=(Min=50.000000,Max=55.000000))
        UniformSize=True
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_Bullet_Add'
        LifetimeRange=(Min=0.500000,Max=1.500000)
        StartVelocityRange=(X=(Min=-20.000000,Max=20.000000),Y=(Min=-5.000000,Max=5.000000),Z=(Min=100.000000,Max=200.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XWaveCrash_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XWaveCrash_SpriteEmitter2
        Acceleration=(X=0.000000,Y=0.000000,Z=-250.000000)
        FadeOut=True
        FadeInEndTime=2.000000
        MaxParticles=3
        RespawnDeadParticles=False
        AutoDestroy=False
        StartLocationRange=(X=(Min=-25.000000,Max=25.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=0.000000,Max=0.000000))
        UseRotationFrom=PTRS_Actor
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=2.000000,RelativeSize=20.000000)
        StartSizeRange=(X=(Min=15.000000,Max=15.000000),Y=(Min=15.000000,Max=15.000000),Z=(Min=15.000000,Max=15.000000))
        UniformSize=True
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_Bullet_Add'
        LifetimeRange=(Min=1.000000,Max=1.000000)
        StartVelocityRange=(X=(Min=-50.000000,Max=50.000000),Y=(Min=-50.000000,Max=50.000000),Z=(Min=40.000000,Max=50.000000))
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XWaveCrash_SpriteEmitter2'
}
