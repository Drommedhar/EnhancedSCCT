class XEM_UnderWaterSuspendedDust extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_UnderWaterSuspendedDust_SpriteEmitter0
        Acceleration=(X=-0.050000,Y=0.000000,Z=-1.000000)
        FadeOutStartTime=5.000000
        FadeOut=True
        FadeInEndTime=5.000000
        FadeIn=True
        MaxParticles=50
        StartLocationRange=(X=(Min=-50.000000,Max=50.000000),Y=(Min=-50.000000,Max=50.000000),Z=(Min=-50.000000,Max=50.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=-0.025000,Max=0.025000),Y=(Min=-0.025000,Max=0.025000),Z=(Min=-0.025000,Max=0.025000))
        StartSpinRange=(X=(Min=-180.000000,Max=180.000000),Y=(Min=-180.000000,Max=180.000000),Z=(Min=-180.000000,Max=180.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=1.000000)
        SizeScale(1)=(RelativeTime=20.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=25.000000,Max=50.000000),Y=(Min=25.000000,Max=50.000000),Z=(Min=25.000000,Max=50.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_SuspendedDust'
        LifetimeRange=(Min=40.000000,Max=40.000000)
        StartVelocityRange=(X=(Min=-10.000000,Max=-10.000000),Y=(Min=-5.000000,Max=5.000000),Z=(Min=-10.000000,Max=-10.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_UnderWaterSuspendedDust_SpriteEmitter0'
    bUnlit=False
}
