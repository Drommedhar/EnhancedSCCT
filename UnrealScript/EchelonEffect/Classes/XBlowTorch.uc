class XBlowTorch extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XBlowTorch_SpriteEmitter0
        UseDirectionAs=PTDU_Up
        FadeOutStartTime=0.250000
        FadeOut=True
        FadeInEndTime=0.250000
        FadeIn=True
        CoordinateSystem=PTCS_Relative
        MaxParticles=2
        StartSizeRange=(X=(Min=0.850000,Max=1.000000),Y=(Min=5.000000,Max=10.000000),Z=(Min=1.000000,Max=1.000000))
        Material=SCX_glow_material'SFX_Tex.Fire.GFX_Fire_Propane_Glow'
        LifetimeRange=(Min=0.500000,Max=0.500000)
        StartVelocityRange=(X=(Min=0.010000,Max=0.010000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XBlowTorch_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XBlowTorch_SpriteEmitter1
        UseDirectionAs=PTDU_Up
        FadeOutStartTime=0.250000
        FadeOut=True
        FadeInEndTime=0.250000
        FadeIn=True
        CoordinateSystem=PTCS_Relative
        MaxParticles=2
        StartLocationRange=(X=(Min=-6.000000,Max=-6.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSizeRange=(X=(Min=0.850000,Max=0.850000),Y=(Min=5.000000,Max=5.000000),Z=(Min=1.000000,Max=1.000000))
        Material=SCX_glow_material'SFX_Tex.Fire.GFX_Fire_Propane_Glow'
        LifetimeRange=(Min=0.500000,Max=0.500000)
        StartVelocityRange=(X=(Min=0.010000,Max=0.010000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XBlowTorch_SpriteEmitter1'
    DrawScale=0.100000
    HeatIntensity=1.000000
}
