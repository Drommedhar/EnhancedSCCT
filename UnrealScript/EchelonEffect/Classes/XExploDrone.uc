class XExploDrone extends Emitter;

var EDynLight ppLight;

function PostBeginPlay()
{
	Super.PostBeginPlay();

	ppLight = spawn(class'EDynLight', self);
	ppLight.SetBase(self);
    ppLight.DiffuseRadius = 1000;
    ppLight.LightEffect = LE_EPP_Omni;
    ppLight.LightSet = LS_Particles;
    ppLight.LightBrightness = 255;
    ppLight.LightHue = 21;
    ppLight.LightSaturation = 0;
    ppLight.MaxDistance = 1000;
	PerPixelLightsList[0] = ppLight;

    spawn(class'XExploDrone_A', self).PerPixelLightsList[0] = ppLight;
    spawn(class'XExploDrone_B', self).PerPixelLightsList[0] = ppLight;
}

function Destroyed()
{
	Super.Destroyed();
	ppLight.Destroy();
}

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XExploDrone_SpriteEmitter0
        Acceleration=(X=0.000000,Y=0.000000,Z=-20.000000)
        FadeOut=True
        MaxParticles=20
        RespawnDeadParticles=False
        SpinParticles=True
        SpinCCWorCW=(X=1.000000,Y=1.000000,Z=1.000000)
        SpinsPerSecondRange=(X=(Min=0.050000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.500000)
        SizeScale(1)=(RelativeTime=0.100000,RelativeSize=1.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=100.000000,Max=100.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.GFX_Fire_A_Comb'
        LifetimeRange=(Min=3.000000,Max=3.000000)
        StartVelocityRange=(X=(Min=1500.000000,Max=-1500.000000),Y=(Min=-1500.000000,Max=1500.000000),Z=(Min=0.000000,Max=0.000000))
        VelocityLossRange=(X=(Min=6.000000,Max=6.000000),Y=(Min=6.000000,Max=6.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XExploDrone_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XExploDrone_SpriteEmitter1
        UseDirectionAs=PTDU_Normal
        Acceleration=(X=0.000000,Y=0.000000,Z=-20.000000)
        ColorMultiplierRange=(X=(Min=1.000000,Max=1.000000),Y=(Min=0.500000,Max=0.500000),Z=(Min=0.200000,Max=0.200000))
        FadeOutStartTime=0.500000
        FadeOut=True
        MaxParticles=2
        RespawnDeadParticles=False
        SpinParticles=True
        SpinCCWorCW=(X=0.000000,Y=0.000000,Z=0.000000)
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=0.100000,RelativeSize=1.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=250.000000,Max=250.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=8.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_expsmoke_Alpha'
        LifetimeRange=(Min=1.000000,Max=1.000000)
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XExploDrone_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XExploDrone_SpriteEmitter2
        UseDirectionAs=PTDU_Up
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=126,G=143,R=141,A=0))
        ColorScale(1)=(RelativeTime=1.000000,Color=(B=0,G=0,R=0,A=0))
        MaxParticles=5
        RespawnDeadParticles=False
        SpinCCWorCW=(X=0.000000,Y=0.000000,Z=0.000000)
        SpinsPerSecondRange=(X=(Min=0.050000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.500000)
        SizeScale(1)=(RelativeTime=0.100000,RelativeSize=1.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=80.000000,Max=80.000000),Y=(Min=150.000000,Max=150.000000),Z=(Min=80.000000,Max=80.000000))
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.Fire_Mine_Comb'
        LifetimeRange=(Min=0.500000,Max=0.500000)
        StartVelocityRange=(X=(Min=-1000.000000,Max=1000.000000),Y=(Min=-1000.000000,Max=1000.000000),Z=(Min=-1000.000000,Max=1000.000000))
        VelocityLossRange=(X=(Min=3.000000,Max=3.000000),Y=(Min=3.000000,Max=3.000000),Z=(Min=3.000000,Max=3.000000))
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XExploDrone_SpriteEmitter2'
    Begin Object Class=SpriteEmitter Name=XExploDrone_SpriteEmitter3
        UseDirectionAs=PTDU_Normal
        FadeOutStartTime=-10.000000
        FadeOut=True
        MaxParticles=2
        RespawnDeadParticles=False
        SpinParticles=True
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=0.150000,RelativeSize=2.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=2.200000)
        StartSizeRange=(X=(Min=200.000000,Max=200.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Explosion.GFX_explosion_02_Comb'
        LifetimeRange=(Min=1.500000,Max=2.000000)
    End Object
    Emitters(3)=SpriteEmitter'EchelonEffect.XExploDrone_SpriteEmitter3'
    Begin Object Class=SpriteEmitter Name=XExploDrone_SpriteEmitter4
        FadeOutStartTime=-10.000000
        FadeOut=True
        MaxParticles=1
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=0.150000,RelativeSize=2.000000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=2.200000)
        StartSizeRange=(X=(Min=150.000000,Max=150.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Explosion.GFX_explosion_02_Comb'
        LifetimeRange=(Min=2.000000,Max=2.000000)
    End Object
    Emitters(4)=SpriteEmitter'EchelonEffect.XExploDrone_SpriteEmitter4'
    Begin Object Class=SpriteEmitter Name=XExploDrone_SpriteEmitter5
        Acceleration=(X=0.000000,Y=0.000000,Z=-980.000000)
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=1.000000,Max=2.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSizeRange=(X=(Min=5.000000,Max=20.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.FirePaper_Comb'
        StartVelocityRange=(X=(Min=-2000.000000,Max=2000.000000),Y=(Min=-2000.000000,Max=2000.000000),Z=(Min=-200.000000,Max=1000.000000))
        VelocityLossRange=(X=(Min=3.000000,Max=3.000000),Y=(Min=3.000000,Max=3.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(5)=SpriteEmitter'EchelonEffect.XExploDrone_SpriteEmitter5'
    HeatOpacity=2.000000
    HeatIntensity=4.000000
}
