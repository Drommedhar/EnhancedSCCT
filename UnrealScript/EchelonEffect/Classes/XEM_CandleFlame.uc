class XEM_CandleFlame extends Emitter
	NoUniqueName;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_CandleFlame_SpriteEmitter0
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=15.000000)
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.250000,Color=(B=100,G=19,R=17,A=0))
        ColorScale(1)=(RelativeTime=0.300000,Color=(B=12,G=48,R=54,A=0))
        ColorScale(2)=(RelativeTime=0.800000,Color=(B=50,G=116,R=148,A=0))
        ColorScale(3)=(RelativeTime=1.000000,Color=(B=24,G=51,R=78,A=0))
        FadeOutStartTime=1.000000
        FadeOut=True
        FadeInEndTime=0.500000
        FadeIn=True
        MaxParticles=19
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.800000)
        SizeScale(1)=(RelativeTime=0.600000,RelativeSize=0.500000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=0.000000)
        StartSizeRange=(X=(Min=5.000000,Max=5.000000),Y=(Min=20.000000,Max=20.000000),Z=(Min=20.000000,Max=20.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.Candle.GFX_Candle_Fire_Add'
        LifetimeRange=(Min=1.500000,Max=1.500000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=-0.100000,Max=0.100000),Z=(Min=0.000000,Max=0.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.500000),Y=(Min=0.000000,Max=0.500000),Z=(Min=0.000000,Max=0.500000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_CandleFlame_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XEM_CandleFlame_SpriteEmitter1
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=41,G=90,R=114,A=0))
        ColorScale(1)=(RelativeTime=1.000000,Color=(B=41,G=90,R=114,A=0))
        FadeOutStartTime=0.800000
        FadeInEndTime=0.500000
        MaxParticles=1
        StartLocationRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=10.000000,Max=10.000000))
        StartSizeRange=(X=(Min=10.000000,Max=10.000000),Y=(Min=20.000000,Max=20.000000),Z=(Min=20.000000,Max=20.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.Candle.GFX_Candle_Glow_Add'
        LifetimeRange=(Min=1.000000,Max=1.000000)
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XEM_CandleFlame_SpriteEmitter1'
    HeatIntensity=1.000000
}
