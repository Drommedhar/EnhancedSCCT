class XExploGazol_A extends Emitter;
//support emitter for XExploGazol

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XExploGazol_A_SpriteEmitter0
        FadeOut=True
        MaxParticles=2
        RespawnDeadParticles=False
        SpinParticles=True
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=150.000000,Max=150.000000),Y=(Min=0.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Lightning.GFX_Lighthning_Comb'
        LifetimeRange=(Min=0.500000,Max=0.500000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=150.000000,Max=200.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XExploGazol_A_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XExploGazol_A_SpriteEmitter1
        UseDirectionAs=PTDU_Normal
        FadeOut=True
        MaxParticles=2
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-10.000000,Max=-10.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=250.000000,Max=250.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Lightning.GFX_Lighthning_Comb'
        LifetimeRange=(Min=0.500000,Max=0.500000)
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XExploGazol_A_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XExploGazol_A_SpriteEmitter2
        FadeOutStartTime=-1.000000
        FadeOut=True
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.050000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.250000)
        SizeScale(1)=(RelativeTime=0.085000,RelativeSize=1.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=1.250000)
        StartSizeRange=(X=(Min=100.000000,Max=100.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.GFX_Fire_A2_Comb'
        LifetimeRange=(Min=10.000000,Max=10.000000)
        InitialDelayRange=(Min=0.100000,Max=0.100000)
        StartVelocityRange=(X=(Min=-50.000000,Max=50.000000),Y=(Min=-50.000000,Max=50.000000),Z=(Min=0.000000,Max=600.000000))
        VelocityLossRange=(X=(Min=2.000000,Max=2.000000),Y=(Min=2.000000,Max=2.000000),Z=(Min=2.000000,Max=2.000000))
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XExploGazol_A_SpriteEmitter2'
    Begin Object Class=SpriteEmitter Name=XExploGazol_A_SpriteEmitter3
        FadeOutStartTime=-3.000000
        FadeOut=True
        MaxParticles=1
        RespawnDeadParticles=False
        SpinParticles=True
        StartSpinRange=(X=(Min=-31500.000000,Max=-31500.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=0.350000,RelativeSize=2.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=3.000000)
        StartSizeRange=(X=(Min=150.000000,Max=150.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.Fire_Mine_Comb'
        LifetimeRange=(Min=1.250000,Max=1.250000)
        InitialDelayRange=(Min=0.350000,Max=0.350000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-25.000000,Max=-25.000000))
    End Object
    Emitters(3)=SpriteEmitter'EchelonEffect.XExploGazol_A_SpriteEmitter3'
    Begin Object Class=SpriteEmitter Name=XExploGazol_A_SpriteEmitter4
        FadeOutStartTime=0.500000
        FadeOut=True
        FadeInEndTime=0.500000
        FadeIn=True
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-10.000000,Max=10.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=0.000000,Max=250.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.100000,Max=0.200000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=0.200000,RelativeSize=0.850000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=75.000000,Max=75.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=10.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.GFX_Fire_Anim_Comb'
        LifetimeRange=(Min=10.000000,Max=10.000000)
        InitialDelayRange=(Min=0.250000,Max=0.250000)
    End Object
    Emitters(4)=SpriteEmitter'EchelonEffect.XExploGazol_A_SpriteEmitter4'
}
