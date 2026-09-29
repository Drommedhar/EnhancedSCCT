class XEM_PanelFire extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_PanelFire_SpriteEmitter0
        UseDirectionAs=PTDU_Normal
        ProjectionNormal=(X=0.000000,Y=1.000000,Z=0.000000)
        FadeOutStartTime=0.500000
        FadeOut=True
        FadeInEndTime=0.500000
        FadeIn=True
        CoordinateSystem=PTCS_Relative
        MaxParticles=5
        StartLocationRange=(X=(Min=-10.000000,Max=10.000000),Y=(Min=-5.000000,Max=5.000000),Z=(Min=-140.000000,Max=-140.000000))
        SpinParticles=True
        StartSpinRange=(X=(Min=16384.000000,Max=16384.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        StartSizeRange=(X=(Min=80.000000,Max=90.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=50.000000))
        UniformSize=True
        Material=SCX_combine_material'SFX_Tex.Fire.Fire_petit_Comb'
        LifetimeRange=(Min=4.000000,Max=5.000000)
        VelocityLossRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=1.000000,Max=2.000000))
        IsGlowing=True
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_PanelFire_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XEM_PanelFire_SpriteEmitter1
        Acceleration=(X=0.000000,Y=0.000000,Z=50.000000)
        FadeOutStartTime=1.000000
        FadeOut=True
        FadeInEndTime=1.000000
        FadeIn=True
        MaxParticles=15
        StartLocationRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-200.000000,Max=-105.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.020000,Max=0.050000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=1.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=40.000000,Max=60.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_Smoke_Black_Alpha02'
        LifetimeRange=(Min=1.500000,Max=2.000000)
        StartVelocityRange=(X=(Min=-50.000000,Max=50.000000),Y=(Min=-50.000000,Max=50.000000),Z=(Min=150.000000,Max=200.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=1.500000,Max=2.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XEM_PanelFire_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XEM_PanelFire_SpriteEmitter2
        UseDirectionAs=PTDU_Normal
        ProjectionNormal=(X=0.000000,Y=1.000000,Z=0.000000)
        FadeOutStartTime=0.200000
        FadeOut=True
        FadeInEndTime=0.210000
        FadeIn=True
        CoordinateSystem=PTCS_Relative
        StartLocationRange=(X=(Min=-10.000000,Max=10.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=-160.000000,Max=-180.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.020000,Max=0.050000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-16384.000000,Max=-16384.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=1.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=20.000000,Max=50.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.Fire.GFX_Fire_A_Particle'
        LifetimeRange=(Min=1.000000,Max=0.500000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=100.000000,Max=150.000000))
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XEM_PanelFire_SpriteEmitter2'
}
