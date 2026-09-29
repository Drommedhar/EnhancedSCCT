class XFirePawn extends Emitter
	NoUniqueName;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XFirePawn_SpriteEmitter0
        Acceleration=(X=0.000000,Y=0.000000,Z=200.000000)
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=114,G=154,R=242,A=0))
        ColorScale(1)=(RelativeTime=1.000000,Color=(B=84,G=174,R=226,A=0))
        FadeOutStartTime=0.260000
        FadeOut=True
        FadeInEndTime=0.250000
        FadeIn=True
        MaxParticles=12
        StartLocationOffset=(X=0.000000,Y=0.000000,Z=-5.000000)
        StartLocationRange=(X=(Min=0.000000,Max=40.000000),Y=(Min=-5.000000,Max=5.000000),Z=(Min=0.000000,Max=0.000000))
        UseRotationFrom=PTRS_Actor
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=-0.200000,Max=0.200000),Y=(Min=-0.200000,Max=0.200000),Z=(Min=-1.000000,Max=1.000000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        DampRotation=True
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=1.000000,RelativeSize=0.500000)
        SizeScale(1)=(RelativeTime=0.200000,RelativeSize=0.500000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=0.050000)
        StartSizeRange=(X=(Min=10.000000,Max=20.000000),Y=(Min=60.000000,Max=60.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.Fire.GFX_Fire_Anim_Add'
        LifetimeRange=(Min=0.250000,Max=0.800000)
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XFirePawn_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XFirePawn_SpriteEmitter1
        Acceleration=(X=0.000000,Y=0.000000,Z=200.000000)
        FadeOutStartTime=0.260000
        FadeOut=True
        FadeInEndTime=0.250000
        FadeIn=True
        MaxParticles=12
        StartLocationOffset=(X=0.000000,Y=0.000000,Z=-5.000000)
        StartLocationRange=(X=(Min=0.000000,Max=40.000000),Y=(Min=-5.000000,Max=5.000000),Z=(Min=0.000000,Max=0.000000))
        UseRotationFrom=PTRS_Actor
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=-0.200000,Max=0.200000),Y=(Min=-0.200000,Max=0.200000),Z=(Min=-1.000000,Max=1.000000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        DampRotation=True
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=1.000000,RelativeSize=0.500000)
        StartSizeRange=(X=(Min=10.000000,Max=20.000000),Y=(Min=60.000000,Max=60.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.Fire.GFX_Fire_Anim_Add'
        LifetimeRange=(Min=0.250000,Max=0.500000)
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XFirePawn_SpriteEmitter1'
    AutoDestroy=False
    HeatOpacity=3.000000
    HeatRadius=2.000000
    HeatIntensity=4.000000
}
