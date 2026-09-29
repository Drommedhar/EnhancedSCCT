class XEM_WaterTrail extends Emitter
	NoUniqueName;

var EDynLight ppLight;

function PostBeginPlay()
{
	Super.PostBeginPlay();

	// Setup emitter light
	ppLight = spawn(class'EDynLight', self, , Location - vect(0, 0, 30));
	ppLight.SetBase(self);
    ppLight.DiffuseRadius = 1000;
    ppLight.LightEffect = LE_EPP_Omni;
    ppLight.LightSet = LS_Particles;
    ppLight.LightBrightness = 5;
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
    Begin Object Class=SpriteEmitter Name=XEM_WaterTrail_SpriteEmitter0
        UseDirectionAs=PTDU_Normal
        FadeOutStartTime=0.300000
        FadeOut=True
        FadeInEndTime=0.300000
        FadeIn=True
        CoordinateSystem=PTCS_Relative
        MaxParticles=3
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=-1.000000,Max=1.000000),Z=(Min=0.000000,Max=0.000000))
        StartLocationPolarRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=-1.000000,Max=1.000000),Z=(Min=-1.000000,Max=1.000000))
        AcceptsProjectors=True
        SpinParticles=True
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=3.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=10.000000)
        StartSizeRange=(X=(Min=10.000000,Max=10.000000),Y=(Min=10.000000,Max=10.000000),Z=(Min=10.000000,Max=10.000000))
        UniformSize=True
        InitialParticlesPerSecond=5.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_TrailAdd_Particle'
        LifetimeRange=(Min=1.000000,Max=1.000000)
        StartVelocityRange=(X=(Min=2.000000,Max=2.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_WaterTrail_SpriteEmitter0'
    NoLightBrightness=80
    bUnlit=False
    HeatOpacity=0.150000
}
