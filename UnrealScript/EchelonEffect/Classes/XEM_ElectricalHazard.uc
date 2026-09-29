class XEM_ElectricalHazard extends Emitter;

defaultproperties
{
    Begin Object Class=BeamEmitter Name=XEM_ElectricalHazard_BeamEmitter0
        BeamDistanceRange=(Min=10.000000,Max=15.000000)
        DetermineEndPointBy=PTEP_Distance
        RotatingSheets=2
        LowFrequencyNoiseRange=(X=(Min=2.000000,Max=2.000000),Y=(Min=2.000000,Max=2.000000),Z=(Min=2.000000,Max=2.000000))
        LowFrequencyPoints=2
        HighFrequencyNoiseRange=(X=(Min=-3.000000,Max=3.000000),Y=(Min=-3.000000,Max=3.000000),Z=(Min=-3.000000,Max=3.000000))
        HighFrequencyPoints=4
        UseBranching=True
        BranchProbability=(Min=0.000000,Max=1.000000)
        BranchEmitter=1
        BranchSpawnAmountRange=(Min=10.000000,Max=100.000000)
        LinkupLifetime=True
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=155,G=109,R=108,A=0))
        ColorScale(1)=(RelativeTime=0.050000,Color=(B=83,G=62,R=64,A=0))
        ColorScale(2)=(RelativeTime=0.100000,Color=(B=155,G=109,R=108,A=0))
        ColorScale(3)=(RelativeTime=0.150000,Color=(B=83,G=62,R=64,A=0))
        ColorScale(4)=(RelativeTime=1.000000,Color=(B=0,G=0,R=0,A=0))
        FadeOutStartTime=0.200000
        FadeOut=True
        MaxParticles=100
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-10.000000,Max=10.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-10.000000,Max=10.000000))
        InitialParticlesPerSecond=80.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Lightning.GFX_Lightning_Add'
        LifetimeRange=(Min=0.500000,Max=0.500000)
        StartVelocityRange=(X=(Min=-50.000000,Max=50.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-50.000000,Max=50.000000))
    End Object
    Emitters(0)=BeamEmitter'EchelonEffect.XEM_ElectricalHazard_BeamEmitter0'
    Begin Object Class=BeamEmitter Name=XEM_ElectricalHazard_BeamEmitter1
        BeamDistanceRange=(Min=-10.000000,Max=10.000000)
        BeamTextureUScale=0.000000
        BeamTextureVScale=0.000000
        RotatingSheets=2
        LowFrequencyPoints=1
        HighFrequencyPoints=3
        UseHighFrequencyScale=True
        UseLowFrequencyScale=True
        Material=SCX_particle_material'SFX_Tex.Lightning.GFX_Lightning_Add'
        LifetimeRange=(Min=1.000000,Max=1.000000)
        StartVelocityRange=(X=(Min=-10.000000,Max=10.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-10.000000,Max=10.000000))
    End Object
    Emitters(1)=BeamEmitter'EchelonEffect.XEM_ElectricalHazard_BeamEmitter1'
    Begin Object Class=SpriteEmitter Name=XEM_ElectricalHazard_SpriteEmitter0
        MaxParticles=0
        UniformSize=True
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XEM_ElectricalHazard_SpriteEmitter0'
}
