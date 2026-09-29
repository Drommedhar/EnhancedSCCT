class XEM_GenericPlant extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_GenericPlant_SpriteEmitter0
        Acceleration=(X=0.000000,Y=0.000000,Z=-700.000000)
        DampingFactorRange=(X=(Min=0.000000,Max=1.000000),Y=(Min=0.000000,Max=1.000000),Z=(Min=0.200000,Max=0.500000))
        FadeOutStartTime=0.800000
        FadeOut=True
        MaxParticles=20
        ResetAfterChange=True
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSizeRange=(X=(Min=2.000000,Max=10.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Fragment.GFX_PlantGeneric_Alpha'
        LifetimeRange=(Min=1.000000,Max=1.000000)
        StartVelocityRange=(X=(Min=-100.000000,Max=-1200.000000),Y=(Min=-150.000000,Max=150.000000),Z=(Min=-50.000000,Max=500.000000))
        VelocityLossRange=(X=(Min=3.000000,Max=5.000000),Y=(Min=1.000000,Max=2.000000),Z=(Min=1.000000,Max=2.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_GenericPlant_SpriteEmitter0'
}
