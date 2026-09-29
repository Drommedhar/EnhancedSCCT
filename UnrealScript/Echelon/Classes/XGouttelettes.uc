class XGouttelettes extends ELightning;

defaultproperties
{
    weatherPropArray(0)=(interval=(Min=2.000000,Max=5.000000),flashDuration=(Min=1.000000,Max=1.000000),soundDelay=2.000000)
    Begin Object Class=SpriteEmitter Name=XGouttelettes_SpriteEmitter0
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-700.000000)
        FadeOutStartTime=0.800000
        FadeOut=True
        MaxParticles=2
        RespawnDeadParticles=False
        AutoDestroy=False
        StartLocationRange=(X=(Min=22.000000,Max=22.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartLocationPolarRange=(X=(Min=50.000000,Max=50.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=0.200000,RelativeSize=1.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=1.000000,Max=1.500000),Y=(Min=4.000000,Max=8.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=1.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Goute_Alpha'
        LifetimeRange=(Min=0.800000,Max=1.000000)
    End Object
    Emitters(0)=SpriteEmitter'Echelon.XGouttelettes_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XGouttelettes_SpriteEmitter1
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-700.000000)
        FadeOutStartTime=0.800000
        FadeOut=True
        MaxParticles=2
        RespawnDeadParticles=False
        AutoDestroy=False
        StartLocationRange=(X=(Min=12.000000,Max=12.000000),Y=(Min=-20.000000,Max=-20.000000),Z=(Min=-2.000000,Max=-2.000000))
        StartLocationPolarRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=20.000000,Max=20.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=0.200000,RelativeSize=1.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=1.000000,Max=2.000000),Y=(Min=4.000000,Max=8.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=3.000000
        Material=SCX_particle_material'SFX_Tex.water.GFX_Goute_Alpha'
        LifetimeRange=(Min=1.200000,Max=1.000000)
    End Object
    Emitters(1)=SpriteEmitter'Echelon.XGouttelettes_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XGouttelettes_SpriteEmitter2
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-700.000000)
        FadeOutStartTime=0.800000
        FadeOut=True
        MaxParticles=2
        RespawnDeadParticles=False
        AutoDestroy=False
        StartLocationRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=20.000000,Max=20.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=0.200000,RelativeSize=1.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=1.000000,Max=2.000000),Y=(Min=4.000000,Max=8.000000),Z=(Min=1.000000,Max=1.000000))
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Goute_Alpha'
        LifetimeRange=(Min=1.500000,Max=1.000000)
    End Object
    Emitters(2)=SpriteEmitter'Echelon.XGouttelettes_SpriteEmitter2'
    GlobalOffsetRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000))
}
