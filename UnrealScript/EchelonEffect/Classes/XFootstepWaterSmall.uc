class XFootstepWaterSmall extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XFootstepWaterSmall_SpriteEmitter0
        UseDirectionAs=PTDU_Normal
        FadeOut=True
        MaxParticles=1
        RespawnDeadParticles=False
        StartLocationOffset=(X=0.000000,Y=0.000000,Z=-10.000000)
        StartLocationRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=10.000000,Max=10.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.050000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.200000,RelativeSize=5.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=8.000000)
        StartSizeRange=(X=(Min=5.000000,Max=5.000000),Y=(Min=5.000000,Max=5.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Ripple_Alpha'
        LifetimeRange=(Min=0.500000,Max=1.000000)
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XFootstepWaterSmall_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XFootstepWaterSmall_SpriteEmitter1
        UseDirectionAs=PTDU_Normal
        FadeOutStartTime=-3.000000
        FadeOut=True
        MaxParticles=2
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.025000,Max=0.050000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.500000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.500000)
        StartSizeRange=(X=(Min=15.000000,Max=15.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_TrailAdd_Particle'
        LifetimeRange=(Min=1.000000,Max=1.000000)
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XFootstepWaterSmall_SpriteEmitter1'
    DrawScale=0.100000
}
