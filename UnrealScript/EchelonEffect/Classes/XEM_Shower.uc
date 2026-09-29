class XEM_Shower extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_Shower_SpriteEmitter0
        UseDirectionAs=PTDU_Normal
        Acceleration=(X=0.000000,Y=0.000000,Z=-20.000000)
        ColorMultiplierRange=(X=(Min=0.800000,Max=0.800000),Y=(Min=0.800000,Max=0.800000),Z=(Min=0.800000,Max=0.800000))
        FadeOutStartTime=0.500000
        FadeOut=True
        FadeInEndTime=0.200000
        FadeIn=True
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.050000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=40.000000,Max=40.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.Sprinkler.GFX_Sprinkler_01_Brigten'
        LifetimeRange=(Min=1.000000,Max=1.000000)
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_Shower_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XEM_Shower_SpriteEmitter1
        Acceleration=(X=0.000000,Y=0.000000,Z=-300.000000)
        ColorMultiplierRange=(X=(Min=0.400000,Max=0.400000),Y=(Min=0.400000,Max=0.400000),Z=(Min=0.400000,Max=0.400000))
        FadeOutStartTime=0.500000
        FadeOut=True
        FadeInEndTime=0.200000
        FadeIn=True
        MaxParticles=5
        StartLocationRange=(X=(Min=-10.000000,Max=10.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=-20.000000,Max=-20.000000))
        StartLocationPolarRange=(X=(Min=-20.000000,Max=20.000000),Y=(Min=-20.000000,Max=20.000000),Z=(Min=0.000000,Max=0.000000))
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.500000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=4.000000)
        StartSizeRange=(X=(Min=30.000000,Max=50.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.Sprinkler.GFX_Sprinkler_03_Brighten'
        LifetimeRange=(Min=2.000000,Max=2.000000)
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XEM_Shower_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XEM_Shower_SpriteEmitter2
        Acceleration=(X=0.000000,Y=0.000000,Z=-80.000000)
        ColorMultiplierRange=(X=(Min=0.300000,Max=0.300000),Y=(Min=0.300000,Max=0.300000),Z=(Min=0.300000,Max=0.300000))
        FadeOutStartTime=0.500000
        FadeOut=True
        FadeInEndTime=0.500000
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=15.000000)
        StartSizeRange=(X=(Min=25.000000,Max=25.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.Sprinkler.GFX_Sprinkler_Bande_brighten'
        LifetimeRange=(Min=2.000000,Max=2.000000)
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XEM_Shower_SpriteEmitter2'
}
