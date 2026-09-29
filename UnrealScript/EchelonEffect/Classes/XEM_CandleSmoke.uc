class XEM_CandleSmoke extends Emitter
	NoUniqueName;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_CandleSmoke_SpriteEmitter0
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=10.000000)
        UseColorScale=True
        ColorMultiplierRange=(X=(Min=0.200000,Max=0.200000),Y=(Min=0.200000,Max=0.200000),Z=(Min=0.200000,Max=0.200000))
        FadeOutStartTime=2.000000
        FadeOut=True
        FadeInEndTime=0.500000
        FadeIn=True
        MaxParticles=5
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=10.000000,Max=10.000000))
        UseRotationFrom=PTRS_Actor
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.200000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=5.000000)
        StartSizeRange=(X=(Min=10.000000,Max=10.000000),Y=(Min=50.000000,Max=50.000000),Z=(Min=20.000000,Max=20.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.Candle.GFX_Candle_Smoke_Brighten'
        StartVelocityRange=(X=(Min=-0.100000,Max=0.100000),Y=(Min=-0.100000,Max=0.100000),Z=(Min=4.000000,Max=4.000000))
        VelocityLossRange=(X=(Min=0.200000,Max=0.200000),Y=(Min=0.200000,Max=0.200000),Z=(Min=0.200000,Max=0.200000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_CandleSmoke_SpriteEmitter0'
}
