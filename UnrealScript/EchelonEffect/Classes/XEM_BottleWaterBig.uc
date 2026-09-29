class XEM_BottleWaterBig extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_BottleWaterBig_SpriteEmitter0
        UseDirectionAs=PTDU_Up
        FadeOutStartTime=-1.000000
        FadeOut=True
        MaxParticles=20
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-10.000000,Max=10.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=-10.000000,Max=10.000000))
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.200000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=1.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=6.000000)
        StartSizeRange=(X=(Min=10.000000,Max=12.000000),Y=(Min=25.000000,Max=30.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.WaterGicleur4_Alpha'
        LifetimeRange=(Min=0.700000,Max=0.700000)
        StartVelocityRange=(X=(Min=-100.000000,Max=100.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=20.000000,Max=20.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_BottleWaterBig_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XEM_BottleWaterBig_SpriteEmitter1
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-80.000000)
        FadeOutStartTime=-1.000000
        FadeOut=True
        FadeInEndTime=0.100000
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=-20.000000,Max=-20.000000))
        UseRotationFrom=PTRS_Actor
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=3.000000)
        StartSizeRange=(X=(Min=8.000000,Max=10.000000),Y=(Min=25.000000,Max=30.000000),Z=(Min=0.000000,Max=0.000000))
        InitialParticlesPerSecond=200.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.WaterGicleur4_Alpha'
        LifetimeRange=(Min=0.700000,Max=0.700000)
        StartVelocityRange=(X=(Min=-50.000000,Max=50.000000),Y=(Min=-50.000000,Max=50.000000),Z=(Min=150.000000,Max=250.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XEM_BottleWaterBig_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XEM_BottleWaterBig_SpriteEmitter2
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-500.000000)
        FadeOutStartTime=-2.000000
        FadeOut=True
        MaxParticles=20
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.200000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=5.000000)
        StartSizeRange=(X=(Min=12.000000,Max=15.000000),Y=(Min=20.000000,Max=22.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.WaterGicleur4_Alpha'
        LifetimeRange=(Min=0.800000,Max=1.500000)
        StartVelocityRange=(X=(Min=-100.000000,Max=100.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=80.000000,Max=80.000000))
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XEM_BottleWaterBig_SpriteEmitter2'
}
