class XEM_JumpWaterSplash extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_JumpWaterSplash_SpriteEmitter0
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-10.000000)
        FadeOut=True
        MaxParticles=50
        ResetAfterChange=True
        EffectAxis=PTEA_PositiveZ
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-25.000000,Max=25.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-10.000000,Max=-10.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=2.000000,RelativeSize=5.000000)
        StartSizeRange=(X=(Min=5.000000,Max=10.000000),Y=(Min=10.000000,Max=20.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=10000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_N'
        LifetimeRange=(Min=0.500000,Max=1.000000)
        StartVelocityRange=(X=(Min=-100.000000,Max=100.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=20.000000,Max=60.000000))
        VelocityLossRange=(X=(Min=0.500000,Max=1.000000),Y=(Min=0.500000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_JumpWaterSplash_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XEM_JumpWaterSplash_SpriteEmitter1
        UseDirectionAs=PTDU_Normal
        FadeOutStartTime=-5.000000
        FadeOut=True
        MaxParticles=25
        EffectAxis=PTEA_PositiveZ
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-30.000000,Max=30.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=0.000000,Max=0.000000))
        SpinParticles=True
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=4.000000)
        StartSizeRange=(X=(Min=20.000000,Max=35.000000),Y=(Min=20.000000,Max=35.000000),Z=(Min=20.000000,Max=35.000000))
        InitialParticlesPerSecond=10000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_N'
        LifetimeRange=(Min=1.000000,Max=2.000000)
        StartVelocityRange=(X=(Min=-25.000000,Max=25.000000),Y=(Min=-25.000000,Max=25.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XEM_JumpWaterSplash_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XEM_JumpWaterSplash_SpriteEmitter2
        UseDirectionAs=PTDU_Normal
        FadeOutStartTime=-4.000000
        FadeOut=True
        MaxParticles=1
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-10.000000,Max=10.000000),Y=(Min=-5.000000,Max=5.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=20.000000)
        StartSizeRange=(X=(Min=8.000000,Max=10.000000),Y=(Min=8.000000,Max=10.000000),Z=(Min=8.000000,Max=10.000000))
        InitialParticlesPerSecond=10000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Ripple_Alpha'
        LifetimeRange=(Min=4.000000,Max=5.000000)
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XEM_JumpWaterSplash_SpriteEmitter2'
    Begin Object Class=SpriteEmitter Name=XEM_JumpWaterSplash_SpriteEmitter3
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-10.000000)
        FadeOut=True
        MaxParticles=50
        ResetAfterChange=True
        EffectAxis=PTEA_PositiveZ
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-25.000000,Max=25.000000),Y=(Min=-25.000000,Max=25.000000),Z=(Min=-10.000000,Max=-10.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=2.000000,RelativeSize=5.000000)
        StartSizeRange=(X=(Min=5.000000,Max=10.000000),Y=(Min=10.000000,Max=20.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=10000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.WaterGicleur4_Alpha'
        LifetimeRange=(Min=0.500000,Max=1.000000)
        StartVelocityRange=(X=(Min=-25.000000,Max=25.000000),Y=(Min=-25.000000,Max=25.000000),Z=(Min=40.000000,Max=120.000000))
        VelocityLossRange=(X=(Min=0.500000,Max=1.000000),Y=(Min=0.500000,Max=1.000000),Z=(Min=1.000000,Max=2.000000))
    End Object
    Emitters(3)=SpriteEmitter'EchelonEffect.XEM_JumpWaterSplash_SpriteEmitter3'
}
