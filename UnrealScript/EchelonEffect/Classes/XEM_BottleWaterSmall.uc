class XEM_BottleWaterSmall extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_BottleWaterSmall_SpriteEmitter0
        UseDirectionAs=PTDU_Up
        FadeOutStartTime=0.100000
        FadeOut=True
        FadeInEndTime=0.200000
        MaxParticles=8
        RespawnDeadParticles=False
        UseRotationFrom=PTRS_Actor
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.500000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=5.000000,Max=5.000000),Y=(Min=15.000000,Max=20.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_Bullet_Add'
        LifetimeRange=(Min=0.500000,Max=0.500000)
        StartVelocityRange=(X=(Min=-20.000000,Max=20.000000),Y=(Min=-20.000000,Max=20.000000),Z=(Min=20.000000,Max=20.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_BottleWaterSmall_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XEM_BottleWaterSmall_SpriteEmitter1
        UseDirectionAs=PTDU_Up
        FadeOut=True
        MaxParticles=5
        RespawnDeadParticles=False
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.200000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=4.000000,Max=6.000000),Y=(Min=35.000000,Max=45.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.WaterGicleur4_Alpha'
        LifetimeRange=(Min=0.500000,Max=0.500000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=50.000000,Max=50.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XEM_BottleWaterSmall_SpriteEmitter1'
}
