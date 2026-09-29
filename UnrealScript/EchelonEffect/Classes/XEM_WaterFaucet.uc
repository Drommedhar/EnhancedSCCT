class XEM_WaterFaucet extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_WaterFaucet_SpriteEmitter0
        UseDirectionAs=PTDU_Up
        FadeOut=True
        MaxParticles=20
        StartLocationRange=(X=(Min=-0.250000,Max=0.250000),Y=(Min=-0.250000,Max=0.250000),Z=(Min=0.000000,Max=0.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=-0.010000,Max=0.010000),Y=(Min=-0.010000,Max=0.010000),Z=(Min=-0.010000,Max=0.010000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.500000)
        SizeScale(1)=(RelativeTime=0.500000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=1.000000,Max=1.000000),Y=(Min=5.000000,Max=5.000000),Z=(Min=1.000000,Max=1.000000))
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_Bullet_Add'
        LifetimeRange=(Min=0.500000,Max=0.500000)
        StartVelocityRange=(X=(Min=-5.000000,Max=-5.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-25.000000,Max=-25.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_WaterFaucet_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XEM_WaterFaucet_SpriteEmitter1
        FadeOut=True
        StartLocationOffset=(X=-2.000000,Y=0.000000,Z=-12.000000)
        StartLocationRange=(X=(Min=-0.500000,Max=0.500000),Y=(Min=-0.500000,Max=0.500000),Z=(Min=0.000000,Max=0.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=-0.010000,Max=0.010000),Y=(Min=-0.010000,Max=0.010000),Z=(Min=-0.010000,Max=0.010000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=1.000000,Max=2.000000),Y=(Min=1.000000,Max=2.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_Bullet_Add'
        LifetimeRange=(Min=0.500000,Max=0.500000)
        StartVelocityRange=(X=(Min=-5.000000,Max=-5.000000),Y=(Min=-5.000000,Max=5.000000),Z=(Min=5.000000,Max=5.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XEM_WaterFaucet_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XEM_WaterFaucet_SpriteEmitter2
        UseDirectionAs=PTDU_Normal
        Acceleration=(X=0.000000,Y=0.000000,Z=-0.500000)
        FadeOut=True
        MaxParticles=5
        ResetAfterChange=True
        StartLocationOffset=(X=-1.000000,Y=0.000000,Z=-11.000000)
        UseRotationFrom=PTRS_Normal
        SpinParticles=True
        SpinCCWorCW=(X=0.000000,Y=0.000000,Z=0.500000)
        SpinsPerSecondRange=(X=(Min=0.000000,Max=-0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-180.000000,Max=180.000000),Y=(Min=-180.000000,Max=180.000000),Z=(Min=-180.000000,Max=180.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=8.000000,Max=10.000000),Y=(Min=8.000000,Max=10.000000),Z=(Min=8.000000,Max=10.000000))
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Trail'
        LifetimeRange=(Min=1.500000,Max=2.000000)
        StartVelocityRange=(X=(Min=-2.000000,Max=-2.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XEM_WaterFaucet_SpriteEmitter2'
    NoLightBrightness=80
    DrawScale=0.250000
    RenderPriority=RP_HIGH
}
