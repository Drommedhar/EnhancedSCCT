class XSparks extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XSparks_SpriteEmitter0
        UseDirectionAs=PTDU_UpAndNormal
        Acceleration=(X=0.000000,Y=0.000000,Z=-980.000000)
        UseCollision=True
        CoordinateSystem=PTCS_Relative
        MaxParticles=80
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=3.000000)
        SizeScale(1)=(RelativeTime=0.050000,RelativeSize=1.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=0.250000,Max=0.250000),Y=(Min=5.000000,Max=10.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=80.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.GFX_Spark_02_Comb'
        LifetimeRange=(Min=3.000000,Max=3.000000)
        StartVelocityRange=(X=(Min=-400.000000,Max=-800.000000),Y=(Min=-160.000000,Max=160.000000),Z=(Min=0.000000,Max=300.000000))
        VelocityLossRange=(X=(Min=3.000000,Max=3.000000),Y=(Min=3.000000,Max=3.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XSparks_SpriteEmitter0'
    DrawScale=0.100000
}
