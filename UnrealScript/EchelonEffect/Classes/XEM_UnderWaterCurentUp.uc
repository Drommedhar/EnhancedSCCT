class XEM_UnderWaterCurentUp extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_UnderWaterCurentUp_SpriteEmitter0
        Acceleration=(X=0.000000,Y=-1.000000,Z=1.000000)
        FadeOutStartTime=1.000000
        FadeOut=True
        FadeInEndTime=1.000000
        FadeIn=True
        MaxParticles=50
        StartLocationRange=(X=(Min=-100.000000,Max=100.000000),Y=(Min=-400.000000,Max=400.000000),Z=(Min=-100.000000,Max=100.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=-0.050000,Max=0.050000),Y=(Min=-0.050000,Max=0.050000),Z=(Min=-0.050000,Max=0.050000))
        StartSpinRange=(X=(Min=-180.000000,Max=180.000000),Y=(Min=-180.000000,Max=180.000000),Z=(Min=-180.000000,Max=180.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=1.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=20.000000,Max=60.000000),Y=(Min=10.000000,Max=40.000000),Z=(Min=25.000000,Max=25.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_Sprinkler'
        LifetimeRange=(Min=5.000000,Max=10.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=-5.000000,Max=5.000000),Z=(Min=40.000000,Max=80.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.100000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_UnderWaterCurentUp_SpriteEmitter0'
    bUnlit=False
}
