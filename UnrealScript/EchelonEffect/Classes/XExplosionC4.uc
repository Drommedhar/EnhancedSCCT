class XExplosionC4 extends Emitter
    NoUniqueName;

var EDynLight ppLight;

function PostBeginPlay()
{
	Super.PostBeginPlay();

	ppLight = spawn(class'EDynLight', self);
    ppLight.DiffuseRadius = 1000;
    ppLight.LightEffect = LE_EPP_Omni;
    ppLight.LightSet = LS_Particles;
    ppLight.LightBrightness = 252;
    ppLight.LightHue = 25;
    ppLight.LightSaturation = 3;
    ppLight.MaxDistance = 1000;
	PerPixelLightsList[0] = ppLight;

	spawn(class'XExplosionC4_A', self).PerPixelLightsList[0] = ppLight;
}

function Destroyed()
{
	Super.Destroyed();
    ppLight.Destroy();
}

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XExplosionC4_SpriteEmitter0
        FadeOutStartTime=-5.000000
        FadeOut=True
        MaxParticles=5
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=0.300000,RelativeSize=1.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=1.500000)
        StartSizeRange=(X=(Min=250.000000,Max=250.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_glow_material'SFX_Tex.Lightning.GFX_Lightning_Glow'
        LifetimeRange=(Min=0.750000,Max=0.750000)
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XExplosionC4_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XExplosionC4_SpriteEmitter1
        FadeOutStartTime=-1.000000
        FadeOut=True
        MaxParticles=15
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.050000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.250000)
        SizeScale(1)=(RelativeTime=0.085000,RelativeSize=1.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=1.250000)
        StartSizeRange=(X=(Min=100.000000,Max=100.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.GFX_Fire_A2_Comb'
        LifetimeRange=(Min=10.000000,Max=10.000000)
        StartVelocityRange=(X=(Min=-50.000000,Max=50.000000),Y=(Min=-50.000000,Max=50.000000),Z=(Min=0.000000,Max=700.000000))
        VelocityLossRange=(X=(Min=2.000000,Max=2.000000),Y=(Min=2.000000,Max=2.000000),Z=(Min=1.500000,Max=1.500000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XExplosionC4_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XExplosionC4_SpriteEmitter2
        Acceleration=(X=0.000000,Y=0.000000,Z=5.000000)
        FadeOut=True
        MaxParticles=5
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.050000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.250000)
        SizeScale(1)=(RelativeTime=0.150000,RelativeSize=1.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=1.250000)
        StartSizeRange=(X=(Min=150.000000,Max=150.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.GFX_Fire_A_Comb'
        LifetimeRange=(Min=10.000000,Max=10.000000)
        StartVelocityRange=(X=(Min=-400.000000,Max=400.000000),Y=(Min=-400.000000,Max=400.000000),Z=(Min=0.000000,Max=0.000000))
        VelocityLossRange=(X=(Min=2.000000,Max=2.000000),Y=(Min=2.000000,Max=2.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XExplosionC4_SpriteEmitter2'
    Begin Object Class=SpriteEmitter Name=XExplosionC4_SpriteEmitter3
        FadeOutStartTime=0.500000
        FadeOut=True
        FadeInEndTime=0.500000
        FadeIn=True
        MaxParticles=15
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-10.000000,Max=10.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=0.000000,Max=0.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.100000,Max=0.200000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.500000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=100.000000,Max=100.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.GFX_Fire_Anim_Comb'
        LifetimeRange=(Min=10.000000,Max=10.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=700.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=1.500000,Max=1.500000))
    End Object
    Emitters(3)=SpriteEmitter'EchelonEffect.XExplosionC4_SpriteEmitter3'
    Begin Object Class=SpriteEmitter Name=XExplosionC4_SpriteEmitter4
        Acceleration=(X=0.000000,Y=0.000000,Z=5.000000)
        FadeOutStartTime=-2.000000
        FadeOut=True
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.050000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.500000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=100.000000,Max=100.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.GFX_Fire_Anim_Comb'
        LifetimeRange=(Min=6.000000,Max=6.000000)
        StartVelocityRange=(X=(Min=-500.000000,Max=500.000000),Y=(Min=-500.000000,Max=500.000000),Z=(Min=0.000000,Max=0.000000))
        VelocityLossRange=(X=(Min=4.000000,Max=4.000000),Y=(Min=4.000000,Max=4.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(4)=SpriteEmitter'EchelonEffect.XExplosionC4_SpriteEmitter4'
}
