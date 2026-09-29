class XExploGazol extends Emitter;

var EDynLight ppLight;

function PostBeginPlay()
{
    super.PostBeginPlay();
   	ppLight = spawn(class'EDynLight', self);
   	ppLight.SetBase(self);
   	ppLight.DiffuseRadius=1000;
    ppLight.LightEffect=LE_EPP_Omni;
    ppLight.LightSet=LS_Particles;
    ppLight.LightBrightness=252;
    ppLight.LightHue=25;
    ppLight.LightSaturation=3;
    ppLight.MaxDistance=1000.000000;

    PerPixelLightsList[0]=ppLight;

	spawn(class'XExploGazol_A', self).PerPixelLightsList[0] = ppLight;
}

function Destroyed()
{
	Super.Destroyed();
	ppLight.Destroy();
}

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XExploGazol_SpriteEmitter0
        FadeOutStartTime=5.000000
        FadeOut=True
        MaxParticles=7
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-10.000000,Max=10.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=0.000000,Max=0.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.050000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSizeRange=(X=(Min=125.000000,Max=150.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_Smoke_Black_Alpha'
        LifetimeRange=(Min=10.000000,Max=10.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=400.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=1.000000,Max=1.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XExploGazol_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XExploGazol_SpriteEmitter1
        FadeOut=True
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.050000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=0.100000,RelativeSize=1.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=125.000000,Max=150.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_Smoke_Black_Alpha'
        StartVelocityRange=(X=(Min=-200.000000,Max=200.000000),Y=(Min=-200.000000,Max=200.000000),Z=(Min=0.000000,Max=0.000000))
        VelocityLossRange=(X=(Min=2.000000,Max=2.000000),Y=(Min=2.000000,Max=2.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XExploGazol_SpriteEmitter1'
    bUnlit=False
    RenderPriority=RP_09
}
