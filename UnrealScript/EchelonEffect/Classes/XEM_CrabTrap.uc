class XEM_CrabTrap extends Emitter;

defaultproperties
{
    Begin Object Class=MeshEmitter Name=XEM_CrabTrap_MeshEmitter0
        StaticMesh=StaticMesh'01_LightHouse_OBJ.Details.CrabsTrapSpark1_LGH'
        Acceleration=(X=0.000000,Y=0.000000,Z=-500.000000)
        UseCollision=True
        DampingFactorRange=(X=(Min=0.700000,Max=0.300000),Y=(Min=0.700000,Max=0.300000),Z=(Min=0.300000,Max=0.300000))
        ModulateColorByLighting=True
        FadeOutStartTime=1.000000
        MaxParticles=20
        RespawnDeadParticles=False
        AutoDestroy=False
        StartLocationRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=16.000000,Max=16.000000))
        SphereRadiusRange=(Min=-50.000000,Max=50.000000)
        StartMassRange=(Min=-1.000000,Max=1.000000)
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=1.000000,Max=1.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        StartSpinRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-1.000000,Max=1.000000))
        DampRotation=True
        StartSizeRange=(X=(Min=-1.500000,Max=1.500000),Y=(Min=-1.500000,Max=1.500000),Z=(Min=-1.500000,Max=1.500000))
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        SecondsBeforeInactive=1.000000
        StartVelocityRange=(X=(Min=-200.000000,Max=200.000000),Y=(Min=-200.000000,Max=200.000000),Z=(Min=250.000000,Max=450.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.500000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(0)=MeshEmitter'EchelonEffect.XEM_CrabTrap_MeshEmitter0'
    Begin Object Class=MeshEmitter Name=XEM_CrabTrap_MeshEmitter1
        StaticMesh=StaticMesh'01_LightHouse_OBJ.Details.CrabsTrapSpark2_LGH'
        Acceleration=(X=0.000000,Y=0.000000,Z=-500.000000)
        UseCollision=True
        DampingFactorRange=(X=(Min=0.700000,Max=0.300000),Y=(Min=0.700000,Max=0.300000),Z=(Min=0.700000,Max=0.300000))
        RespawnDeadParticles=False
        AutoDestroy=False
        StartLocationRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=16.000000,Max=16.000000))
        SphereRadiusRange=(Min=-50.000000,Max=50.000000)
        StartMassRange=(Min=-1.000000,Max=1.000000)
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-1.000000,Max=1.000000))
        DampRotation=True
        StartSizeRange=(X=(Min=-1.500000,Max=1.500000),Y=(Min=-1.000000,Max=1.000000),Z=(Min=-1.500000,Max=1.500000))
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        StartVelocityRange=(X=(Min=-150.000000,Max=150.000000),Y=(Min=-150.000000,Max=150.000000),Z=(Min=150.000000,Max=300.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.500000))
    End Object
    Emitters(1)=MeshEmitter'EchelonEffect.XEM_CrabTrap_MeshEmitter1'
}
