class XImpactWater extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XImpactWater_SpriteEmitter0
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-500.000000)
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=192,G=192,R=192,A=0))
        ColorScale(1)=(RelativeTime=1.000000,Color=(B=0,G=0,R=0,A=0))
        MaxParticles=8
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=1.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=0.250000,Max=1.500000),Y=(Min=2.000000,Max=5.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.goutte_Particle'
        LifetimeRange=(Min=0.500000,Max=1.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=150.000000),Y=(Min=-80.000000,Max=80.000000),Z=(Min=-100.000000,Max=200.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XImpactWater_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XImpactWater_SpriteEmitter1
        FadeOutStartTime=-0.250000
        FadeOut=True
        MaxParticles=2
        RespawnDeadParticles=False
        SpinParticles=True
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=30.000000,Max=30.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_Sprinkler'
        LifetimeRange=(Min=0.250000,Max=0.250000)
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XImpactWater_SpriteEmitter1'
    DrawScale=0.500000
}
