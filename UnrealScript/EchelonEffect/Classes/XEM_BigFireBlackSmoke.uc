class XEM_BigFireBlackSmoke extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_BigFireBlackSmoke_SpriteEmitter0
        UseDirectionAs=PTDU_Normal
        ProjectionNormal=(X=0.000000,Y=1.000000,Z=0.000000)
        Acceleration=(X=1.000000,Y=0.000000,Z=2.000000)
        FadeOutStartTime=0.500000
        FadeOut=True
        FadeInEndTime=0.500000
        ResetAfterChange=True
        StartLocationOffset=(X=0.000000,Y=0.000000,Z=-5.000000)
        StartLocationRange=(X=(Min=-60.000000,Max=60.000000),Y=(Min=-60.000000,Max=60.000000),Z=(Min=-5.000000,Max=5.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.010000),Y=(Min=0.000000,Max=0.001000),Z=(Min=0.000000,Max=0.001000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=20.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=1000.000000,Max=1250.000000),Y=(Min=750.000000,Max=1000.000000),Z=(Min=750.000000,Max=1000.000000))
        Material=SCX_particle_material'SFX_Tex.Fire.GFX_Fire_Flamme'
        LifetimeRange=(Min=1.500000,Max=3.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=20.000000,Max=25.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_BigFireBlackSmoke_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XEM_BigFireBlackSmoke_SpriteEmitter1
        Acceleration=(X=1.000000,Y=0.000000,Z=2.000000)
        LightingAttenuationFactor=0.500000
        FadeOutStartTime=1.000000
        FadeOut=True
        MaxParticles=60
        StartLocationOffset=(X=0.000000,Y=0.000000,Z=-2.000000)
        StartLocationRange=(X=(Min=-100.000000,Max=100.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=-25.000000,Max=25.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=-0.025000,Max=0.025000),Y=(Min=-0.025000,Max=0.025000),Z=(Min=-0.025000,Max=0.025000))
        StartSpinRange=(X=(Min=-180.000000,Max=180.000000),Y=(Min=-180.000000,Max=180.000000),Z=(Min=-180.000000,Max=180.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=2.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=300.000000,Max=600.000000),Y=(Min=300.000000,Max=600.000000),Z=(Min=300.000000,Max=600.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_Smoke_Black_Alpha'
        LifetimeRange=(Min=16.000000,Max=20.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=10.000000,Max=10.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XEM_BigFireBlackSmoke_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XEM_BigFireBlackSmoke_SpriteEmitter2
        Acceleration=(X=1.000000,Y=0.000000,Z=2.000000)
        FadeOutStartTime=4.000000
        FadeOut=True
        FadeInEndTime=4.000000
        FadeIn=True
        StartLocationRange=(X=(Min=-50.000000,Max=50.000000),Y=(Min=-50.000000,Max=50.000000),Z=(Min=-10.000000,Max=10.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=-0.025000,Max=0.025000),Y=(Min=-0.025000,Max=0.025000),Z=(Min=-0.025000,Max=0.025000))
        StartSpinRange=(X=(Min=-180.000000,Max=180.000000),Y=(Min=-180.000000,Max=180.000000),Z=(Min=-180.000000,Max=180.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=5.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=300.000000,Max=600.000000),Y=(Min=300.000000,Max=600.000000),Z=(Min=300.000000,Max=600.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.Fire.Fire_A_Add'
        LifetimeRange=(Min=6.000000,Max=8.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=20.000000,Max=20.000000))
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XEM_BigFireBlackSmoke_SpriteEmitter2'
    bUnlit=False
    RenderPriority=RP_HIGH
}
