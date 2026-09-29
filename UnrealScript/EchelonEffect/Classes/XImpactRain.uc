class XImpactRain extends Emitter
	NoUniqueName;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XImpactRain_SpriteEmitter0
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-500.000000)
        FadeOutStartTime=0.200000
        FadeOut=True
        MaxParticles=5
        RespawnDeadParticles=False
        UseRotationFrom=PTRS_Actor
        DampRotation=True
        UseRegularSizeScale=False
        StartSizeRange=(X=(Min=0.100000,Max=0.100000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Fire.GFX_Spark_01_Add'
        LifetimeRange=(Min=0.100000,Max=0.500000)
        StartVelocityRange=(X=(Min=-100.000000,Max=100.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=200.000000,Max=100.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=2.000000),Y=(Min=0.000000,Max=2.000000),Z=(Min=0.000000,Max=2.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XImpactRain_SpriteEmitter0'
}
