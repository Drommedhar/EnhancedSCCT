class XImpactOcp extends Emitter;

function PostBeginPlay()
{
	Super.PostBeginPlay();
	SetBase(Owner);
}

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XImpactOcp_SpriteEmitter0
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=53,G=0,R=0,A=0))
        ColorScale(1)=(RelativeTime=0.500000,Color=(B=53,G=0,R=0,A=0))
        ColorScale(2)=(RelativeTime=0.501000,Color=(B=0,G=0,R=0,A=0))
        ColorScale(3)=(RelativeTime=1.000000,Color=(B=0,G=0,R=0,A=0))
        ColorScaleRepeats=10.000000
        FadeOutStartTime=0.750000
        FadeOut=True
        FadeInEndTime=0.750000
        FadeIn=True
        MaxParticles=30
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-20.000000,Max=20.000000),Y=(Min=-20.000000,Max=20.000000),Z=(Min=-20.000000,Max=20.000000))
        StartSizeRange=(X=(Min=50.000000,Max=50.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=10.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Lightning.Spec_Comb'
        LifetimeRange=(Min=1.500000,Max=1.500000)
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XImpactOcp_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XImpactOcp_SpriteEmitter1
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=255,G=168,R=168,A=0))
        ColorScale(1)=(RelativeTime=0.500000,Color=(B=255,G=0,R=0,A=0))
        ColorScale(2)=(RelativeTime=0.501000,Color=(B=0,G=0,R=0,A=0))
        ColorScale(3)=(RelativeTime=1.000000,Color=(B=0,G=0,R=0,A=0))
        ColorScaleRepeats=10.000000
        MaxParticles=30
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-8.000000,Max=8.000000),Y=(Min=-8.000000,Max=8.000000),Z=(Min=-8.000000,Max=8.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.250000,Max=0.500000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=15.000000,Max=15.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=10.000000
        AutomaticInitialSpawning=False
        Material=SCX_glow_material'SFX_Tex.Embers.Embers_Fire_01'
        LifetimeRange=(Min=0.250000,Max=0.250000)
        InitialDelayRange=(Min=0.400000,Max=0.400000)
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XImpactOcp_SpriteEmitter1'
}
