//-----------------------------------------------------------
//
//-----------------------------------------------------------
class XEM_SprinklerLawnSmall extends Emitter
	NoUniqueName;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_SprinklerLawnSmall_SpriteEmitter0
        Acceleration=(X=0.000000,Y=0.000000,Z=-300.000000)
        FadeOutStartTime=-0.500000
        FadeOut=True
        FadeInEndTime=0.200000
        FadeIn=True
        MaxParticles=15
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=6.000000)
        StartSizeRange=(X=(Min=25.000000,Max=35.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.Sprinkler.GFX_Lawn_Sprinkler'
        LifetimeRange=(Min=1.000000,Max=1.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=400.000000,Max=400.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=1.000000,Max=1.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_SprinklerLawnSmall_SpriteEmitter0'
}
