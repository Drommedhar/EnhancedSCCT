class XEM_BankDomeVitraux extends Emitter;

defaultproperties
{
    Begin Object Class=MeshEmitter Name=XEM_BankDomeVitraux_MeshEmitter0
        StaticMesh=StaticMesh'03_Bank_OBJ.Details.2ndFlrSec_Glass_Sharp_BNK'
        UseMeshBlendMode=False
        RenderTwoSided=True
        UseFade=True
        Acceleration=(X=0.000000,Y=0.000000,Z=-250.000000)
        DampingFactorRange=(X=(Min=0.000000,Max=0.250000),Y=(Min=0.000000,Max=0.250000),Z=(Min=0.000000,Max=0.250000))
        SpawnFromOtherEmitter=1
        UseSpawnedVelocityScale=True
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-125.000000,Max=125.000000),Y=(Min=-125.000000,Max=125.000000),Z=(Min=100.000000,Max=100.000000))
        AcceptsProjectors=True
        SpinParticles=True
        RotationOffset=(Pitch=180,Yaw=180,Roll=180)
        SpinsPerSecondRange=(X=(Min=-0.500000,Max=0.500000),Y=(Min=-0.500000,Max=0.500000),Z=(Min=-0.500000,Max=0.500000))
        StartSpinRange=(X=(Min=-180.000000,Max=180.000000),Y=(Min=-180.000000,Max=180.000000),Z=(Min=-180.000000,Max=180.000000))
        DampRotation=True
        RotationDampingFactorRange=(X=(Min=0.000000,Max=1.000000),Y=(Min=0.000000,Max=1.000000),Z=(Min=0.000000,Max=1.000000))
        StartSizeRange=(X=(Min=0.100000,Max=4.000000),Y=(Min=0.100000,Max=4.000000),Z=(Min=0.100000,Max=4.000000))
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        LifetimeRange=(Min=5.000000,Max=5.000000)
        StartVelocityRange=(X=(Min=-25.000000,Max=25.000000),Y=(Min=-25.000000,Max=25.000000),Z=(Min=125.000000,Max=-250.000000))
        StartVelocityRadialRange=(Min=1.000000,Max=1.000000)
        GetVelocityDirectionFrom=PTVD_AddRadial
    End Object
    Emitters(0)=MeshEmitter'EchelonEffect.XEM_BankDomeVitraux_MeshEmitter0'
    Begin Object Class=SpriteEmitter Name=XEM_BankDomeVitraux_SpriteEmitter0
        UseDirectionAs=PTDU_RightAndNormal
        Acceleration=(X=0.000000,Y=0.000000,Z=-480.000000)
        UseCollision=True
        DampingFactorRange=(X=(Min=0.500000,Max=0.000000),Y=(Min=0.500000,Max=0.000000),Z=(Min=0.100000,Max=0.000000))
        MaxParticles=25
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-20.000000,Max=20.000000),Y=(Min=-20.000000,Max=20.000000),Z=(Min=-1.000000,Max=1.000000))
        UseRotationFrom=PTRS_Normal
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=-0.500000,Max=0.500000),Y=(Min=-0.500000,Max=0.500000),Z=(Min=-0.500000,Max=0.500000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=-1.000000,Max=1.000000),Z=(Min=-1.000000,Max=1.000000))
        DampRotation=True
        StartSizeRange=(X=(Min=5.000000,Max=15.000000),Y=(Min=5.000000,Max=15.000000),Z=(Min=5.000000,Max=15.000000))
        UniformSize=True
        InitialParticlesPerSecond=1000.000000
        Material=SCX_particle_material'SFX_Tex.Fragment.GFX_Dome_Vitraux_Pieces'
        LifetimeRange=(Min=1.000000,Max=2.000000)
        StartVelocityRange=(X=(Min=-100.000000,Max=100.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=50.000000,Max=400.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XEM_BankDomeVitraux_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XEM_BankDomeVitraux_SpriteEmitter1
        UseDirectionAs=PTDU_UpAndNormal
        ProjectionNormal=(X=1.000000,Y=1.000000,Z=1.000000)
        Acceleration=(X=0.000000,Y=0.000000,Z=-500.000000)
        UseCollision=True
        DampingFactorRange=(X=(Min=0.000000,Max=0.250000),Y=(Min=0.000000,Max=0.250000),Z=(Min=0.000000,Max=0.250000))
        UseMaxCollisions=True
        MaxCollisions=(Min=10.000000,Max=10.000000)
        SpawnFromOtherEmitter=1
        SpawnAmount=10
        MaxParticles=25
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-150.000000,Max=150.000000),Y=(Min=-150.000000,Max=150.000000),Z=(Min=0.000000,Max=0.000000))
        SphereRadiusRange=(Min=200.000000,Max=200.000000)
        StartLocationPolarRange=(X=(Min=-200.000000,Max=200.000000),Y=(Min=-200.000000,Max=200.000000),Z=(Min=-200.000000,Max=200.000000))
        SpinParticles=True
        RotationOffset=(Pitch=1,Yaw=1,Roll=1)
        SpinsPerSecondRange=(X=(Min=0.000000,Max=1.000000),Y=(Min=0.000000,Max=1.000000),Z=(Min=0.000000,Max=1.000000))
        StartSpinRange=(X=(Min=-180.000000,Max=180.000000),Y=(Min=-180.000000,Max=180.000000),Z=(Min=-180.000000,Max=180.000000))
        DampRotation=True
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=2.000000)
        SizeScale(1)=(RelativeTime=2.000000,RelativeSize=0.000000)
        StartSizeRange=(X=(Min=5.000000,Max=25.000000),Y=(Min=5.000000,Max=25.000000),Z=(Min=5.000000,Max=25.000000))
        UniformSize=True
        InitialParticlesPerSecond=50.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Fragment.GFX_Dome_Vitraux_Pieces'
        LifetimeRange=(Min=1.000000,Max=1.500000)
        StartVelocityRange=(X=(Min=-25.000000,Max=25.000000),Y=(Min=-25.000000,Max=25.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XEM_BankDomeVitraux_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XEM_BankDomeVitraux_SpriteEmitter2
        UseDirectionAs=PTDU_Right
        Acceleration=(X=0.000000,Y=0.000000,Z=-1.000000)
        FadeOutStartTime=-20.000000
        FadeOut=True
        MaxParticles=100
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-150.000000,Max=150.000000),Y=(Min=-150.000000,Max=150.000000),Z=(Min=0.000000,Max=0.000000))
        SpinsPerSecondRange=(X=(Min=0.001000,Max=0.000100),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=10.000000)
        StartSizeRange=(X=(Min=75.000000,Max=100.000000),Y=(Min=10.000000,Max=20.000000),Z=(Min=50.000000,Max=50.000000))
        InitialParticlesPerSecond=50.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_GazGrenade'
        LifetimeRange=(Min=5.000000,Max=5.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-100.000000,Max=-700.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=1.000000,Max=2.000000))
    End Object
    Emitters(3)=SpriteEmitter'EchelonEffect.XEM_BankDomeVitraux_SpriteEmitter2'
    Begin Object Class=SpriteEmitter Name=XEM_BankDomeVitraux_SpriteEmitter3
        Acceleration=(X=0.000000,Y=0.000000,Z=-250.000000)
        MaxParticles=25
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-150.000000,Max=150.000000),Y=(Min=-150.000000,Max=150.000000),Z=(Min=-100.000000,Max=100.000000))
        SphereRadiusRange=(Min=0.000000,Max=200.000000)
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSizeRange=(X=(Min=0.100000,Max=5.000000),Y=(Min=0.100000,Max=5.000000),Z=(Min=0.100000,Max=5.000000))
        UniformSize=True
        InitialParticlesPerSecond=25.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Fragment.GFX_Dome_Vitraux_Pieces'
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=-500.000000))
    End Object
    Emitters(4)=SpriteEmitter'EchelonEffect.XEM_BankDomeVitraux_SpriteEmitter3'
    bUnlit=False
}
