class XLightningCloud extends ELightning
    //dependson(ELightning)
    ;

defaultproperties
{
    SyncLightsWithFlash=False
    weatherPropArray(0)=(interval=(Min=12.000000,Max=15.000000),flashDuration=(Min=0.000000,Max=0.000000),soundDelay=0.000000)
    Begin Object Class=SpriteEmitter Name=SpriteEmitterLightning
        UseDirectionAs=PTDU_Normal
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.050000,Color=(B=159,G=98,R=96,A=0))
        ColorScale(1)=(RelativeTime=0.100000,Color=(B=0,G=0,R=0,A=0))
        ColorScale(2)=(RelativeTime=0.150000,Color=(B=167,G=122,R=116,A=0))
        ColorScale(3)=(RelativeTime=0.200000,Color=(B=0,G=0,R=0,A=0))
        ColorScale(4)=(RelativeTime=1.000000,Color=(B=0,G=0,R=0,A=0))
        ColorScaleRepeats=3.000000
        FadeOutStartTime=0.200000
        FadeOut=True
        MaxParticles=4
        ResetAfterChange=True
        RespawnDeadParticles=False
        AutoDestroy=False
        AutoResetTimeRange=(Min=1.000000,Max=1.000000)
        StartLocationRange=(X=(Min=-500.000000,Max=500.000000),Y=(Min=-500.000000,Max=500.000000),Z=(Min=0.000000,Max=0.000000))
        RotationOffset=(Pitch=5000,Yaw=5000,Roll=5000)
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.000001),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        DampRotation=True
        RotationNormal=(X=500.000000,Y=500.000000,Z=500.000000)
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=2.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=5.000000)
        StartSizeRange=(X=(Min=300.000000,Max=400.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        Material=SCX_particle_material'SFX_Tex.Lightning.GFX_Lightning_Cloud_Add'
        LifetimeRange=(Min=8.000000,Max=20.000000)
    End Object
    Emitters(0)=SpriteEmitter'Echelon.SpriteEmitterLightning'
}
