class XImpactGlass extends Emitter
	 NoUniqueName;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XImpactGlass_SpriteEmitter0
        FadeOut=True
        FadeIn=True
        MaxParticles=1
        RespawnDeadParticles=False
        UseRotationFrom=PTRS_Actor
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=30.000000,Max=30.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Flare.GFX_Flare_01_Brighten'
        LifetimeRange=(Min=0.250000,Max=0.250000)
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XImpactGlass_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XImpactGlass_SpriteEmitter1
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-1000.000000)
        UseCollision=True
        FadeOutStartTime=0.500000
        MaxParticles=5
        RespawnDeadParticles=False
        UseRotationFrom=PTRS_Actor
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.250000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=0.100000,Max=0.100000),Y=(Min=5.000000,Max=5.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Fire.GFX_Spark_01_Add'
        LifetimeRange=(Min=1.000000,Max=3.000000)
        StartVelocityRange=(X=(Min=800.000000,Max=250.000000),Y=(Min=-250.000000,Max=250.000000),Z=(Min=-250.000000,Max=250.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=2.000000),Y=(Min=0.000000,Max=2.000000),Z=(Min=0.000000,Max=2.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XImpactGlass_SpriteEmitter1'
}
