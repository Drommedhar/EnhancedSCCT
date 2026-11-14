class XSmokeCloud extends Emitter
	NoUniqueName;

var actor Timee;
var EDynLight ppLight;

function PostBeginPlay()
{
	Super.PostBeginPlay();

	// Setup emitter light
	ppLight = spawn(class'EDynLight', self);
	ppLight.SetBase(self);
	ppLight.FlickerMinIntensity = 77;
	ppLight.LightEffect = LE_EPP_Omni;
	ppLight.LightSet = LS_Particles;
	ppLight.LightBrightness = 71;
	ppLight.LightHue = 16;
	ppLight.LightSaturation = 153;
	PerPixelLightsList[0] = ppLight;
}

function StartTimer(actor t, float secs)
{
	Timee = t;
	SetTimer(secs, false);
}
function Timer()
{
	Timee.EndEvent();
}

function Destroyed()
{
	Super.Destroyed();
	ppLight.Destroy();
}

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XSmokeCloud_SpriteEmitter0
        Acceleration=(X=0.000000,Y=0.000000,Z=250.000000)
        FadeOutStartTime=2.000000
        FadeOut=True
        FadeInEndTime=0.200000
        FadeIn=True
        MaxParticles=15
        ResetAfterChange=True
        RespawnDeadParticles=False
        UseRotationFrom=PTRS_Actor
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.050000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.300000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=5.000000)
        StartSizeRange=(X=(Min=50.000000,Max=150.000000),Y=(Min=100.000000,Max=100.000000),Z=(Min=100.000000,Max=100.000000))
        UniformSize=True
        InitialParticlesPerSecond=6.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_Smoke_Alpha'
        LifetimeRange=(Min=6.000000,Max=6.000000)
        StartVelocityRange=(X=(Min=10.000000,Max=50.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=350.000000,Max=500.000000))
        VelocityLossRange=(X=(Min=3.000000,Max=3.000000),Y=(Min=3.000000,Max=3.000000),Z=(Min=3.000000,Max=3.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XSmokeCloud_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XSmokeCloud_SpriteEmitter1
        Acceleration=(X=0.000000,Y=0.000000,Z=5.000000)
        FadeOutStartTime=10.000000
        FadeOut=True
        FadeInEndTime=5.000000
        FadeIn=True
        MaxParticles=15
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-200.000000,Max=200.000000),Y=(Min=-200.000000,Max=200.000000),Z=(Min=-200.000000,Max=200.000000))
        UseRotationFrom=PTRS_Actor
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.050000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=3.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=4.000000)
        StartSizeRange=(X=(Min=80.000000,Max=80.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=2.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_Smoke_Alpha'
        LifetimeRange=(Min=15.000000,Max=15.000000)
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XSmokeCloud_SpriteEmitter1'
    bUsePointLuminosity=True
    bUseSynchedRand=True
    bUnlit=False
    HeatOpacity=0.150000
}
