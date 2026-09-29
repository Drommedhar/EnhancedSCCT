class XEM_Sheets extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_Sheets_SpriteEmitter0
        UseDirectionAs=PTDU_RightAndNormal
        ProjectionNormal=(X=0.000000,Y=1.000000,Z=1.000000)
        Acceleration=(X=0.000000,Y=100.000000,Z=-900.000000)
        UseCollision=True
        DampingFactorRange=(X=(Min=0.000000,Max=1.000000),Y=(Min=0.000000,Max=1.000000),Z=(Min=0.000000,Max=0.000000))
        FadeOutStartTime=1.000000
        FadeOut=True
        MaxParticles=5
        ResetAfterChange=True
        RespawnDeadParticles=False
        UseRotationFrom=PTRS_Normal
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.100000,Max=0.800000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=10.000000),Y=(Min=0.000000,Max=10.000000),Z=(Min=0.000000,Max=10.000000))
        StartSizeRange=(X=(Min=7.000000,Max=7.000000),Y=(Min=10.000000,Max=10.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Sheet.Sheet01a_DPL'
        LifetimeRange=(Min=1.500000,Max=2.500000)
        StartVelocityRange=(X=(Min=-300.000000,Max=300.000000),Y=(Min=-300.000000,Max=300.000000),Z=(Min=100.000000,Max=1000.000000))
        VelocityLossRange=(X=(Min=5.000000,Max=6.000000),Y=(Min=5.000000,Max=6.000000),Z=(Min=5.000000,Max=6.000000))
        AddVelocityMultiplierRange=(X=(Min=1.000000,Max=0.000000),Y=(Min=1.000000,Max=0.000000),Z=(Min=1.000000,Max=0.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_Sheets_SpriteEmitter0'
    bUnlit=False
}
