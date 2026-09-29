class XExploGaz_C extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XExploGaz_C_SpriteEmitter0
        FadeOutStartTime=-1.000000
        FadeOut=True
        MaxParticles=1
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=0.300000,RelativeSize=2.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=2.500000)
        StartSizeRange=(X=(Min=100.000000,Max=100.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Explosion.explosion_Add_Comb'
        LifetimeRange=(Min=0.500000,Max=0.500000)
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XExploGaz_C_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XExploGaz_C_SpriteEmitter1
        FadeOutStartTime=-1.000000
        FadeOut=True
        MaxParticles=2
        RespawnDeadParticles=False
        SpinParticles=True
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=0.250000,RelativeSize=1.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=1.500000)
        StartSizeRange=(X=(Min=100.000000,Max=100.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Explosion.GFX_explosion_02_Comb'
        LifetimeRange=(Min=0.500000,Max=0.500000)
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XExploGaz_C_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XExploGaz_C_SpriteEmitter2
        UseDirectionAs=PTDU_Up
        ProjectionNormal=(X=0.000000,Y=1.000000,Z=0.000000)
        FadeOut=True
        MaxParticles=2
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=0.200000,RelativeSize=1.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=1.500000)
        StartSizeRange=(X=(Min=10.000000,Max=20.000000),Y=(Min=100.000000,Max=150.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Explosion.GFX_explosion_02_Comb'
        LifetimeRange=(Min=0.100000,Max=0.500000)
        StartVelocityRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=-1.000000,Max=1.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XExploGaz_C_SpriteEmitter2'
    Begin Object Class=SpriteEmitter Name=XExploGaz_C_SpriteEmitter3
        Acceleration=(X=0.000000,Y=0.000000,Z=50.000000)
        FadeOut=True
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.100000,Max=0.250000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSizeRange=(X=(Min=25.000000,Max=50.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.GFX_Fire_A_Comb'
        StartVelocityRange=(X=(Min=-200.000000,Max=200.000000),Y=(Min=-200.000000,Max=200.000000),Z=(Min=0.000000,Max=200.000000))
        VelocityLossRange=(X=(Min=5.000000,Max=5.000000),Y=(Min=5.000000,Max=5.000000),Z=(Min=5.000000,Max=5.000000))
    End Object
    Emitters(3)=SpriteEmitter'EchelonEffect.XExploGaz_C_SpriteEmitter3'
    DrawScale=0.100000
}
