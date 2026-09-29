class XExploGlassBottle extends Emitter;

var EDynLight ppLight;

function PostBeginPlay()
{
	Super.PostBeginPlay();

	ppLight = spawn(class'EDynLight', self);
    ppLight.DiffuseRadius = 1000;
    ppLight.LightEffect = LE_EPP_Omni;
    ppLight.LightSet = LS_Particles;
    ppLight.LightBrightness = 250;
    ppLight.MaxDistance = 1000;
	PerPixelLightsList[0] = ppLight;
}

function Destroyed()
{
	Super.Destroyed();
	ppLight.Destroy();
}

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XExploGlassBottle_SpriteEmitter0
        Acceleration=(X=0.000000,Y=0.000000,Z=-980.000000)
        UseCollision=True
        DampingFactorRange=(X=(Min=0.800000,Max=0.800000),Y=(Min=0.800000,Max=0.800000),Z=(Min=0.600000,Max=0.500000))
        LightingAttenuationFactor=0.500000
        FadeOutStartTime=1.500000
        FadeOut=True
        MaxParticles=30
        ResetAfterChange=True
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-5.000000,Max=5.000000),Y=(Min=-5.000000,Max=5.000000),Z=(Min=-5.000000,Max=5.000000))
        SpinsPerSecondRange=(X=(Min=-10.000000,Max=10.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=-10.000000,Max=10.000000))
        DampRotation=True
        RotationDampingFactorRange=(X=(Min=1.000000,Max=1.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        RotationNormal=(X=20.000000,Y=20.000000,Z=20.000000)
        UseRegularSizeScale=False
        StartSizeRange=(X=(Min=0.500000,Max=3.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Fragment.GFX_Glass_Sprite_Brighten'
        LifetimeRange=(Min=20.000000,Max=20.000000)
        StartVelocityRange=(X=(Min=-100.000000,Max=100.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=-50.000000,Max=300.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XExploGlassBottle_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XExploGlassBottle_SpriteEmitter1
        FadeOutStartTime=-5.000000
        FadeOut=True
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.500000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.750000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.500000)
        StartSizeRange=(X=(Min=20.000000,Max=20.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=50.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_SmokeBain_HOK_Brighten'
        LifetimeRange=(Min=1.500000,Max=1.500000)
        StartVelocityRange=(X=(Min=-200.000000,Max=200.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=-10.000000,Max=10.000000))
        VelocityLossRange=(X=(Min=10.000000,Max=10.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XExploGlassBottle_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XExploGlassBottle_SpriteEmitter2
        FadeOutStartTime=-5.000000
        FadeOut=True
        RespawnDeadParticles=False
        SpinParticles=True
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.750000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.500000)
        StartSizeRange=(X=(Min=20.000000,Max=20.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=50.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_SmokeBain_HOK_Brighten'
        LifetimeRange=(Min=1.500000,Max=1.500000)
        StartVelocityRange=(X=(Min=0.000000,Max=500.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=-10.000000,Max=10.000000))
        VelocityLossRange=(X=(Min=10.000000,Max=10.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XExploGlassBottle_SpriteEmitter2'
    NoLightBrightness=100
}
