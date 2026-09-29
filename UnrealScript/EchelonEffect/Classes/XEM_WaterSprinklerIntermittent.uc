class XEM_WaterSprinklerIntermittent extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_WaterSprinklerIntermittent_SpriteEmitter0
        UseDirectionAs=PTDU_UpAndNormal
        ProjectionNormal=(X=1.000000,Y=0.000000,Z=0.000000)
        Acceleration=(X=0.000000,Y=0.000000,Z=-250.000000)
        FadeOutStartTime=-5.000000
        FadeOut=True
        FadeInEndTime=0.100000
        MaxParticles=25
        ResetAfterChange=True
        UseRotationFrom=PTRS_Normal
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.100000),Y=(Min=0.000000,Max=0.100000),Z=(Min=0.000000,Max=0.100000))
        StartSpinRange=(X=(Min=180.000000,Max=180.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        RotationNormal=(X=1.000000,Y=0.000000,Z=0.000000)
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=40.000000,Max=50.000000),Y=(Min=90.000000,Max=100.000000),Z=(Min=50.000000,Max=50.000000))
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_Sprinkler'
        LifetimeRange=(Min=0.500000,Max=0.500000)
        StartVelocityRange=(X=(Min=-25.000000,Max=25.000000),Y=(Min=-250.000000,Max=-250.000000),Z=(Min=100.000000,Max=100.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_WaterSprinklerIntermittent_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XEM_WaterSprinklerIntermittent_SpriteEmitter1
        ProjectionNormal=(X=1.000000,Y=0.000000,Z=0.000000)
        Acceleration=(X=0.000000,Y=0.000000,Z=-250.000000)
        FadeOutStartTime=-5.000000
        FadeOut=True
        FadeInEndTime=0.100000
        MaxParticles=25
        ResetAfterChange=True
        UseRotationFrom=PTRS_Normal
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.100000),Y=(Min=0.000000,Max=0.100000),Z=(Min=0.000000,Max=0.100000))
        StartSpinRange=(X=(Min=180.000000,Max=180.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        RotationNormal=(X=1.000000,Y=0.000000,Z=0.000000)
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=40.000000,Max=50.000000),Y=(Min=90.000000,Max=100.000000),Z=(Min=50.000000,Max=50.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_Sprinkler'
        LifetimeRange=(Min=0.500000,Max=0.500000)
        StartVelocityRange=(X=(Min=-25.000000,Max=25.000000),Y=(Min=-250.000000,Max=-250.000000),Z=(Min=100.000000,Max=100.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XEM_WaterSprinklerIntermittent_SpriteEmitter1'
    bUnlit=False
    DrawScale=0.250000
}
