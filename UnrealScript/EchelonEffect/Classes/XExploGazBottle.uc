class XExploGazBottle extends Emitter;

function PostBeginPlay()
{
	local EDynLight	ppLight;
	Super.PostBeginPlay();

	ppLight = spawn(class'EDynLight', self);
	ppLight.LightEffect = LE_EPP_Omni;
	ppLight.LightSet = LS_Particles;
	ppLight.LightBrightness = 255;
	ppLight.LightHue = 21;
	ppLight.LightSaturation = 0;
	ppLight.MaxDistance = 1000;
	PerPixelLightsList[0] = ppLight;
}

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XExploGazBottle_SpriteEmitter0
        FadeOutStartTime=-2.000000
        FadeOut=True
        MaxParticles=5
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.010000,Max=0.200000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.500000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.300000)
        StartSizeRange=(X=(Min=45.000000,Max=55.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=200.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.GFX_Fire_A2_Comb'
        LifetimeRange=(Min=1.000000,Max=1.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=500.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=5.000000,Max=5.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XExploGazBottle_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XExploGazBottle_SpriteEmitter1
        FadeOut=True
        MaxParticles=5
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.050000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.600000)
        SizeScale(1)=(RelativeTime=0.000000,RelativeSize=1.300000)
        StartSizeRange=(X=(Min=60.000000,Max=60.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=200.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_Smoke_Black_Alpha'
        LifetimeRange=(Min=1.000000,Max=2.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=200.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=3.000000,Max=3.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XExploGazBottle_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XExploGazBottle_SpriteEmitter2
        UseDirectionAs=PTDU_Normal
        FadeOutStartTime=-1.000000
        FadeOut=True
        MaxParticles=1
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=50.000000,Max=50.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=200.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Explosion.GFX_explosion_02_Comb'
        LifetimeRange=(Min=0.500000,Max=0.500000)
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XExploGazBottle_SpriteEmitter2'
    Begin Object Class=SpriteEmitter Name=XExploGazBottle_SpriteEmitter3
        FadeOutStartTime=1.000000
        FadeOut=True
        FadeInEndTime=1.000000
        FadeIn=True
        MaxParticles=3
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=50.000000,Max=50.000000))
        SpinParticles=True
        StartSpinRange=(X=(Min=32768.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=1.500000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=25.000000,Max=50.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=20.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.Fire_petit_Comb'
        LifetimeRange=(Min=3.000000,Max=4.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-5.000000,Max=-5.000000))
    End Object
    Emitters(3)=SpriteEmitter'EchelonEffect.XExploGazBottle_SpriteEmitter3'
    Begin Object Class=SpriteEmitter Name=XExploGazBottle_SpriteEmitter4
        FadeOutStartTime=-5.000000
        FadeOut=True
        RespawnDeadParticles=False
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.020000,Max=0.050000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=1.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=50.000000,Max=50.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=200.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_Smoke_Black_Alpha'
        StartVelocityRange=(X=(Min=500.000000,Max=-500.000000),Y=(Min=-500.000000,Max=500.000000),Z=(Min=0.000000,Max=0.000000))
        VelocityLossRange=(X=(Min=6.000000,Max=6.000000),Y=(Min=6.000000,Max=6.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(4)=SpriteEmitter'EchelonEffect.XExploGazBottle_SpriteEmitter4'
    Begin Object Class=SpriteEmitter Name=XExploGazBottle_SpriteEmitter5
        FadeOut=True
        FadeInEndTime=0.500000
        MaxParticles=1
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=3.000000)
        StartSizeRange=(X=(Min=20.000000,Max=50.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=200.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.GFX_Fire_A2_Comb'
        LifetimeRange=(Min=0.500000,Max=0.500000)
    End Object
    Emitters(5)=SpriteEmitter'EchelonEffect.XExploGazBottle_SpriteEmitter5'
    bSideFadeEffect=True
    DrawScale=0.200000
}
