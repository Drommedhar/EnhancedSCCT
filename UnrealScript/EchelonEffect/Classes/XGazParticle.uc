class XGazParticle extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XGazParticle_SpriteEmitter0
        Acceleration=(X=0.000000,Y=0.000000,Z=50.000000)
        FadeOutStartTime=2.000000
        FadeOut=True
        FadeInEndTime=1.000000
        FadeIn=True
        MaxParticles=30
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.500000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=5.000000)
        StartSizeRange=(X=(Min=50.000000,Max=50.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=3.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_GazGrenade'
        LifetimeRange=(Min=3.000000,Max=3.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=80.000000,Max=80.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=1.000000,Max=2.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XGazParticle_SpriteEmitter0'
    bUsePointLuminosity=True
    bUseSynchedRand=True
    HeatOpacity=0.000000
}
