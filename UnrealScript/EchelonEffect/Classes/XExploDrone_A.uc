//-----------------------------------------------------------
//
//-----------------------------------------------------------
class XExploDrone_A extends Emitter;
//support emitter for XExploDrone

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XExploDrone_A_SpriteEmitter0
        FadeOut=True
        MaxParticles=1
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=0.100000,RelativeSize=1.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=1.500000)
        StartSizeRange=(X=(Min=70.000000,Max=75.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Lightning.GFX_Lighthning_Comb'
        LifetimeRange=(Min=0.500000,Max=0.500000)
        InitialDelayRange=(Min=1.000000,Max=1.000000)
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XExploDrone_A_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XExploDrone_A_SpriteEmitter1
        FadeOut=True
        MaxParticles=1
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=0.500000,RelativeSize=1.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=1.500000)
        StartSizeRange=(X=(Min=100.000000,Max=100.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Explosion.GFX_explosion_02_Comb'
        LifetimeRange=(Min=0.750000,Max=0.750000)
        InitialDelayRange=(Min=1.100000,Max=1.100000)
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XExploDrone_A_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XExploDrone_A_SpriteEmitter2
        UseDirectionAs=PTDU_Normal
        FadeOutStartTime=-1.500000
        FadeOut=True
        MaxParticles=2
        RespawnDeadParticles=False
        SpinParticles=True
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=0.200000,RelativeSize=1.500000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=150.000000,Max=150.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Explosion.GFX_explosion_02_Comb'
        LifetimeRange=(Min=0.800000,Max=0.800000)
        InitialDelayRange=(Min=1.100000,Max=1.100000)
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XExploDrone_A_SpriteEmitter2'
    Begin Object Class=SpriteEmitter Name=XExploDrone_A_SpriteEmitter3
        Acceleration=(X=0.000000,Y=0.000000,Z=-50.000000)
        FadeOut=True
        MaxParticles=8
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.050000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.500000)
        SizeScale(1)=(RelativeTime=0.750000,RelativeSize=2.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=2.250000)
        StartSizeRange=(X=(Min=100.000000,Max=100.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.GFX_Fire_A_Comb'
        LifetimeRange=(Min=5.000000,Max=5.000000)
        InitialDelayRange=(Min=1.250000,Max=1.250000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-1500.000000,Max=0.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=4.000000,Max=4.000000))
    End Object
    Emitters(3)=SpriteEmitter'EchelonEffect.XExploDrone_A_SpriteEmitter3'
    Begin Object Class=SpriteEmitter Name=XExploDrone_A_SpriteEmitter4
        UseDirectionAs=PTDU_Up
        FadeOutStartTime=-1.000000
        FadeOut=True
        MaxParticles=1
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=0.200000,RelativeSize=1.500000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=100.000000,Max=100.000000),Y=(Min=125.000000,Max=125.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.Fire_Mine_Comb'
        LifetimeRange=(Min=1.250000,Max=1.250000)
        InitialDelayRange=(Min=1.250000,Max=1.250000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-400.000000,Max=-400.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=2.000000,Max=2.000000))
    End Object
    Emitters(4)=SpriteEmitter'EchelonEffect.XExploDrone_A_SpriteEmitter4'
}
