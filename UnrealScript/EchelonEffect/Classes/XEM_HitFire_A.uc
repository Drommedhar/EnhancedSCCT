class XEM_HitFire_A extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_HitFire_A_SpriteEmitter0
        Acceleration=(X=0.000000,Y=0.000000,Z=30.000000)
        FadeOutStartTime=4.000000
        FadeOut=True
        FadeInEndTime=1.000000
        FadeIn=True
        MaxParticles=5
        StartLocationRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=0.000000,Max=0.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.050000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=1.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=5.000000)
        StartSizeRange=(X=(Min=50.000000,Max=80.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_Black_Smoke_2_Alpha'
        LifetimeRange=(Min=5.000000,Max=5.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=-20.000000,Max=20.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_HitFire_A_SpriteEmitter0'
    bSideFadeEffect=True
    bUnlit=False
    DrawScale=0.500000
    HeatOpacity=0.500000
    HeatIntensity=4.000000
}
