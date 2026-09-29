class XFootstepWaterHuge extends Emitter
	NoUniqueName;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XFootstepWaterHuge_SpriteEmitter0
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-30.000000)
        FadeOutStartTime=-3.000000
        FadeOut=True
        FadeInEndTime=5.000000
        FadeIn=True
        MaxParticles=35
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-30.000000,Max=30.000000),Y=(Min=-30.000000,Max=30.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=1.000000,RelativeSize=6.000000)
        StartSizeRange=(X=(Min=2.000000,Max=2.000000),Y=(Min=20.000000,Max=20.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_Bullet_Add'
        LifetimeRange=(Min=0.500000,Max=1.000000)
        StartVelocityRange=(X=(Min=-30.000000,Max=30.000000),Y=(Min=-30.000000,Max=30.000000),Z=(Min=20.000000,Max=30.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XFootstepWaterHuge_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XFootstepWaterHuge_SpriteEmitter1
        UseDirectionAs=PTDU_Forward
        Acceleration=(X=0.000000,Y=0.000000,Z=-400.000000)
        FadeOut=True
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-20.000000,Max=20.000000),Y=(Min=-20.000000,Max=20.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UniformSize=True
        InitialParticlesPerSecond=50.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Bullet_Trail_ADD'
        LifetimeRange=(Min=0.800000,Max=1.000000)
        StartVelocityRange=(X=(Min=-75.000000,Max=75.000000),Y=(Min=-75.000000,Max=75.000000),Z=(Min=125.000000,Max=150.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XFootstepWaterHuge_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XFootstepWaterHuge_SpriteEmitter2
        UseDirectionAs=PTDU_Normal
        FadeOut=True
        MaxParticles=1
        RespawnDeadParticles=False
        StartLocationOffset=(X=0.000000,Y=0.000000,Z=-10.000000)
        StartLocationRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=20.000000,Max=20.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.050000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.200000,RelativeSize=5.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=8.000000)
        StartSizeRange=(X=(Min=10.000000,Max=10.000000),Y=(Min=10.000000,Max=10.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Ripple_Alpha'
        LifetimeRange=(Min=0.500000,Max=1.000000)
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XFootstepWaterHuge_SpriteEmitter2'
}
